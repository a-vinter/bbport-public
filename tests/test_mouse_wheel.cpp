#include <cassert>
#include <cstdio>
#include <limits>
#include "../gpu/shim/mouse_wheel.h"

int main() {
    Frontend::MouseWheel wheel;
    constexpr uint64_t ms = 1'000'000;
    wheel.Add(1);
    assert(wheel.Read(0) == 1);
    assert(wheel.Read(1 * ms) == 1);
    assert(wheel.Read(49 * ms) == 1);
    assert(wheel.Read(50 * ms) == 0);
    assert(wheel.Read(500 * ms) == 0);

    wheel.Reset();
    wheel.Add(3);
    wheel.Add(-1);
    for (int i = 0; i < 4; ++i) {
        const uint64_t start = i * 80 * ms;
        assert(wheel.Read(start) == (i < 3 ? 1 : -1));
        assert(wheel.Read(start + 50 * ms) == 0);
        assert(wheel.Read(start + 79 * ms) == 0);
    }
    assert(wheel.Read(400 * ms) == 0);

    wheel.Reset();
    wheel.Add(.25f); wheel.Add(.5f);
    assert(wheel.Read(0) == 0);
    wheel.Add(.25f);
    assert(wheel.Read(0) == 1);
    wheel.Reset();
    wheel.Add(1, true);
    assert(wheel.Read(0) == -1);
    wheel.Reset();
    wheel.Add(-1, true);
    assert(wheel.Read(0) == 1);

    wheel.Reset();
    wheel.Add(2);
    assert(wheel.Read(0) == 1);
    assert(wheel.Read(2000 * ms) == 0); // A hitch still produces a release.
    assert(wheel.Read(2029 * ms) == 0);
    assert(wheel.Read(2030 * ms) == 1);
    wheel.Reset(); // Losing focus/capture discards the held press and queue.
    assert(wheel.Read(3000 * ms) == 0);
    wheel.Add(.5f); wheel.Reset(); wheel.Add(.5f);
    assert(wheel.Read(3000 * ms) == 0);
    wheel.Reset();
    wheel.Add(std::numeric_limits<float>::infinity());
    wheel.Add(std::numeric_limits<float>::quiet_NaN());
    assert(wheel.Read(0) == 0);

    puts("PASS: one wheel pulse per notch, releases, queued directions, precise/flipped scroll, capture reset");
}
