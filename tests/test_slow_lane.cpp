// The slow models on live capture: the worker hands them over without
// waiting, their results come back on the worker, and stop loses none.

#include "doctest.h"
#include "engine.hpp"
#include "live_capture_fixture.hpp"
#include "mockingbird/mockingbird.h"
#include "worker/slow_lane.hpp"
#include "../bench/wav.hpp"

#include <future>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {
struct Seen {
    std::vector<mockingbird_event_t> events;
    std::set<std::thread::id>        threads;

    size_t count(mockingbird_event_type_t type) const {
        size_t n = 0;
        for (const auto& e : events) n += e.type == type ? 1u : 0u;
        return n;
    }
};

void on_event(const mockingbird_event_t* evt, void* user) {
    auto* seen = static_cast<Seen*>(user);
    seen->events.push_back(*evt);
    seen->threads.insert(std::this_thread::get_id());
}

mockingbird_engine_t* live_engine(mockingbird_config_t cfg, Seen& seen) {
    cfg.backend         = MOCKINGBIRD_BACKEND_MINIAUDIO;
    cfg.enable_anomaly  = 0;
    cfg.pcm_ring_frames = 1u << 18;
    mockingbird_engine_t* e = nullptr;
    REQUIRE(mockingbird_create(&cfg, &e) == MOCKINGBIRD_OK);
    REQUIRE(mockingbird_set_event_callback(e, on_event, &seen) == MOCKINGBIRD_OK);
    return e;
}

mockingbird_config_t defaults() {
    mockingbird_config_t cfg{};
    mockingbird_config_defaults(&cfg);
    return cfg;
}

void play(const std::vector<int16_t>& audio) {
    for (size_t i = 0; i + 320 <= audio.size(); i += 320) {
        LiveCapture::deliver(audio.data() + i, 320, i * 1'000'000ull / 16000);
    }
}

}

TEST_CASE("SlowLane: live work never holds up the caller and is collected once done") {
    LiveCapture live;
    Seen        seen;
    mockingbird_engine_t* e = live_engine(defaults(), seen);
    {
        mockingbird::SlowLane lane(e);
        std::promise<void>    release;
        auto                  gate      = release.get_future().share();
        int                   collected = 0;
        REQUIRE(lane.run([&collected, gate]() -> mockingbird::SlowLane::Outcome {
            gate.wait();
            return [&collected] { ++collected; };
        }));
        lane.collect();
        CHECK(collected == 0);
        release.set_value();
        lane.finish();
        CHECK(collected == 1);
        CHECK(lane.take_busy_ns() > 0);
    }
    mockingbird_destroy(e);
}

TEST_CASE("SlowLane: work that throws has no outcome and later work still runs") {
    LiveCapture live;
    Seen        seen;
    mockingbird_engine_t* e = live_engine(defaults(), seen);
    {
        mockingbird::SlowLane lane(e);
        int                   collected = 0;
        REQUIRE(lane.run([]() -> mockingbird::SlowLane::Outcome { throw std::bad_alloc(); }));
        REQUIRE(lane.run([&collected]() -> mockingbird::SlowLane::Outcome { return [&collected] { ++collected; }; }));
        lane.finish();
        CHECK(collected == 1);
        CHECK_FALSE(lane.run([]() -> mockingbird::SlowLane::Outcome { return {}; }));
    }
    mockingbird_destroy(e);
}

#ifdef MOCKINGBIRD_HAVE_SOUND_CLASS

TEST_CASE("SlowLane: live sound events come from the worker and every due inference is counted") {
    const std::string fixtures = MOCKINGBIRD_TEST_FIXTURE_DIR;
    const std::string yamnet   = fixtures + "/yamnet_3s.onnx";
    LiveCapture live;
    Seen        seen;
    mockingbird_config_t cfg    = defaults();
    cfg.enable_sound_class      = 1;
    cfg.sound_class_model_path  = yamnet.c_str();
    cfg.sound_class_threshold   = 0.1f;
    cfg.sound_class_interval_ms = 500;
    mockingbird_engine_t* e = live_engine(cfg, seen);
    const auto audio = bench::read_wav(fixtures + "/hello.wav");
    REQUIRE(mockingbird_start(e) == MOCKINGBIRD_OK);
    for (int i = 0; i < 4; ++i) play(audio);
    REQUIRE(mockingbird_stop(e) == MOCKINGBIRD_OK);

    mockingbird_stats_t st{};
    REQUIRE(mockingbird_get_stats(e, &st) == MOCKINGBIRD_OK);
    const uint64_t frames = st.frames_captured / 320;
    REQUIRE(frames > 200u);
    CHECK(st.sound_class_inferences >= 1u);
    CHECK(st.sound_class_inferences + st.sound_class_inferences_skipped >= (frames - 100) / 25);
    CHECK(seen.count(MOCKINGBIRD_EVT_SOUND_CLASS) >= 1u);
    CHECK(seen.count(MOCKINGBIRD_EVT_SPEECH_BEGIN) >= 1u);
    CHECK(seen.threads.size() == 1u);
    mockingbird_destroy(e);
}

TEST_CASE("SlowLane: a live utterance gets its speaker verdict by the time stop returns") {
    const std::string fixtures = MOCKINGBIRD_TEST_FIXTURE_DIR;
    const std::string model    = fixtures + "/../../models/speaker_campplus.onnx";
    LiveCapture live;
    Seen        seen;
    mockingbird_config_t cfg = defaults();
    cfg.vad_aggressiveness   = 3;
    mockingbird_engine_t* e  = live_engine(cfg, seen);
    REQUIRE(mockingbird_set_speaker_model(e, model.c_str()) == MOCKINGBIRD_OK);
    auto audio = bench::read_wav(fixtures + "/speaker_a1.wav");
    std::vector<float> target(192);
    uint32_t dim = 0;
    REQUIRE(mockingbird_speaker_embedding(e, audio.data(), static_cast<uint32_t>(audio.size()), target.data(), 192,
                                          &dim) == MOCKINGBIRD_OK);
    REQUIRE(mockingbird_set_target_speaker(e, target.data(), dim, 0.0f) == MOCKINGBIRD_OK);
    audio.insert(audio.begin(), 16000, 0);
    audio.insert(audio.end(), 16000, 0);
    REQUIRE(mockingbird_start(e) == MOCKINGBIRD_OK);
    play(audio);
    REQUIRE(mockingbird_stop(e) == MOCKINGBIRD_OK);
    REQUIRE(seen.count(MOCKINGBIRD_EVT_SPEAKER) >= 1u);
    for (const auto& evt : seen.events) {
        if (evt.type == MOCKINGBIRD_EVT_SPEAKER) CHECK(evt.reason_mask == 1u);
    }
    CHECK(seen.threads.size() == 1u);
    mockingbird_destroy(e);
}

#endif
