// SPDX-License-Identifier: Apache-2.0
#include "nvs.h"
#include "state_store.hpp"
#include "storage.hpp"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>
using namespace sniffer;
namespace {
unsigned checks{}, step{}, cut_after{}, fail_before{};
struct PowerCut {};
using Bytes = std::vector<uint8_t>;
using Values = std::map<std::string, Bytes>;
std::map<std::string, Values> flash;
struct Handle {
    std::string space;
    Values pending;
};
std::map<unsigned, Handle> handles;
unsigned next_handle{};
bool buffered{};
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::cerr << "line " << __LINE__ << ": " #x "\n";                                      \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
bool start_write() {
    return ++step != fail_before;
}
void end_write() {
    if (step == cut_after)
        throw PowerCut{};
}
void restart() {
    handles.clear();
    step = cut_after = fail_before = 0;
}
void same_saved(const storage::State &a, const storage::State &b) {
    CHECK(a.settings.name == b.settings.name);
    CHECK(a.settings.brightness == b.settings.brightness);
    CHECK(a.settings.version == b.settings.version && a.settings.vibration == b.settings.vibration);
    CHECK(a.settings.portrait == b.settings.portrait);
    CHECK(a.settings.sound == b.settings.sound && a.settings.volume == b.settings.volume);
    CHECK(a.pet.xp == b.pet.xp && a.pet.fullness == b.pet.fullness && a.pet.mood == b.pet.mood);
    CHECK(a.pet.meals == b.pet.meals && a.pet.decay_ms == 0);
    CHECK(a.companion.equipped == b.companion.equipped);
    CHECK(a.companion.unlocked == b.companion.unlocked);
    CHECK(a.companion.play == b.companion.play);
    CHECK(a.companion.ignored == b.companion.ignored);
    CHECK(a.companion.ignored[0].category == b.companion.ignored[0].category);
    CHECK(a.meal_key == b.meal_key);
    CHECK(a.calibration.ax == b.calibration.ax && a.calibration.valid == b.calibration.valid);
    CHECK(a.appearance.inverted == b.appearance.inverted);
    CHECK(a.appearance.dim_minutes == b.appearance.dim_minutes);
    CHECK(a.appearance.saver_minutes == b.appearance.saver_minutes);
    CHECK(a.appearance.off_minutes == b.appearance.off_minutes);
}
} // namespace
int nvs_flash_init() {
    return ESP_OK;
}
unsigned esp_reset_reason() {
    return 1;
}
void esp_fill_random(void *p, size_t n) {
    std::memset(p, 0x5a, n);
}
int nvs_open(const char *space, int mode, nvs_handle_t *out) {
    if (mode == NVS_READONLY && !flash.contains(space))
        return ESP_ERR_NVS_NOT_FOUND;
    *out = ++next_handle;
    handles[*out] = {space, {}};
    return ESP_OK;
}
void nvs_close(nvs_handle_t h) {
    handles.erase(h);
}
int nvs_set_blob(nvs_handle_t h, const char *key, const void *data, size_t n) {
    if (!start_write())
        return ESP_FAIL;
    const auto *bytes = static_cast<const uint8_t *>(data);
    auto &handle = handles.at(h);
    (buffered ? handle.pending : flash[handle.space])[key] = Bytes(bytes, bytes + n);
    end_write();
    return ESP_OK;
}
int nvs_get_blob(nvs_handle_t h, const char *key, void *data, size_t *n) {
    const auto &values = flash[handles.at(h).space];
    auto it = values.find(key);
    if (it == values.end())
        return ESP_ERR_NVS_NOT_FOUND;
    auto capacity = *n;
    *n = it->second.size();
    if (capacity < *n)
        return ESP_ERR_NVS_INVALID_LENGTH;
    std::memcpy(data, it->second.data(), *n);
    return ESP_OK;
}
int nvs_set_u32(nvs_handle_t h, const char *key, uint32_t value) {
    return nvs_set_blob(h, key, &value, sizeof(value));
}
int nvs_get_u32(nvs_handle_t h, const char *key, uint32_t *value) {
    size_t n = sizeof(*value);
    return nvs_get_blob(h, key, value, &n);
}
int nvs_commit(nvs_handle_t h) {
    if (!start_write())
        return ESP_FAIL;
    auto &handle = handles.at(h);
    for (const auto &[key, value] : handle.pending)
        flash[handle.space][key] = value;
    handle.pending.clear();
    end_write();
    return ESP_OK;
}
int main() {
    storage::State original;
    CHECK(storage::load(original));
    original.settings.onboarded = true;
    original.settings.name = {'R', 'O', 'V', 'E', 'R', 0};
    original.settings.brightness = 60;
    original.pet.fullness = 44;
    original.pet.mood = 55;
    original.pet.xp = 100;
    original.pet.meals = 7;
    original.companion.unlock(original.pet.xp);
    original.companion.equipped = 1;
    original.companion.play[0].training = {5, 3, 0, 0, 0}; // Existing sequential progress.
    CHECK(original.companion.ignore(1234, Category::FLIPPER));
    original.calibration.valid = true;
    original.calibration.ax = 0.123f;
    CHECK(storage::detail::persist(original));
    const auto baseline = flash;
    auto changed = original;
    changed.settings.brightness = 80;
    changed.settings.vibration = 2;
    changed.settings.sound = true;
    changed.settings.volume = 3;
    changed.settings.portrait = true;
    changed.settings.name = {'S', 'C', 'O', 'U', 'T', 0};
    changed.pet.fullness = 15;
    changed.pet.mood = 21;
    changed.pet.xp = 350;
    changed.pet.meals = 17;
    changed.pet.decay_ms = 999999;
    changed.companion.unlock(changed.pet.xp);
    changed.companion.equipped = 4;
    changed.companion.play[1].bond = 750;
    changed.companion.play[1].fetches = 37;
    changed.companion.play[1].training = {0, 1, 0, 5, 2}; // Optional practice, any order.
    changed.companion.play[1].quiet_tree = 0;
    changed.companion.ignored[0] = {5678, Category::FLIPPER};
    CHECK(changed.companion.ignore(9999, Category::AIRTAG));
    changed.appearance.inverted = true;
    changed.appearance.dim_minutes = 1;
    changed.appearance.saver_minutes = 10;
    changed.appearance.off_minutes = 0;
    CHECK(storage::valid_current(changed));
    // The pinned SDK writes in nvs_set_*; nvs_commit is currently a no-op.
    // Also model future buffered commits. Both must recover one whole generation.
    for (bool mode : {false, true}) {
        buffered = mode;
        for (unsigned boundary = 1; boundary <= 12; ++boundary) {
            flash = baseline;
            restart();
            storage::State before;
            CHECK(storage::load(before));
            step = 0;
            cut_after = boundary;
            bool interrupted = false;
            try {
                storage::detail::persist(changed);
            } catch (const PowerCut &) {
                interrupted = true;
            }
            CHECK(interrupted);
            restart();
            storage::State recovered;
            CHECK(storage::load(recovered));
            same_saved(recovered, boundary >= (buffered ? 12U : 11U) ? changed : original);
        }
        // A failure before publication retains the old generation; a failed commit
        // after immediate publication can already have saved the complete new one.
        for (unsigned failure = 1; failure <= 12; ++failure) {
            flash = baseline;
            restart();
            storage::State before;
            CHECK(storage::load(before));
            step = 0;
            fail_before = failure;
            CHECK(!storage::detail::persist(changed));
            restart();
            storage::State recovered;
            CHECK(storage::load(recovered));
            same_saved(recovered, !buffered && failure == 12 ? changed : original);
            CHECK(storage::detail::persist(changed));
            restart();
            CHECK(storage::load(recovered));
            same_saved(recovered, changed);
        }
    }
    // Corruption in every required namespace must fail closed and leave the
    // existing flash untouched instead of resetting user progress/preferences.
    for (auto space :
         {"hound_settings", "hound_pet", "hound_system", "hound_companion", "hound_look"}) {
        flash = baseline;
        restart();
        uint32_t generation{};
        const auto &g = flash.at("system").at("generation");
        std::memcpy(&generation, g.data(), sizeof(generation));
        auto &blob = flash.at(space).at(generation % 2 ? "slot1" : "slot0");
        blob.back() ^= 0x80;
        const auto corrupt = flash;
        storage::State rejected;
        CHECK(!storage::load(rejected));
        CHECK(flash == corrupt);
    }
    // Real V1/V2 envelope sizes, CRCs and dirty legacy padding. New timeouts must
    // come from defaults, never the unused bytes of an earlier appearance save.
    buffered = false;
    for (uint32_t version : {1U, 2U, 3U, 99U}) {
        flash = baseline;
        restart();
        uint32_t gen{};
        const auto &g = flash.at("system").at("generation");
        std::memcpy(&gen, g.data(), sizeof(gen));
        auto &blob = flash.at("hound_look").at(gen % 2 ? "slot1" : "slot0");
        blob.resize(version == 1 ? 20 : 24);
        std::memcpy(blob.data() + 12, &version, 4);
        blob[16] = 2; // theme
        blob[17] = 1; // dog park
        blob[18] = 2; // speech
        blob[19] = 1; // compact
        if (version != 1) {
            blob[20] = 1; // inversion
            blob[21] = 0xa7;
            blob[22] = 0xff;
            blob[23] = 0x34;
        }
        uint32_t crc = ~0U;
        for (size_t i = 12; i < blob.size(); ++i) {
            crc ^= blob[i];
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
        }
        crc = ~crc;
        std::memcpy(blob.data() + 8, &crc, 4);
        const auto old_flash = flash;
        storage::State migrated;
        if (version > 2) {
            CHECK(!storage::load(migrated)); // Valid CRC cannot excuse invalid timeouts/version.
            CHECK(flash == old_flash);
            continue;
        }
        CHECK(storage::load(migrated));
        auto expected = original;
        expected.appearance.inverted = version == 2;
        same_saved(migrated, expected);
        CHECK(migrated.appearance.version == 3 && migrated.appearance.theme == 2 &&
              migrated.appearance.scene == 1 && migrated.appearance.speech == 2 &&
              migrated.appearance.compact == 1);
        restart();
        storage::State reloaded;
        CHECK(storage::load(reloaded));
        same_saved(reloaded, migrated);
    }
    // The released V3 companion layout must survive a power cut at every V4
    // migration write. Preserve old settings/ignores and start only play at zero.
    {
        struct V3Envelope {
            uint32_t version{1}, generation{}, crc{};
            CompanionV3 value{};
        } env{};
        static_assert(sizeof(V3Envelope) == 1112);
        std::memcpy(&env.generation, baseline.at("system").at("generation").data(), 4);
        env.value.scents = original.companion.scents;
        env.value.ignored = original.companion.ignored;
        env.value.equipped = original.companion.equipped;
        env.value.unlocked = original.companion.unlocked;
        uint32_t crc = ~0U;
        for (auto byte :
             std::span(reinterpret_cast<const uint8_t *>(&env.value), sizeof(env.value))) {
            crc ^= byte;
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
        }
        env.crc = ~crc;
        flash = baseline;
        const auto *bytes = reinterpret_cast<const uint8_t *>(&env);
        flash["hound_companion"][env.generation % 2 ? "slot1" : "slot0"] =
            Bytes(bytes, bytes + sizeof(env));
        const auto v3_flash = flash;
        auto v3_expected = original;
        v3_expected.companion.play = {}; // V3 predates play progress.
        for (bool mode : {false, true}) {
            buffered = mode;
            for (unsigned boundary = 1; boundary <= 12; ++boundary) {
                flash = v3_flash;
                restart();
                cut_after = boundary;
                storage::State interrupted;
                try {
                    storage::load(interrupted);
                } catch (const PowerCut &) {
                }
                restart();
                storage::State recovered;
                CHECK(storage::load(recovered));
                same_saved(recovered, v3_expected);
                CHECK(recovered.companion.version == 4);
                for (const auto &play : recovered.companion.play)
                    CHECK(play == PlayProgress{});
                recovered.companion.play[0].bond = 99;
                recovered.companion.play[0].training = {3, 1, 0, 0, 0};
                CHECK(storage::detail::persist(recovered));
                restart();
                storage::State replayed;
                CHECK(storage::load(replayed));
                same_saved(replayed, recovered);
            }
        }
    }
    // Frozen 728-byte V1 companion records migrate all 16 ignores, preserving
    // hashes/categories/outfit/scents. A power cut at every migration write must
    // leave the old or new complete generation loadable.
    flash = baseline;
    restart();
    uint32_t legacy_gen{};
    std::memcpy(&legacy_gen, flash.at("system").at("generation").data(), 4);
    auto expected = original;
    CompanionV1 old{};
    std::copy_n(original.companion.scents.begin(), old.scents.size(), old.scents.begin());
    old.scents[0].observations = 33;
    old.equipped = original.companion.equipped;
    old.unlocked = original.companion.unlocked;
    for (size_t i = 0; i < old.ignored.size(); ++i)
        old.ignored[i] = {0x123456789abc0000ULL + i, Category(i % category_count)};
    CHECK(migrate_companion(old, expected.companion));
    struct OldEnvelope {
        uint32_t version{1}, generation{}, crc{};
        CompanionV1 value{};
    } env{};
    static_assert(sizeof(OldEnvelope) == 744);
    auto install_old = [&](const CompanionV1 &value) {
        env.generation = legacy_gen;
        env.value = value;
        uint32_t crc = ~0U;
        for (auto byte :
             std::span(reinterpret_cast<const uint8_t *>(&env.value), sizeof(env.value))) {
            crc ^= byte;
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
        }
        env.crc = ~crc;
        const auto *bytes = reinterpret_cast<const uint8_t *>(&env);
        flash["hound_companion"][legacy_gen % 2 ? "slot1" : "slot0"] =
            Bytes(bytes, bytes + sizeof(env));
    };
    install_old(old);
    const auto legacy_flash = flash;
    for (bool mode : {false, true}) {
        buffered = mode;
        for (unsigned boundary = 1; boundary <= 12; ++boundary) {
            flash = legacy_flash;
            restart();
            cut_after = boundary;
            storage::State interrupted;
            try {
                storage::load(interrupted);
            } catch (const PowerCut &) {
            }
            restart();
            storage::State recovered;
            CHECK(storage::load(recovered));
            same_saved(recovered, expected);
            CHECK(recovered.companion.version == 4 && recovered.companion.ignored_count() == 16);
            CHECK(recovered.companion.scents[0].observations == 33);
            for (unsigned i = 16; i < ignore_capacity; ++i)
                CHECK(recovered.companion.ignore(1000 + i, Category::AIRTAG));
            CHECK(recovered.companion.ignored_count() == ignore_capacity);
            CHECK(storage::detail::persist(recovered));
            restart();
            storage::State full;
            CHECK(storage::load(full));
            same_saved(full, recovered);
        }
    }
    for (unsigned invalid = 0; invalid < 4; ++invalid) {
        flash = legacy_flash;
        restart();
        auto broken = old;
        if (invalid == 0)
            broken.version = 2;
        if (invalid == 1)
            broken.ignored[1] = broken.ignored[0];
        if (invalid == 2)
            broken.ignored[3].category = Category(255);
        if (invalid == 3)
            broken.equipped = 255;
        install_old(broken);
        const auto before = flash;
        storage::State rejected;
        CHECK(!storage::load(rejected));
        CHECK(flash == before);
    }
    // Old monolithic records use separate bounded-stack readers as well.
    auto legacy_round_trip = [&](const auto &record, const char *key) {
        flash.clear();
        restart();
        const auto *bytes = reinterpret_cast<const uint8_t *>(&record);
        flash["system"][key] = Bytes(bytes, bytes + sizeof(record));
        storage::State recovered;
        CHECK(storage::load(recovered));
        CHECK(recovered.meal_key == record.meal_key && recovered.pet.xp == record.pet.xp);
        CHECK(recovered.settings.name == record.settings.name);
        CHECK(recovered.companion.version == 4 && !recovered.companion.ignored_count());
        restart();
        storage::State reloaded;
        CHECK(storage::load(reloaded));
        same_saved(reloaded, recovered);
        flash.clear();
        restart();
        flash["system"][key] = Bytes(bytes, bytes + sizeof(record) - 1);
        const auto before = flash;
        CHECK(!storage::load(reloaded));
        CHECK(flash == before);
    };
    storage::StateV2 old_state2;
    old_state2.meal_key.fill(0x72);
    old_state2.pet.xp = 350;
    old_state2.settings.volume = 0xff;
    old_state2.settings.vibration = 0xff; // Historical padding must never enable an output.
    old_state2.settings.name = {'R', 'O', 'V', 'E', 'R', 0};
    legacy_round_trip(old_state2, "state_v2");
    storage::StateV1 old_state1;
    old_state1.meal_key.fill(0x36);
    old_state1.pet.xp = 400;
    legacy_round_trip(old_state1, "state_v1");
    // Upgrade an actual split V2 config record, including arbitrary padding.
    for (unsigned mode : {0U, 1U, 2U, 3U, 255U}) {
        flash = baseline;
        restart();
        uint32_t generation{};
        std::memcpy(&generation, flash.at("system").at("generation").data(), sizeof(generation));
        auto &blob = flash.at("hound_settings").at(generation % 2 ? "slot1" : "slot0");
        const uint32_t settings_version = mode == 255 ? 2 : 3;
        std::memcpy(blob.data() + 12, &settings_version, 4);
        blob[12 + offsetof(Settings, vibration)] = mode;
        uint32_t crc = ~0U;
        for (size_t i = 12; i < blob.size(); ++i) {
            crc ^= blob[i];
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
        }
        crc = ~crc;
        std::memcpy(blob.data() + 8, &crc, 4);
        storage::State loaded;
        CHECK(storage::load(loaded) == (mode != 3));
        if (mode == 3)
            continue;
        auto expected = original;
        expected.settings.vibration = mode == 255 ? 0 : mode;
        same_saved(loaded, expected);
        CHECK(storage::detail::persist(loaded));
        restart();
        storage::State again;
        CHECK(storage::load(again));
        same_saved(again, expected);
    }
    // Every volume persists, including Off, across a production save/load cycle.
    for (unsigned level : {0U, 1U, 2U, 3U}) {
        flash = baseline;
        restart();
        auto selected = original;
        selected.settings.sound = level != 0;
        selected.settings.volume = level ? level : 1;
        CHECK(storage::detail::persist(selected));
        restart();
        storage::State loaded;
        CHECK(storage::load(loaded));
        same_saved(loaded, selected);
        CHECK(loaded.settings.sound_level() == level);
    }
    for (uint8_t bad : {0, 4, 255}) {
        auto invalid = original;
        invalid.settings.volume = bad;
        CHECK(!storage::valid_current(invalid) && !storage::detail::persist(invalid));
    }
    // V2/V3/V4 had arbitrary padding at offset 35. Never let it choose a volume.
    for (uint32_t version : {2U, 3U, 4U})
        for (bool enabled : {false, true}) {
            flash = baseline;
            restart();
            uint32_t gen{};
            std::memcpy(&gen, flash.at("system").at("generation").data(), 4);
            auto &blob = flash.at("hound_settings").at(gen % 2 ? "slot1" : "slot0");
            std::memcpy(blob.data() + 12, &version, 4);
            blob[12 + offsetof(Settings, volume)] = 0xff;
            blob[12 + offsetof(Settings, sound)] = enabled;
            uint32_t crc = ~0U;
            for (size_t i = 12; i < blob.size(); ++i) {
                crc ^= blob[i];
                for (unsigned bit = 0; bit < 8; ++bit)
                    crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
            }
            crc = ~crc;
            std::memcpy(blob.data() + 8, &crc, 4);
            const auto old_flash = flash;
            for (unsigned boundary = 1; boundary <= 12; ++boundary) {
                flash = old_flash;
                restart();
                cut_after = boundary;
                storage::State interrupted;
                try {
                    storage::load(interrupted);
                } catch (const PowerCut &) {
                }
                restart();
                storage::State loaded;
                CHECK(storage::load(loaded));
                auto expected = original;
                expected.settings.sound = enabled;
                same_saved(loaded, expected);
                CHECK(loaded.settings.version == 5 && loaded.settings.volume == 1);
            }
        }
    // Upgrade the actual 19-category split record layout, including all 64 ignores.
    // Every commit boundary must leave a readable old or new complete generation.
    for (bool all_off : {false, true}) {
        flash = baseline;
        restart();
        uint32_t gen{};
        std::memcpy(&gen, flash.at("system").at("generation").data(), 4);
        auto install = [&](const char *space, const auto &value) {
            using T = std::decay_t<decltype(value)>;
            struct E {
                uint32_t version{1}, generation{}, crc{};
                T value{};
            } e{};
            e.generation = gen;
            e.value = value;
            uint32_t crc = ~0U;
            for (auto b : std::span(reinterpret_cast<const uint8_t *>(&e.value), sizeof(e.value))) {
                crc ^= b;
                for (unsigned bit = 0; bit < 8; ++bit)
                    crc = (crc >> 1) ^ (0xedb88320U & -(crc & 1U));
            }
            e.crc = ~crc;
            auto bytes = reinterpret_cast<const uint8_t *>(&e);
            flash[space][gen % 2 ? "slot1" : "slot0"] = Bytes(bytes, bytes + sizeof(e));
        };
        struct OldConfig {
            Settings settings;
            board::Calibration calibration;
            BatteryCalibration battery;
        } config{};
        config.settings = original.settings;
        config.settings.version = 3;
        config.settings.enabled_categories =
            all_off ? 0
                    : ((1U << legacy_category_count) - 1U) & ~(1U << unsigned(Category::AIRTAG));
        config.settings.alert_categories = all_off ? 0
                                                   : ((1U << legacy_category_count) - 1U) &
                                                         ~(1U << unsigned(Category::SAMSUNG_TAG));
        config.calibration = original.calibration;
        config.battery = original.battery;
        install("hound_settings", config);
        struct OldPet {
            storage::PetV1 pet;
            std::array<MealStamp, 32> recent;
            std::array<uint8_t, 32> key;
        } op{};
        op.pet.xp = 725;
        op.pet.meals = 54;
        op.pet.unique = 61;
        op.pet.fullness = 42;
        op.pet.mood = 31;
        op.pet.category_mask = 0x1234;
        op.pet.lifetime_meals[18] = 17;
        op.key = original.meal_key;
        op.recent = original.recent;
        install("hound_pet", op);
        CompanionV2 c{};
        c.equipped = original.companion.equipped;
        c.unlocked = original.companion.unlocked;
        c.scents[18].observations = 53;
        c.scents[18].best_score = 70;
        c.scents[18].last_score = 60;
        for (unsigned i = 0; i < ignore_capacity; ++i)
            c.ignored[i] = {9000 + i, Category(i % legacy_category_count)};
        install("hound_companion", c);
        const auto old_flash = flash;
        for (bool mode : {false, true})
            for (unsigned boundary = 1; boundary <= 12; ++boundary) {
                flash = old_flash;
                restart();
                buffered = mode;
                cut_after = boundary;
                storage::State interrupted;
                try {
                    storage::load(interrupted);
                } catch (const PowerCut &) {
                }
                restart();
                storage::State loaded;
                CHECK(storage::load(loaded));
                CHECK(loaded.settings.version == 5 && loaded.settings.volume == 1 &&
                      loaded.companion.version == 4);
                constexpr uint32_t extra = 3U << legacy_category_count;
                CHECK(loaded.settings.enabled_categories ==
                      (config.settings.enabled_categories | (all_off ? 0 : extra)));
                CHECK(loaded.settings.alert_categories ==
                      (config.settings.alert_categories | (all_off ? 0 : extra)));
                CHECK(loaded.companion.ignored == c.ignored &&
                      loaded.companion.equipped == c.equipped);
                CHECK(loaded.companion.scents[18].observations == 53 &&
                      loaded.companion.scents[19].observations == 0 &&
                      loaded.companion.scents[20].observations == 0);
                CHECK(loaded.pet.xp == 725 && loaded.pet.meals == 54 && loaded.pet.unique == 61 &&
                      loaded.pet.category_mask == 0x1234);
                CHECK(loaded.pet.fullness == 42 && loaded.pet.mood == 31 &&
                      loaded.pet.lifetime_meals[18] == 17 && loaded.pet.lifetime_meals[19] == 0 &&
                      loaded.pet.lifetime_meals[20] == 0);
                CHECK(loaded.meal_key == op.key &&
                      loaded.appearance.theme == original.appearance.theme);
                loaded.pet.lifetime_meals[20] = 7;
                loaded.companion.scents[19].observations = 3;
                CHECK(storage::detail::persist(loaded));
                restart();
                storage::State again;
                CHECK(storage::load(again));
                CHECK(again.pet.lifetime_meals[20] == 7 &&
                      again.companion.scents[19].observations == 3);
            }
        // The older layouts cannot claim a category that did not exist then.
        Companion result;
        c.ignored[0].category = Category::DULT_TAG;
        CHECK(!migrate_companion(c, result));
    }
    CHECK(handles.empty());
    std::cout << checks << " production persistence and interrupted-save checks passed\n";
}
