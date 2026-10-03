// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
namespace sniffer::audio {
// Peak DAC deviation around midpoint 128. Low retains the verified test tone;
// higher levels remain below the 8-bit DAC rails. Invalid levels stay silent.
constexpr uint8_t amplitude(unsigned volume) {
    return volume == 1 ? 16 : volume == 2 ? 32 : volume == 3 ? 64 : 0;
}
} // namespace sniffer::audio
