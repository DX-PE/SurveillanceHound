// SPDX-License-Identifier: Apache-2.0
#include "signatures_generated.h"
#include "ui.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace sniffer;
static unsigned checks;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "signatures:%d: %s\n", __LINE__, #x);                             \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
using Bytes = std::vector<uint8_t>;
const Rule &rule(const char *id) {
    for (const auto &r : production_rules)
        if (std::string_view(r.id) == id)
            return r;
    std::abort();
}
Bytes hex(const char *s) {
    Bytes b;
    const auto n = std::strlen(s);
    CHECK(n % 2 == 0);
    for (size_t i = 0; i < n; i += 2) {
        unsigned v{};
        CHECK(std::sscanf(s + i, "%2x", &v) == 1);
        b.push_back(v);
    }
    return b;
}
Observation ad(uint8_t type, const Bytes &payload) {
    Bytes b{uint8_t(payload.size() + 1), type};
    b.insert(b.end(), payload.begin(), payload.end());
    Observation o{};
    o.address = {2, 0, 0, 0, 0, 1};
    o.ms = 1000;
    o.rssi = -60;
    CHECK(parse_ble(b, o));
    return o;
}
Bytes basic() {
    Bytes m(25);
    m[0] = 2;
    m[1] = 0x12;
    constexpr char id[] = "SYNTHETIC-DRONE";
    std::copy_n(id, sizeof(id) - 1, m.begin() + 2);
    return m;
}
Bytes pack(unsigned count = 1) {
    Bytes p{0xfa, 0x0b, 0xbc, 0x0d, 7, 0xf2, 25, uint8_t(count)};
    for (unsigned i = 0; i < count; ++i) {
        auto m = basic();
        p.insert(p.end(), m.begin(), m.end());
    }
    return p;
}
Bytes beacon(const Bytes &payload) {
    Bytes b(36);
    b[0] = 0x80;
    b[10] = 2;
    b.insert(b.end(),
             {0, 3, 'L', 'A', 'B', 221, 4, 0x00, 0x50, 0xf2, 1}); // Unrelated vendor IE first.
    b.push_back(221);
    b.push_back(payload.size());
    b.insert(b.end(), payload.begin(), payload.end());
    return b;
}
int main() {
    Settings settings;
    CHECK(category_count == 21 && unsigned(Category::EVIL_TWIN) == 18);
    CHECK(unsigned(Category::WEARABLE) == 19 && unsigned(Category::DULT_TAG) == 20);
    // Assigned services and exact 128-bit on-air byte order; no Wi-Fi crossover.
    for (auto id : {"ble.axon.fe6b", "ble.axon.fe6c", "ble.axon.fc81", "ble.glasses.snap",
                    "ble.beacon.estimote", "ble.beacon.kontakt"}) {
        const auto &r = rule(id);
        auto b = hex(r.value);
        std::reverse(b.begin(), b.end());
        auto o = ad(3, b);
        CHECK(matches(r, o));
        o.radio = Radio::Wifi;
        CHECK(!matches(r, o));
        o = ad(3, {0x0f, 0x18});
        CHECK(!matches(r, o));
    }
    for (auto id : {"ble.glasses.frame", "ble.wearable.bee", "ble.wearable.limitless"}) {
        const auto &r = rule(id);
        auto b = hex(r.value);
        std::reverse(b.begin(), b.end());
        auto o = ad(7, b);
        CHECK(matches(r, o));
        b[0] ^= 1;
        CHECK(!matches(r, ad(7, b)));
        CHECK(!matches(r, ad(7, hex(r.value))));
    }
    CHECK(!matches(rule("ble.glasses.frame"), ad(7, hex("0068637461574C65A4A675540100237A"))));
    // Arduino's shared UUID alone cannot identify an Omi.
    auto omi = ad(7, hex("14128A7604D16C4F7E53F2E80000B119"));
    CHECK(!matches(rule("ble.wearable.omi"), omi));
    std::strcpy(omi.name.data(), "Omi-LAB");
    CHECK(matches(rule("ble.wearable.omi"), omi));
    std::strcpy(omi.name.data(), "Ominous");
    CHECK(!matches(rule("ble.wearable.omi"), omi));
    std::strcpy(omi.name.data(), "Omi");
    omi.uuid128_count = 0;
    CHECK(!matches(rule("ble.wearable.omi"), omi));
    for (auto id : {"ble.axon.name_body", "ble.axon.name_fleet"}) {
        auto &r = rule(id);
        Bytes name(r.value, r.value + std::strlen(r.value));
        name.push_back('3');
        CHECK(matches(r, ad(9, name)));
        CHECK(!matches(r, ad(9, {'A', 'x', 'o', 'n'})));
    }
    // DULT requires service data and a valid header, not merely the FCB2 UUID.
    const auto &dult = rule("ble.dult.layout");
    CHECK(!matches(dult, ad(3, {0xb2, 0xfc})));
    for (unsigned len = 2; len <= 29; ++len) {
        Bytes payload(len);
        payload[0] = 0xb2;
        payload[1] = 0xfc;
        auto o = ad(0x16, payload);
        CHECK(matches(dult, o) == (len >= 4 && len <= 26));
    }
    auto separated = ad(0x16, {0xb2, 0xfc, 2, 0});
    auto near = ad(0x16, {0xb2, 0xfc, 2, 1});
    CHECK(separated.tracker_state == TrackerState::Separated);
    CHECK(near.tracker_state == TrackerState::NearOwner);
    CHECK(!matches(dult, ad(0x16, {0xb2, 0xfc, 2, 2})));
    CHECK(!matches(dult, ad(0x16, {0xb2, 0xfc, 2, 0x81})));
    Engine engine(production_rules);
    std::array<Detection, 4> found{};
    CHECK(engine.ingest(separated, settings, found) == 1);
    auto d = found[0];
    CHECK(d.category == Category::DULT_TAG && should_alert(settings, d));
    TagWatch w;
    w.start(1000, false);
    for (unsigned minute = 0; minute <= 10; ++minute) {
        d.last_ms = 1000 + 60000 * minute;
        w.observe(1, d, d.last_ms);
    }
    CHECK(w.warning(d.last_ms));
    near.ms = d.last_ms + 100;
    CHECK(engine.ingest(near, settings, found) == 1); // State change emitted promptly.
    d = found[0];
    CHECK(d.tracker_state == TrackerState::NearOwner && !should_alert(settings, d));
    w.observe(1, d, d.last_ms);
    CHECK(!w.find(1) && !w.warning(d.last_ms));
    Settings muted = settings;
    muted.enabled_categories &= ~(1U << unsigned(Category::DULT_TAG));
    near.ms += 31000;
    CHECK(engine.ingest(near, muted, found) == 0);
    // Find Hub Normal is not assumed to mean its owner is nearby.
    Bytes hub(23);
    hub[0] = 0xaa;
    hub[1] = 0xfe;
    hub[2] = 0x40;
    auto h = ad(0x16, hub);
    CHECK(h.tracker_state == TrackerState::Normal);
    CHECK(matches(rule("ble.google.find_hub"), h));
    CHECK(!matches(rule("ble.beacon.eddystone"), h));
    hub[2] = 0x41;
    CHECK(ad(0x16, hub).tracker_state == TrackerState::Separated);
    hub.resize(22);
    CHECK(ad(0x16, hub).tracker_state == TrackerState::Unavailable);
    // Informational beacons stay quiet even with all alert toggles on / low feeding.
    for (const auto &payload :
         {Bytes{0xaa, 0xfe, 0x10, 0xc8, 3, 'x'}, Bytes(22), Bytes(16), Bytes(12)}) {
        auto b = payload;
        if (b[0] == 0) {
            b[0] = 0xaa;
            b[1] = 0xfe;
            b[2] = b.size() == 22 ? 0 : b.size() == 16 ? 0x20 : 0x30;
        }
        auto o = ad(0x16, b);
        const auto &r = rule("ble.beacon.eddystone");
        CHECK(matches(r, o));
        Engine e(production_rules);
        CHECK(e.ingest(o, settings, found) == 1);
        d = found[0];
        CHECK(d.score == 19 && !TagWatch::tag(d.category));
        Settings s = settings;
        s.threshold = 20;
        s.low_feeding = true;
        s.alert_categories = (1U << category_count) - 1;
        Pet pet;
        ui::View v(s, pet);
        v.now = d.last_ms;
        v.requests = 0;
        v.event(d);
        CHECK(v.alert_until == 0 && v.meal_until == 0 && v.requests == 0);
        CHECK(v.companion.discoveries() == 0 && pet.xp == 0 && v.recent_count == 1);
        MealGuard guard;
        CHECK(!guard.award(1, o.ms, d.category, d.score, true));
        auto c = e.recent_counts(o.ms, s);
        CHECK(c[0] + c[1] + c[2] == 0);
        CHECK(!matches(r, ad(0x16, {0xaa, 0xfe, 0x20, 0}))); // Truncated telemetry.
    }
    // Existing ignore and per-category controls apply to appended categories.
    Settings s = settings;
    Pet pet;
    ui::View v(s, pet);
    v.identity_key[0] = 7;
    v.scanning = true;
    auto o = ad(7, hex("FBF350E963790FA86B444C6001E02D63"));
    Engine wearable(production_rules);
    CHECK(wearable.ingest(o, s, found) == 1);
    d = found[0];
    CHECK(d.category == Category::WEARABLE);
    v.now = d.last_ms;
    CHECK(v.companion.ignore(v.identity(d), d.category));
    v.event(d);
    CHECK(v.alert_until == 0);
    s.alert_categories &= ~(1U << unsigned(Category::WEARABLE));
    CHECK(!should_alert(s, d));
    // Complete beacon message packs, including a ninth message beyond the old vendor buffer.
    for (unsigned count : {1U, 2U, 9U}) {
        const auto p = pack(count);
        auto bytes = beacon(p);
        Observation wi{};
        wi.ms = 1000;
        CHECK(parse_wifi(bytes, wi));
        CHECK(wi.wifi_remote_id && matches(rule("wifi.drone.remote_id"), wi));
        CHECK(wi.vendor_len == 4 && wi.vendor[0] == 0); // Existing AP fingerprint preserved.
        DroneCache cache;
        cache.ingest(wi);
        CHECK(cache.find(wi.address, 0, 1000, Radio::Wifi));
        CHECK(!cache.find(wi.address, 0, 1000, Radio::Ble));
        for (size_t n = 0; n < p.size(); ++n) {
            std::array<uint8_t, 29> out{};
            out[0] = 99;
            CHECK(!parse_wifi_remote_id(std::span(p).first(n), out));
            CHECK(out[0] == 99);
        }
    }
    for (unsigned field : {0U, 3U, 5U, 6U, 7U, 8U, 9U, 30U}) {
        auto p = pack();
        p[field] ^= 0xff;
        Observation wi{};
        CHECK(parse_wifi(beacon(p), wi));
        CHECK(!matches(rule("wifi.drone.remote_id"), wi));
    }
    auto bytes = beacon(pack());
    bytes[0] = 0x50;
    Observation wi{};
    CHECK(parse_wifi(bytes, wi));
    CHECK(!wi.wifi_remote_id); // Beacon transport only.
    bytes = beacon(pack());
    bytes.insert(bytes.end(), {221, 10, 1});
    Observation sentinel{};
    sentinel.ms = 987;
    CHECK(!parse_wifi(bytes, sentinel));
    CHECK(sentinel.ms == 987 && !sentinel.wifi_remote_id);
    // Experimental candidates are excluded from production; bounded parser tested separately.
    for (const auto &r : production_rules)
        CHECK(std::string_view(r.id).find("candidate") == std::string_view::npos &&
              std::string_view(r.id) != "ble.camera.nest_weave");
    Rule candidate{
        "test.target", Category::IBEACON, Kind::Protocol, "target_beacon", 19, 19, true, "", ""};
    auto target = hex("4C0002155993A94C7D974DF79ABFE493BFD5D00000010002C5");
    CHECK(matches(candidate, ad(0xff, target)));
    target[4] ^= 1;
    CHECK(!matches(candidate, ad(0xff, target)));
    candidate.value = "nest_camera";
    auto nest = hex("AFFE100100015A230E00000000000000000000");
    CHECK(matches(candidate, ad(0x16, nest)));
    nest[8] = 1;
    CHECK(!matches(candidate, ad(0x16, nest)));
    nest[8] = 14;
    nest[6] = 0;
    CHECK(!matches(candidate, ad(0x16, nest)));
    std::printf("%u signature expansion checks passed\n", checks);
}
