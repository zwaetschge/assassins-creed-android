#pragma once
#include <cstdint>

// AC_D3D_TRACE=3. Count guest submissions, not GPU completions or visible pixels.
// One window ends every 30 Presents. No resource addresses or vertex data.
struct SceneTrace {
    uint32_t frames = 0, empty = 0, indexedFrames = 0, largeFrames = 0;
    uint32_t draws = 0, indexed = 0, up = 0, tiny = 0, patches = 0;
    uint64_t primitives = 0;
    uint32_t maxPrims = 0, rt = 0, depth = 0, clears = 0, fills = 0, blits = 0;
    uint32_t failures = 0, firstMethod = 0, firstError = 0, presentErrors = 0;
    bool hasDraw = false, hasIndexed = false, hasLarge = false;

    void record(uint32_t method, const uint32_t* a, uint32_t hr) {
        if (hr & 0x80000000u) {
            if (!failures++) { firstMethod = method; firstError = hr; }
            return;
        }
        switch (method) {
        case 81: case 82: case 83: case 84: {
            const uint32_t n = a[method == 81 ? 3 : method == 82 ? 6 : method == 83 ? 2 : 4];
            ++draws;
            hasDraw = true;
            if (method == 82 || method == 84) { ++indexed; hasIndexed = true; }
            if (method >= 83) ++up;
            if (n <= 2) ++tiny;
            if (n >= 32) hasLarge = true;
            if (n > maxPrims) maxPrims = n;
            primitives += n;
            break;
        }
        case 115: case 116: ++patches; hasDraw = true; break;
        case 34: ++blits; break;
        case 35: ++fills; break;
        case 37: if (a[1] == 0) ++rt; break;
        case 39: if (a[1]) ++depth; break;
        case 43: if (a[3] & 1u) ++clears; break;
        }
    }

    bool present(uint32_t hr) {
        empty += !hasDraw;
        indexedFrames += hasIndexed;
        largeFrames += hasLarge;
        presentErrors += hr >> 31;
        hasDraw = hasIndexed = hasLarge = false;
        return ++frames == 30;
    }
};
