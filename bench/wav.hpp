// Reads the bundled 16-bit mono WAV fixtures and repeats one to a length.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace bench {
inline std::vector<int16_t> read_wav(const std::string& path) {
    std::vector<uint8_t> bytes;
    if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
        uint8_t block[4096];
        for (size_t n = 0; (n = std::fread(block, 1, sizeof(block), f)) > 0;) bytes.insert(bytes.end(), block, block + n);
        std::fclose(f);
    }
    for (size_t at = 12; at + 8 <= bytes.size();) {
        uint32_t size = 0;
        std::memcpy(&size, &bytes[at + 4], sizeof(size));
        if (std::memcmp(&bytes[at], "data", 4) == 0 && at + 8 + size <= bytes.size()) {
            std::vector<int16_t> pcm(size / 2);
            std::memcpy(pcm.data(), &bytes[at + 8], pcm.size() * 2);
            return pcm;
        }
        at += 8 + size + (size & 1u);
    }
    return {};
}

inline std::vector<int16_t> looped(const std::vector<int16_t>& clip, size_t samples) {
    std::vector<int16_t> out;
    while (!clip.empty() && out.size() < samples) out.insert(out.end(), clip.begin(), clip.end());
    out.resize(samples);
    return out;
}

}
