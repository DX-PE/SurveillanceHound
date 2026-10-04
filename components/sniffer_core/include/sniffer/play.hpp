// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace sniffer {
constexpr unsigned dog_count = 6, trick_count = 5;
constexpr const char *trick_names[] = {"SIT", "SHAKE", "SPIN", "ROLL OVER", "PLAY DEAD"};
struct PlayProgress {
    uint16_t bond{}, fetches{};
    std::array<uint8_t, trick_count> training{};
    uint8_t quiet_tree{1};
    bool operator==(const PlayProgress &) const = default;
    bool available(unsigned trick) const {
        return trick < trick_count && (!trick || training[trick - 1] >= 3);
    }
    void befriend(unsigned amount) {
        bond = uint16_t(std::min(1000U, unsigned(bond) + amount));
    }
    const char *friendship() const {
        return bond >= 700   ? "INSEPARABLE"
               : bond >= 350 ? "BEST BUDDIES"
               : bond >= 150 ? "GOOD PALS"
               : bond >= 50  ? "BUDDIES"
                             : "NEW FRIENDS";
    }
    bool valid() const {
        if (bond > 1000 || quiet_tree > 1)
            return false;
        for (unsigned i = 0; i < trick_count; ++i)
            if (training[i] > 5 || (training[i] && !available(i)))
                return false;
        return true;
    }
};
static_assert(sizeof(PlayProgress) == 10);
enum class PlayActivity : uint8_t { None, Fetch, Trick, CameraTree };
struct PlaySession {
    PlayActivity activity{};
    uint64_t started{}, quiet_since{}, tree_after{}, reward_after{}, pet_after{};
    uint8_t dog{}, trick{};
    bool demo{}, keeps_ball{};
    int target{160};
    uint64_t elapsed(uint64_t now) const {
        return now >= started ? now - started : 0;
    }
    uint64_t duration() const {
        return activity == PlayActivity::Fetch   ? 6500
               : activity == PlayActivity::Trick ? 4000
                                                 : 10000;
    }
};
} // namespace sniffer
