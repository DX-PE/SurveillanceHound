// SPDX-License-Identifier: Apache-2.0
#include "board.hpp"
#include "bootloader_random.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "radio.hpp"
#include "signatures_generated.h"
#include "sniffer/core.hpp"
#include "sniffer/save_retry.hpp"
#include "sniffer/touch_input.hpp"
#include "storage.hpp"
#include "ui.hpp"
#include <array>
#include <cstdio>
#include <cstring>
namespace {
using namespace sniffer;
static storage::State state;
static Engine engine(production_rules);
static MealGuard meals;
static ui::View view(state.settings, state.pet);
static std::array<uint8_t, 32> session_key;
DMA_ATTR static uint16_t tile[ui::View::max_tile_pixels];
static bool radio_started{}, calibrating{}, was_button{};
static board::Point raw_points[3];
static TouchSamples touch_samples;
static TouchContact touch_contact;
static uint32_t touch_polls{}, touch_gap_ms{}, touch_overflows{};

static uint64_t button_at{}, demo_at{}, last_diag{};
static SaveRetry saves;
static Pet real_pet;
static const Rule demo_flipper{"demo.flipper",
                               Category::FLIPPER,
                               Kind::Protocol,
                               "synthetic",
                               85,
                               100,
                               false,
                               "Synthetic Flipper",
                               "DEMO: synthetic evidence only"};
static const Rule demo_pineapple{"demo.pineapple",
                                 Category::PINEAPPLE,
                                 Kind::Protocol,
                                 "synthetic",
                                 65,
                                 79,
                                 false,
                                 "Synthetic Pineapple",
                                 "DEMO: synthetic evidence only"};
void save(bool backup = false) {
    if (view.demo)
        return;
    state.recent = meals.snapshot(view.now);
    state.battery = view.battery_cal;
    state.companion = view.companion;
    state.appearance = view.appearance;
    saves.backup_requested |= backup;
    const bool requested_backup = saves.backup_requested;
    const bool accepted = storage::save(state, requested_backup);
    saves.result(view.now, accepted);
    if (requested_backup)
        view.backup_queued(accepted);
    view.save_pending = saves.pending;
}
void begin_radio() {
    if (view.demo || view.paused)
        return;
    if (!radio_started) {
        radio_started = radio::start(state.settings.region);
        if (!radio_started)
            std::snprintf(view.notice.data(), view.notice.size(), "RADIO INIT FAILED");
    }
    radio::pause(!radio_started);
}
void diagnostics() {
    char json[256];
    std::snprintf(json, sizeof(json),
                  "{\"firmware\":\"%s\",\"reset_reason\":%lu,\"heap\":%lu,\"min_heap\":%lu,"
                  "\"dropped\":%lu,\"battery_adc\":%d}\n",
                  firmware_version, static_cast<unsigned long>(state.reset_reason),
                  static_cast<unsigned long>(view.heap), static_cast<unsigned long>(view.min_heap),
                  static_cast<unsigned long>(view.dropped), view.battery_adc);
    storage::diagnostics(json);
}
void collect_touch() {
    const uint64_t now = esp_timer_get_time() / 1000;
    if (!touch_samples.due(now))
        return;
    if (touch_samples.polled && now >= touch_samples.last_poll)
        touch_gap_ms = std::max<uint32_t>(
            touch_gap_ms, std::min<uint64_t>(UINT32_MAX, now - touch_samples.last_poll));
    board::Point raw{};
    const bool pressed = board::touch(raw);
    touch_samples.record({now, int16_t(raw.x), int16_t(raw.y), pressed});
    if (touch_polls != UINT32_MAX)
        ++touch_polls;
}
TouchPhase handle_touch(TouchSample sample) {
    view.now = sample.ms;
    view.update_display(); // A contact at the idle deadline must still be wake-only.
    if (sample.pressed) {
        view.touch_x = sample.x;
        view.touch_y = sample.y;
    }
    const auto phase = touch_contact.update(sample);
    if (phase == TouchPhase::None)
        return phase;
    const board::Point raw_touch{touch_contact.last.x, touch_contact.last.y};
    if (phase == TouchPhase::Down && calibrating) {
        raw_points[view.calibration_step] = raw_touch;
        ++view.calibration_step;
        if (view.calibration_step == 3) {
            board::Point targets[3];
            for (int i = 0; i < 3; ++i) {
                auto p = display::to_portrait(display::target(i, state.settings.portrait),
                                              state.settings.portrait);
                targets[i] = {p.x, p.y};
            }
            if (board::calibrate(raw_points, targets, state.calibration)) {
                calibrating = false;
                view.screen = state.settings.onboarded ? ui::Screen::Home : ui::Screen::Welcome;
                save();
                if (state.settings.onboarded)
                    begin_radio();
            } else
                view.calibration_step = 0;
        }
    } else if (!calibrating && state.calibration.valid) {
        const auto point = board::map(raw_touch, state.calibration);
        const auto mapped = display::from_portrait({point.x, point.y}, state.settings.portrait);
        if (phase == TouchPhase::Down)
            view.touch_down(mapped.x, mapped.y);
        else if (phase == TouchPhase::Move)
            view.touch_move(mapped.x, mapped.y);
        else
            view.touch_up(mapped.x, mapped.y);
    } else if (phase == TouchPhase::Down && view.screen == ui::Screen::Welcome) {
        // Uncalibrated touch begins calibration with the conservative US channel plan.
        state.settings.region = 0;
        view.requests |= ui::Calibrate;
        view.screen = ui::Screen::Calibration;
    }
    return phase;
}
void replay_touch() {
    if (touch_samples.overflow) {
        view.touch_cancel();
        touch_contact.cancel_until_release();
        if (touch_overflows != UINT32_MAX)
            ++touch_overflows;
    } else {
        for (unsigned i = 0; i < touch_samples.count; ++i) {
            const auto screen = view.screen;
            const bool portrait = state.settings.portrait;
            const auto calibration_step = view.calibration_step;
            const auto phase = handle_touch(touch_samples.samples[i]);
            if (view.screen != screen || state.settings.portrait != portrait ||
                view.calibration_step != calibration_step || phase == TouchPhase::Up ||
                (phase == TouchPhase::Down && !view.touch_trace.active)) {
                // Remaining points belong to the old visible page/calibration target.
                view.touch_cancel();
                touch_contact.cancel_until_release();
                break;
            }
        }
    }
    touch_samples.clear();
}
void app_task(void *) {
    esp_task_wdt_add(nullptr);
    unsigned brightness = state.settings.brightness;
    bool display_on = true, button_woke = false;
    for (;;) {
        esp_task_wdt_reset();
        collect_touch();
        replay_touch();
        view.now = esp_timer_get_time() / 1000;
        view.update_tag_watch();
        view.update_display();
        view.tick_pet();
        radio::Raw raw{};
        // Bounded work per UI frame prevents a radio flood from starving
        // touch/rendering.
        for (int budget = 0; budget < 16 && radio::receive(raw); ++budget) {
            if (view.demo || calibrating || view.paused)
                continue;
            Observation o{};
            o.ms = raw.ms;
            o.rssi = raw.rssi;
            o.channel = raw.channel;
            o.address = raw.address;
            o.address_type = raw.address_type;
            auto bytes = std::span(raw.bytes).first(raw.size);
            bool valid = raw.radio == Radio::Wifi ? parse_wifi(bytes, o) : parse_ble(bytes, o);
            if (!valid) {
                ++view.malformed;
                if (raw.radio == Radio::Wifi)
                    ++view.wifi_malformed;
                else
                    ++view.ble_malformed;
                continue;
            }
            if (raw.radio == Radio::Wifi)
                ++view.wifi_accepted;
            else
                ++view.ble_accepted;
            // The radio task can enqueue another packet while this batch is
            // processed. Refresh the clock per received packet so valid new
            // timestamps are not rejected as being in the future by Follow Scent or
            // Tag Watch.
            view.now = esp_timer_get_time() / 1000;
            view.observe(o);
            view.drones.ingest(o);
            std::array<Detection, 4> found{};
            auto count = engine.ingest(o, state.settings, found);
            for (size_t i = 0; i < count; ++i) {
                auto &d = found[i];
                d.unix_seconds = view.utc_now();
                std::array<char, 21> token{};
                if (!private_token(session_key, d, token))
                    continue;
                bool category_allowed =
                    d.category != Category::IBEACON || state.settings.ibeacon_alerts;
                if (category_allowed)
                    d.meal = meals.award(meal_hash(state.meal_key, d), view.now, d.category,
                                         d.score, state.settings.low_feeding);
                if (d.seen_count == 1 && d.score >= 20)
                    ++state.pet.unique;
                unsigned old_level = state.pet.level();
                state.pet.feed(d, state.settings.low_feeding);
                view.event(d);
                if (d.meal)
                    save();
                storage::append(d, token.data(), state.settings.research, state.settings.region);
                if (state.settings.sound && view.alert_allowed(d))
                    storage::sound(state.pet.level() > old_level ? 2
                                   : d.meal                      ? 1
                                                                 : 0,
                                   state.settings.sound_level());
            }
        }
        bool button = board::button();
        if (button && !was_button) {
            button_at = view.now;
            button_woke = view.wake_display();
        }
        if (button)
            view.wake_display();
        if (!button && was_button && !button_woke) {
            if (view.now - button_at >= 1000) {
                state.settings.sound = false;
                state.settings.vibration = 0;
                view.haptics.cancel();
                board::vibration(false, false, view.now);
                save();
            } else if (view.screen == ui::Screen::Welcome) {
                view.requests |= ui::Calibrate;
                view.screen = ui::Screen::Calibration;
            } else
                view.next();
        }
        was_button = button;
        uint32_t request = view.requests;
        view.requests = 0;
        if (request & ui::Calibrate) {
            view.touch_cancel();
            radio::pause(true);
            view.follow.restart(view.now);
            view.tag_watch.clear();
            calibrating = true;
            view.calibration_step = 0;
        }
        if (request & ui::Pause) {
            if (view.paused)
                radio::pause(true);
            else if (!calibrating)
                begin_radio();
        }
        if (request & ui::ClearLogs) {
            if (!view.demo) {
                if (storage::clear_logs())
                    std::snprintf(view.notice.data(), view.notice.size(), "LOG DELETE QUEUED");
            }
        }
        if (request & ui::Rotate)
            board::orientation(state.settings.portrait);
        if (request & ui::Invert)
            board::inversion(view.look().inverted);
        if (request & ui::Start)
            begin_radio();
        if (request & ui::Save) {
            save();
            radio::metrics.region = state.settings.region;
        }
        if (request & ui::BackupIgnores)
            save(true);
        if (request & ui::Export) {
            view.export_queued(!view.demo && storage::export_history());
        }
        if (request & ui::Eject) {
            if (!view.demo) {
                save();
                view.eject_queued(storage::eject());
            }
        }
        if (request & ui::TestSound) {
            const char *message = !state.settings.sound   ? "ENABLE SOUND FIRST"
                                  : !board::sound_ready() ? "SPEAKER DRIVER UNAVAILABLE"
                                  : storage::sound(4, state.settings.sound_level())
                                      ? "SPEAKER TEST QUEUED"
                                      : "AUDIO QUEUE BUSY / TRY AGAIN";
            std::snprintf(view.notice.data(), view.notice.size(), "%s", message);
        }
        if (request & ui::DiagnosticCopy)
            diagnostics();
        if (request & ui::Reset) {
            view.reset_progress();
            save();
        }
        if (request & ui::Demo) {
            board::inversion(view.look().inverted);
            view.follow = {};
            if (view.demo) {
                real_pet = state.pet;
                view.preview_fullness = view.preview_mood = 70;
                view.preview_decay_ms = view.now;
                radio::pause(true);
            } else {
                state.pet = real_pet;
                state.pet.decay_ms = view.now;
                begin_radio();
            }
            view.recent_count = 0;
            view.alert_until = 0;
            view.meal_until = 0;
        }
        if (view.demo && !view.paused && view.now - demo_at >= 8000) {
            Detection d{};
            d.demo = true;
            d.meal = true;
            d.category = (view.now / 8000) % 2 ? Category::FLIPPER : Category::PINEAPPLE;
            d.rules[0] = d.category == Category::FLIPPER ? &demo_flipper : &demo_pineapple;
            d.rule_count = 1;
            d.score = d.rules[0]->score;
            d.seen_count = 1;
            d.address = {2, 0, 0, 0, 0, uint8_t(unsigned(d.category) + 1)};
            d.radio = d.category == Category::PINEAPPLE ? Radio::Wifi : Radio::Ble;
            d.first_ms = d.last_ms = view.now;
            Observation sample{};
            sample.address = d.address;
            sample.radio = d.radio;
            sample.ms = view.now;
            sample.rssi = -65;
            view.observe(sample, true);
            d.rssi_sum = -65;
            d.rssi_min = -70;
            d.rssi_max = -60;
            view.event(d);
            demo_at = view.now;
        }
        if (!view.demo && saves.due(view.now))
            save();
        constexpr uint32_t heap_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
        view.memory_status(heap_caps_get_free_size(heap_caps),
                           heap_caps_get_minimum_free_size(heap_caps),
                           heap_caps_get_largest_free_block(heap_caps));
        view.wifi_count = radio::metrics.wifi_seen;
        view.ble_count = radio::metrics.ble_seen;
        view.dropped = radio::metrics.dropped + storage::health.dropped;
        view.queue_high = radio::metrics.queue_high;
        view.ble = radio::metrics.ble_window;
        view.channel = radio::metrics.channel;
        view.scanning = radio::metrics.ready && !radio::metrics.paused;
        const bool ejected = storage::health.ejected;
        view.sd = storage::health.mounted && !ejected;
        view.eject_progress(ejected, storage::health.eject_failed);
        view.sd_error = storage::health.failed;
        const auto backup_completions = storage::health.manual_backups.load();
        view.ignore_backup = storage::health.ignore_backup;
        view.ignore_backup_count = storage::health.ignore_backup_count;
        view.backup_progress(backup_completions);
        view.sd_checking = storage::health.checking;
        view.sd_checked_rows = storage::health.checked_rows;
        view.sd_checked_files = storage::health.checked_files;
        view.writes = storage::health.writes;
        view.save_count = storage::health.saves;
        view.save_errors = storage::health.save_errors;
        view.boot_reason = state.reset_reason;
        view.stack_free = uxTaskGetStackHighWaterMark(nullptr);
        view.sd_read_only = storage::health.read_only;
        const auto exports = storage::health.exports.load();
        view.export_progress(exports, storage::health.export_rows);
        view.storage_stack = storage::health.stack_free;
        view.radio_stack = radio::metrics.stack_free;
        view.ble_stack = radio::metrics.ble_stack;
        view.oversized = radio::metrics.oversized;
        view.radio_errors = radio::metrics.errors;
        view.sd_free = storage::health.free_bytes;
        view.sd_total = storage::health.total_bytes;
        if (view.sd_read_only)
            std::snprintf(view.notice.data(), view.notice.size(),
                          "SD READ ONLY - CHECK LOGS ON COMPUTER");
        static uint32_t last_clears = 0;
        if (storage::health.clears != last_clears) {
            last_clears = storage::health.clears;
            view.recent_count = 0;
            view.log_page = 0;
            std::snprintf(view.notice.data(), view.notice.size(), "SD LOGS DELETED");
        }

        if (view.now - last_diag >= 2000) {
            if (!view.demo)
                view.counts = engine.recent_counts(view.now, state.settings);
            view.battery_adc = board::battery_raw();
            view.battery_millivolts =
                view.battery_cal.enabled ? battery_mv(view.battery_cal, view.battery_adc) : -1;
            view.battery_level = battery_percent(view.battery_millivolts);
            static unsigned critical = 0;
            static bool sleeping = false;
            static uint64_t low_sound = 0;
            critical =
                view.battery_millivolts >= 0 && view.battery_millivolts <= 3300 ? critical + 1 : 0;
            if (!view.demo && view.battery_millivolts >= 0 && view.battery_millivolts < 3500)
                std::snprintf(view.notice.data(), view.notice.size(),
                              "LOW BATTERY - CONNECT POWER");
            if (!view.demo && state.settings.sound && view.battery_millivolts >= 0 &&
                view.battery_millivolts < 3500 && (!low_sound || view.now - low_sound > 60000)) {
                storage::sound(3, state.settings.sound_level());
                low_sound = view.now;
            }
            if (!view.demo && critical >= 5 && !sleeping) {
                view.paused = true;
                state.settings.vibration = 0;
                view.haptics.cancel();
                board::vibration(false, false, view.now);
                radio::pause(true);
                save();
                sleeping = storage::sleep(state);
                std::snprintf(view.notice.data(), view.notice.size(),
                              "CRITICAL BATTERY - SAVING AND SLEEPING");
            }
            if (storage::health.sleep_failed)
                std::snprintf(view.notice.data(), view.notice.size(),
                              "SD FLUSH FAILED - CONNECT POWER");
            last_diag = view.now;
        }
        view.update_haptics();
        view.haptic_driver = board::vibration(!view.demo && state.settings.vibration &&
                                                  state.settings.onboarded && !calibrating,
                                              view.vibration_on(), view.now);
        // Aggregate USB health only: no addresses, names, tokens or radio payloads.
        static uint64_t last_health{};
        if ((!last_health && view.now >= 5000) ||
            (last_health && view.now - last_health >= 30000)) {
            uint64_t watch_seconds = 0;
            unsigned watch_minutes = 0;
            for (const auto &entry : view.tag_watch.entries)
                if (entry.fresh(view.now) && view.watch_eligible(entry) &&
                    (entry.last - entry.first) / 1000 >= watch_seconds) {
                    watch_seconds = (entry.last - entry.first) / 1000;
                    watch_minutes = entry.minutes;
                }
            std::printf(
                "HOUND health: heap=%lu min=%lu largest=%lu stacks=%lu/%lu/%lu/%lu "
                "wifi=%lu ble=%lu drops=%lu radio_errors=%lu save_errors=%lu "
                "strong=%lu "
                "likely=%lu uptime_s=%llu watch=%u watch_tags=%u watch_seconds=%llu "
                "watch_minutes=%u watch_gap=%lu watch_filter=%lu watch_clock=%lu "
                "threshold=%u snoozed=%u touch_polls=%lu touch_gap_ms=%lu touch_overflows=%lu\n",
                static_cast<unsigned long>(view.heap), static_cast<unsigned long>(view.min_heap),
                static_cast<unsigned long>(view.largest_heap),
                static_cast<unsigned long>(view.stack_free),
                static_cast<unsigned long>(view.radio_stack),
                static_cast<unsigned long>(view.ble_stack),
                static_cast<unsigned long>(view.storage_stack),
                static_cast<unsigned long>(view.wifi_count),
                static_cast<unsigned long>(view.ble_count),
                static_cast<unsigned long>(view.dropped),
                static_cast<unsigned long>(view.radio_errors),
                static_cast<unsigned long>(storage::health.save_errors.load()),
                static_cast<unsigned long>(view.counts[0]),
                static_cast<unsigned long>(view.counts[1]),
                static_cast<unsigned long long>(view.now / 1000), unsigned(view.tag_watch.armed),
                view.watch_count(), static_cast<unsigned long long>(watch_seconds), watch_minutes,
                static_cast<unsigned long>(view.tag_watch.gap_resets),
                static_cast<unsigned long>(view.tag_watch.filter_resets),
                static_cast<unsigned long>(view.tag_watch.clock_skips),
                unsigned(state.settings.threshold), unsigned(view.snoozed_until() > view.now),
                static_cast<unsigned long>(touch_polls), static_cast<unsigned long>(touch_gap_ms),
                static_cast<unsigned long>(touch_overflows));
            touch_gap_ms = 0;
            last_health = view.now;
        }
        bool alert = view.alert_until > view.now && !view.paused;
        bool pulse = (view.now / 250) % 2 == 0;
        board::led(alert && view.alert_detection.score >= 80 && pulse,
                   (alert && view.alert_detection.score < 80 && pulse) ||
                       view.meal_until > view.now,
                   !alert && view.scanning && (view.now / 1000) % 2 == 0);
        view.update_display();
        const bool wanted_on = view.display_mode != ui::DisplayMode::Off;
        if (!wanted_on && display_on) {
            board::brightness(0);
            brightness = 0;
            board::display_power(false);
        }
        if (wanted_on) {
            // Replace old display RAM before lighting a waking screen.
            for (int y = 0; y < view.height(); y += view.tile_rows()) {
                collect_touch();
                view.render(y, std::span(tile).first(view.width() * view.tile_rows()));
                board::blit(y, view.tile_rows(),
                            std::span(tile).first(view.width() * view.tile_rows()));
            }
            if (!display_on)
                board::display_power(true);
            const auto wanted_brightness = view.display_brightness();
            if (wanted_brightness != brightness) {
                board::brightness(wanted_brightness);
                brightness = wanted_brightness;
            }
        }
        display_on = wanted_on;
        collect_touch();
        vTaskDelay(pdMS_TO_TICKS(10));
        collect_touch();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
} // namespace
extern "C" void app_main() {
    if (!board::init()) {
        for (;;) {
            board::led(true, false, false);
            vTaskDelay(pdMS_TO_TICKS(300));
            board::led(false, false, false);
            vTaskDelay(pdMS_TO_TICKS(900));
        }
    }
    bootloader_random_enable();
    if (!storage::load(state)) {
        bootloader_random_disable();
        view.screen = ui::Screen::Diagnostics;
        std::snprintf(view.notice.data(), view.notice.size(), "NVS ERROR - SCAN DISABLED");
        // A failed state store must not silently reset privacy settings or resume
        // scanning.
        for (;;) {
            for (int y = 0; y < view.height(); y += view.tile_rows()) {
                view.render(y, std::span(tile).first(view.width() * view.tile_rows()));
                board::blit(y, view.tile_rows(),
                            std::span(tile).first(view.width() * view.tile_rows()));
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    view.battery_cal = state.battery;
    view.companion = state.companion;
    view.appearance = view.preview_appearance = state.appearance;
    board::inversion(view.look().inverted);
    view.companion.unlock(state.pet.xp);
    view.identity_key = state.meal_key;
    view.known_level = state.pet.level();
    board::orientation(state.settings.portrait);
    esp_fill_random(session_key.data(), session_key.size());
    char session[33];
    std::array<uint8_t, 16> session_random{};
    esp_fill_random(session_random.data(), session_random.size());
    for (size_t i = 0; i < 16; ++i)
        std::snprintf(session + i * 2, 3, "%02x", session_random[i]);
    bootloader_random_disable();
    meals.restore(state.recent);
    board::brightness(state.settings.brightness);
    if (!storage::start(session))
        std::snprintf(view.notice.data(), view.notice.size(), "STORAGE TASK FAILED / RESTART");
#ifndef CONFIG_SNIFFER_DEMO
    // Initial backup after mounting, including an unchanged list retained across
    // reboot.
    save();
#endif
    view.screen = state.settings.onboarded ? ui::Screen::Home : ui::Screen::Welcome;
    if (!state.calibration.valid) {
        calibrating = true;
        view.screen = ui::Screen::Calibration;
    }
#ifdef CONFIG_SNIFFER_DEMO
    view.demo = true;
    view.screen = ui::Screen::Home;
    real_pet = state.pet;
#endif
    if (state.settings.onboarded && !calibrating)
        begin_radio();
    view.now = esp_timer_get_time() / 1000;
    view.wake_display();
    xTaskCreatePinnedToCore(app_task, "pet_ui_detect", 8192, nullptr, 4, nullptr, 1);
}
