#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace acpixel {
enum class Layout { RGB8, RGB10, RGB16, Half, Float };

inline float half(uint16_t v) {
    unsigned exp = (v >> 10) & 31, frac = v & 1023;
    if (exp == 31) return frac ? NAN : INFINITY;
    float x = std::ldexp(float(exp ? 1024 + frac : frac), int(exp ? exp : 1) - 25);
    return v & 32768 ? -x : x;
}

struct Stats {
    unsigned valid = 0, bad = 0, edges = 0, centerEdges = 0;
    uint32_t hash = 2166136261u;
    float lo = INFINITY, hi = -INFINITY;
    double sum = 0;
};

// Channel order does not affect mean intensity or maximum channel difference.
// Ignore alpha/X. Compare neighbours in each row, excluding the HUD margins
// separately. Keep HDR range and count nonfinite samples before any clamping.
constexpr unsigned W = 64, H = 36;
inline Stats measure(const void* bits, unsigned pitch, Layout layout) {
    Stats s;
    for (unsigned y = 0; y < H; ++y) {
        auto row = static_cast<const uint8_t*>(bits) + y * pitch;
        float prev[3]{};
        bool adjacent = false;
        for (unsigned x = 0; x < W; ++x) {
            float rgb[3];
            if (layout == Layout::Float) std::memcpy(rgb, row + x * 16, 12);
            else if (layout == Layout::Half || layout == Layout::RGB16) {
                uint16_t v[3];
                std::memcpy(v, row + x * 8, 6);
                for (int i = 0; i < 3; ++i)
                    rgb[i] = layout == Layout::Half ? half(v[i]) : v[i] / 65535.f;
            } else {
                uint32_t v;
                std::memcpy(&v, row + x * 4, 4);
                unsigned step = layout == Layout::RGB10 ? 10 : 8, mask = (1u << step) - 1;
                for (int i = 0; i < 3; ++i) rgb[i] = ((v >> (i * step)) & mask) / float(mask);
            }
            bool edge = false, bad = false;
            for (int i = 0; i < 3; ++i) {
                uint32_t word;
                std::memcpy(&word, &rgb[i], 4);
                s.hash = (s.hash ^ word) * 16777619u;
                bad |= (word & 0x7f800000u) == 0x7f800000u;
                edge |= std::fabs(prev[i] - rgb[i]) > 0.02f;
                prev[i] = rgb[i];
            }
            if (bad) { ++s.bad; adjacent = false; continue; }
            if (adjacent && edge) {
                ++s.edges;
                if (x > 16 && x < 48 && y >= 9 && y < 27) ++s.centerEdges;
            }
            adjacent = true;
            float v = float((double(rgb[0]) + rgb[1] + rgb[2]) / 3);
            if (v < s.lo) s.lo = v;
            if (v > s.hi) s.hi = v;
            ++s.valid;
            s.sum += v;
        }
    }
    return s;
}
}
