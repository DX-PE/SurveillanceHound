// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sniffer/haptics.hpp"
#include <array>
#include <cstdint>

namespace board {
// TI DRV2605L SLOS854D sections 8.5.2, 8.5.6 and 9.3.
// Vybronics VG0832022D: 1.8 Vrms / 235 Hz. Conservative initial profile:
// reg 39 at 300us sampling gives ~0.997 Vrms; clamp 70 gives 1.485 V peak.
// Validate on the mounted actuator before release; not a universal LRA profile.
class Drv2605 {
  public:
    using State = sniffer::HapticDriverState;
    static constexpr uint8_t address = 0x5a, rated = 39, clamp = 70;
    State state() const {
        return state_;
    }

    template <class Bus> State update(Bus &bus, bool enabled, bool pulse, uint64_t now) {
        if (!enabled) {
            if (state_ != State::Off) {
                // Best effort on a disconnected bus; effects are finite on-chip.
                bus.write(0x0c, 0);
                bus.write(0x01, 0x40);
            }
            state_ = State::Off;
            previous_ = false;
            return state_;
        }
        if (state_ == State::Missing || state_ == State::Fault)
            return state_; // No repeated I2C attempts until Off -> On.
        if (state_ == State::Off) {
            uint8_t status{};
            if (!bus.read(0x00, status) || (status & 0xe0) != 0xe0) {
                state_ = State::Missing;
                return state_;
            }
            if (status & 0x03)
                return fail(bus);
            // No GO until every voltage/mode register and finite sequencer is set.
            constexpr uint8_t config[][2] =
                {
                    {0x0c, 0},    {0x01, 0x07}, {0x16, rated}, {0x17, clamp},
                    {0x1a, 0xaa}, // LRA, brake factor 2, loop gain 2, initial BEMF gain 2.
                    {0x1b, 0x90}, // Startup boost, 2.1ms initial half-period (~235Hz).
                    {0x1c, 0xf5}, // Bidirectional library input, brake stabilization, 300us sample.
                    {0x1d, 0x80}, // Closed loop, supply compensation enabled.
                    {0x1e, 0x30}, // 1000-1200ms calibration; never program OTP.
                    {0x1f, 0x80}, // Never fall back to open-loop drive.
                    {0x03, 6},    {0x04, 1}, // LRA library; one finite click, then stop.
                    {0x05, 0},    {0x06, 0},    {0x07, 0},     {0x08, 0},
                    {0x09, 0},    {0x0a, 0},    {0x0b, 0}};
            for (const auto &entry : config)
                if (!bus.write(entry[0], entry[1]))
                    return fail(bus);
            if (!profile_ok(bus) || !bus.write(0x0c, 1))
                return fail(bus);
            state_ = State::Calibrating;
            deadline_ = now + 1500;
            poll_at_ = now + 10;
            previous_ = false;
            return state_;
        }
        if (state_ == State::Calibrating) {
            if (now >= deadline_)
                return fail(bus);
            if (now < poll_at_)
                return state_;
            poll_at_ = now + 10;
            uint8_t go{}, status{};
            if (!bus.read(0x0c, go))
                return fail(bus);
            if (go & 1)
                return state_;
            if (!bus.read(0x00, status) || (status & 0x0b) || !profile_ok(bus) ||
                !bus.write(0x01, 0x40))
                return fail(bus);
            state_ = State::Ready;
            // Drop requests received during calibration, never replay stale alerts.
            previous_ = pulse;
            return state_;
        }
        if (pulse != previous_) {
            previous_ = pulse;
            if (pulse) {
                uint8_t status{};
                if (!bus.read(0x00, status) || (status & 0xe0) != 0xe0 || (status & 0x0b) ||
                    !profile_ok(bus) || !bus.write(0x01, 0) || !bus.write(0x0c, 1))
                    return fail(bus);
            } else if (!bus.write(0x0c, 0) || !bus.write(0x01, 0x40)) {
                return fail(bus);
            }
        }
        return state_;
    }

  private:
    State state_{State::Off};
    bool previous_{};
    uint64_t deadline_{}, poll_at_{};
    template <class Bus> bool profile_ok(Bus &bus) {
        uint8_t a{}, b{}, c{}, library{};
        return bus.read(0x16, a) && bus.read(0x17, b) && bus.read(0x1a, c) &&
               bus.read(0x03, library) && a == rated && b == clamp && (c & 0x80) && library == 6;
    }
    template <class Bus> State fail(Bus &bus) {
        bus.write(0x0c, 0);
        bus.write(0x01, 0x40);
        previous_ = false;
        return state_ = State::Fault;
    }
};
} // namespace board
