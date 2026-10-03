// SPDX-License-Identifier: Apache-2.0
#include "sniffer/audio.hpp"
#include "ui.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace sniffer;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "haptics:%d: %s\n", __LINE__, #x);                                \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
int main() {
    CHECK(audio::amplitude(0) == 0 && audio::amplitude(4) == 0 && audio::amplitude(255) == 0);
    CHECK(audio::amplitude(1) == 16 && audio::amplitude(2) > audio::amplitude(1) &&
          audio::amplitude(3) > audio::amplitude(2) && audio::amplitude(3) < 128);
    using P = Haptics::Pattern;
    Haptics h;
    CHECK(!h.on(0));
    CHECK(h.start(1000, P::Strong));
    CHECK(h.on(1000) && h.on(1179) && !h.on(1180));
    CHECK(!h.on(1359) && h.on(1360) && h.on(1539) && !h.on(1540));
    CHECK(!h.start(5999, P::Alert));
    CHECK(h.start(6000, P::Alert));
    CHECK(h.start(6050, P::Watch)); // Warning preempts an ordinary alert.
    CHECK(h.on(6289) && !h.on(6290) && h.on(6470) && h.on(6890));
    CHECK(!h.active(7130) && !h.start(6500, P::Test));
    h.cancel();
    CHECK(!h.on(6600) && !h.start(66049, P::Watch));
    CHECK(h.start(66050, P::Watch));
    CHECK(!h.on(UINT64_MAX)); // No latched output after a long unattended run.

    Settings settings;
    settings.onboarded = true;
    Pet pet;
    ui::View v(settings, pet);
    v.screen = ui::Screen::Home;
    v.scanning = true;
    v.identity_key[0] = 1;
    v.haptic_driver = HapticDriverState::Ready;
    v.now = 1000;
    Detection d{};
    d.category = Category::AIRTAG;
    d.radio = Radio::Ble;
    d.score = 60;
    d.address = {2, 3, 4, 5, 6, 7};
    v.event(d);
    v.update_haptics();
    CHECK(!v.vibration_on()); // Off is the default.
    settings.vibration = 1;
    settings.sound = false;
    v.event(d);
    v.update_haptics();
    CHECK(v.vibration_on()); // Sound and vibration are independent.
    v.tap(0, 0);
    CHECK(!v.vibration_on());
    for (unsigned filter = 0; filter < 6; ++filter) {
        v.now += 6000;
        settings.alert_categories = ~0U >> (32 - category_count);
        settings.enabled_categories = settings.alert_categories;
        settings.threshold = 50;
        v.paused = false;
        v.snooze_until = 0;
        v.companion.ignored = {};
        if (filter == 0)
            settings.alert_categories &= ~(1U << unsigned(d.category));
        if (filter == 1)
            settings.enabled_categories &= ~(1U << unsigned(d.category));
        if (filter == 2)
            settings.threshold = 80;
        if (filter == 3)
            CHECK(v.companion.ignore(v.identity(d), d.category));
        if (filter == 4)
            v.snooze_until = v.now + 1000;
        if (filter == 5)
            v.paused = true;
        v.event(d);
        v.update_haptics();
        CHECK(!v.vibration_on());
    }
    v.paused = false;
    settings.vibration = 2;
    v.event(d);
    v.update_haptics();
    CHECK(!v.vibration_on());
    v.tag_watch.start(v.now, false);
    for (unsigned minute = 0; minute <= 10; ++minute) {
        d.last_ms = v.now;
        v.event(d);
        if (minute < 10)
            v.now += 60000;
    }
    CHECK(v.watch_warning());
    CHECK(v.haptics.start(v.now, P::Test));
    v.update_haptics();
    CHECK(v.vibration_on());
    v.now += 180;
    v.update_haptics(); // An expired manual test must not suppress Watch.
    CHECK(v.haptics.pattern == P::Watch && v.vibration_on());
    v.tap(0, 0);
    v.update_haptics();
    CHECK(!v.vibration_on());
    v.now += 60000;
    d.last_ms = v.now;
    v.event(d);
    v.update_haptics();
    CHECK(v.vibration_on());
    v.snooze_until = v.now + 100000;
    v.update_haptics();
    CHECK(!v.vibration_on());
    v.snooze_until = 0;
    v.now += 60000;
    d.last_ms = v.now;
    v.event(d);
    CHECK(v.companion.ignore(v.identity(d), d.category));
    v.update_haptics();
    CHECK(!v.vibration_on());

    for (bool portrait : {false, true}) {
        settings.portrait = portrait;
        v.screen = ui::Screen::Settings;
        v.settings_page = 2;
        const int top = portrait ? 80 : 66, stride = portrait ? 55 : 34;
        v.requests = 0;
        v.tap(30, top + 10);
        CHECK(v.screen == ui::Screen::Feedback && !(v.requests & ui::Save));
        settings.vibration = 0;
        for (unsigned mode = 1; mode <= 3; ++mode) {
            v.tap(30, top + stride + 10);
            CHECK(settings.vibration == mode % 3 && (v.requests & ui::Save));
        }
        settings.sound = false;
        for (unsigned level : {1U, 2U, 3U, 0U, 1U}) {
            v.requests = 0;
            v.tap(30, top + 10);
            CHECK(settings.sound_level() == level && (v.requests & ui::Save));
            CHECK(!(v.requests & ui::TestSound)); // Changing volume does not beep.
        }
        // Manual speaker tests do not require an eligible RF detection. They
        // remain explicitly opt-in and cannot flood the storage/audio queue.
        v.requests = 0;
        settings.sound = false;
        v.tap(30, top + 2 * stride + 10);
        CHECK(!(v.requests & ui::TestSound));
        CHECK(std::string_view(v.notice.data()) == "ENABLE SOUND FIRST");
        settings.sound = true;
        v.now += 6000;
        v.snooze_until = v.now + 60000;
        v.paused = true;
        v.tap(30, top + 2 * stride + 10);
        CHECK(v.requests == ui::TestSound);
        v.requests = 0;
        v.tap(30, top + 2 * stride + 10);
        CHECK(!v.requests);
        v.now += 5000;
        v.tap(30, top + 2 * stride + 10);
        CHECK(v.requests == ui::TestSound);
        v.requests = 0;
        v.tap(30, top + 3 * stride + 10);
        CHECK(!v.requests && std::string_view(v.notice.data()) == "ENABLE VIBRATION FIRST");
        std::vector<uint16_t> pixels(v.width() * v.tile_rows() + 2, 0x1234);
        for (int y = 0; y < v.height(); y += v.tile_rows())
            v.render(y, {pixels.data() + 1, pixels.size() - 2});
        CHECK(pixels.front() == 0x1234 && pixels.back() == 0x1234);
    }
    std::puts("haptics policy and UI passed");
}
