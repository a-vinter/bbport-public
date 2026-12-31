#include <cassert>
#include <cmath>
#include <cstdio>
#include "../gpu/shim/mouse_camera.h"

int main() {
    using Frontend::MouseCamera;
    MouseCamera camera;
    camera.Add(0.5f, 0.0f);
    const auto small = camera.Read(1000000000, 6.0f);
    assert(small.first > 24.0f && small.second == 0.0f);
    assert(camera.Read(1000100000, 6.0f) == small);
    const auto stopped = camera.Read(1016666667, 6.0f);
    assert(stopped.first == 0.0f && stopped.second == 0.0f);
    camera.Add(2.0f, 1.0f);
    const auto direction = camera.Read(1033333334, 6.0f);
    assert(std::abs(direction.first / direction.second - 2.0f) < 0.001f);
    camera.Add(3.0f, 0.0f);
    assert(camera.Read(1033400000, 6.0f) == direction);
    assert(camera.Read(1050000001, 6.0f).first > 24.0f);
    camera.Add(1000.0f, 1000.0f);
    const auto full = camera.Read(1066666668, 6.0f);
    assert(std::abs(std::hypot(full.first, full.second) - 127.0f) < 0.001f);
    camera.Add(100.0f, 100.0f); camera.Reset();
    assert(camera.Read(2000000000, 6.0f) == std::pair(0.0f, 0.0f));
    MouseCamera hz60, hz30;
    hz60.Read(1, 6.0f); hz30.Read(1, 6.0f);
    hz60.Add(10.0f, -5.0f); hz30.Add(20.0f, -10.0f);
    const auto a = hz60.Read(16666668, 6.0f), b = hz30.Read(33333335, 6.0f);
    assert(std::abs(a.first - b.first) < 0.001f && std::abs(a.second - b.second) < 0.001f);
    puts("PASS: tiny motion clears dead zone, no smoothing tail, repeated reads preserve motion, radial clamp, focus reset, 30/60 Hz normalization");
}
