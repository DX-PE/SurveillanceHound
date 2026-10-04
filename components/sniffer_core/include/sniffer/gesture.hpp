// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace sniffer {
enum class Gesture : uint8_t { Unknown, Tap, Hold, Down, Across, Circle };
// Fixed-size, screen-space trace. Simplify long strokes instead of allocating.
struct TouchTrace {
    struct Point {
        int16_t x{}, y{};
    };
    std::array<Point, 32> points{};
    uint64_t started{};
    uint8_t count{};
    bool active{};
    void begin(int x, int y, uint64_t now) {
        count = 1;
        points[0] = {int16_t(x), int16_t(y)};
        started = now;
        active = true;
    }
    void add(int x, int y) {
        if (!active || x < 0 || y < 0 || x >= 480 || y >= 480)
            return;
        const auto last = points[count - 1];
        if (std::abs(x - last.x) + std::abs(y - last.y) < 4)
            return;
        if (count == points.size()) {
            // Remove the least significant bend. Repeatedly halving the old
            // points would discard the beginning of a densely sampled circle.
            unsigned remove = 1;
            int best = INT32_MAX;
            for (unsigned i = 1; i + 1 < count; ++i) {
                const auto a = points[i - 1], b = points[i], c = points[i + 1];
                const int area = std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
                if (area < best) {
                    best = area;
                    remove = i;
                }
            }
            for (unsigned i = remove; i + 1 < count; ++i)
                points[i] = points[i + 1];
            --count;
        }
        points[count++] = {int16_t(x), int16_t(y)};
    }
    int distance() const {
        int sum = 0;
        for (unsigned i = 1; i < count; ++i)
            sum +=
                std::abs(points[i].x - points[i - 1].x) + std::abs(points[i].y - points[i - 1].y);
        return sum;
    }
    Gesture classify(uint64_t now) const {
        if (!count || now < started || now - started > 8000)
            return Gesture::Unknown;
        int lo_x = points[0].x, hi_x = lo_x, lo_y = points[0].y, hi_y = lo_y, area = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto p = points[i], q = points[(i + 1) % count];
            lo_x = std::min<int>(lo_x, p.x);
            hi_x = std::max<int>(hi_x, p.x);
            lo_y = std::min<int>(lo_y, p.y);
            hi_y = std::max<int>(hi_y, p.y);
            area += p.x * q.y - q.x * p.y;
        }
        const int w = hi_x - lo_x, h = hi_y - lo_y;
        const int dx = points[count - 1].x - points[0].x;
        const int dy = points[count - 1].y - points[0].y;
        if (w <= 12 && h <= 12)
            return now - started >= 800 ? Gesture::Hold : Gesture::Tap;
        if (count >= 6 && w >= 48 && h >= 48 && std::abs(dx) + std::abs(dy) <= (w + h) / 5 &&
            std::abs(area) >= w * h && distance() >= (w + h) * 3 / 2 && distance() <= (w + h) * 5)
            return Gesture::Circle;
        if (dy >= 40 && w * 2 <= dy && distance() <= dy * 2)
            return Gesture::Down;
        if (std::abs(dx) >= 56 && h <= 24 && distance() <= std::abs(dx) * 2)
            return Gesture::Across;
        return Gesture::Unknown;
    }
};
static_assert(sizeof(TouchTrace) <= 144);
} // namespace sniffer
