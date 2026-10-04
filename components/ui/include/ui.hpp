// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sniffer/appearance.hpp"
#include "sniffer/companion.hpp"
#include "sniffer/display.hpp"
#include "sniffer/follow.hpp"
#include "sniffer/gesture.hpp"
#include "sniffer/haptics.hpp"
#include "sniffer/tag_watch.hpp"
namespace sniffer::ui {
enum class Screen {
    Welcome,
    Calibration,
    Choose,
    Name,
    Privacy,
    Home,
    Log,
    Detectors,
    Settings,
    Diagnostics,
    Details,
    ResearchWarning,
    ResetWarning,
    Alerts,
    Clock,
    Battery,
    ClearWarning,
    SelfTest,
    ScentBook,
    ScentCard,
    Wardrobe,
    AlertActions,
    Ignored,
    Follow,
    Appearance,
    Display,
    TagWatch,
    WatchProgress,
    IdleDisplay,
    IgnoreBackup,
    Coverage,
    Feedback,
    Play,
    Fetch,
    Tricks,
    Yard
};
enum Request : uint32_t {
    Save = 1,
    Start = 2,
    Export = 4,
    Eject = 8,
    Demo = 16,
    Calibrate = 32,
    DiagnosticCopy = 64,
    Reset = 128,
    Rotate = 256,
    Pause = 512,
    ClearLogs = 1024,
    Sleep = 2048,
    Invert = 4096,
    BackupIgnores = 8192,
    TestSound = 16384
};
enum class DisplayMode : uint8_t { Active, Dim, Saver, Off };
enum class SnackPhase { None, Turn, Approach, Chew, Happy };
enum class ExportStatus : uint8_t {
    Idle,
    Checking,
    Exporting,
    Complete,
    NoCard,
    ReadOnly,
    Failed,
    QueueFull,
    Demo
};
enum class EjectStatus : uint8_t { Idle, Ejecting, Safe, Failed, QueueFull, NoCard, Demo };
struct SnackPose {
    SnackPhase phase{SnackPhase::None};
    int frame{}, approach{}, bites{};
};
class View {
  public:
    View(Settings &s, Pet &p) : settings(s), pet(p) {}
    Settings &settings;
    Pet &pet;
    Screen screen{Screen::Welcome};
    Companion companion{}, preview_companion{};
    std::array<uint8_t, 32> identity_key{};
    uint64_t snooze_until{}, preview_snooze_until{}, unlock_until{}, sound_test_after{};
    uint32_t preview_xp{};
    uint8_t unlocked_outfit{};
    int book_page{}, scent_index{}, scent_page{}, wardrobe_index{}, ignored_page{}, coverage_page{};
    IgnoreBackupStatus ignore_backup{IgnoreBackupStatus::Waiting};
    uint32_t ignore_backup_count{}, manual_backup_count{}, sd_checked_rows{}, sd_checked_files{};
    bool backup_pending{}, sd_checking{};
    void backup_queued(bool accepted);
    void backup_progress(uint32_t completed);
    unsigned ignored_pages() const {
        return std::max(1U, (collection().ignored_count() + 3) / 4);
    }
    size_t ignored_slot(unsigned ordinal) const {
        const auto &list = collection().ignored;
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].hash() && ordinal-- == 0)
                return i;
        return list.size();
    }
    const char *ignore_backup_message() const;
    // Reuse the action snapshot to retain the last drawn Home card until touch.
    Detection action_detection{};
    uint64_t displayed_identity{};
    bool frame_presented{}, home_alert_shown{}, displayed_ignored{};
    Companion &collection() {
        return demo ? preview_companion : companion;
    }
    const Companion &collection() const {
        return demo ? preview_companion : companion;
    }
    uint64_t snoozed_until() const {
        return demo ? preview_snooze_until : snooze_until;
    }
    uint64_t identity(const Detection &) const;
    bool is_ignored(const Detection &) const;
    bool alert_allowed(const Detection &) const;
    void reset_progress();
    void open_actions(const Detection &d);
    sniffer::Appearance appearance{}, preview_appearance{};
    sniffer::Appearance &look() {
        return demo ? preview_appearance : appearance;
    }
    const sniffer::Appearance &look() const {
        return demo ? preview_appearance : appearance;
    }
    // Display idling is independent of radio pause, pet care and Travel Watch.
    DisplayMode display_mode{DisplayMode::Active};
    uint64_t last_activity{}, saver_since{}, alert_wake_until{};
    bool saver_preview{};
    void update_display();
    bool wake_display(bool alert = false);
    void wake_for_alert();
    void preview_saver();
    unsigned display_brightness() const;
    display::Point saver_position() const;
    PlaySession play{};
    Screen play_return_screen{Screen::Home};
    uint8_t play_return_dog{};
    bool play_return_demo{};
    TouchTrace touch_trace{};
    Screen touch_screen{Screen::Home};
    uint8_t touch_dog{};
    bool touch_demo{}, touch_portrait{}, yard_tricks{}, yard_belly{};
    uint64_t affection_until{}, affection_after{}, gesture_hint_until{};
    const char *gesture_hint{};
    void touch_down(int x, int y);
    void touch_move(int x, int y);
    void touch_up(int x, int y);
    void touch_cancel() {
        touch_trace.active = false;
    }
    bool touch_context() const;
    void show_gesture_hint(const char *hint);
    void pet_yard();
    PlayProgress &play_progress() {
        return collection().play[std::min<unsigned>(settings.character, dog_count - 1)];
    }
    const PlayProgress &play_progress() const {
        return collection().play[std::min<unsigned>(settings.character, dog_count - 1)];
    }
    bool play_screen() const {
        return screen == Screen::Play || screen == Screen::Fetch || screen == Screen::Tricks ||
               screen == Screen::Yard;
    }
    bool start_play(PlayActivity activity, unsigned trick = 0, int target = 160);
    void cancel_play();
    void interrupt_play();
    void restore_play();
    void tick_play();
    uint32_t pets{};
    uint8_t preview_fullness{70}, preview_mood{70};
    uint64_t preview_decay_ms{}, celebration_until{};
    uint8_t fullness() const {
        return demo ? preview_fullness : pet.fullness;
    }
    uint8_t mood() const {
        return demo ? preview_mood : pet.mood;
    }
    bool needs_care() const {
        return fullness() <= Pet::low_needs || mood() <= Pet::low_needs;
    }
    void tick_pet() {
        if (demo)
            Pet::decay_needs(now, preview_decay_ms, preview_fullness, preview_mood);
        else
            pet.tick(now);
    }
    bool celebrating() const {
        return !paused && now < celebration_until &&
               (now >= meal_until || snack_pose().phase == SnackPhase::Happy);
    }
    int celebration_jump() const {
        if (!celebrating() || settings.reduced_animation)
            return 0;
        // Three gentle hops, bounded to the dog stage in both orientations.
        const auto start = celebration_until - 3800;
        const auto phase = (now - start) % 900;
        return phase < 600 ? int((phase < 300 ? phase : 600 - phase) * 14 / 300) : 0;
    }
    bool speaking() const {
        return look().speech && (happy_until > now ||
                                 (look().speech == 2 ? now % 12000 < 8000 : now % 24000 < 5000));
    }
    FollowScent follow{};
    sniffer::TagWatch tag_watch{};
    uint64_t watch_review{};
    unsigned watch_page{};
    bool watch_eligible(const sniffer::TagWatch::Entry &e) const {
        return (settings.enabled_categories & (1U << unsigned(e.category))) &&
               (settings.alert_categories & (1U << unsigned(e.category))) &&
               e.score >= std::max<uint8_t>(50, settings.threshold) &&
               !collection().is_ignored(e.hash);
    }
    void update_tag_watch() {
        if (tag_watch.demo != demo) {
            tag_watch.clear();
            watch_review = 0;
        }
        for (auto &e : tag_watch.entries)
            if (e.hash && (!e.fresh(now) || !watch_eligible(e) || !listening()))
                tag_watch.drop(e, !e.fresh(now));
        if (screen == Screen::TagWatch && !watch_review)
            if (const auto *warning = watch_warning())
                watch_review = warning->hash;
    }
    unsigned watch_count() const {
        unsigned count = 0;
        for (const auto &e : tag_watch.entries)
            count += e.fresh(now) && watch_eligible(e);
        return count;
    }
    const char *watch_hint() const {
        if (!tag_watch.armed)
            return "WATCH OFF / START IN CONTROLS";
        if (!listening())
            return "SNIFFING PAUSED / NO TIMING";
        if (snoozed_until() > now)
            return "ALERTS SNOOZED / RESUME IN CONTROLS";
        if (watch_count())
            return "SEEN = LAST SIGHTING / 2 MIN GAP RESTARTS";
        if (settings.threshold == 80)
            return "HIGH FILTER EXCLUDES SAMSUNG / FIND MY";
        for (size_t i = 0; i < recent_count; ++i) {
            const auto &d = recent[i];
            if (d.demo != demo || !TagWatch::tag(d.category) || now < d.last_ms ||
                now - d.last_ms > 90000)
                continue;
            if (!(settings.enabled_categories & (1U << unsigned(d.category))))
                return "RECENT TAG DETECTOR IS DISABLED";
            if (!(settings.alert_categories & (1U << unsigned(d.category))))
                return "RECENT TAG ALERT TYPE IS OFF";
            if (d.score < 50)
                return "RECENT TAG EVIDENCE BELOW MEDIUM";
        }
        if (collection().ignored_count())
            return "NO TIMERS / CHECK IGNORED SCENTS";
        return "WAITING FOR TAGS / NO MOVEMENT PROOF";
    }
    const sniffer::TagWatch::Entry *watch_warning() const {
        if (!tag_watch.armed || tag_watch.demo != demo || !listening() || snoozed_until() > now)
            return nullptr;
        for (const auto &e : tag_watch.entries)
            if (e.ready(now) && !e.acknowledged && watch_eligible(e))
                return &e;
        return nullptr;
    }
    bool watch_red() const {
        return settings.onboarded && screen != Screen::Calibration && screen != Screen::SelfTest &&
               watch_warning() &&
               (!tag_watch.flash || settings.reduced_animation || now % 2000 < 1000);
    }
    void open_tag_watch() {
        const auto *warning = watch_warning();
        watch_review = warning ? warning->hash : 0;
        watch_page = 0;
        screen = warning || !tag_watch.armed ? Screen::TagWatch : Screen::WatchProgress;
    }
    bool listening() const {
        return !paused && (demo || scanning);
    }
    ScentSignal signal() const {
        return follow.state(
            now, listening() && (settings.enabled_categories & (1U << unsigned(follow.category))));
    }
    void follow_scent(const Detection &d) {
        play_return_screen = Screen::Home;
        follow.select(d, now);
        alert_until = 0;
        screen = Screen::Follow;
    }
    void observe(const Observation &o, bool synthetic = false) {
        if (!paused && synthetic == demo && o.ms <= now &&
            (settings.enabled_categories & (1U << unsigned(follow.category))))
            follow.observe(o, synthetic);
    }
    uint32_t requests{};
    Haptics haptics{};
    HapticDriverState haptic_driver{HapticDriverState::Off};
    const char *vibration_status() const {
        if (demo)
            return "PREVIEW / NO HARDWARE OUTPUT";
        switch (haptic_driver) {
        case HapticDriverState::Off:
            return "DRV2605L: OFF";
        case HapticDriverState::Calibrating:
            return "DRV2605L: CALIBRATING";
        case HapticDriverState::Ready:
            return "DRV2605L: READY";
        case HapticDriverState::Missing:
            return "DRV2605L NOT FOUND / OFF THEN ON";
        default:
            return "VIBE ERROR / CHECK WIRING / RETRY";
        }
    }
    void update_haptics() {
        const bool testing = haptics.pattern == Haptics::Pattern::Test && haptics.active(now);
        if (!settings.vibration || !settings.onboarded || screen == Screen::Calibration ||
            (!demo && haptic_driver != HapticDriverState::Ready) ||
            (!testing && (!listening() || snoozed_until() > now))) {
            haptics.cancel();
            return;
        }
        if (!testing) {
            if (watch_warning())
                haptics.start(now, Haptics::Pattern::Watch);
            else if (haptics.pattern == Haptics::Pattern::Watch)
                haptics.cancel();
            if (settings.vibration == 2 && haptics.pattern != Haptics::Pattern::Watch)
                haptics.cancel();
        }
    }
    bool vibration_on() const {
        return settings.vibration && haptics.on(now);
    }
    uint64_t now{}, alert_until{}, meal_until{}, happy_until{};
    Category meal_category{Category::FLIPPER};
    Detection alert_detection{}, detail_detection{};
    DroneTrack detail_drone{};
    bool detail_valid{};
    int detail_page{};
    bool demo{}, sd{}, sd_error{}, ble{}, scanning{}, paused{}, sd_read_only{};
    uint32_t wifi_accepted{}, ble_accepted{}, wifi_malformed{}, ble_malformed{}, radio_stack{},
        storage_stack{}, ble_stack{}, oversized{}, radio_errors{};
    uint64_t sd_free{}, sd_total{}, clock_seconds{}, clock_set_ms{}, level_until{};
    BatteryCalibration battery_cal{};
    int battery_millivolts{-1}, battery_level{-1}, battery_point{}, diagnostic_page{}, log_page{};
    std::array<char, 13> clock_input{};
    unsigned known_level{1}, self_test_taps{};
    DroneCache drones{};
    uint32_t heap{}, min_heap{}, wifi_count{}, ble_count{}, malformed{}, dropped{}, queue_high{},
        writes{}, boot_reason{}, stack_free{}, export_count{};
    int battery_adc{-1}, touch_x{}, touch_y{}, calibration_step{}, channel{}, detector_page{},
        settings_page{}, alert_page{};
    unsigned selected{};
    std::array<Detection, 32> recent{};
    size_t recent_count{};
    std::array<uint32_t, 3> counts{};
    std::array<char, 64> notice{};
    ExportStatus export_status{ExportStatus::Idle};
    uint32_t exported_rows{}, save_count{}, save_errors{};
    EjectStatus eject_status{EjectStatus::Idle};
    void request_eject();
    void eject_queued(bool accepted);
    void eject_progress(bool stopped, bool failed);
    const char *eject_message() const;
    void request_export();
    void export_queued(bool accepted);
    void export_progress(uint32_t completed, uint32_t rows);
    void export_message(std::span<char> output) const;
    uint32_t largest_heap{};
    bool low_heap{}, save_pending{};
    void memory_status(uint32_t free, uint32_t minimum, uint32_t largest) {
        heap = free;
        min_heap = minimum;
        largest_heap = largest;
        low_heap = free < 80000;
    }
    const char *home_notice() const {
        return notice[0]      ? notice.data()
               : save_pending ? "SAVE WAITING / RETRYING"
               : low_heap     ? "LOW HEAP - SEE DIAGNOSTICS"
                              : "";
    }
    int width() const {
        return display::width(settings.portrait);
    }
    int height() const {
        return display::height(settings.portrait);
    }
    int tile_rows() const {
        return settings.portrait ? 16 : 8;
    }
    static constexpr int max_tile_pixels = 320 * 16;
    static constexpr uint64_t meal_duration = 7000;
    SnackPose snack_pose() const;
    uint64_t utc_now() const {
        return clock_seconds && now >= clock_set_ms ? clock_seconds + (now - clock_set_ms) / 1000
                                                    : 0;
    }
    void rotate();
    void event(const Detection &);
    void tap(int x, int y);
    void next();
    void render(int tile_y, std::span<uint16_t> pixels);
};
} // namespace sniffer::ui
