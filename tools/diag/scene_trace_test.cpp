// Run with c++ -std=c++17 tools/diag/scene_trace_test.cpp -o /tmp/scene && /tmp/scene
#include "../../gfx/d3d9/scene_trace.h"
#include <cassert>

int main() {
    SceneTrace s;
    uint32_t a[] = {0, 0, 2, 9, 32, 0, 500};
    s.record(37, a, 0);
    s.record(43, a, 0);
    s.record(34, a, 0);
    s.record(35, a, 0);
    s.record(82, a, 0x8876086c);
    assert(!s.present(0));
    assert(s.empty == 1 && !s.draws && s.failures == 1 && s.firstMethod == 82);
    assert(s.rt == 1 && s.clears == 1 && s.blits == 1 && s.fills == 1);
    s.record(83, a, 0);
    assert(!s.present(0));
    assert(s.tiny == 1 && !s.indexedFrames && !s.largeFrames);
    s.record(81, a, 0);
    s.record(82, a, 0);
    s.record(84, a, 0);
    assert(!s.present(0));
    assert(s.draws == 4 && s.indexed == 2 && s.up == 2);
    assert(s.primitives == 543 && s.maxPrims == 500);
    assert(s.indexedFrames == 1 && s.largeFrames == 1);
    for (int i = 3; i < 29; ++i) assert(!s.present(0));
    assert(s.present(0x88760868) && s.presentErrors == 1 && s.empty == 28);
    s = SceneTrace{};
    assert(!s.frames && !s.failures && !s.primitives && !s.empty);
}
