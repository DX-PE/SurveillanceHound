// SPDX-License-Identifier: Apache-2.0
#include "drv2605.hpp"
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "drv2605:%d: %s\n", __LINE__, #x);                                \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
struct Bus {
    std::array<uint8_t, 256> registers{};
    std::vector<std::pair<uint8_t, uint8_t>> writes;
    unsigned reads{}, calls{}, fail_at{};
    bool missing{};
    Bus() {
        registers[0] = 0xe0;
    }
    bool write(uint8_t reg, uint8_t value) {
        ++calls;
        if (missing || calls == fail_at)
            return false;
        registers[reg] = value;
        writes.emplace_back(reg, value);
        return true;
    }
    bool read(uint8_t reg, uint8_t &value) {
        ++reads;
        ++calls;
        if (missing || calls == fail_at)
            return false;
        value = registers[reg];
        return true;
    }
    unsigned starts() const {
        unsigned count = 0;
        for (const auto &entry : writes)
            if (entry == std::pair<uint8_t, uint8_t>{0x0c, 1})
                ++count;
        return count;
    }
};
using Driver = board::Drv2605;
using State = sniffer::HapticDriverState;
static void ready(Driver &d, Bus &b) {
    CHECK(d.update(b, true, false, 1000) == State::Calibrating);
    CHECK(b.registers[0x1a] & 0x80); // LRA, never ERM.
    CHECK(!(b.registers[0x1d] & 1) && !(b.registers[0x1f] & 0x20));
    CHECK(b.registers[0x16] == 39 && b.registers[0x17] == 70);
    CHECK(b.registers[0x03] == 6 && b.registers[0x04] == 1);
    for (unsigned i = 5; i <= 11; ++i)
        CHECK(b.registers[i] == 0);
    CHECK(!(b.registers[0x1e] & 1)); // OTP must never be programmed.
    b.registers[0x0c] = 0;           // Chip reports calibration completed.
    CHECK(d.update(b, true, false, 2200) == State::Ready);
    CHECK(b.registers[1] == 0x40);
}
int main() {
    Driver d;
    Bus b;
    CHECK(d.update(b, false, true, 1) == State::Off && b.calls == 0);
    ready(d, b);
    auto starts = b.starts();
    CHECK(d.update(b, true, true, 2300) == State::Ready && b.starts() == starts + 1);
    const auto calls = b.calls;
    CHECK(d.update(b, true, true, 500000) == State::Ready && b.calls == calls);
    CHECK(d.update(b, true, false, 500001) == State::Ready && !b.registers[0x0c]);
    CHECK(b.registers[1] == 0x40);
    b.registers[0x1a] = 0x36; // Separately powered driver rebooted to ERM defaults.
    CHECK(d.update(b, true, true, 500010) == State::Fault);
    CHECK(b.starts() == starts + 1 && !b.registers[0x0c]);
    auto failed_calls = b.calls;
    CHECK(d.update(b, true, true, 600000) == State::Fault && b.calls == failed_calls);
    CHECK(d.update(b, false, false, 600001) == State::Off);
    ready(d, b);
    CHECK(d.update(b, false, false, 2300) == State::Off && b.registers[1] == 0x40);
    for (unsigned failure = 1; failure <= 25; ++failure) {
        Driver broken;
        Bus bus;
        bus.fail_at = failure;
        const auto state = broken.update(bus, true, true, 0);
        CHECK(state == State::Fault || state == State::Missing);
        CHECK(bus.starts() == 0); // No calibration/playback after incomplete setup.
    }
    for (uint8_t status : {uint8_t(0xe8), uint8_t(0xe1), uint8_t(0xe2)}) {
        Driver broken;
        Bus bus;
        CHECK(broken.update(bus, true, false, 0) == State::Calibrating);
        bus.registers[0x0c] = 0;
        bus.registers[0] = status;
        CHECK(broken.update(bus, true, false, 1200) == State::Fault);
    }
    Driver timed;
    Bus timed_bus;
    CHECK(timed.update(timed_bus, true, true, 1000) == State::Calibrating);
    CHECK(timed.update(timed_bus, true, true, 2500) == State::Fault);
    CHECK(timed_bus.registers[1] == 0x40 && !timed_bus.registers[0x0c]);
    Driver absent;
    Bus missing;
    missing.missing = true;
    CHECK(absent.update(missing, true, true, 0) == State::Missing);
    CHECK(absent.update(missing, true, true, 999999) == State::Missing && missing.calls == 1);
    Driver interrupted;
    Bus interrupt_bus;
    CHECK(interrupted.update(interrupt_bus, true, true, 0) == State::Calibrating);
    CHECK(interrupted.update(interrupt_bus, false, false, 100) == State::Off);
    CHECK(!interrupt_bus.registers[0x0c] && interrupt_bus.registers[1] == 0x40);
    std::puts("DRV2605L configuration, bounded effects, calibration and fault checks passed");
}
