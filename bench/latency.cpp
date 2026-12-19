// How long the engine holds audio back. A speech clip is pushed in 10 ms
// chunks at the pace a microphone delivers them, and a polling host records
// when each packet and the first SPEECH_BEGIN come out. A packet's latency is
// the time from the push that completed its 20 ms frame to its arrival, so
// 0 means the engine added nothing. The chunks arrive as a live capture's do;
// "pushed" sends them through mockingbird_push_pcm instead, where the slow
// models run in line.
//
//   ./bench_latency [seconds] [pushed]        (default 20)
#include "live_feed.hpp"
#include "wav.hpp"

#include <mockingbird/mockingbird.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;

bool g_pushed = false;

constexpr uint32_t kChunk        = 160;
constexpr uint64_t kChunkUs      = 10000;
constexpr uint64_t kFrameUs      = 20000;
constexpr uint64_t kFirstTsUs    = 1000000;

struct Arrival {
    uint64_t          ts_us;
    Clock::time_point at;
};

struct Observed {
    std::vector<Arrival> packets;
    Clock::time_point    speech{};
    bool                 heard = false;
};

/// Windows rounds any sleep up to its 15.6 ms timer, so the reader yields there.
void wait_briefly() {
#if defined(_WIN32)
    std::this_thread::yield();
#else
    std::this_thread::sleep_for(std::chrono::microseconds(50));
#endif
}

void feed(mockingbird_engine_t* e, const int16_t* chunk, uint64_t ts_us) {
    if (g_pushed) {
        mockingbird_push_pcm(e, chunk, kChunk, ts_us);
        return;
    }
    bench::LiveFeed::deliver(chunk, kChunk, ts_us);
}

void collect(mockingbird_engine_t* e, Observed& out) {
    mockingbird_packet_t pkt{};
    while (mockingbird_drain(e, &pkt) == MOCKINGBIRD_OK) {
        if ((pkt.flags & MOCKINGBIRD_PKT_FLAG_PREROLL) == 0) out.packets.push_back({pkt.capture_ts_us, Clock::now()});
        mockingbird_release(e, &pkt);
    }
    mockingbird_event_t evt{};
    while (mockingbird_poll_event(e, &evt) == MOCKINGBIRD_OK) {
        if (evt.type != MOCKINGBIRD_EVT_SPEECH_BEGIN || out.heard) continue;
        out.heard  = true;
        out.speech = Clock::now();
    }
}

double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

double at_rank(const std::vector<double>& sorted, double q) {
    return sorted[static_cast<size_t>(q * static_cast<double>(sorted.size() - 1))];
}

void report(const char* name, const Observed& seen, const std::vector<Clock::time_point>& pushed) {
    std::vector<double> late;
    for (const Arrival& a : seen.packets) {
        const size_t last_chunk = static_cast<size_t>((a.ts_us - kFirstTsUs + kFrameUs) / kChunkUs) - 1;
        if (last_chunk < pushed.size()) late.push_back(ms(a.at - pushed[last_chunk]));
    }
    if (late.empty()) {
        std::printf("%-30s  no packets\n", name);
        return;
    }
    std::sort(late.begin(), late.end());
    std::printf("%-30s  p50 %6.2f  p95 %6.2f  p99 %6.2f  max %6.2f ms   speech after %6.1f ms\n", name,
                at_rank(late, 0.5), at_rank(late, 0.95), at_rank(late, 0.99), late.back(),
                seen.heard ? ms(seen.speech - pushed.front()) : -1.0);
}

void run(const char* name, mockingbird_config_t cfg, const std::vector<int16_t>& audio) {
    if (const char* only = std::getenv("MOCKINGBIRD_BENCH_ONLY"); only && !std::strstr(name, only)) return;
    mockingbird_engine_t* e = nullptr;
    if (mockingbird_create(&cfg, &e) != MOCKINGBIRD_OK || mockingbird_start(e) != MOCKINGBIRD_OK) {
        std::printf("%-30s  SKIPPED\n", name);
        mockingbird_destroy(e);
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    std::atomic<bool> done{false};
    Observed          seen;
    std::thread       host([&] {
        while (!done.load()) {
            collect(e, seen);
            wait_briefly();
        }
    });
    std::vector<Clock::time_point> pushed;
    const auto                     start = Clock::now();
    for (size_t i = 0; (i + 1) * kChunk <= audio.size(); ++i) {
        std::this_thread::sleep_until(start + std::chrono::microseconds(i * kChunkUs));
        pushed.push_back(Clock::now());
        feed(e, audio.data() + i * kChunk, kFirstTsUs + i * kChunkUs);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    done = true;
    host.join();
    report(name, seen, pushed);
    mockingbird_stop(e);
    mockingbird_destroy(e);
}

mockingbird_config_t base() {
    mockingbird_config_t c{};
    mockingbird_config_defaults(&c);
    c.backend        = g_pushed ? MOCKINGBIRD_BACKEND_HOST_PCM : MOCKINGBIRD_BACKEND_MINIAUDIO;
    c.codec          = MOCKINGBIRD_CODEC_OPUS;
    c.enable_anomaly = 0;
    return c;
}

}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const size_t      seconds = argc > 1 ? static_cast<size_t>(std::atoi(argv[1])) : 20;
    g_pushed                  = argc > 2 && std::strcmp(argv[2], "pushed") == 0;
    if (!g_pushed) bench::LiveFeed::install();
    const char*       env     = std::getenv("MOCKINGBIRD_BENCH_FIXTURES");
    const std::string dir     = env != nullptr ? env : MOCKINGBIRD_BENCH_FIXTURE_DIR;
    const std::string silero = dir + "/silero_vad.onnx", yamnet = dir + "/yamnet_3s.onnx";
    const auto        audio = bench::looped(bench::read_wav(dir + "/hello.wav"), seconds * 16000);
    std::printf("Mockingbird %s, %zu s of %s speech at microphone pace per config\n\n",
                mockingbird_version_string(), seconds, g_pushed ? "pushed" : "live");

    auto fast = base();
    run("fast VAD", fast, audio);
    auto neural = base();
    neural.vad_tier              = MOCKINGBIRD_VAD_NEURAL;
    neural.neural_vad_model_path = silero.c_str();
    run("neural VAD", neural, audio);
    auto sounds = neural;
    sounds.enable_sound_class     = 1;
    sounds.sound_class_model_path = yamnet.c_str();
    run("neural VAD + YAMNet", sounds, audio);
    auto all = sounds;
    all.enable_rnnoise = 1;
    all.enable_anomaly = 1;
    run("everything", all, audio);
    return 0;
}
