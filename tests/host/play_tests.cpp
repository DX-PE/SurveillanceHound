// SPDX-License-Identifier: Apache-2.0
#include "sniffer/touch_input.hpp"
#include "ui.hpp"
#include <cmath>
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
static void sampled_stylus() {
    // Reproduce a slow display: 10 ms stylus samples, delivered only every 330 ms.
    // The old once-per-frame input provides only three or four points per circle.
    for (bool portrait : {false, true})
        for (int direction : {-1, 1})
            for (unsigned duration : {600U, 1000U, 3000U}) {
                Settings s;
                s.onboarded = true;
                s.portrait = portrait;
                Pet pet;
                View v(s, pet);
                v.scanning = true;
                v.screen = Screen::Yard;
                v.yard_tricks = true;
                v.play_progress().training.fill(5);
                TouchSamples samples;
                TouchContact contact;
                unsigned downs = 0, moves = 0, ups = 0;
                auto replay = [&] {
                    CHECK(!samples.overflow);
                    for (unsigned i = 0; i < samples.count; ++i) {
                        const auto sample = samples.samples[i];
                        v.now = sample.ms;
                        switch (contact.update(sample)) {
                        case TouchPhase::Down:
                            ++downs;
                            v.touch_down(sample.x, sample.y);
                            break;
                        case TouchPhase::Move:
                            ++moves;
                            v.touch_move(sample.x, sample.y);
                            break;
                        case TouchPhase::Up:
                            ++ups;
                            v.touch_up(contact.last.x, contact.last.y);
                            break;
                        default:
                            break;
                        }
                    }
                    samples.clear();
                };
                for (unsigned ms = 0; ms <= duration + 180; ms += 10) {
                    const double angle =
                        double(direction) * std::min(ms, duration) * 6.283185307 / duration;
                    const int x = v.width() / 2 + int(std::lround(52 * std::cos(angle)));
                    const int y = v.height() - 146 + int(std::lround(52 * std::sin(angle)));
                    const bool down = ms <= duration && ms != duration / 2; // One dropped read.
                    CHECK(samples.due(ms + 1000));
                    samples.record({ms + 1000, int16_t(x), int16_t(y), down});
                    if (ms && ms % 330 == 0)
                        replay();
                }
                replay();
                CHECK(downs == 1 && moves >= 50 && ups == 1);
                CHECK(v.touch_trace.count >= 6 && v.touch_trace.count <= 32);
                if (v.play.activity != PlayActivity::Trick || v.play.trick != 2)
                    std::fprintf(stderr,
                                 "stylus portrait=%d direction=%d duration=%u count=%u gesture=%u "
                                 "activity=%u hint=%s\n",
                                 portrait, direction, duration, v.touch_trace.count,
                                 unsigned(v.touch_trace.classify(v.now)), unsigned(v.play.activity),
                                 v.gesture_hint ? v.gesture_hint : "");
                CHECK(v.play.activity == PlayActivity::Trick && v.play.trick == 2);
                CHECK(v.play_progress().bond == 0); // Recognition doesn't reward completion.
            }
    TouchSamples samples;
    CHECK(samples.due(0));
    samples.record({0, 100, 100, true});
    CHECK(!samples.due(9) && samples.due(10));
    for (unsigned i = 1; i < 1000; ++i)
        samples.record({i * 10, 100, 100, true});
    CHECK(samples.overflow && samples.count == samples.samples.size());
    samples.clear();
    CHECK(!samples.overflow && !samples.count);
    TouchContact contact;
    CHECK(contact.update({1000, 100, 100, true}) == TouchPhase::Down);
    CHECK(contact.update({1010, 0, 0, false}) == TouchPhase::None);
    CHECK(contact.update({1020, 120, 130, true}) == TouchPhase::Move);
    CHECK(contact.update({1139, 0, 0, false}) == TouchPhase::None);
    CHECK(contact.update({1140, 0, 0, false}) == TouchPhase::Up);
    CHECK(contact.last.x == 120 && contact.last.y == 130);
    CHECK(contact.update({1150, 100, 100, true}) == TouchPhase::Down);
    contact.cancel_until_release(); // Page change or overflow consumes the held contact.
    CHECK(contact.update({1160, 110, 110, true}) == TouchPhase::None);
    CHECK(contact.update({1279, 0, 0, false}) == TouchPhase::None);
    CHECK(contact.update({1280, 0, 0, false}) == TouchPhase::None);
    CHECK(contact.update({1300, 100, 100, true}) == TouchPhase::Down);
    CHECK(contact.update({1, 100, 100, true}) == TouchPhase::None); // Backward clock cancels.
    CHECK(contact.update({121, 0, 0, false}) == TouchPhase::None);
    CHECK(contact.update({150, 100, 100, true}) == TouchPhase::Down);
}
static void returns_after_alerts() {
    for (bool portrait : {false, true})
        for (auto origin : {Screen::Play, Screen::Yard, Screen::Fetch, Screen::Tricks})
            for (bool tricks : {false, true})
                for (int close = 0; close < 5; ++close) {
                    Settings s;
                    s.onboarded = true;
                    s.portrait = portrait;
                    s.character = 2;
                    Pet pet;
                    View v(s, pet);
                    v.identity_key.fill(42);
                    v.scanning = true;
                    v.now = v.last_activity = 10000;
                    v.screen = origin;
                    v.yard_tricks = tricks;
                    v.yard_belly = true;
                    v.collection().equipped = 3;
                    if (origin == Screen::Fetch)
                        CHECK(v.start_play(PlayActivity::Fetch));
                    else if (origin == Screen::Tricks || (origin == Screen::Yard && tricks))
                        CHECK(v.start_play(PlayActivity::Trick));
                    const auto progress = v.play_progress();
                    Detection d{};
                    d.category = Category::FLIPPER;
                    d.score = 90;
                    d.address = {2, 1, 2, 3, 4, 5};
                    v.event(d);
                    CHECK(v.screen == Screen::Home && v.play.activity == PlayActivity::None);
                    CHECK(v.play_return_screen == origin);
                    if (close == 0) {
                        v.now += 5000; // Automatic expiry must not count as user activity.
                    } else if (close == 1) {
                        v.tap(100, 120); // Dismiss the compact Home card.
                    } else {
                        render(v);
                        v.tap(portrait ? 200 : 360, portrait ? 375 : 201);
                        CHECK(v.screen == Screen::AlertActions);
                        v.now += 6000;
                        v.tick_play();
                        CHECK(v.screen == Screen::AlertActions); // Never close a review early.
                        if (close == 4)
                            v.tap(30, v.height() - 70); // Back without changing alert settings.
                        else {
                            const int row = close == 2 ? 0 : 3; // Snooze / Ignore.
                            v.tap(30, (portrait ? 90 : 76) + row * (portrait ? 55 : 34));
                        }
                    }
                    v.tick_play();
                    CHECK(v.screen == origin && v.play_return_screen == Screen::Home);
                    CHECK(v.yard_tricks == tricks && v.yard_belly && s.character == 2);
                    CHECK(v.collection().equipped == 3 && v.play_progress() == progress);
                    CHECK(v.play.activity == PlayActivity::None && !v.touch_trace.active);
                    if (close == 0)
                        CHECK(v.last_activity == 10000);
                    // A late pointer-up cannot resume the interrupted game or earn a reward.
                    v.touch_up(v.width() / 2, 150);
                    v.now += 10000;
                    v.tick_play();
                    CHECK(v.play.activity == PlayActivity::None && v.play_progress() == progress);
                }
    Settings s;
    s.onboarded = true;
    Pet pet;
    View v(s, pet);
    v.identity_key.fill(42);
    v.scanning = true;
    v.now = v.last_activity = 1000000;
    v.screen = Screen::Yard;
    v.yard_tricks = true;
    Detection d{};
    d.category = Category::FLIPPER;
    d.score = 90;
    d.address = {2, 1, 2, 3, 4, 5};
    v.event(d);
    v.now += 4000;
    auto second = d;
    second.address[5] = 6;
    v.event(second);
    v.now += 1000;
    v.tick_play();
    CHECK(v.screen == Screen::Home && v.play_return_screen == Screen::Yard);
    v.now += 4000;
    v.tick_play();
    CHECK(v.screen == Screen::Yard && v.yard_tricks);
    // Ignoring the reviewed identity must leave a newer, unrelated alert visible.
    v.event(d);
    v.open_actions(d);
    v.event(second);
    v.tap(30, 178);
    v.tick_play();
    CHECK(v.screen == Screen::Home && v.alert_until > v.now);
    v.now += 5000;
    v.tick_play();
    CHECK(v.screen == Screen::Yard);
    // Explicit navigation, including HOUND, must not be undone when a card expires.
    for (unsigned nav = 0; nav < 4; ++nav) {
        v.screen = Screen::Fetch;
        v.event(second);
        v.tap(nav * 120 + 20, 300);
        const auto destination = v.screen;
        v.now += 5000;
        v.tick_play();
        CHECK(v.screen == destination && v.play_return_screen == Screen::Home);
    }
    v.screen = Screen::Fetch;
    v.event(second);
    v.next();
    v.now += 5000;
    v.tick_play();
    CHECK(v.screen == Screen::Log && v.play_return_screen == Screen::Home);
    // Changing the dog/session or resetting progress discards the pending destination.
    for (int change = 0; change < 3; ++change) {
        v.demo = false;
        v.screen = Screen::Yard;
        v.event(second);
        if (change == 0)
            ++s.character;
        else if (change == 1)
            v.demo = true;
        else
            v.reset_progress();
        v.now += 5000;
        v.tick_play();
        CHECK(v.screen == Screen::Home && v.play_return_screen == Screen::Home);
    }
    v.demo = false;
    // Travel Watch can interrupt even without a new ordinary card, including while idle.
    for (bool idle : {false, true}) {
        v.screen = Screen::Yard;
        v.display_mode = idle ? DisplayMode::Saver : DisplayMode::Active;
        v.tag_watch.start(v.now - 600000, false);
        v.tag_watch.entries[0] = {1234, v.now - 600000, v.now, 11, Category::SAMSUNG_TAG,
                                  70,   false};
        v.update_display();
        v.tick_play();
        CHECK(v.screen == Screen::Home && v.play_return_screen == Screen::Yard);
        v.open_tag_watch();
        v.tag_watch.entries[1] = {5678, v.now - 600000, v.now, 11, Category::SAMSUNG_TAG,
                                  70,   false};
        v.tap(30, 144); // Acknowledge the frozen first tag; the other warning still wins.
        v.tick_play();
        CHECK(v.screen == Screen::Home && v.watch_warning());
        v.open_tag_watch();
        v.tap(30, 144);
        v.tick_play();
        CHECK(v.screen == Screen::Yard && !v.watch_warning());
        v.tag_watch.clear();
    }
    // A normal alert during idle returns to the yard without renewing the idle deadline.
    v.last_activity = 0;
    v.display_mode = DisplayMode::Off;
    v.event(second);
    v.now += 5000;
    v.update_display();
    v.tick_play();
    CHECK(v.screen == Screen::Yard && v.display_mode == DisplayMode::Off && !v.last_activity);
}
int main() {
    interactions();
    sampled_stylus();
    returns_after_alerts();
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
