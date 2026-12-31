#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>

namespace Frontend {

// Wheel notches become pad presses separated by a release. Sampling several
// times in one game frame must not consume several notches or miss the press.
class MouseWheel {
public:
    void Add(float delta, bool flipped = false) {
        if (!std::isfinite(delta)) return;
        fraction += std::clamp(flipped ? -delta : delta, -32.0f, 32.0f);
        const int notches = static_cast<int>(fraction);
        fraction -= notches;
        for (int i = 0; i < std::abs(notches) && pending.size() < 32; ++i)
            pending.push_back(notches > 0 ? 1 : -1);
    }

    int Read(uint64_t now_ns) {
        if (pressed) {
            if (now_ns - press_start < PressNs) return pressed;
            pressed = 0;
            release_start = now_ns;
            releasing = true;
            return 0; // Always deliver a release, even after a long frame.
        }
        if (releasing && now_ns - release_start < ReleaseNs) return 0;
        releasing = false;
        if (pending.empty()) return 0;
        pressed = pending.front();
        pending.pop_front();
        press_start = now_ns;
        return pressed;
    }

    void Reset() {
        pending.clear();
        fraction = 0.0f;
        pressed = 0;
        releasing = false;
        press_start = release_start = 0;
    }

private:
    static constexpr uint64_t PressNs = 50'000'000;
    static constexpr uint64_t ReleaseNs = 30'000'000;
    std::deque<int> pending;
    float fraction{};
    int pressed{};
    bool releasing{};
    uint64_t press_start{}, release_start{};
};

} // namespace Frontend
