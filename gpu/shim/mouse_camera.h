#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace Frontend {
// Keep all motion until the game polls its pad. No smoothing or decaying tail.
class MouseCamera {
public:
    void Add(float x, float y) { pending_x += x; pending_y += y; }
    void Reset() {
        pending_x = pending_y = output_x = output_y = 0.0f;
        read_ns = 0;
    }
    std::pair<float, float> Read(uint64_t now_ns, float sensitivity) {
        // Repeated pad reads in the same frame must see the same camera input.
        if (read_ns && now_ns - read_ns < 2000000) return {output_x, output_y};
        const double elapsed = read_ns ? double(now_ns - read_ns) / 1.0e9 : 1.0 / 60.0;
        read_ns = now_ns;
        const float scale = sensitivity / float(std::max(elapsed, 1.0 / 240.0) * 60.0);
        const float x = pending_x * scale, y = pending_y * scale;
        pending_x = pending_y = 0.0f;
        const float length = std::hypot(x, y);
        if (!std::isfinite(length) || length < 0.5f) {
            output_x = output_y = 0.0f;
        } else {
            // Small physical movements must clear the game's analogue dead zone.
            const float magnitude = std::min(127.0f, 24.0f + length * (103.0f / 127.0f));
            output_x = x * magnitude / length;
            output_y = y * magnitude / length;
        }
        return {output_x, output_y};
    }

private:
    float pending_x{}, pending_y{}, output_x{}, output_y{};
    uint64_t read_ns{};
};
} // namespace Frontend
