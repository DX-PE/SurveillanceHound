// SPDX-License-Identifier: Apache-2.0
#include "ui.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace sniffer;
using namespace sniffer::ui;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "play:%d: %s\n", __LINE__, #x);                                   \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)
static void render(View &v) {
    std::vector<uint16_t> tile(v.width() * v.tile_rows() + 2, 0xABCD);
    for (int y = 0; y < v.height(); y += v.tile_rows()) {
        v.render(y, {tile.data() + 1, tile.size() - 2});
        CHECK(tile.front() == 0xABCD && tile.back() == 0xABCD);
    }
}
static void interactions() {
    for (bool portrait : {false, true}) {
        Settings s;
        s.onboarded = true;
        s.portrait = portrait;
        Pet pet;
        View v(s, pet);
        v.scanning = true;
        v.screen = Screen::Yard;
        v.now = 1000;
        const int cx = v.width() / 2, y = v.height() - 208, ground = v.height() - 120;
        // A stroke in Pet mode gives affection, never an accidental roll or detector reward.
        v.touch_down(cx - 25, y + 48);
        v.now += 200;
        v.touch_move(cx + 25, y + 48);
        v.now += 200;
        v.touch_up(cx - 20, y + 50);
        CHECK(pet.mood == 72 && pet.fullness == 70 && pet.meals == 0 && pet.xp == 0);
        CHECK(v.play_progress().bond == 2 && v.play.activity == PlayActivity::None);
        CHECK((v.play_progress().training == std::array<uint8_t, 5>{}));
        CHECK(v.requests & Save);
        v.requests = 0;
        v.touch_down(cx, y + 48);
        v.touch_up(cx, y + 48);
        CHECK(pet.mood == 72 && !v.requests); // Cooldown, including repeated taps.
        v.now += 3500;
        v.touch_down(cx, y + 48);
        v.touch_move(cx + 30, y + 48);
        v.touch_cancel();
        v.touch_up(cx + 30, y + 48);
        CHECK(pet.mood == 72); // Cancel has no reward.
        // Wake-only contact and wrong-context releases must not pet or click hidden controls.
        v.display_mode = DisplayMode::Saver;
        v.touch_down(cx, y + 48);
        v.touch_move(cx + 30, y + 48);
        v.touch_up(cx + 30, y + 48);
        CHECK(pet.mood == 72 && v.screen == Screen::Yard);
        v.touch_down(cx, y + 48);
        s.character = 1;
        v.touch_up(cx, y + 48);
        CHECK(pet.mood == 72 && v.play_progress().bond == 0);
        s.character = 0;
        v.touch_down(cx, y + 48);
        v.touch_move(cx, v.height() - 28);
        v.touch_up(cx, v.height() - 28);
        CHECK(v.screen == Screen::Yard && pet.mood == 72);
        // Gesture tricks honor the same training requirements as their buttons.
        v.tap(v.width() - 40, v.height() - 28);
        CHECK(v.yard_tricks);
        v.touch_down(cx + 35, y + 90);
        v.now += 100;
        v.touch_up(cx + 35, y + 90);
        CHECK(v.play.activity == PlayActivity::None); // Shake is still locked.
        for (int i = 0; i < 3; ++i) {
            v.touch_down(cx, y + 8);
            v.now += 300;
            v.touch_move(cx + 2, y + 35);
            v.now += 300;
            v.touch_up(cx + 1, y + 72);
            CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 0);
            v.now += 4000;
            v.tick_play();
            CHECK(v.play_progress().training[0] == i + 1);
        }
        v.touch_down(cx + 35, y + 90);
        v.now += 100;
        v.touch_up(cx + 35, y + 90);
        CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 1);
        v.cancel_play();
        v.play_progress().training.fill(5);
        const std::array<TouchTrace::Point, 9> circle = {{{0, -50},
                                                          {36, -36},
                                                          {50, 0},
                                                          {36, 36},
                                                          {0, 50},
                                                          {-36, 36},
                                                          {-50, 0},
                                                          {-36, -36},
                                                          {0, -50}}};
        for (bool reverse : {false, true}) {
            for (size_t i = 0; i < circle.size(); ++i) {
                auto point = circle[reverse ? circle.size() - 1 - i : i];
                v.now += 100;
                if (!i)
                    v.touch_down(cx + point.x, y + 64 + point.y);
                else
                    v.touch_move(cx + point.x, y + 64 + point.y);
            }
            v.touch_up(cx, y + 14);
            CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 2);
            render(v);
            v.cancel_play();
        }
        v.touch_down(cx - 45, y + 60);
        v.now += 500;
        v.touch_up(cx + 45, y + 62);
        CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 3);
        v.cancel_play();
        v.touch_down(v.width() - 35, y + 85);
        v.now += 850;
        v.touch_up(v.width() - 35, y + 85);
        CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 4);
        v.cancel_play();
        const auto progress = v.play_progress();
        v.touch_down(cx, y + 30);
        v.touch_up(cx + 22, y + 42);
        CHECK(v.play.activity == PlayActivity::None && v.play_progress() == progress);
        // Fetch drag doesn't throw until release. Outside/cancel/alerts never throw.
        v.screen = Screen::Fetch;
        v.touch_down(40, ground);
        v.touch_move(cx, 140);
        CHECK(v.play.activity == PlayActivity::None);
        v.touch_up(v.width() - 50, 140);
        CHECK(v.play.activity == PlayActivity::Fetch && v.play.target == v.width() - 50);
        render(v);
        v.cancel_play();
        v.touch_down(40, ground);
        v.touch_move(-1, 100);
        v.touch_up(cx, 140);
        CHECK(v.play.activity == PlayActivity::None);
        v.touch_down(40, ground);
        Detection d{};
        d.category = Category::FLIPPER;
        d.score = 90;
        d.address = {2, 1, 2, 3, 4, 5};
        v.event(d);
        v.touch_up(cx, 140);
        CHECK(v.screen == Screen::Home && v.play.activity == PlayActivity::None);
        CHECK(v.play_progress() == progress);
        v.alert_until = v.unlock_until = 0;
        v.screen = Screen::Yard;
        v.yard_tricks = false;
        v.demo = true;
        v.now += 30000;
        v.touch_down(cx, y + 45);
        v.touch_move(cx + 30, y + 45);
        v.requests = 0;
        v.touch_up(cx + 30, y + 45);
        CHECK(v.preview_mood == 72 && !v.requests && v.companion.play[0] == progress);
        for (unsigned dog = 0; dog < dog_count; ++dog)
            for (bool reduced : {false, true}) {
                s.character = dog;
                s.reduced_animation = reduced;
                v.collection().equipped = dog;
                for (bool belly : {false, true}) {
                    v.yard_belly = belly;
                    v.affection_until = v.now + 500;
                    render(v);
                }
                v.yard_tricks = true;
                render(v);
                v.yard_tricks = false;
            }
    }
    TouchTrace trace;
    trace.begin(10, 10, 1000);
    for (int i = 0; i < 20000; ++i)
        trace.add(20 + i % 400, 30 + i % 300);
    CHECK(trace.count <= trace.points.size());
    CHECK(trace.classify(999) == Gesture::Unknown && trace.classify(10000) == Gesture::Unknown);
}
int main() {
    interactions();
    Settings s;
    s.onboarded = true;
    Pet pet;
    View v(s, pet);
    v.scanning = true;
    v.screen = Screen::Home;
    v.now = 1000;
    // Both orientations reach play without stealing the wardrobe or BOOK touch.
    for (bool portrait : {false, true}) {
        s.portrait = portrait;
        v.screen = Screen::Home;
        v.tap(portrait ? 255 : 240, 81);
        CHECK(v.screen == Screen::Play);
        v.tap(40, 130);
        CHECK(v.screen == Screen::Yard);
        v.tap(v.width() / 2, v.height() - 28);
        CHECK(v.screen == Screen::Fetch);
        v.tap(210, 140);
        CHECK(v.play.activity == PlayActivity::Fetch);
        v.tap(40, v.height() - 70);
        CHECK(v.screen == Screen::Yard && v.play.activity == PlayActivity::None);
        CHECK(v.play_progress().bond == 0);
    }
    s.portrait = false;
    v.screen = Screen::Fetch;
    CHECK(v.start_play(PlayActivity::Fetch));
    const auto before = pet;
    v.now += 6499;
    v.tick_play();
    CHECK(v.play_progress().bond == 0);
    ++v.now;
    v.tick_play();
    CHECK(v.play_progress().bond == 8 && v.play_progress().fetches == 1);
    CHECK(pet.mood == before.mood + 5 && pet.fullness == before.fullness);
    CHECK(pet.meals == before.meals && pet.xp == before.xp && v.collection().discoveries() == 0);
    CHECK(v.requests & Save);
    // Completion is idempotent and rewards cannot be farmed faster than the cooldown.
    v.requests = 0;
    for (int i = 0; i < 20; ++i)
        v.tick_play();
    CHECK(v.play_progress().bond == 8 && !v.requests);
    CHECK(v.start_play(PlayActivity::Fetch));
    v.now += 6500;
    v.tick_play();
    CHECK(v.play_progress().bond == 8 && v.play_progress().fetches == 2);
    // An enabled alert cancels immediately, with no reward, even if its meal is false.
    v.now += 20000;
    CHECK(v.start_play(PlayActivity::Fetch));
    Detection d{};
    d.category = Category::FLIPPER;
    d.score = 90;
    d.address = {2, 1, 2, 3, 4, 5};
    v.event(d);
    CHECK(v.screen == Screen::Home && v.play.activity == PlayActivity::None);
    CHECK(v.play_progress().bond == 8 && v.alert_until > v.now);
    v.alert_until = v.unlock_until = 0;
    v.screen = Screen::Fetch;
    s.alert_categories &= ~(1U << unsigned(d.category));
    CHECK(v.start_play(PlayActivity::Fetch));
    v.event(d);
    CHECK(v.play.activity == PlayActivity::Fetch && v.screen == Screen::Fetch);
    v.cancel_play();
    // Each practice unlocks the next trick after three rewarded completions.
    v.screen = Screen::Tricks;
    CHECK(!v.start_play(PlayActivity::Trick, 1));
    for (unsigned trick = 0; trick < trick_count; ++trick) {
        for (unsigned n = 1; n <= 5; ++n) {
            v.now += 20000;
            CHECK(v.start_play(PlayActivity::Trick, trick));
            v.now += 4000;
            v.tick_play();
            CHECK(v.play_progress().training[trick] == n);
        }
    }
    CHECK(valid_companion(v.companion));
    const auto learned = v.play_progress();
    s.character = 1;
    CHECK(!v.play_progress().bond && !v.play_progress().training[0]);
    s.character = 0;
    CHECK(v.play_progress() == learned);
    // Preview progress never touches the real dog's saved state or emits Save.
    v.demo = true;
    v.requests = 0;
    v.now += 20000;
    v.screen = Screen::Fetch;
    CHECK(v.start_play(PlayActivity::Fetch));
    v.now += 6500;
    v.tick_play();
    CHECK(v.play_progress().bond == 8 && !v.requests);
    CHECK(v.companion.play[0] == learned);
    v.demo = false;
    v.screen = Screen::Home;
    v.play = {};
    v.now = v.last_activity = 1000000;
    v.alert_until = v.meal_until = v.celebration_until = v.happy_until = v.unlock_until =
        v.level_until = 0;
    v.now += 89999;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None);
    ++v.now;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::CameraTree);
    CHECK(v.last_activity == 1000000); // Animation cannot postpone the saver.
    v.now += 10000;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None && v.play_progress() == learned);
    v.now += 90000;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None); // Ten minute repeat limit.
    v.now += 600000;
    v.display_mode = DisplayMode::Saver;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None);
    v.display_mode = DisplayMode::Active;
    v.paused = true;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None);
    v.paused = false;
    v.play_progress().quiet_tree = 0;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::None);
    v.play_progress().quiet_tree = 1;
    v.tick_play();
    CHECK(v.play.activity == PlayActivity::CameraTree);
    v.tap(80, 150);
    CHECK(v.play.activity == PlayActivity::None);
    // Watch warnings preempt all play screens without waiting for a new pop-up.
    v.screen = Screen::Fetch;
    CHECK(v.start_play(PlayActivity::Fetch));
    v.tag_watch.start(v.now - 600000, false);
    v.tag_watch.entries[0] = {1234, v.now - 600000, v.now, 11, Category::SAMSUNG_TAG, 70, false};
    v.tick_play();
    CHECK(v.screen == Screen::Home && v.play.activity == PlayActivity::None);
    v.tag_watch.clear();
    // Rotated/mirrored dogs and accessories stay inside bounded tiles in both views.
    for (bool portrait : {false, true})
        for (bool reduced : {false, true}) {
            s.portrait = portrait;
            s.reduced_animation = reduced;
            for (unsigned dog = 0; dog < dog_count; ++dog) {
                s.character = dog;
                v.collection().unlocked = 63;
                v.collection().equipped = dog;
                v.play_progress().training.fill(5);
                for (unsigned trick = 0; trick < trick_count; ++trick) {
                    v.cancel_play();
                    v.screen = Screen::Tricks;
                    CHECK(v.start_play(PlayActivity::Trick, trick));
                    for (int i = 0; i < 4; ++i) {
                        v.now += 500;
                        render(v);
                    }
                }
                v.cancel_play();
                v.screen = Screen::Home;
                CHECK(v.start_play(PlayActivity::CameraTree));
                for (int i = 0; i < 4; ++i) {
                    v.now += 2000;
                    render(v);
                }
            }
        }
    CompanionV3 old;
    old.ignored[3] = {1234567, Category::AIRTAG};
    old.scents[0].observations = 72;
    old.equipped = 3;
    old.unlocked = 15;
    Companion migrated;
    CHECK(migrate_companion(old, migrated));
    CHECK(migrated.ignored == old.ignored && migrated.scents[0].observations == 72);
    CHECK(migrated.equipped == 3 && migrated.unlocked == 15 && valid_companion(migrated));
    for (const auto &p : migrated.play)
        CHECK(p == PlayProgress{});
    migrated.play[0].bond = 1001;
    CHECK(!valid_companion(migrated));
    migrated.play[0] = {};
    migrated.play[0].training[4] = 1;
    CHECK(!valid_companion(migrated));
    v.demo = false;
    v.companion.ignored[0] = {123, Category::AIRTAG};
    v.reset_progress();
    CHECK(v.companion.ignored_count() == 1);
    for (const auto &p : v.companion.play)
        CHECK(p == PlayProgress{});
    std::puts("Play progression, interrupts, isolation, migration and bounded rendering passed.");
}
