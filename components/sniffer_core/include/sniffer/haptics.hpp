// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
namespace sniffer {
enum class HapticDriverState : uint8_t { Off, Calibrating, Ready, Missing, Fault };
// Bounded pulses with no queue, allocation, or delay on the radio/UI path.
class Haptics {
  public:
    enum class Pattern : uint8_t { None, Alert, Strong, Watch, Test };
    Pattern pattern{Pattern::None};
    uint64_t started{}, next_alert{}, next_watch{};
    bool start(uint64_t now, Pattern requested) {
        if (requested == Pattern::None)
            return false;
        if (requested == Pattern::Watch) {
            if (now < next_watch)
                return false;
            next_watch = now + 60000;
        } else {
            if (now < next_alert || (pattern == Pattern::Watch && active(now)))
                return false;
            next_alert = now + 5000;
        }
        pattern = requested;
        started = now;
        return true;
    }
    unsigned count() const {
        return pattern == Pattern::Watch ? 3 : pattern == Pattern::Strong ? 2 : 1;
    }
    unsigned pulse_ms() const {
        return pattern == Pattern::Watch ? 240 : 180;
    }
    bool active(uint64_t now) const {
        return pattern != Pattern::None && now >= started &&
               now - started < (count() - 1) * (pulse_ms() + 180) + pulse_ms();
    }
    bool on(uint64_t now) const {
        return active(now) && (now - started) % (pulse_ms() + 180) < pulse_ms();
    }
    void cancel() {
        pattern = Pattern::None; // Keep cooldowns: toggling a setting cannot flood the motor.
    }
};
} // namespace sniffer
