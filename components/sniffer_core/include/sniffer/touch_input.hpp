// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>

namespace sniffer {
struct TouchSample {
    uint64_t ms{};
    int16_t x{}, y{};
    bool pressed{};
};
// The display and digitizer share a bus. Collect between complete tile transfers,
// then replay in time order before changing UI state for the next frame.
struct TouchSamples {
    static constexpr uint64_t interval_ms = 10;
    std::array<TouchSample, 48> samples{};
    uint64_t last_poll{};
    uint8_t count{};
    bool polled{}, overflow{};
    bool due(uint64_t now) const {
        return !polled || now < last_poll || now - last_poll >= interval_ms;
    }
    void record(TouchSample sample) {
        last_poll = sample.ms;
        polled = true;
        if (count < samples.size())
            samples[count++] = sample;
        else
            overflow = true;
    }
    void clear() {
        count = 0;
        overflow = false;
    }
};
enum class TouchPhase : uint8_t { None, Down, Move, Up };
struct TouchContact {
    TouchSample last{};
    uint64_t last_down{};
    bool held{}, blocked{}, has_down{};
    void cancel_until_release() {
        blocked = held = true;
    }
    TouchPhase update(TouchSample sample) {
        if (sample.ms < last.ms) {
            last = sample;
            has_down = false;
            cancel_until_release();
            return TouchPhase::None;
        }
        if (sample.pressed) {
            const bool already_held = held;
            last = sample;
            held = true;
            if (blocked)
                return TouchPhase::None;
            if (already_held)
                return TouchPhase::Move;
            if (!has_down || sample.ms - last_down >= 150) {
                last_down = sample.ms;
                has_down = true;
                return TouchPhase::Down;
            }
        } else if (held && sample.ms - last.ms >= 120) {
            const bool was_blocked = blocked;
            held = blocked = false;
            return was_blocked ? TouchPhase::None : TouchPhase::Up;
        }
        return TouchPhase::None;
    }
};
static_assert(sizeof(TouchSamples) <= 800);
} // namespace sniffer
