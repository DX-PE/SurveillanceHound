// SPDX-License-Identifier: Apache-2.0
#include "ui.hpp"
#include "assets_generated.h"
#include "scent_guide.hpp"
#include "signatures_generated.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
namespace sniffer::ui {
namespace {
constexpr uint16_t bg = 0x0863, panel = 0x18C6, ink = 0xF7BF, muted = 0xA4F7, mint = 0x3F1C,
                   amber = 0xFE6B, pink = 0xFBB6, grid = 0x312B;
// Original compact 5x7 display alphabet, stored as row masks.
constexpr uint8_t font[][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
    {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
    {0, 0, 0, 31, 0, 0, 0},       {0, 4, 4, 0, 4, 4, 0},        {0, 0, 0, 0, 0, 4, 4},
    {0, 1, 2, 4, 8, 16, 0},       {14, 17, 1, 2, 4, 0, 4},      {4, 4, 4, 4, 4, 0, 4},
    {0, 0, 0, 0, 0, 0, 0}};
int glyph(char c) {
    c = char(std::toupper(static_cast<unsigned char>(c)));
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= '0' && c <= '9')
        return c - '0' + 26;
    if (c == '-')
        return 36;
    if (c == ':')
        return 37;
    if (c == '.')
        return 38;
    if (c == '/')
        return 39;
    if (c == '?')
        return 40;
    if (c == '!')
        return 41;
    return 42;
}
class Canvas {
  public:
    int tile, width, height, rows;
    std::span<uint16_t> pixels;
    uint8_t theme{};
    bool red_warning{};
    int pose_x{}, pose_y{}, pose_size{}, pose_turn{};
    bool pose_mirror{};
    uint16_t color(uint16_t value) const {
        if (red_warning) {
            if (value == bg)
                return 0x7800;
            if (value == panel)
                return 0x4000;
            if (value == grid)
                return 0xB000;
            // Keep white text on dark red even when the normal theme is Daylight.
            return value;
        }
        if (!theme)
            return value;
        constexpr uint16_t source[] = {bg, panel, ink, muted, mint, amber, pink, grid};
        constexpr uint16_t palettes[][8] = {
            {bg, panel, ink, muted, mint, amber, pink, grid},
            {0x18A4, 0x2907, 0xFF9B, 0xC594, 0xFDCA, 0xFF14, 0xFCB6, 0x51AB},
            {0xEF7C, 0xFFFF, 0x1926, 0x4ACD, 0x03AD, 0x9B40, 0xA1AA, 0xC638}};
        for (size_t i = 0; i < std::size(source); ++i)
            if (source[i] == value)
                return palettes[std::min<unsigned>(theme, 2)][i];
        return value;
    }
    void rect(int x, int y, int w, int h, uint16_t c) {
        if (pose_size) {
            int dx = x - pose_x, dy = y - pose_y;
            if (pose_mirror)
                dx = pose_size - dx - w;
            for (int i = 0; i < pose_turn; ++i) {
                const int nx = pose_size - dy - h;
                dy = dx;
                dx = nx;
                std::swap(w, h);
            }
            x = pose_x + dx;
            y = pose_y + dy;
        }
        c = color(c);
        int bottom = std::min({y + h, tile + rows, height}), right = std::min(width, x + w);
        for (int yy = std::max(y, tile); yy < bottom; ++yy)
            for (int xx = std::max(0, x); xx < right; ++xx)
                pixels[(yy - tile) * width + xx] = c;
    }
    void text(int x, int y, std::string_view text, uint16_t color = ink, int scale = 2) {
        for (char ch : text) {
            const auto &rows = font[glyph(ch)];
            for (int yy = 0; yy < 7; ++yy)
                for (int xx = 0; xx < 5; ++xx)
                    if (rows[yy] & (1 << (4 - xx)))
                        rect(x + xx * scale, y + yy * scale, scale, scale, color);
            x += 6 * scale;
        }
    }
    void wrap(int x, int y, std::string_view text, int width = 24, uint16_t color = muted,
              int scale = 2, int max_lines = 1000) {
        while (!text.empty() && max_lines-- > 0) {
            size_t n = std::min<size_t>(width, text.size());
            if (n < text.size()) {
                auto space = text.substr(0, n).find_last_of(' ');
                if (space != text.npos && space)
                    n = space;
            }
            this->text(x, y, text.substr(0, n), color, scale);
            text.remove_prefix(n);
            while (text.starts_with(' '))
                text.remove_prefix(1);
            y += 11 * scale;
        }
    }
    void box(int x, int y, int w, int h, uint16_t edge = grid) {
        rect(x, y, w, h, edge);
        rect(x + 1, y + 1, w - 2, h - 2, panel);
    }
    void button(int x, int y, int w, std::string_view label, bool active = false, int h = 40) {
        box(x, y, w, h, active ? mint : grid);
        int scale = int(label.size()) * 12 + 20 <= w ? 2 : 1;
        text(x + (w - int(label.size()) * 6 * scale) / 2, y + (h - 7 * scale) / 2, label,
             active ? mint : ink, scale);
    }
    void line(int x0, int y0, int x1, int y1, uint16_t color) {
        int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1, error = dx + dy;
        for (;;) {
            rect(x0, y0, 1, 1, color);
            if (x0 == x1 && y0 == y1)
                break;
            int e = 2 * error;
            if (e >= dy) {
                error += dy;
                x0 += sx;
            }
            if (e <= dx) {
                error += dx;
                y0 += sy;
            }
        }
    }
    void sprite(int x, int y, int character, int frame, int scale = 2, int outfit = 0) {
        const auto &f = assets::frames[std::clamp(character, 0, 5)][frame % assets::frame_count];
        size_t at = 0;
        for (size_t i = f.offset; i < f.offset + f.length; i += 2) {
            uint8_t run = assets::pixels[i], index = assets::pixels[i + 1];
            for (unsigned j = 0; j < run; ++j, ++at)
                if (index && (index != 7 || theme != 2 || red_warning)) {
                    auto color = assets::palettes[std::clamp(character, 0, 5)][index];
                    int px = at % 64, py = at / 64;
                    bool side = frame >= assets::side_walk;
                    if (index == 6 && outfit)
                        color = outfit == 1   ? ((px / 2 + py / 2) % 2 ? pink : mint)
                                : outfit == 2 ? amber
                                              : pink;
                    if (outfit == 2 && index == 6 && py >= (side ? 43 : 45))
                        color = assets::palettes[std::clamp(character, 0, 5)][side ? 1 : 2];
                    if (outfit == 3 && (index == 1 || index == 2) &&
                        (side ? px >= 9 && px <= 37 && py >= 34 && py <= 44
                              : px >= 17 && px <= 46 && py >= 43 && py <= 51))
                        color = amber;
                    rect(x + px * scale, y + py * scale, scale, scale, color);
                }
        }
    }
    void dog(int x, int y, int character, int frame, int outfit, int scale = 2) {
        sprite(x, y, character, frame, scale, outfit);
        const bool side = frame >= assets::side_walk && frame < assets::sit;
        int bob = (frame < 17 || frame >= 22) && frame % 2 ? 1 : 0;
        if (frame >= assets::sit)
            bob = (frame - assets::sit) % 2;
        if (frame >= assets::side_pee && frame < assets::sit)
            bob = 0;
        int face = side ? (frame >= assets::side_pee   ? 28
                           : frame >= assets::side_eat ? 31
                                                       : 28 - (frame - assets::side_walk) % 2)
                        : 27 - bob + (frame >= 8 && frame <= 10 ? 3 : 0);
        if (frame == 20 || frame == 21)
            face += 2 + frame - 20;
        auto part = [&](int dx, int dy, int w, int h, uint16_t color) {
            rect(x + dx * scale, y + dy * scale, w * scale, h * scale, color);
        };
        if (outfit == 2) {
            part(side ? 37 : 21, side ? 40 - bob : 42 - bob, side ? 8 : 23, 3, amber);
            part(side ? 40 : 30, side ? 43 - bob : 45 - bob, 5, 5, amber);
            part(side ? 41 : 31, side ? 44 - bob : 46 - bob, 2, 2, bg);
        } else if (outfit == 4) {
            int hx = side ? 32 : 17, hy = face - 18;
            part(hx + 3, hy - 3, 24, 7, 0xAB44);
            part(hx, hy + 4, 31, 3, amber);
            part(hx + 12, hy - 2, 2, 6, bg);
        } else if (outfit == 5) {
            if (side) {
                part(43, face - 6, 11, 8, bg);
                part(45, face - 5, 7, 2, mint);
                part(37, face - 5, 7, 2, bg);
            } else {
                part(15, face - 5, 13, 9, bg);
                part(34, face - 5, 13, 9, bg);
                part(28, face - 3, 6, 2, bg);
                part(17, face - 4, 8, 2, mint);
                part(36, face - 4, 8, 2, mint);
            }
        }
    }
    void posed_dog(int x, int y, int character, int frame, int outfit, bool mirror = false,
                   int turn = 0) {
        Canvas posed = *this;
        posed.pose_x = x;
        posed.pose_y = y;
        posed.pose_size = 128;
        posed.pose_mirror = mirror;
        posed.pose_turn = turn;
        posed.dog(x, y, character, frame, outfit);
    }
    void ball(int x, int y) {
        rect(x + 2, y, 8, 12, mint);
        rect(x, y + 2, 12, 8, mint);
        line(x + 3, y + 1, x + 8, y + 10, ink);
    }
    void camera_tree(int x, int ground) {
        rect(x - 5, ground - 114, 10, 114, muted);
        rect(x - 2, ground - 112, 3, 110, ink);
        rect(x - 19, ground - 4, 38, 4, muted);
        // Seven cameras on branching brackets form the tree's crown.
        for (int i = 0; i < 7; ++i) {
            const int side = i % 2 ? 1 : -1;
            const int cy = ground - 110 + (i / 2) * 23;
            const int cx = x + side * (i == 6 ? 15 : 24);
            line(x, cy + 12, cx, cy + 5, muted);
            rect(cx - 12, cy - 3, 24, 12, ink);
            rect(cx - 10, cy - 1, 18, 8, muted);
            rect(cx + (side > 0 ? 8 : -12), cy, 5, 6, mint);
            rect(cx - 7, cy + 1, 3, 2, pink);
            rect(cx - 14, cy - 5, 28, 3, ink);
        }
    }
    void food(int x, int y, Category category, int bites = 0) {
        if (bites >= 4)
            return;
        // Cut away the mouth-facing side with each bite; no background paint-over.
        auto part = [&](int dx, int dy, int w, int h, uint16_t color) {
            int left = std::max(dx, bites * 10);
            if (left < dx + w)
                rect(x + left - bites * 8, y + dy, dx + w - left, h, color);
        };
        if (category == Category::FLIPPER) {
            // A dolphin-shaped teal biscuit: tail flukes, dorsal fin and long snout.
            part(0, 12, 8, 6, mint);
            part(2, 8, 4, 14, mint);
            part(8, 9, 22, 14, mint);
            part(13, 6, 16, 4, mint);
            part(15, 0, 5, 10, mint);
            part(20, 4, 3, 6, mint);
            part(28, 10, 8, 8, mint);
            part(33, 14, 7, 4, mint);
            part(15, 19, 5, 9, mint);
            part(19, 19, 4, 5, mint);
            part(27, 11, 3, 3, bg);
            part(10, 18, 20, 3, ink);
        } else if (category == Category::PINEAPPLE) {
            part(5, 11, 29, 20, amber);
            part(9, 8, 21, 28, amber);
            part(11, 13, 17, 2, ink);
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 3; ++col)
                    part(11 + col * 7 + (row % 2) * 2, 18 + row * 6, 3, 3, 0xAB44);
            part(16, 0, 5, 12, mint);
            part(7, 3, 8, 5, mint);
            part(23, 3, 9, 5, mint);
            part(11, 7, 17, 5, mint);
        } else if (category == Category::FLOCK || category == Category::ALPR) {
            part(0, 8, 40, 24, category == Category::FLOCK ? ink : amber);
            part(4, 12, 32, 16, bg);
            part(7, 15, 4, 9, mint);
            part(14, 15, 10, 3, mint);
            part(14, 21, 10, 3, mint);
            part(28, 15, 4, 9, mint);
        } else if (category == Category::AXON || category == Category::CAMERA) {
            part(4, 8, 32, 24, category == Category::AXON ? pink : mint);
            part(8, 4, 12, 5, ink);
            part(16, 12, 14, 14, bg);
            part(19, 15, 8, 8, ink);
            part(7, 12, 4, 4, amber);
        } else if (category == Category::GLASSES) {
            part(0, 12, 17, 15, mint);
            part(23, 12, 17, 15, mint);
            part(15, 16, 10, 4, mint);
            part(4, 16, 9, 7, bg);
            part(27, 16, 9, 7, bg);
            part(0, 8, 4, 8, mint);
            part(36, 8, 4, 8, mint);
        } else if (category == Category::SKIMMER) {
            part(0, 5, 40, 28, amber);
            part(0, 11, 40, 5, bg);
            part(6, 22, 8, 6, ink);
            part(22, 24, 12, 3, pink);
        } else if (category == Category::RAVEN || category == Category::WEARABLE) {
            part(12, 1, 16, 23, pink);
            part(16, 4, 8, 15, bg);
            part(6, 16, 4, 12, ink);
            part(30, 16, 4, 12, ink);
            part(10, 26, 20, 4, ink);
            part(18, 29, 4, 7, ink);
        } else if (category == Category::AIRTAG) {
            part(8, 2, 24, 32, ink);
            part(3, 8, 34, 20, ink);
            part(12, 10, 16, 16, muted);
            part(16, 14, 8, 8, bg);
        } else if (category == Category::TILE || category == Category::DULT_TAG) {
            part(3, 3, 34, 32, mint);
            part(7, 7, 6, 6, bg);
            part(19, 12, 4, 16, bg);
            part(14, 12, 14, 4, bg);
        } else if (category == Category::SAMSUNG_TAG) {
            for (int i = 0; i < 18; ++i)
                part(19 - i, 17 - std::abs(i - 9), 2 * i + 2, 2 * (9 - std::abs(i - 9)) + 8, pink);
            part(17, 5, 6, 6, bg);
            part(14, 18, 12, 5, ink);
        } else if (category == Category::GOOGLE_TAG) {
            part(7, 0, 26, 20, mint);
            part(3, 6, 34, 12, mint);
            part(12, 18, 16, 7, mint);
            part(17, 25, 6, 9, mint);
            part(15, 6, 10, 10, bg);
        } else if (category == Category::DRONE) {
            part(12, 13, 16, 12, amber);
            part(3, 8, 7, 20, muted);
            part(30, 8, 7, 20, muted);
            part(0, 5, 15, 4, mint);
            part(25, 5, 15, 4, mint);
            part(0, 28, 15, 4, mint);
            part(25, 28, 15, 4, mint);
            part(8, 17, 24, 4, ink);
        } else if (category == Category::RING) {
            part(10, 0, 20, 36, ink);
            part(14, 4, 12, 12, bg);
            part(17, 7, 6, 6, mint);
            part(15, 23, 10, 9, mint);
        } else if (category == Category::IBEACON) {
            part(9, 12, 23, 23, pink);
            part(14, 7, 13, 5, mint);
            part(19, 1, 4, 9, mint);
            part(14, 18, 4, 4, ink);
            part(26, 23, 3, 3, ink);
        } else if (category == Category::PWNAGOTCHI) {
            part(7, 3, 26, 29, ink);
            part(3, 10, 34, 20, ink);
            part(3, 29, 7, 7, ink);
            part(16, 29, 8, 7, ink);
            part(30, 29, 7, 7, ink);
            part(11, 12, 6, 8, bg);
            part(25, 12, 6, 8, bg);
        } else if (category == Category::DEAUTH) {
            part(18, 0, 14, 8, amber);
            part(12, 8, 14, 8, amber);
            part(6, 16, 28, 6, amber);
            part(20, 22, 10, 7, amber);
            part(14, 29, 10, 7, amber);
        } else if (category == Category::EVIL_TWIN) {
            part(0, 5, 24, 25, mint);
            part(16, 10, 24, 25, pink);
            part(4, 11, 5, 5, bg);
            part(13, 11, 5, 5, bg);
            part(21, 17, 5, 5, bg);
            part(31, 17, 5, 5, bg);
        } else {
            part(4, 8, 31, 24, amber);
            part(8, 4, 23, 32, amber);
            part(10, 12, 5, 4, 0xAB44);
            part(24, 17, 4, 4, 0xAB44);
            part(15, 25, 5, 4, 0xAB44);
        }
    }
};
struct Rect {
    int x, y, w, h;
    bool has(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};
struct Layout {
    bool portrait;
    int w, h;
    explicit Layout(bool p) : portrait(p), w(display::width(p)), h(display::height(p)) {}
    Rect yard() const {
        return {12, 66, w - 24, h - 130};
    }
    Rect yard_dog() const {
        return {w / 2 - 64, h - 208, 128, 128};
    }
    Rect yard_mode(int i) const {
        return {12 + i * (w - 24) / 3, h - 42, (w - 24) / 3 - 4, 30};
    }
    Rect yard_back() const {
        return {w - 76, 32, 64, 25};
    }
    Rect yard_option() const {
        return {w - 162, 32, 80, 25};
    }
    Rect book(int i) const {
        int cols = portrait ? 2 : 3, cw = (w - 24) / cols;
        return {12 + (i % cols) * cw, (portrait ? 78 : 68) + (i / cols) * (portrait ? 100 : 80),
                cw - 6, portrait ? 94 : 74};
    }
    Rect book_coverage() const {
        return {12, h - 40, w - 24, 28};
    }
    Rect home_book() const {
        return portrait ? Rect{238, 32, 70, 25} : Rect{390, 32, 78, 25};
    }
    Rect home_watch() const {
        return portrait ? Rect{168, 32, 64, 25} : Rect{302, 32, 80, 25};
    }
    Rect home_follow() const {
        return portrait ? Rect{180, 264, 116, 22} : Rect{238, 32, 56, 25};
    }
    Rect quiet() const {
        return portrait ? Rect{180, 362, 118, 28} : Rect{312, 186, 146, 30};
    }
    Rect sniff() const {
        return portrait ? Rect{16, 398, 288, 32} : Rect{306, 226, 162, 30};
    }
    Rect row(int i) const {
        return {12, (portrait ? 80 : 66) + i * (portrait ? 55 : 34), w - 24, portrait ? 48 : 30};
    }
    Rect more() const {
        return {12, h - 82, w - 24, 32};
    }
    Rect choice(int i) const {
        int cols = portrait ? 2 : 3, cw = (w - 24) / cols;
        return {12 + (i % cols) * cw, (portrait ? 88 : 70) + (i / cols) * (portrait ? 106 : 98),
                cw - 8, portrait ? 98 : 90};
    }
    Rect key(int i) const {
        int cols = portrait ? 6 : 10, step = portrait ? 48 : 44;
        return {(portrait ? 16 : 20) + (i % cols) * step,
                (portrait ? 128 : 110) + (i / cols) * (portrait ? 48 : 42), step - 4,
                portrait ? 44 : 38};
    }
    Rect confirm(bool right) const {
        return {right ? w / 2 + 4 : 12, h - 82, w / 2 - 16, 32};
    }
    Rect log(int i) const {
        return detector(i);
    }
    Rect detector(int i) const {
        return {12, (portrait ? 80 : 64) + i * (portrait ? 68 : 43), w - 24, portrait ? 60 : 39};
    }
};
void button(Canvas &c, Rect r, std::string_view label, bool active = false) {
    c.button(r.x, r.y, r.w, label, active, r.h);
}
const char *titles[] = {"HELLO, HOUND",       "CALIBRATE TOUCH",
                        "PICK YOUR PARTNER",  "NAME YOUR HOUND",
                        "YOUR PRIVACY",       "SURVEILLANCE HOUND",
                        "FIELD NOTES",        "DETECTORS",
                        "SETTINGS",           "DIAGNOSTICS",
                        "EVIDENCE DETAILS",   "RESEARCH LOGGING",
                        "RESET PROGRESS",     "ALERT TYPES",
                        "SET UTC TIME",       "BATTERY SETUP",
                        "CLEAR LOGS",         "SELF TEST",
                        "SCENT BOOK",         "SCENT CARD",
                        "WARDROBE",           "QUIET ALERTS",
                        "IGNORED SCENTS",     "FOLLOW SCENT",
                        "ATMOSPHERE",         "DISPLAY OPTIONS",
                        "TAG WATCH",          "WATCH PROGRESS",
                        "SCREEN SAVER",       "IGNORE BACKUP",
                        "DETECTION COVERAGE", "SOUND AND VIBRATION",
                        "PLAY TOGETHER",      "FETCH",
                        "TRICK SCHOOL",       "PLAY YARD"};
static_assert(std::size(titles) == size_t(Screen::Yard) + 1);
} // namespace
const char *View::ignore_backup_message() const {
    if (demo)
        return "DEMO / NO SD WRITES";
    switch (ignore_backup) {
    case IgnoreBackupStatus::Checking:
        return "CHECKING SD / BACKUP WILL FOLLOW";
    case IgnoreBackupStatus::Unavailable:
        return "STORAGE TASK FAILED / RESTART";
    case IgnoreBackupStatus::Saved:
        return "SD BACKUP SAVED";
    case IgnoreBackupStatus::NoCard:
        return "NO SD CARD / INTERNAL SAVE KEPT";
    case IgnoreBackupStatus::Ejected:
        return "SD EJECTED / INTERNAL SAVE KEPT";
    case IgnoreBackupStatus::ReadOnly:
        return "SD READ ONLY / INTERNAL SAVE KEPT";
    case IgnoreBackupStatus::Failed:
        return "SD BACKUP FAILED / INTERNAL SAVE KEPT";
    case IgnoreBackupStatus::InternalError:
        return "INTERNAL SAVE FAILED / RETRY NEEDED";
    default:
        return "WAITING FOR BACKUP";
    }
}
void View::backup_queued(bool accepted) {
    std::snprintf(notice.data(), notice.size(),
                  accepted ? "BACKUP QUEUED" : "BACKUP PENDING / AUTO RETRY");
}
void View::backup_progress(uint32_t completed) {
    if (backup_pending && completed != manual_backup_count) {
        backup_pending = false;
        std::snprintf(notice.data(), notice.size(), "%s", ignore_backup_message());
    }
    manual_backup_count = completed;
}
bool View::wake_display(bool alert) {
    const bool was_idle = display_mode != DisplayMode::Active;
    if (alert && was_idle) {
        interrupt_play();
        screen = Screen::Home;
    }
    last_activity = now;
    alert_wake_until = 0;
    saver_preview = false;
    display_mode = DisplayMode::Active;
    return was_idle;
}
void View::wake_for_alert() {
    // A bounded five-second glance, at most once every thirty seconds. Ordinary
    // sightings cannot renew it or move the user's idle deadline in a busy room.
    if (alert_wake_until && (now < alert_wake_until || now - alert_wake_until < 25000))
        return;
    alert_wake_until = now + 5000;
    if (display_mode != DisplayMode::Active)
        screen = Screen::Home;
    saver_preview = false;
    display_mode = DisplayMode::Active;
}
void View::preview_saver() {
    wake_display();
    saver_since = now;
    saver_preview = true;
    display_mode = DisplayMode::Saver;
}
void View::update_display() {
    if (now < last_activity)
        wake_display();
    // Following warnings remain visible. Ordinary alerts use a separate bounded
    // wake window, leaving interaction-based idle deadlines untouched.
    const bool alert = watch_warning();
    if (!settings.onboarded || screen == Screen::Calibration || screen == Screen::SelfTest ||
        alert || export_status == ExportStatus::Exporting ||
        eject_status == EjectStatus::Ejecting) {
        wake_display(alert);
        return;
    }
    if (now < alert_wake_until && now < alert_until) {
        display_mode = DisplayMode::Active;
        return;
    }
    const auto idle = now - last_activity;
    const auto &a = look();
    auto due = [&](uint8_t minutes) { return minutes && idle >= uint64_t(minutes) * 60000; };
    const auto next = saver_preview                            ? DisplayMode::Saver
                      : due(a.off_minutes) && !tag_watch.armed ? DisplayMode::Off
                      : due(a.saver_minutes)                   ? DisplayMode::Saver
                      : due(a.dim_minutes)                     ? DisplayMode::Dim
                                                               : DisplayMode::Active;
    if (next == DisplayMode::Saver && display_mode != DisplayMode::Saver && !saver_preview)
        saver_since = last_activity + uint64_t(a.saver_minutes) * 60000;
    display_mode = next;
}
unsigned View::display_brightness() const {
    return display_mode == DisplayMode::Off      ? 0
           : display_mode == DisplayMode::Active ? settings.brightness
                                                 : std::min<unsigned>(settings.brightness, 15);
}
display::Point View::saver_position() const {
    uint64_t elapsed = now >= saver_since ? now - saver_since : 0;
    // Reduced motion relocates the sprite occasionally rather than leaving a
    // fixed image. Both modes use the same reflected DVD-style diagonal path.
    if (settings.reduced_animation)
        elapsed = elapsed / 15000 * 15000;
    auto bounce = [](uint64_t distance, unsigned limit) {
        const auto phase = unsigned(distance % (2 * limit));
        return int(phase <= limit ? phase : 2 * limit - phase) + 8;
    };
    return {bounce(37 + elapsed / 40, width() - 144), bounce(23 + elapsed / 55, height() - 144)};
}
void View::request_eject() {
    if (demo) {
        eject_status = EjectStatus::Demo;
        return;
    }
    if (eject_status == EjectStatus::Ejecting || eject_status == EjectStatus::Safe ||
        eject_status == EjectStatus::Failed)
        return;
    if (!sd)
        eject_status = EjectStatus::NoCard;
    else {
        eject_status = EjectStatus::Ejecting;
        requests |= Eject;
    }
}
void View::eject_queued(bool accepted) {
    if (eject_status == EjectStatus::Ejecting && !accepted)
        eject_status = EjectStatus::QueueFull;
}
void View::eject_progress(bool stopped, bool failed) {
    if (!demo && stopped)
        eject_status = failed ? EjectStatus::Failed : EjectStatus::Safe;
}
const char *View::eject_message() const {
    switch (eject_status) {
    case EjectStatus::Ejecting:
        return "EJECTING...";
    case EjectStatus::Safe:
        return "SAFE TO REMOVE";
    case EjectStatus::Failed:
        return "FAILED / POWER OFF";
    case EjectStatus::QueueFull:
        return "BUSY / TAP TO RETRY";
    case EjectStatus::NoCard:
        return "NO MOUNTED CARD";
    case EjectStatus::Demo:
        return "DEMO / NO CARD EJECTED";
    default:
        return "";
    }
}
void View::request_export() {
    if (export_status == ExportStatus::Exporting)
        return;
    if (demo)
        export_status = ExportStatus::Demo;
    else if (sd_checking)
        export_status = ExportStatus::Checking;
    else if (!sd || eject_status == EjectStatus::Ejecting || eject_status == EjectStatus::Safe ||
             eject_status == EjectStatus::Failed)
        export_status = ExportStatus::NoCard;
    else if (sd_read_only)
        export_status = ExportStatus::ReadOnly;
    else if (sd_error)
        export_status = ExportStatus::Failed;
    else {
        export_status = ExportStatus::Exporting;
        requests |= Export;
    }
}
void View::export_queued(bool accepted) {
    if (export_status == ExportStatus::Exporting && !accepted)
        export_status = ExportStatus::QueueFull;
}
void View::export_progress(uint32_t completed, uint32_t rows) {
    if (export_status == ExportStatus::Exporting) {
        if (completed != export_count) {
            exported_rows = rows;
            export_status = ExportStatus::Complete;
        } else if (sd_error)
            export_status = ExportStatus::Failed;
        else if (sd_read_only)
            export_status = ExportStatus::ReadOnly;
        else if (!sd)
            export_status = ExportStatus::NoCard;
    }
    export_count = completed;
}
void View::export_message(std::span<char> output) const {
    if (export_status == ExportStatus::Complete) {
        std::snprintf(output.data(), output.size(), "COMPLETE: %lu RECORDS",
                      static_cast<unsigned long>(exported_rows));
        return;
    }
    const char *message = "";
    switch (export_status) {
    case ExportStatus::Checking:
        message = "CHECKING SD / EXPORT AFTER CHECK";
        break;
    case ExportStatus::Exporting:
        message = "EXPORTING...";
        break;
    case ExportStatus::NoCard:
        message = "INSERT SD / RESTART";
        break;
    case ExportStatus::ReadOnly:
        message = "SD READ ONLY";
        break;
    case ExportStatus::Failed:
        message = "FAILED / CHECK SD";
        break;
    case ExportStatus::QueueFull:
        message = "BUSY / TAP TO RETRY";
        break;
    case ExportStatus::Demo:
        message = "DEMO / NO FILES SAVED";
        break;
    default:
        break;
    }
    std::snprintf(output.data(), output.size(), "%s", message);
}
uint64_t View::identity(const Detection &d) const {
    if (std::none_of(identity_key.begin(), identity_key.end(), [](auto b) { return b != 0; }))
        return 0;
    return meal_hash(identity_key, d);
}
bool View::is_ignored(const Detection &d) const {
    const auto hash = identity(d);
    if (!hash)
        return false;
    const auto &c = d.demo ? preview_companion : companion;
    return c.is_ignored(hash) ||
           (samsung_identity(d) && c.is_ignored(address_hash(identity_key, d)));
}
bool View::alert_allowed(const Detection &d) const {
    return !paused && should_alert(settings, d) &&
           now >= (d.demo ? preview_snooze_until : snooze_until) && !is_ignored(d);
}
void View::open_actions(const Detection &d) {
    action_detection = d; // Freeze the target even if another event arrives.
    home_alert_shown = false;
    alert_until = 0;
    notice[0] = 0;
    screen = Screen::AlertActions;
}
bool View::touch_context() const {
    return touch_trace.active && screen == touch_screen && settings.character == touch_dog &&
           settings.portrait == touch_portrait && demo == touch_demo && !watch_warning() &&
           alert_until <= now && display_mode != DisplayMode::Saver &&
           display_mode != DisplayMode::Off && now >= touch_trace.started &&
           now - touch_trace.started <= 8000;
}
void View::show_gesture_hint(const char *hint) {
    gesture_hint = hint;
    gesture_hint_until = now + 3000;
}
void View::pet_yard() {
    affection_until = now + 2000;
    happy_until = now + 2000;
    if (now < affection_after)
        return;
    affection_after = now + 3000;
    if (pets != UINT32_MAX)
        ++pets;
    if (demo)
        preview_mood = std::min<unsigned>(100, preview_mood + 2);
    else
        pet.stroke();
    if (now >= play.pet_after) {
        play_progress().befriend(2);
        play.pet_after = now + 30000;
    }
    if (!demo)
        requests |= Save;
}
void View::touch_down(int x, int y) {
    touch_cancel();
    if (x < 0 || y < 0 || x >= width() || y >= height() || screen == Screen::Calibration)
        return;
    haptics.cancel();
    if (wake_display())
        return; // The whole first contact only wakes, including subsequent movement/release.
    play.quiet_since = now;
    const Layout l(settings.portrait);
    const bool field = screen == Screen::Yard
                           ? l.yard().has(x, y)
                           : screen == Screen::Fetch && Rect{12, 70, l.w - 24, l.h - 160}.has(x, y);
    if (field && play.activity == PlayActivity::None && !watch_warning() && alert_until <= now) {
        touch_trace.begin(x, y, now);
        touch_screen = screen;
        touch_dog = settings.character;
        touch_demo = demo;
        touch_portrait = settings.portrait;
    } else
        tap(x, y);
}
void View::touch_move(int x, int y) {
    if (!saver_preview)
        wake_display();
    if (!touch_context()) {
        touch_cancel();
        return;
    }
    const Layout l(settings.portrait);
    const auto field = screen == Screen::Yard ? l.yard() : Rect{12, 70, l.w - 24, l.h - 160};
    if (!field.has(x, y)) {
        touch_cancel(); // Leaving a play field cannot click an adjacent control or throw a ball.
        return;
    }
    touch_trace.add(x, y);
    if (screen == Screen::Yard && !yard_tricks && l.yard_dog().has(x, y) &&
        l.yard_dog().has(touch_trace.points[0].x, touch_trace.points[0].y) &&
        touch_trace.distance() >= 16)
        affection_until = now + 500;
}
void View::touch_up(int x, int y) {
    if (!touch_trace.active)
        return;
    touch_move(x, y);
    if (!touch_context())
        return;
    const auto gesture = touch_trace.classify(now);
    const auto first = touch_trace.points[0];
    const int distance = touch_trace.distance();
    touch_cancel();
    const Layout l(settings.portrait);
    const auto dog = l.yard_dog();
    if (screen == Screen::Fetch) {
        const bool ball = Rect{16, l.h - 144, 48, 48}.has(first.x, first.y);
        if (gesture == Gesture::Tap || (ball && distance >= 16))
            start_play(PlayActivity::Fetch, 0, x);
        else
            show_gesture_hint("DRAG FROM THE BALL / OR TAP TO THROW");
        return;
    }
    if (!yard_tricks) {
        if (dog.has(first.x, first.y) && dog.has(x, y) &&
            (gesture == Gesture::Tap || distance >= 16))
            pet_yard();
        return;
    }
    unsigned trick = trick_count;
    if (gesture == Gesture::Down)
        trick = 0;
    else if (gesture == Gesture::Tap && Rect{dog.x + 72, dog.y + 62, 48, 56}.has(x, y))
        trick = 1;
    else if (gesture == Gesture::Circle)
        trick = 2;
    else if (gesture == Gesture::Across)
        trick = 3;
    else if (gesture == Gesture::Hold && !dog.has(first.x, first.y))
        trick = 4;
    if (trick == trick_count) {
        show_gesture_hint("HEAD TILT... TRY THE HINTS ABOVE");
        return;
    }
    if (!play_progress().available(trick)) {
        constexpr const char *hints[] = {
            "", "PRACTICE SIT 3 TIMES FIRST", "PRACTICE SHAKE 3 TIMES FIRST",
            "PRACTICE SPIN 3 TIMES FIRST", "PRACTICE ROLL OVER 3 TIMES FIRST"};
        show_gesture_hint(hints[trick]);
        return;
    }
    if (start_play(PlayActivity::Trick, trick))
        show_gesture_hint(trick_names[trick]);
}
void View::cancel_play() {
    touch_cancel();
    play.activity = PlayActivity::None;
    play.quiet_since = now;
}
void View::interrupt_play() {
    if (play_screen()) {
        play_return_screen = screen;
        play_return_dog = settings.character;
        play_return_demo = demo;
        screen = Screen::Home;
    }
    cancel_play();
}
void View::restore_play() {
    if (play_return_screen == Screen::Home)
        return;
    // Alert review can take several pages. Deliberate navigation elsewhere wins.
    if (settings.character != play_return_dog || demo != play_return_demo ||
        (screen != Screen::Home && screen != Screen::AlertActions && screen != Screen::TagWatch &&
         screen != Screen::WatchProgress)) {
        play_return_screen = Screen::Home;
        return;
    }
    if (screen != Screen::Home || alert_until > now || watch_warning())
        return;
    screen = play_return_screen;
    play_return_screen = Screen::Home;
    touch_cancel(); // A release after the interruption cannot finish a gesture or throw.
    affection_until = gesture_hint_until = 0;
}
bool View::start_play(PlayActivity activity, unsigned trick, int target) {
    if (play.activity != PlayActivity::None || watch_warning() || alert_until > now ||
        (activity == PlayActivity::Trick && !play_progress().available(trick)))
        return false;
    play.activity = activity;
    play.started = now;
    play.dog = settings.character;
    play.demo = demo;
    play.trick = uint8_t(trick);
    play.target = std::clamp(target, 145, width() - 32);
    play.keeps_ball = play_progress().fetches % 4 == 3;
    return true;
}
void View::tick_play() {
    restore_play();
    if (touch_trace.active && !touch_context())
        touch_cancel();
    const bool idle = display_mode == DisplayMode::Saver || display_mode == DisplayMode::Off;
    const bool urgent = watch_warning() || alert_until > now;
    if (urgent && play_screen())
        interrupt_play();
    if (play.activity != PlayActivity::None) {
        const bool wrong_screen = play.activity == PlayActivity::CameraTree ? screen != Screen::Home
                                  : play.activity == PlayActivity::Fetch
                                      ? screen != Screen::Fetch
                                      : screen != Screen::Tricks && screen != Screen::Yard;
        if (urgent || idle || wrong_screen || settings.character != play.dog || demo != play.demo ||
            (play.activity == PlayActivity::CameraTree &&
             (!listening() || !play_progress().quiet_tree))) {
            cancel_play();
            return;
        }
        if (play.elapsed(now) >= play.duration()) {
            const auto activity = play.activity;
            cancel_play();
            if (activity != PlayActivity::CameraTree) {
                auto &p = play_progress();
                bool changed = false;
                if (activity == PlayActivity::Fetch && p.fetches != UINT16_MAX) {
                    ++p.fetches;
                    changed = true;
                } else if (activity == PlayActivity::Trick && p.training[play.trick] < 5) {
                    ++p.training[play.trick];
                    changed = true;
                }
                if (now >= play.reward_after) {
                    p.befriend(activity == PlayActivity::Fetch ? 8 : 6);
                    if (demo)
                        preview_mood = std::min<unsigned>(100, preview_mood + 5);
                    else
                        pet.mood = std::min<unsigned>(100, pet.mood + 5);
                    play.reward_after = now + 15000;
                    changed = true;
                }
                if (!demo && changed)
                    requests |= Save;
                if (screen == Screen::Yard && activity == PlayActivity::Trick && play.trick == 3)
                    yard_belly = true;
                happy_until = now + 2500;
            }
        }
        return;
    }
    const auto quiet = std::max(play.quiet_since, last_activity);
    if (screen == Screen::Home && settings.onboarded && listening() && !idle && !urgent &&
        play_progress().quiet_tree && now >= quiet && now - quiet >= 90000 &&
        now >= play.tree_after && now >= meal_until && now >= celebration_until &&
        now >= happy_until && now >= unlock_until && now >= level_until) {
        if (start_play(PlayActivity::CameraTree))
            play.tree_after = now + 600000;
    }
}
void View::reset_progress() {
    auto &c = collection();
    c.scents = {};
    c.play = {};
    play = {};
    play_return_screen = Screen::Home;
    touch_cancel();
    yard_belly = false;
    c.equipped = 0;
    c.unlocked = 1;
    if (demo) {
        preview_xp = 0;
        preview_fullness = preview_mood = 70;
        preview_decay_ms = now;
    } else {
        pet = Pet{};
        pet.decay_ms = now;
    }
    known_level = pet.level();
    unlock_until = level_until = celebration_until = 0;
}
void View::event(const Detection &d) {
    if (paused || size_t(d.category) >= category_count || d.score > 100)
        return;
    update_tag_watch();
    if (d.demo == demo && TagWatch::tag(d.category)) {
        const auto hash = identity(d);
        // A full payload supersedes a service-only watch entry at this exact address.
        // Do not carry its elapsed time into a newly learned broadcast identity.
        if (samsung_identity(d))
            if (auto *legacy = tag_watch.find(address_hash(identity_key, d)))
                tag_watch.drop(*legacy, false);
        if (listening() && (settings.enabled_categories & (1U << unsigned(d.category))) &&
            should_alert(settings, d) && d.score >= 50 && !is_ignored(d))
            tag_watch.observe(hash, d, now);
        else if (auto *e = tag_watch.find(hash))
            tag_watch.drop(*e, false);
    }
    auto &book = d.demo ? preview_companion : companion;
    bool first = d.score >= 20 && !book.scents[size_t(d.category)].observations;
    book.observe(d);
    if (d.demo && d.meal)
        preview_xp = std::min<uint64_t>(UINT32_MAX, uint64_t(preview_xp) + 25);
    auto unlocked = d.score >= 20 ? book.unlock(d.demo ? preview_xp : pet.xp) : 0;
    if (unlocked) {
        unlocked_outfit = std::countr_zero(unsigned(unlocked));
        unlock_until = now + 12000;
    }
    if (!d.demo && (first || unlocked))
        requests |= Save;
    if (!d.demo && pet.level() > known_level)
        level_until = now + 11000;
    known_level = pet.level();
    for (size_t i = recent.size() - 1; i > 0; --i)
        recent[i] = recent[i - 1];
    recent[0] = d;
    recent_count = std::min(recent_count + 1, recent.size());
    if (alert_allowed(d)) {
        interrupt_play();
        wake_for_alert();
        alert_detection = d;
        alert_until = now + 5000;
        if (settings.vibration == 1 && d.demo == demo &&
            (settings.enabled_categories & (1U << unsigned(d.category))))
            haptics.start(now, d.score >= 80 ? Haptics::Pattern::Strong : Haptics::Pattern::Alert);
    } else if (alert_until && d.demo == alert_detection.demo) {
        const auto &pending = alert_detection;
        const bool same = samsung_identity(d) && samsung_identity(pending)
                              ? d.samsung.id == pending.samsung.id
                              : d.category == pending.category && d.radio == pending.radio &&
                                    d.address == pending.address &&
                                    d.address_type == pending.address_type;
        if (same)
            alert_until = 0;
    }
    if (d.meal) {
        if (play.activity == PlayActivity::CameraTree)
            cancel_play();
        play.quiet_since = now;
        meal_category = d.category;
        meal_until = now + meal_duration;
        celebration_until = meal_until + 2500;
        if (demo && d.demo) {
            Pet::nourish(d.score, preview_fullness, preview_mood);
            preview_decay_ms = now;
        }
    }
}
SnackPose View::snack_pose() const {
    if (now >= meal_until)
        return {};
    if (settings.reduced_animation)
        return {SnackPhase::Chew, assets::side_eat, 100, 0};
    uint64_t elapsed = now - (meal_until - meal_duration);
    if (elapsed < 450)
        return {SnackPhase::Turn, 11 + int(elapsed / 225), 0, 0};
    if (elapsed < 2300)
        return {SnackPhase::Approach, assets::side_walk + int((elapsed - 450) / 140) % 4,
                int((elapsed - 450) * 100 / 1850), 0};
    if (elapsed < 5700)
        return {SnackPhase::Chew, assets::side_eat + int((elapsed - 2300) / 160) % 4, 100,
                std::min(4, int((elapsed - 2300) / 800))};
    return {SnackPhase::Happy, 22 + int((elapsed - 5700) / 180) % 3, 100, 4};
}
void View::rotate() {
    touch_cancel();
    wake_display();
    if (screen == Screen::Calibration || settings.rotation_locked)
        return;
    settings.portrait = !settings.portrait;
    requests |= Save | Rotate;
}
void View::next() {
    if (wake_display())
        return;
    cancel_play();
    play_return_screen = Screen::Home;
    screen = screen == Screen::Home        ? Screen::Log
             : screen == Screen::Log       ? Screen::Detectors
             : screen == Screen::Detectors ? Screen::Settings
                                           : Screen::Home;
    if (screen == Screen::Settings)
        settings_page = 0;
}
void View::tap(int x, int y) {
    touch_cancel();
    haptics.cancel(); // Ignore, snooze, pause and other touches silence an active pulse.
    const Layout l(settings.portrait);
    if (x < 0 || y < 0 || x >= l.w || y >= l.h || screen == Screen::Calibration)
        return;
    if (wake_display())
        return;
    play.quiet_since = now;
    if (play.activity == PlayActivity::CameraTree)
        cancel_play();
    if (screen == Screen::Yard) {
        if (l.yard_back().has(x, y)) {
            cancel_play();
            screen = Screen::Play;
        } else if (l.yard_option().has(x, y)) {
            cancel_play();
            if (yard_tricks)
                screen = Screen::Tricks;
            else
                yard_belly = !yard_belly;
        } else {
            for (int i = 0; i < 3; ++i)
                if (l.yard_mode(i).has(x, y)) {
                    cancel_play();
                    gesture_hint_until = 0;
                    if (i == 1)
                        screen = Screen::Fetch;
                    else
                        yard_tricks = i == 2;
                    return;
                }
            if (!yard_tricks && play.activity == PlayActivity::None && l.yard_dog().has(x, y))
                pet_yard();
        }
        return;
    }
    if (play_screen()) {
        if (l.more().has(x, y)) {
            cancel_play();
            screen = screen == Screen::Play ? Screen::Home : Screen::Yard;
            return;
        }
        if (screen == Screen::Play) {
            if (Rect{16, 117, l.w - 32, 32}.has(x, y))
                screen = Screen::Yard;
            if (Rect{16, 157, l.w - 32, 32}.has(x, y))
                screen = Screen::Tricks;
            if (Rect{16, 197, l.w - 32, 32}.has(x, y)) {
                play_progress().quiet_tree ^= 1;
                if (!demo)
                    requests |= Save;
            }
        } else if (screen == Screen::Fetch && y >= 70 && y < l.h - 90) {
            start_play(PlayActivity::Fetch, 0, x);
        } else if (screen == Screen::Tricks) {
            for (unsigned i = 0; i < trick_count; ++i)
                if (Rect{12, 66 + int(i) * 32, l.w - 24, 29}.has(x, y))
                    start_play(PlayActivity::Trick, i);
        }
        return;
    }
    if (screen == Screen::Home && Rect{l.portrait ? 238 : 222, 74, 64, 17}.has(x, y)) {
        screen = Screen::Play;
        return;
    }
    if (y < 26 && x < 174 && watch_warning()) {
        open_tag_watch();
        return;
    }
    if ((screen == Screen::Home && l.home_watch().has(x, y)) ||
        (screen == Screen::Settings && settings_page == 0 &&
         Rect{l.w - 170, 32, 108, 25}.has(x, y))) {
        open_tag_watch();
        return;
    }
    if (screen == Screen::WatchProgress) {
        if (Rect{l.w - 108, 32, 96, 25}.has(x, y)) {
            const auto *warning = watch_warning();
            watch_review = warning ? warning->hash : 0;
            screen = Screen::TagWatch;
        }
        if (l.confirm(false).has(x, y))
            screen = Screen::Home;
        if (l.confirm(true).has(x, y))
            watch_page = (watch_page + 1) % std::max(1U, (watch_count() + 3) / 4);
        return;
    }
    if (screen == Screen::TagWatch) {
        if (Rect{l.w - 150, 32, 78, 25}.has(x, y)) {
            watch_page = 0;
            screen = Screen::WatchProgress;
            return;
        }
        if (l.row(0).has(x, y)) {
            if (tag_watch.armed)
                tag_watch.clear();
            else {
                tag_watch.start(now, demo);
                screen = Screen::WatchProgress;
                watch_page = 0;
            }
            watch_review = 0;
            notice[0] = 0;
        }
        if (l.row(1).has(x, y))
            tag_watch.flash = !tag_watch.flash;
        // The target is frozen on opening this page, even when another tag qualifies.
        auto *target = tag_watch.find(watch_review);
        if ((!target || !target->ready(now) || !watch_eligible(*target)) && l.row(2).has(x, y) &&
            watch_warning()) {
            open_tag_watch();
            return;
        }
        if (target && target->ready(now) && watch_eligible(*target)) {
            if (l.row(2).has(x, y)) {
                target->acknowledged = true;
                screen = Screen::Home;
            }
            if (l.row(3).has(x, y)) {
                if (collection().ignore(target->hash, target->category)) {
                    requests |= Save;
                    if (!alert_allowed(alert_detection))
                        alert_until = 0;
                    update_tag_watch();
                    screen = Screen::Home;
                } else
                    std::snprintf(notice.data(), notice.size(),
                                  "IGNORE LIST FULL / REMOVE AN ENTRY");
            }
        }
        if (l.row(4).has(x, y))
            screen = Screen::Home;
        if (l.more().has(x, y)) {
            (demo ? preview_snooze_until : snooze_until) = snoozed_until() > now ? 0 : now + 900000;
            alert_until = 0;
            screen = Screen::Home;
        }
        return;
    }
    if (y < 26 && x >= l.w - 60) {
        rotate();
        return;
    }
    if (screen == Screen::Home && l.home_book().has(x, y)) {
        screen = Screen::ScentBook;
        return;
    }
    if (screen == Screen::Home && Rect{20, 72, l.portrait ? 280 : 264, 21}.has(x, y) &&
        alert_until <= now) {
        collection().unlock(demo ? preview_xp : pet.xp);
        wardrobe_index = collection().equipped;
        screen = Screen::Wardrobe;
        return;
    }
    if (screen == Screen::Home && l.sniff().has(x, y)) {
        paused = !paused;
        follow.restart(now);
        if (tag_watch.armed)
            tag_watch.start(now, demo);
        watch_review = 0;
        requests |= Pause;
        alert_until = meal_until = happy_until = celebration_until = 0;
        scanning = !paused;
        notice[0] = 0;
        return;
    }
    if (screen == Screen::Home && home_alert_shown && l.quiet().has(x, y)) {
        // Radio events run before touch. Select what was actually drawn, even if
        // the backing alert expired or was replaced since the previous frame.
        open_actions(action_detection);
        return;
    }
    if (screen == Screen::Home && watch_warning() && l.quiet().has(x, y)) {
        open_tag_watch();
        return;
    }
    if (screen == Screen::Home && !frame_presented && alert_until > now && l.quiet().has(x, y)) {
        open_actions(alert_detection);
        return;
    }
    if (screen == Screen::Home && follow.active && l.home_follow().has(x, y)) {
        screen = Screen::Follow;
        return;
    }
    if (screen == Screen::Follow) {
        if (l.confirm(false).has(x, y))
            screen = Screen::Home;
        if (l.confirm(true).has(x, y)) {
            follow = {};
            screen = Screen::Home;
        }
        return;
    }
    if (screen == Screen::Display) {
        if (l.row(0).has(x, y)) {
            settings.brightness = settings.brightness >= 100 ? 20 : settings.brightness + 20;
            requests |= Save;
        }
        if (l.row(1).has(x, y)) {
            look().inverted ^= 1;
            requests |= Save | Invert;
        }
        if (l.row(2).has(x, y)) {
            settings.reduced_animation = !settings.reduced_animation;
            requests |= Save;
        }
        if (l.row(3).has(x, y))
            screen = Screen::SelfTest;
        if (l.row(4).has(x, y))
            screen = Screen::IdleDisplay;
        if (l.more().has(x, y))
            screen = Screen::Settings;
        return;
    }
    if (screen == Screen::IdleDisplay) {
        if (l.row(0).has(x, y)) {
            look().dim_minutes = next_timeout(look().dim_minutes);
            requests |= Save;
        }
        if (l.row(1).has(x, y)) {
            look().saver_minutes = next_timeout(look().saver_minutes);
            requests |= Save;
        }
        if (l.row(2).has(x, y)) {
            look().off_minutes = next_timeout(look().off_minutes);
            requests |= Save;
        }
        if (l.row(3).has(x, y))
            preview_saver();
        if (l.row(4).has(x, y))
            screen = Screen::Display;
        if (l.more().has(x, y))
            screen = Screen::Home;
        return;
    }
    if (screen == Screen::Appearance) {
        if (l.row(0).has(x, y))
            look().theme = (look().theme + 1) % 3;
        if (l.row(1).has(x, y))
            look().scene = (look().scene + 1) % 3;
        if (l.row(2).has(x, y))
            look().speech = (look().speech + 1) % 3;
        if (l.row(3).has(x, y))
            look().compact ^= 1;
        if (l.row(4).has(x, y))
            screen = Screen::Settings;
        if (l.more().has(x, y))
            screen = Screen::Home;
        requests |= Save;
        return;
    }
    if (screen == Screen::Coverage) {
        if (l.confirm(false).has(x, y))
            screen = Screen::ScentBook;
        else if (l.confirm(true).has(x, y))
            coverage_page = (coverage_page + 1) % std::size(coverage_guide);
        return;
    }
    if (screen == Screen::ScentBook) {
        if (l.book_coverage().has(x, y)) {
            coverage_page = 0;
            screen = Screen::Coverage;
        } else if (l.confirm(false).has(x, y))
            screen = Screen::Settings;
        else if (l.confirm(true).has(x, y))
            book_page = (book_page + 1) % 4;
        else
            for (int i = 0; i < 6; ++i)
                if (l.book(i).has(x, y) && book_page * 6 + i < int(category_count)) {
                    scent_index = book_page * 6 + i;
                    scent_page = 0;
                    screen = Screen::ScentCard;
                }
        return;
    }
    if (screen == Screen::ScentCard) {
        if (l.confirm(false).has(x, y))
            screen = Screen::ScentBook;
        if (l.confirm(true).has(x, y))
            scent_page = (scent_page + 1) % 3;
        return;
    }
    if (screen == Screen::Wardrobe) {
        if (Rect{12, 68, 44, 120}.has(x, y))
            wardrobe_index = (wardrobe_index + int(outfit_count) - 1) % outfit_count;
        if (Rect{l.w - 56, 68, 44, 120}.has(x, y))
            wardrobe_index = (wardrobe_index + 1) % outfit_count;
        if (l.confirm(false).has(x, y))
            screen = Screen::Settings;
        if (l.confirm(true).has(x, y) && (collection().unlocked & (1U << wardrobe_index))) {
            collection().equipped = wardrobe_index;
            requests |= Save;
        }
        return;
    }
    if (screen == Screen::AlertActions) {
        for (int i = 0; i < 3; ++i)
            if (l.row(i).has(x, y)) {
                constexpr uint64_t minutes[] = {5, 15, 60};
                (demo ? preview_snooze_until : snooze_until) = now + minutes[i] * 60000;
                alert_until = 0;
                screen = Screen::Home;
                return;
            }
        if (l.row(3).has(x, y)) {
            auto &c = action_detection.demo ? preview_companion : companion;
            if (c.ignore(identity(action_detection), action_detection.category)) {
                requests |= Save;
                // A repeat may have queued a Home card while this frozen target was open.
                // Recheck its eligibility; an unrelated eligible alert must remain visible.
                if (!alert_allowed(alert_detection))
                    alert_until = 0;
                update_tag_watch();
                screen = Screen::Home;
                std::snprintf(notice.data(), notice.size(), "IGNORED / LOGS AND MEALS KEPT");
            } else
                std::snprintf(notice.data(), notice.size(),
                              "IGNORE UNAVAILABLE OR FULL / REMOVE AN ENTRY");
        }
        if (l.row(4).has(x, y)) {
            (demo ? preview_snooze_until : snooze_until) = 0;
            screen = Screen::Home;
        }
        if (l.more().has(x, y))
            screen = Screen::Home;
        return;
    }
    if (screen == Screen::IgnoreBackup) {
        if (l.row(0).has(x, y)) {
            if (demo)
                std::snprintf(notice.data(), notice.size(), "DEMO / NO SD WRITES");
            else if (!backup_pending) {
                backup_pending = true;
                requests |= BackupIgnores;
                std::snprintf(notice.data(), notice.size(), "BACKUP REQUESTED");
            }
        }
        if (l.more().has(x, y))
            screen = Screen::Ignored;
        return;
    }
    if (screen == Screen::Ignored) {
        ignored_page = std::min(ignored_page, int(ignored_pages()) - 1);
        if (l.confirm(false).has(x, y))
            screen = Screen::Settings;
        if (l.confirm(true).has(x, y))
            ignored_page = (ignored_page + 1) % ignored_pages();
        if (Rect{l.w - 148, l.h - 42, 136, 30}.has(x, y)) {
            screen = Screen::IgnoreBackup;
            notice = {};
        }
        for (int i = 0; i < 4; ++i)
            if (l.detector(i).has(x, y)) {
                size_t slot = ignored_slot(unsigned(ignored_page * 4 + i));
                if (slot < collection().ignored.size()) {
                    collection().ignored[slot] = {};
                    requests |= Save;
                    ignored_page = std::min(ignored_page, int(ignored_pages()) - 1);
                }
            }
        return;
    }
    if (screen == Screen::Clock) {
        size_t n = std::strlen(clock_input.data());
        for (int i = 0; i < 10; ++i) {
            Rect r{16 + (i % 5) * (l.w - 32) / 5, 120 + (i / 5) * 48, (l.w - 32) / 5 - 4, 44};
            if (r.has(x, y) && n < 12) {
                clock_input[n] = '0' + i;
                clock_input[n + 1] = 0;
                return;
            }
        }
        if (Rect{16, 80, l.w - 32, 32}.has(x, y) && n)
            clock_input[n - 1] = 0;
        if (l.confirm(false).has(x, y))
            screen = Screen::Settings;
        if (l.confirm(true).has(x, y)) {
            uint64_t seconds;
            if (parse_utc(clock_input.data(), seconds)) {
                clock_seconds = seconds;
                clock_set_ms = now;
                screen = Screen::Settings;
                notice[0] = 0;
            } else
                std::snprintf(notice.data(), notice.size(), "USE YYYYMMDDHHMM / VALID UTC DATE");
        }
        return;
    }
    if (screen == Screen::Battery) {
        if (l.row(0).has(x, y))
            battery_point = (battery_point + 1) % 3;
        if (l.row(1).has(x, y)) {
            int delta = x < l.w / 2 ? -50 : 50;
            auto &v = battery_cal.millivolts[battery_point];
            v = std::clamp(int(v) + delta, 2500, 4500);
            battery_cal.enabled = false;
            requests |= Save;
        }
        if (l.row(2).has(x, y) && battery_adc >= 0 && battery_adc <= 4095) {
            battery_cal.adc[battery_point] = battery_adc;
            battery_cal.enabled = false;
            requests |= Save;
        }
        if (l.row(3).has(x, y)) {
            battery_cal.enabled = !battery_cal.enabled && valid_battery(battery_cal);
            requests |= Save;
        }
        if (l.row(4).has(x, y)) {
            battery_cal = {};
            requests |= Save;
        }
        if (l.more().has(x, y))
            screen = Screen::Settings;
        return;
    }
    if (screen == Screen::SelfTest) {
        if (l.more().has(x, y))
            screen = Screen::Settings;
        else {
            ++self_test_taps;
            touch_x = x;
            touch_y = y;
        }
        return;
    }
    if (screen == Screen::ClearWarning) {
        if (l.confirm(false).has(x, y))
            screen = Screen::Settings;
        if (l.confirm(true).has(x, y)) {
            requests |= ClearLogs;
            screen = Screen::Settings;
        }
        return;
    }
    if (screen == Screen::Welcome) {
        if (l.confirm(false).has(x, y) || l.confirm(true).has(x, y)) {
            settings.region = x < l.w / 2 ? 0 : 1;
            requests |= Save;
            screen = Screen::Choose;
        }
        return;
    }
    if (screen == Screen::Choose) {
        for (int i = 0; i < 6; ++i)
            if (l.choice(i).has(x, y)) {
                settings.character = i;
                screen = Screen::Name;
                requests |= Save;
                return;
            }
        return;
    }
    if (screen == Screen::Name) {
        size_t n = std::strlen(settings.name.data());
        for (int i = 0; i < 30; ++i)
            if (l.key(i).has(x, y) && n < 12) {
                settings.name[n] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"[i];
                settings.name[n + 1] = 0;
                return;
            }
        if (l.confirm(false).has(x, y) && n)
            settings.name[n - 1] = 0;
        if (l.confirm(true).has(x, y) && n) {
            requests |= Save;
            screen = settings.onboarded ? Screen::Home : Screen::Privacy;
        }
        return;
    }
    if (screen == Screen::Privacy) {
        if (l.confirm(false).has(x, y)) {
            settings.research = false;
            settings.onboarded = true;
            screen = Screen::Home;
            requests |= Save | Start;
        } else if (l.confirm(true).has(x, y))
            screen = Screen::ResearchWarning;
        return;
    }
    if (screen == Screen::ResearchWarning || screen == Screen::ResetWarning) {
        if (l.confirm(false).has(x, y))
            screen = settings.onboarded ? Screen::Settings : Screen::Privacy;
        else if (l.confirm(true).has(x, y)) {
            if (screen == Screen::ResetWarning) {
                requests |= Reset;
                screen = Screen::Settings;
            } else {
                settings.research = true;
                settings.onboarded = true;
                requests |= Save | Start;
                screen = Screen::Home;
            }
        }
        return;
    }
    if (screen == Screen::Details) {
        if (Rect{12, l.h - 40, l.w - 24, 32}.has(x, y) &&
            (detail_valid || selected < recent_count)) {
            follow_scent(detail_valid ? detail_detection : recent[selected]);
            return;
        }
        if (Rect{l.w - 108, 32, 96, 30}.has(x, y))
            detail_page = 1 - detail_page;
        if (l.confirm(false).has(x, y))
            screen = Screen::Log;
        if (l.confirm(true).has(x, y) && (detail_valid || selected < recent_count))
            open_actions(detail_valid ? detail_detection : recent[selected]);
        return;
    }
    if (settings.onboarded && y >= l.h - 44) {
        play_return_screen = Screen::Home;
        constexpr Screen nav[] = {Screen::Home, Screen::Log, Screen::Detectors, Screen::Settings};
        screen = nav[x / (l.w / 4)];
        if (screen == Screen::Settings)
            settings_page = 0;
        return;
    }
    if (screen == Screen::Home) {
        if (alert_until > now) {
            alert_until = 0;
            return;
        }
        if (y >= 64 && y < (l.portrait ? 308 : 254) && (l.portrait || x < 300)) {
            if (pets != UINT32_MAX)
                ++pets;
            if (demo)
                preview_mood = std::min<int>(100, preview_mood + 2);
            else
                pet.stroke();
            if (now >= play.pet_after) {
                play_progress().befriend(2);
                play.pet_after = now + 30000;
                if (!demo)
                    requests |= Save;
            }
            happy_until = now + 2500;
        }
    } else if (screen == Screen::Log) {
        if (l.more().has(x, y)) {
            log_page = (log_page + 1) % std::max(1, int((recent_count + 3) / 4));
            return;
        }
        for (unsigned i = 0; i < 4 && size_t(log_page * 4 + i) < recent_count; ++i)
            if (l.log(i).has(x, y)) {
                selected = log_page * 4 + i;
                detail_detection = recent[selected];
                detail_drone = {};
                if (const auto *track =
                        drones.find(detail_detection.address, detail_detection.address_type, now,
                                    detail_detection.radio))
                    detail_drone = *track;
                detail_valid = true;
                detail_page = 0;
                screen = Screen::Details;
            }
    } else if (screen == Screen::Detectors) {
        if (l.more().has(x, y))
            detector_page = (detector_page + 1) % 5;
        else
            for (int i = 0; i < 4; ++i)
                if (l.detector(i).has(x, y)) {
                    int index = detector_page * 4 + i;
                    if (index < int(category_count)) {
                        settings.enabled_categories ^= 1U << index;
                        requests |= Save;
                    }
                }
    } else if (screen == Screen::Alerts) {
        if (l.more().has(x, y))
            alert_page = (alert_page + 1) % 5;
        else
            for (int i = 0; i < 4; ++i)
                if (l.detector(i).has(x, y)) {
                    int index = alert_page * 4 + i;
                    if (index < int(category_count)) {
                        settings.alert_categories ^= 1U << index;
                        if (index == int(Category::IBEACON))
                            settings.ibeacon_alerts = settings.alert_categories & (1U << index);
                        if (alert_until > now && int(alert_detection.category) == index &&
                            !should_alert(settings, alert_detection))
                            alert_until = 0;
                        requests |= Save;
                    }
                }
    } else if (screen == Screen::Diagnostics) {
        if (l.more().has(x, y))
            diagnostic_page = (diagnostic_page + 1) % 3;
        if (Rect{l.w - 90, 35, 78, 24}.has(x, y))
            requests |= DiagnosticCopy;
    } else if (screen == Screen::Feedback) {
        if (l.row(0).has(x, y)) {
            if (!settings.sound) {
                settings.sound = true;
                settings.volume = 1;
            } else if (settings.volume < 3)
                ++settings.volume;
            else {
                settings.sound = false;
                settings.volume = 1;
            }
            requests |= Save;
        } else if (l.row(1).has(x, y)) {
            settings.vibration = (settings.vibration + 1) % 3;
            requests |= Save;
        } else if (l.row(2).has(x, y)) {
            const char *message = "ENABLE SOUND FIRST";
            if (settings.sound) {
                if (now < sound_test_after)
                    message = "WAIT 5 SECONDS BETWEEN TESTS";
                else {
                    requests |= TestSound;
                    sound_test_after = now + 5000;
                    message = "REQUESTING SPEAKER TEST";
                }
            }
            std::snprintf(notice.data(), notice.size(), "%s", message);
        } else if (l.row(3).has(x, y)) {
            const char *message = !settings.vibration ? "ENABLE VIBRATION FIRST"
                                  : !demo && haptic_driver != HapticDriverState::Ready
                                      ? vibration_status()
                                  : haptics.start(now, Haptics::Pattern::Test)
                                      ? (demo ? "VIBRATION PREVIEW / NO MOTOR" : "TEST PULSE")
                                      : "WAIT 5 SECONDS BETWEEN TESTS";
            std::snprintf(notice.data(), notice.size(), "%s", message);
        } else if (l.more().has(x, y))
            screen = Screen::Settings;
    } else if (screen == Screen::Settings) {
        if (l.more().has(x, y)) {
            settings_page = (settings_page + 1) % 6;
            return;
        }
        int row = -1;
        for (int i = 0; i < 5; ++i)
            if (l.row(i).has(x, y))
                row = i;
        if (row < 0)
            return;
        if (settings_page == 0) {
            switch (row) {
            case 0:
                collection().unlock(demo ? preview_xp : pet.xp);
                wardrobe_index = collection().equipped;
                screen = Screen::Wardrobe;
                break;
            case 1:
                screen = Screen::Appearance;
                break;
            case 2:
                screen = Screen::Play;
                break;
            case 3:
                screen = Screen::Ignored;
                break;
            case 4:
                (demo ? preview_snooze_until : snooze_until) =
                    snoozed_until() > now ? 0 : now + 900000;
                alert_until = 0;
                break;
            }
        } else if (settings_page == 1) {
            switch (row) {
            case 0:
                settings.rotation_locked = !settings.rotation_locked;
                requests |= Save;
                break;
            case 1:
                rotate();
                break;
            case 2:
                screen = Screen::Display;
                break;
            case 3:
                settings.reduced_animation = !settings.reduced_animation;
                requests |= Save;
                break;
            case 4:
                screen = Screen::Alerts;
                break;
            }
        } else if (settings_page == 2) {
            switch (row) {
            case 0:
                screen = Screen::Feedback;
                return;
            case 1:
                settings.threshold = settings.threshold == 80   ? 20
                                     : settings.threshold == 20 ? 50
                                                                : 80;
                break;
            case 2:
                settings.region = (settings.region + 1) % 2;
                break;
            case 3:
                settings.low_feeding = !settings.low_feeding;
                break;
            case 4:
                settings.ibeacon_alerts = !settings.ibeacon_alerts;
                settings.alert_categories ^= 1U << unsigned(Category::IBEACON);
                break;
            }
            requests |= Save;
        } else if (settings_page == 3) {
            switch (row) {
            case 0:
                if (settings.research) {
                    settings.research = false;
                    requests |= Save;
                } else
                    screen = Screen::ResearchWarning;
                break;
            case 1:
                request_export();
                break;
            case 2:
                request_eject();
                break;
            case 3:
                demo = !demo;
                if (demo)
                    preview_appearance = appearance;
                follow = {};
                tag_watch.clear();
                watch_review = 0;
                requests |= Demo;
                screen = Screen::Home;
                break;
            case 4:
                screen = Screen::Diagnostics;
                break;
            }
        } else if (settings_page == 5) {
            switch (row) {
            case 0:
                screen = Screen::Clock;
                break;
            case 1:
                screen = Screen::Battery;
                break;
            case 2:
                screen = Screen::ClearWarning;
                break;
            case 3:
                screen = Screen::SelfTest;
                break;
            case 4:
                request_export();
                break;
            }
        } else {
            switch (row) {
            case 0:
                requests |= Calibrate;
                screen = Screen::Calibration;
                break;
            case 1:
                screen = Screen::ResetWarning;
                break;
            case 2:
                screen = Screen::Choose;
                break;
            case 3:
                settings_page = 1;
                break;
            case 4:
                screen = Screen::Home;
                break;
            }
        }
    }
}
void View::render(int tile_y, std::span<uint16_t> pixels) {
    const Layout l(settings.portrait);
    if (tile_y < 0 || tile_y >= l.h || pixels.size() != size_t(l.w * tile_rows()))
        return;
    if (tile_y == 0) {
        tick_play();
        frame_presented = true;
        home_alert_shown = false;
        displayed_identity = 0;
        displayed_ignored = false;
        const Detection *target = nullptr;
        if (display_mode != DisplayMode::Saver && display_mode != DisplayMode::Off) {
            if (screen == Screen::Home && !watch_warning() && alert_until > now) {
                action_detection = alert_detection;
                home_alert_shown = true;
                target = &action_detection;
            } else if (screen == Screen::AlertActions)
                target = &action_detection;
            else if (screen == Screen::Details && (detail_valid || selected < recent_count))
                target = detail_valid ? &detail_detection : &recent[selected];
        }
        if (target) {
            // Hash once per frame, never once per tile. This short on-screen code
            // is only a comparison aid; matching/ignoring still uses all 64 bits.
            displayed_identity = identity(*target);
            const auto &list = target->demo ? preview_companion : companion;
            displayed_ignored =
                list.is_ignored(displayed_identity) ||
                (samsung_identity(*target) && list.is_ignored(address_hash(identity_key, *target)));
        }
    }
    if (display_mode == DisplayMode::Saver || display_mode == DisplayMode::Off) {
        std::fill(pixels.begin(), pixels.end(), uint16_t(0));
        if (display_mode == DisplayMode::Saver) {
            Canvas saver{tile_y, l.w, l.h, tile_rows(), pixels};
            const auto p = saver_position();
            saver.dog(p.x, p.y, settings.character,
                      settings.reduced_animation ? 0 : int(now / 250 % 4), collection().equipped);
        }
        return;
    }
    Canvas c{tile_y, l.w, l.h, tile_rows(), pixels, look().theme, watch_red()};
    std::fill(pixels.begin(), pixels.end(), c.color(bg));
    char text[100];
    c.rect(0, 0, l.w, 26, panel);
    const auto *warning = watch_warning();
    c.text(12, 9,
           warning             ? (demo ? "DEMO TAG / REVIEW" : "TAG ALERT / REVIEW")
           : demo              ? "DEMO / NO SAVES"
           : settings.research ? "RAW LOG"
                               : "PRIVATE",
           warning ? ink : mint, 1);
    const char *sd_label = eject_status == EjectStatus::Safe       ? "SD SAFE"
                           : eject_status == EjectStatus::Ejecting ? "SD WAIT"
                           : sd_error                              ? "SD ERROR"
                           : sd_checking                           ? "SD CHECK"
                           : sd                                    ? "SD OK"
                                                                   : "SD OFF";
    c.text(l.w - 174, 9, sd_label, muted, 1);
    c.text(l.w - 57, 9, settings.rotation_locked ? "LOCKED" : "TURN",
           settings.rotation_locked ? muted : pink, 1);
    if (screen == Screen::Home && l.portrait) {
        c.text(13, 31, "SURVEILLANCE", pink, 2);
        c.text(12, 29, "SURVEILLANCE", ink, 2);
        c.text(13, 48, "HOUND", pink, 2);
        c.text(12, 46, "HOUND", ink, 2);
    } else {
        c.text(13, 42, titles[int(screen)], pink, 2);
        c.text(12, 40, titles[int(screen)], ink, 2);
    }
    switch (screen) {
    case Screen::Welcome:
        c.sprite(l.w - 154, l.portrait ? 164 : 78, settings.character,
                 settings.reduced_animation ? 0 : int(now / 250) % 4, 2);
        c.text(16, 88, "GOOD DOG.", mint, 3);
        c.text(16, 120, "SHARP NOSE.", pink, 2);
        c.wrap(16, l.portrait ? 312 : 160, "Passive clues. No uploads. No proof of intent.",
               l.portrait ? 24 : 25, muted, 1);
        c.text(16, l.h - 102, "CHOOSE YOUR RADIO REGION", muted, 1);
        button(c, l.confirm(false), "US 1-11");
        button(c, l.confirm(true), "EU 1-13");
        break;
    case Screen::Calibration: {
        c.text(12, 68, "TAP EACH CROSS WITH A STYLUS", muted, 1);
        auto p = display::target(std::clamp(calibration_step, 0, 2), l.portrait);
        c.rect(p.x - 15, p.y - 1, 31, 3, mint);
        c.rect(p.x - 1, p.y - 15, 3, 31, mint);
        break;
    }
    case Screen::Choose:
        for (int i = 0; i < 6; ++i) {
            auto r = l.choice(i);
            c.box(r.x, r.y, r.w, r.h, settings.character == i ? mint : grid);
            c.sprite(r.x + (r.w - 64) / 2, r.y + 2, i, 0, 1);
            c.text(r.x + (r.w - int(std::strlen(assets::names[i])) * 6) / 2, r.y + r.h - 17,
                   assets::names[i], settings.character == i ? mint : ink, 1);
        }
        break;
    case Screen::Name:
        c.text(16, 76, settings.name.data(), mint, 3);
        for (int i = 0; i < 30; ++i) {
            char key[] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"[i], 0};
            button(c, l.key(i), key);
        }
        button(c, l.confirm(false), "DELETE");
        button(c, l.confirm(true), "DONE", true);
        break;
    case Screen::Privacy:
        c.wrap(
            16, 94,
            "Private logs use a new anonymous token each boot. No raw names, packets or location.",
            l.portrait ? 24 : 37);
        button(c, l.confirm(false), "PRIVATE", true);
        button(c, l.confirm(true), "RESEARCH");
        break;
    case Screen::ResearchWarning:
        c.wrap(16, 94,
               "Research mode writes raw radio addresses to your SD card. These can identify "
               "devices. Exports stay sanitized.",
               l.portrait ? 24 : 37, amber);
        button(c, l.confirm(false), "CANCEL");
        button(c, l.confirm(true), "ENABLE");
        break;
    case Screen::ResetWarning:
        c.wrap(16, 94,
               "Reset XP, meals, Scent Book, outfits, bond and tricks? Logs and ignored devices "
               "remain.",
               l.portrait ? 24 : 37);
        button(c, l.confirm(false), "CANCEL");
        button(c, l.confirm(true), "RESET");
        break;
    case Screen::Play: {
        const auto &p = play_progress();
        std::snprintf(text, sizeof(text), "%s / %s", settings.name.data(), p.friendship());
        c.text(16, 72, text, mint, 1);
        c.rect(16, 89, l.w - 32, 7, grid);
        c.rect(16, 89, (l.w - 32) * p.bond / 1000, 7, pink);
        std::snprintf(text, sizeof(text), "BOND %u / 1000   FETCHES %u", p.bond, p.fetches);
        c.text(16, 102, text, muted, 1);
        button(c, {16, 117, l.w - 32, 32}, "ENTER PLAY YARD");
        button(c, {16, 157, l.w - 32, 32}, "TEACH TRICKS");
        button(c, {16, 197, l.w - 32, 32}, p.quiet_tree ? "CAMERA TREE: ON" : "CAMERA TREE: OFF",
               p.quiet_tree);
        button(c, l.more(), "BACK TO PATROL");
        c.text(16, l.h - 30, "PLAY BUILDS BOND / SCENTS FEED YOUR HOUND", muted, 1);
        break;
    }
    case Screen::Yard: {
        const auto field = l.yard(), dog = l.yard_dog();
        const int ground = dog.y + 120;
        button(c, l.yard_back(), "BACK");
        button(c, l.yard_option(), yard_tricks ? "BUTTONS" : yard_belly ? "HEAD RUB" : "BELLY RUB");
        c.box(field.x, field.y, field.w, field.h, grid);
        constexpr uint16_t grass[] = {0x1945, 0x3146, 0xC6D1};
        c.rect(field.x + 1, ground - 10, field.w - 2, field.y + field.h - ground + 9,
               grass[look().theme]);
        for (int x = 20; x < l.w - 20; x += 24) {
            c.rect(x, ground - 38, 4, 33, muted);
            c.rect(x, ground - 27, 24, 2, muted);
        }
        c.text(22, 76,
               yard_tricks ? "DOWN: SIT / PAW: SHAKE / CIRCLE: SPIN"
                           : "STROKE YOUR HOUND / A LITTLE LOVE",
               mint, 1);
        c.text(22, 89,
               yard_tricks ? "ACROSS: ROLL / HOLD GROUND: PLAY DEAD"
                           : "RUB BACK AND FORTH / TAP FOR A PAT",
               muted, 1);
        int frame = assets::sit, turn = !yard_tricks && yard_belly ? 1 : 0;
        int lean = 0;
        bool mirror = false;
        if (play.activity == PlayActivity::Trick) {
            const auto t = play.elapsed(now);
            if (play.trick == 1)
                frame = assets::shake + (settings.reduced_animation ? 0 : int(t / 300) % 2);
            else if (play.trick == 2) {
                frame = assets::side_walk + (settings.reduced_animation ? 0 : int(t / 140) % 4);
                mirror = !settings.reduced_animation && t % 1200 >= 600;
            } else if (play.trick == 3) {
                frame = 0;
                turn = settings.reduced_animation ? 1 : int(t / 450) % 4;
            } else if (play.trick == 4) {
                frame = 3;
                turn = 1;
            }
        } else if (!yard_tricks) {
            frame = now < affection_until ? 22 : assets::sit;
            if (now < affection_until && !settings.reduced_animation)
                lean = int(now / 180 % 3) - 1;
            if (yard_belly)
                frame = now < affection_until && !settings.reduced_animation
                            ? 22 + int(now / 200 % 3)
                            : 0;
        } else if (now < gesture_hint_until && gesture_hint && gesture_hint[0] == 'H')
            frame = 2;
        c.posed_dog(dog.x + lean * 2, dog.y, settings.character, frame, collection().equipped,
                    mirror, turn);
        if (!yard_tricks && now < affection_until) {
            c.text(dog.x + 5, dog.y - 5, yard_belly ? "HAPPY BELLY!" : "THAT IS THE SPOT!", pink,
                   1);
            for (int x : {dog.x - 12, dog.x + 133}) {
                c.rect(x, dog.y + 18, 4, 4, pink);
                c.rect(x + 6, dog.y + 18, 4, 4, pink);
                c.rect(x + 2, dog.y + 22, 6, 3, pink);
                c.rect(x + 4, dog.y + 25, 2, 2, pink);
            }
        }
        if (yard_tricks && play.activity == PlayActivity::None) {
            c.box(dog.x + 87, dog.y + 84, 22, 20, pink);
            c.text(dog.x + 86, dog.y + 108, "PAW", pink, 1);
        }
        if (yard_tricks && touch_trace.active && !settings.reduced_animation)
            for (unsigned i = 0; i < touch_trace.count; ++i)
                c.rect(touch_trace.points[i].x, touch_trace.points[i].y, 2, 2, mint);
        const char *caption = now < gesture_hint_until               ? gesture_hint
                              : play.activity == PlayActivity::Trick ? trick_names[play.trick]
                              : listening() ? "NOSE STILL ON / ALERTS INTERRUPT PLAY"
                                            : "SNIFFING PAUSED / PLAY IS STILL ON";
        c.text(16, l.h - 56, caption ? caption : "", muted, 1);
        constexpr const char *modes[] = {"PET", "FETCH", "TRICKS"};
        for (int i = 0; i < 3; ++i)
            button(c, l.yard_mode(i), modes[i], i == (yard_tricks ? 2 : 0));
        break;
    }
    case Screen::Fetch:
    case Screen::Tricks: {
        const bool fetching = screen == Screen::Fetch;
        const bool active = play.activity != PlayActivity::None;
        const int ground = l.h - 108, y = ground - 124;
        if (!fetching && !active) {
            for (unsigned i = 0; i < trick_count; ++i) {
                const auto &p = play_progress();
                if (p.available(i))
                    std::snprintf(text, sizeof(text), "%s / %u OF 5%s", trick_names[i],
                                  p.training[i], p.training[i] == 5 ? " MASTERED" : "");
                else
                    std::snprintf(text, sizeof(text), "%s / LEARN %s FIRST", trick_names[i],
                                  trick_names[i - 1]);
                button(c, {12, 66 + int(i) * 32, l.w - 24, 29}, text, p.available(i));
            }
        } else {
            c.box(12, 66, l.w - 24, l.h - 163, grid);
            c.line(16, ground, l.w - 16, ground, mint);
            const auto t = play.elapsed(now);
            const int frame = settings.reduced_animation ? 0 : int(t / 140) % 4;
            int x = 24;
            const char *caption = happy_until > now ? "GOOD FETCH! THROW ANOTHER?"
                                                    : "DRAG BALL AND RELEASE / OR TAP FIELD";
            if (fetching && active) {
                const int goal = play.target - 116;
                const int journey = play.keeps_ball && t >= 4000 ? 100
                                    : t < 1000                   ? 0
                                    : t < 2800                   ? int((t - 1000) * 100 / 1800)
                                    : t < 4000                   ? 100
                                    : t < 6200 ? 100 - int((t - 4000) * 100 / 2200)
                                               : 0;
                x += (goal - 24) * (settings.reduced_animation ? (t < 4000 ? 100 : 0) : journey) /
                     100;
                const bool returning = t >= 4000 && !play.keeps_ball;
                c.posed_dog(x, y, settings.character, assets::side_walk + frame,
                            collection().equipped, returning);
                int bx = play.target, by = ground - 12;
                if (t < 1000 && !settings.reduced_animation) {
                    const int a = int(t);
                    bx = 30 + (play.target - 30) * a / 1000;
                    by -= a * (1000 - a) / 5000;
                } else if (t >= 2800) {
                    bx = returning ? x + 2 : x + 112;
                    by = y + 67;
                }
                c.ball(bx, by);
                caption = t < 2800          ? "GO GET IT!"
                          : t < 4000        ? "FOUND IT!"
                          : play.keeps_ball ? "MINE. JUST ONE MORE SECOND."
                                            : "SPECIAL DELIVERY FOR YOU.";
            } else if (!fetching && active) {
                x = (l.w - 128) / 2;
                int f = assets::sit, turn = 0;
                bool mirror = false;
                if (play.trick == 1)
                    f = assets::shake + (settings.reduced_animation ? 0 : int(t / 300) % 2);
                if (play.trick == 2) {
                    f = assets::side_walk + frame;
                    mirror = !settings.reduced_animation && t % 1200 >= 600;
                }
                if (play.trick == 3) {
                    f = 0;
                    turn = settings.reduced_animation ? 1 : int(t / 450) % 4;
                }
                if (play.trick == 4) {
                    f = 3;
                    turn = 1;
                }
                c.posed_dog(x, y, settings.character, f, collection().equipped, mirror, turn);
                caption = trick_names[play.trick];
            } else {
                c.dog(x, y, settings.character, happy_until > now ? 22 : assets::sit,
                      collection().equipped);
                if (fetching) {
                    int bx = 40, by = ground - 12;
                    if (touch_trace.active) {
                        const auto end = touch_trace.points[touch_trace.count - 1];
                        bx = end.x;
                        by = end.y;
                        c.line(std::clamp(bx, 145, l.w - 32) - 5, ground,
                               std::clamp(bx, 145, l.w - 32) + 5, ground, pink);
                    }
                    c.ball(bx, by);
                    if (now < gesture_hint_until && gesture_hint)
                        caption = gesture_hint;
                }
            }
            c.text(20, ground + 10, caption, mint, 1);
        }
        button(c, l.more(), active ? "STOP PLAYING" : "BACK TO YARD");
        c.text(16, l.h - 38,
               listening() ? "NOSE STILL ON / ALERTS INTERRUPT PLAY" : "SNIFFING PAUSED", muted, 1);
        c.text(16, l.h - 22,
               now < play.reward_after ? "BOND RECHARGING / PRACTICE STILL COUNTS"
                                       : "PRACTICE 3 TIMES TO UNLOCK NEXT TRICK",
               muted, 1);
        break;
    }
    case Screen::Home: {
        button(c, l.home_book(), "BOOK");
        if (follow.active && !l.portrait)
            button(c, l.home_follow(), "FOLLOW", true);
        button(c, l.home_watch(), "WATCH", tag_watch.armed);
        int stage_w = l.portrait ? 296 : 280, stage_h = l.portrait ? 226 : 192;
        c.box(12, 64, stage_w, stage_h, grid);
        int horizon = 64 + stage_h - 49;
        if (look().scene == 0) {
            for (int col = 0; col < 12; ++col) {
                int x = 22 + col * (stage_w - 20) / 12;
                int y = 72 + (col * 19 + (settings.reduced_animation ? 0 : int(now / 160))) % 80;
                for (int k = 0; k < 3; ++k)
                    c.rect(x, y + k * 7, 2, 3, k == 0 ? mint : grid);
            }
            for (int i = -4; i <= 4; ++i)
                c.line(12 + stage_w / 2, horizon,
                       std::clamp(12 + stage_w / 2 + i * stage_w / 4, 13, stage_w + 10),
                       64 + stage_h - 2, grid);
            for (int y = 0; y < 5; ++y)
                c.rect(13, horizon + y * y * 3, stage_w - 2, 1, grid);
        } else if (look().scene == 1) {
            // Original dog park: shaded grass, picket fence, agility hoop and toys.
            constexpr uint16_t lawns[] = {0x1945, 0x3146, 0xC6D1};
            constexpr uint16_t leaves[] = {0x32E9, 0x642A, 0x53A8};
            constexpr uint16_t tips[] = {0x4C0D, 0x958C, 0x85AC};
            const auto theme = look().theme;
            c.rect(13, horizon - 9, stage_w - 2, 64 + stage_h - horizon + 8, lawns[theme]);
            c.rect(stage_w - 55, 103, 16, 16, amber);
            // Canopies frame the dog, leaving its face and name unobstructed.
            for (int tx : {38, stage_w - 28}) {
                c.rect(tx - 3, 125, 7, horizon - 130, grid);
                c.rect(tx - 18, 114, 37, 21, leaves[theme]);
                c.rect(tx - 12, 103, 25, 12, leaves[theme]);
                c.rect(tx - 23, 121, 47, 9, leaves[theme]);
                c.rect(tx - 10, 107, 17, 6, tips[theme]);
            }
            for (int fy : {horizon - 41, horizon - 23})
                c.rect(14, fy, stage_w - 4, 3, muted);
            for (int fx = 20; fx < stage_w; fx += 19) {
                c.rect(fx + 1, horizon - 49, 3, 3, muted);
                c.rect(fx, horizon - 46, 5, 35, muted);
            }
            c.box(59, horizon - 61, 70, 19, amber);
            c.text(67, horizon - 55, "DOG PARK", ink, 1);
            // Stepped pixel hoop and supports, to the right of the hound.
            int hx = stage_w - 44, hy = horizon - 24;
            c.rect(hx - 18, hy, 3, 27, grid);
            c.rect(hx + 16, hy, 3, 27, grid);
            for (int side : {-1, 1}) {
                c.rect(hx - 10, hy + side * 18, 23, 4, amber);
                c.rect(hx - 17, hy + (side < 0 ? -14 : 12), 7, 6, amber);
                c.rect(hx + 13, hy + (side < 0 ? -14 : 12), 7, 6, amber);
            }
            c.rect(hx - 21, hy - 8, 4, 20, amber);
            c.rect(hx + 20, hy - 8, 4, 20, amber);
            // A hydrant, tennis ball, frisbee and little tufts of grass.
            c.rect(38, horizon - 15, 10, 24, pink);
            c.rect(36, horizon - 18, 14, 5, pink);
            c.rect(33, horizon - 8, 20, 6, pink);
            c.rect(35, horizon + 8, 17, 4, pink);
            c.rect(40, horizon - 11, 3, 12, ink);
            c.rect(66, horizon + 8, 8, 10, 0xCFA6);
            c.rect(64, horizon + 10, 12, 6, 0xCFA6);
            c.line(68, horizon + 9, 72, horizon + 16, ink);
            c.rect(stage_w - 51, horizon + 17, 23, 4, mint);
            c.rect(stage_w - 47, horizon + 15, 15, 2, ink);
            for (int gx : {25, 86, stage_w - 14}) {
                c.rect(gx, horizon + 17, 2, 5, leaves[theme]);
                c.rect(gx + 3, horizon + 14, 2, 7, leaves[theme]);
            }
        } else {
            c.rect(stage_w - 42, 104, 18, 18, amber);
            for (int i = 0; i < 8; ++i) {
                int bx = 16 + i * (stage_w - 8) / 8, bh = 37 + (i * 17) % 43;
                c.rect(bx, horizon - bh, 29, bh, grid);
                for (int wy = horizon - bh + 8; wy < horizon - 5; wy += 13)
                    for (int wx = 0; wx < 2; ++wx)
                        c.rect(bx + 6 + wx * 12, wy, 4, 5, i % 3 == 0 ? amber : muted);
            }
            c.rect(13, horizon, stage_w - 2, 3, muted);
            for (int x = 20; x < stage_w; x += 22)
                c.rect(x, horizon + 18, 12, 2, grid);
        }
        c.rect(20, 72, stage_w - 16, 21, panel);
        std::snprintf(text, sizeof(text), "%s / LV %u", settings.name.data(), pet.level());
        c.text(24, 78, text, mint, 1);
        c.box(stage_w - 58, 74, 64, 17, mint);
        c.text(stage_w - 40, 79, "PLAY", mint, 1);
        const auto snack = snack_pose();
        int frame = settings.reduced_animation ? 0 : int(now / 250) % 4;
        const char *state = "ON PATROL", *line = "ALL QUIET. GOOD COMPANY.";
        if (look().scene == 1)
            line =
                (now / 24000) % 2 ? "WHO BROUGHT THE TENNIS BALL?" : "GOOD NOSES. GREAT ZOOMIES.";
        else if (look().scene == 2)
            line = (now / 24000) % 2 ? "CITY LIGHTS. SHARP EARS." : "ROOFTOP WATCH, TAIL READY.";
        else if ((now / 24000) % 2)
            line = "I HEARD THAT. PROBABLY.";
        if (paused) {
            frame = 17 + (settings.reduced_animation ? 0 : int(now / 900) % 3);
            state = "SLEEPING";
            line = "RESTING MY NOSE.";
        } else if (snack.phase != SnackPhase::None) {
            frame = snack.frame;
            state = snack.phase == SnackPhase::Turn       ? "A NEW TREAT"
                    : snack.phase == SnackPhase::Approach ? "WALKING UP"
                    : snack.phase == SnackPhase::Chew     ? "CHOMP CHOMP"
                                                          : "HAPPY HOUND";
            line = snack.phase == SnackPhase::Happy       ? "GONE. THAT WAS DELICIOUS."
                   : meal_category == Category::FLIPPER   ? "DOLPHIN SNACK!"
                   : meal_category == Category::PINEAPPLE ? "PINEAPPLE SNACK!"
                                                          : "A CLUE AND A CHEW.";
        } else if (celebrating()) {
            frame = 22 + (settings.reduced_animation ? 0 : int(now / 160) % 3);
            state = "HAPPY HOUND";
            line = "BELLY FULL. TAIL GOING!";
        } else if (unlock_until > now) {
            frame = 22 + (settings.reduced_animation ? 0 : int(now / 166) % 3);
            state = "NEW OUTFIT!";
            line = "YOUR WARDROBE IS GROWING.";
        } else if (level_until > now) {
            frame = 22 + (settings.reduced_animation ? 0 : int(now / 166) % 3);
            state = "LEVEL UP!";
            line = "A LITTLE OLDER. STILL A PUP.";
        } else if (happy_until > now) {
            frame = (pets % 3 == 0 ? 11 : 22) + int(now / 166) % (pets % 3 == 0 ? 2 : 3);
            const char *reactions[] = {"EAR SCRITCHES!", "THAT IS THE SPOT.", "ONE MORE, PLEASE.",
                                       "TAIL WAGS FOR YOU."};
            state = "GOOD HOUND";
            line = play_progress().bond >= 700   ? "MY FAVORITE HUMAN. ALWAYS."
                   : play_progress().bond >= 350 ? "BEST BUDDIES. BOOP!"
                   : play_progress().bond >= 150 ? "YOU AND ME. GOOD TEAM."
                                                 : reactions[pets % 4];
        } else if (needs_care()) {
            frame = 20 + int(now / 1400) % 2;
            state = fullness() <= Pet::low_needs ? "HUNGRY" : "LOW SPIRITS";
            line = fullness() <= Pet::low_needs ? "A LITTLE SNACK, PLEASE?"
                                                : "COULD USE A SNACK AND A PAT.";
        } else if ((now / 15000) % 4 == 0 && (now / 4000) % 3 == 2) {
            frame = 11 + int(now / 450) % 2;
            state = "ALL EARS";
            line = "DID SOMEONE SAY WALK?";
        } else if ((now / 15000) % 4 == 1) {
            frame = 4 + int(now / 125) % 4;
            state = "PATROLLING";
        } else if ((now / 15000) % 4 == 2) {
            frame = 8 + int(now / 166) % 3;
            state = "SNIFFING";
            line = "NOSE DOWN. EARS UP.";
        } else if ((now / 15000) % 4 == 3) {
            frame = 17 + int(now / 500) % 3;
            state = "RESTING";
            line = "EVEN HOUNDS TAKE BREAKS.";
        }
        if (settings.reduced_animation && snack.phase == SnackPhase::None)
            frame =
                paused ? 17
                : (celebrating() || happy_until > now || level_until > now || unlock_until > now)
                    ? 22
                : needs_care() ? 20
                               : 0;
        int dog_x = 12 + (stage_w - 128) / 2, dog_y = 95 + (l.portrait ? 22 : 0);
        int food_x = stage_w - 30, food_y = dog_y + 68;
        if (celebrating() && !settings.reduced_animation)
            dog_y += 14 - celebration_jump();
        if (snack.phase == SnackPhase::Approach || snack.phase == SnackPhase::Chew)
            dog_x += (food_x - 124 - dog_x) * snack.approach / 100;
        if (snack.phase != SnackPhase::None && snack.phase != SnackPhase::Happy)
            c.food(food_x, food_y, meal_category, snack.bites);
        if (play.activity == PlayActivity::CameraTree) {
            const auto t = play.elapsed(now);
            const int tree_x = stage_w - 32, ground = dog_y + 120;
            c.camera_tree(tree_x, ground);
            const int start_x = 24, stop_x = tree_x - 150;
            int progress = t < 2400   ? int(t * 100 / 2400)
                           : t < 7400 ? 100
                                      : 100 - int((t - 7400) * 100 / 2600);
            if (settings.reduced_animation)
                progress = 100;
            dog_x = start_x + (stop_x - start_x) * progress / 100;
            const bool peeing = t >= 2400 && t < 7400;
            const int f =
                peeing ? assets::side_pee + (settings.reduced_animation ? 0 : int(t / 400) % 2)
                       : assets::side_walk + (settings.reduced_animation ? 0 : int(t / 140) % 4);
            c.posed_dog(dog_x, dog_y, settings.character, f, collection().equipped, t >= 2400);
            if (peeing) {
                for (int i = 0; i < 9; ++i) {
                    if (!settings.reduced_animation && (i + int(t / 150)) % 3 == 0)
                        continue;
                    c.rect(dog_x + 99 + i * 5, dog_y + 96 + (i * i) / 4, 4, 3, 0xFFE0);
                }
            }
            state = "POTTY BREAK";
            line = "YOUR FOOTAGE. MY REVIEW.";
        } else
            c.dog(dog_x, dog_y, settings.character, frame, collection().equipped);
        if (happy_until > now && play_progress().bond >= 50) {
            c.text(dog_x + 113, dog_y + 10, "!", pink, 2);
            c.rect(dog_x + 9, dog_y + 8, 4, 4, pink);
            c.rect(dog_x + 15, dog_y + 8, 4, 4, pink);
            c.rect(dog_x + 11, dog_y + 12, 6, 4, pink);
            c.rect(dog_x + 13, dog_y + 16, 2, 2, pink);
        }
        if (paused)
            for (int i = 0; i < 3; ++i) {
                int drift = settings.reduced_animation ? 0 : int(now / 250) % 12;
                c.text(dog_x + 89 + i * 13, dog_y + 27 - i * 13 - drift, "Z", mint, i == 2 ? 2 : 1);
            }
        if (snack.phase == SnackPhase::Chew && !settings.reduced_animation && snack.bites < 4) {
            int bounce = int(now / 160) % 3;
            uint16_t crumbs = meal_category == Category::FLIPPER ? mint : amber;
            c.rect(food_x + 3, food_y + 26 + bounce * 3, 3, 3, crumbs);
            c.rect(food_x + 12, food_y + 29 + bounce * 2, 2, 2, crumbs);
        }
        if ((speaking() || (look().speech && play.activity == PlayActivity::CameraTree)) &&
            !(l.portrait && follow.active)) {
            int by = 64 + stage_h - 23;
            c.box(20, by, stage_w - 16, 17, mint);
            c.rect(49, by - 4, 6, 5, mint);
            c.text(25, by + 5, line, mint, 1);
        }
        int sx = l.portrait ? 16 : 306, sy = l.portrait ? 304 : 72;
        c.text(sx, sy, state, mint, 2);
        if (look().compact) {
            std::snprintf(text, sizeof(text), "FULL %u / MOOD %u", fullness(), mood());
            c.text(sx, sy + 29, text, muted, 1);
            std::snprintf(text, sizeof(text), "STRONG %lu / LIKELY %lu",
                          static_cast<unsigned long>(counts[0]),
                          static_cast<unsigned long>(counts[1]));
            c.text(sx, sy + 42, demo ? "DEMO / COUNTS EXCLUDED" : "RECENT SIGNALS / 90S", muted, 1);
            c.text(sx, sy + 55, text, ink, 1);
            c.text(sx, sy + 70,
                   paused     ? "SNIFFING STOPPED"
                   : demo     ? "SYNTHETIC SIGHTINGS"
                   : scanning ? "LISTENING ONLY"
                              : "RADIO PAUSED",
                   mint, 1);
            if (!l.portrait) {
                c.text(sx, sy + 102, "LATEST SCENT", muted, 1);
                c.text(sx, sy + 117,
                       recent_count ? categories[size_t(recent[0].category)] : "NONE YET", ink, 1);
                c.text(sx, sy + 143, "TAP LOG FOR EVIDENCE", muted, 1);
            }
        } else {
            c.text(sx, sy + 27, "FULLNESS", muted, 1);
            c.rect(sx + 60, sy + 25, 92, 9, panel);
            c.rect(sx + 60, sy + 25, fullness() * 92 / 100, 9,
                   fullness() <= Pet::low_needs ? amber : mint);
            c.text(sx, sy + 45, "MOOD", muted, 1);
            c.rect(sx + 60, sy + 43, 92, 9, panel);
            c.rect(sx + 60, sy + 43, mood() * 92 / 100, 9, mood() <= Pet::low_needs ? amber : pink);
            std::snprintf(text, sizeof(text), "%lu STRONG", static_cast<unsigned long>(counts[0]));
            c.text(sx, sy + 72, text, ink, l.portrait ? 1 : 2);
            std::snprintf(text, sizeof(text), "%lu LIKELY", static_cast<unsigned long>(counts[1]));
            c.text(l.portrait ? sx + 148 : sx, sy + (l.portrait ? 72 : 94), text, ink,
                   l.portrait ? 1 : 2);
            if (l.portrait)
                c.text(sx, sy + 59, demo ? "DEMO / COUNTS EXCLUDED" : "RECENT SIGNALS / 90S", muted,
                       1);
            if (!l.portrait)
                c.text(sx, sy + 122,
                       demo       ? "SYNTHETIC SIGHTINGS"
                       : paused   ? "SNIFFING STOPPED"
                       : scanning ? "RECENT SIGNALS / 90S"
                                  : "RADIO PAUSED",
                       muted, 1);
            if (!l.portrait) {
                if (battery_level >= 0) {
                    std::snprintf(text, sizeof(text), "BAT %d%% / %d MV", battery_level,
                                  battery_millivolts);
                    c.text(sx, sy + 143, text, mint, 1);
                } else
                    c.text(sx, sy + 143,
                           paused ? "RADIOS STOPPED"
                           : ble  ? "BLE WINDOW"
                                  : "WI-FI WINDOW",
                           mint, 1);
            }
        }
        if (unlock_until > now) {
            c.rect(20, 64 + stage_h - 23, stage_w - 16, 16, panel);
            std::snprintf(text, sizeof(text), "UNLOCKED: %s", outfit_names[unlocked_outfit]);
            c.text(25, 64 + stage_h - 19, text, amber, 1);
        }
        if (home_notice()[0])
            c.text(12, l.h - 58, home_notice(), amber, 1);
        else if (snoozed_until() > now) {
            std::snprintf(text, sizeof(text), "ALERTS SNOOZED / %llu MIN LEFT",
                          static_cast<unsigned long long>((snoozed_until() - now + 59999) / 60000));
            c.text(12, l.h - 58, text, amber, 1);
        }
        if (follow.active && l.portrait)
            button(c, l.home_follow(), "FOLLOW", true);
        button(c, l.sniff(), paused ? "START SNIFFING" : "STOP SNIFFING", paused);
        if (warning || alert_until > now) {
            const auto &d = alert_detection;
            // Every home alert leaves the hound and sniffing control visible.
            int x = l.portrait ? 12 : 302, y = l.portrait ? 302 : 66;
            int w = l.portrait ? 296 : 166, h = l.portrait ? 90 : 158;
            c.box(x, y, w, h, pink);
            c.rect(x + 1, y + 1, w - 2, 24, pink);
            c.text(x + 10, y + 9, warning ? "POSSIBLE FOLLOWING" : "NEW SCENT", bg, 1);
            c.text(x + 10, y + 34, categories[size_t(warning ? warning->category : d.category)],
                   ink, l.portrait ? 2 : 1);
            if (warning)
                std::snprintf(
                    text, sizeof(text), "%llu MIN / SAME ID",
                    static_cast<unsigned long long>((warning->last - warning->first) / 60000));
            else
                std::snprintf(text, sizeof(text), "%s / %u", badge(d.score), d.score);
            c.text(x + 10, y + 56, text, amber, 1);
            if (!warning) {
                if (displayed_identity)
                    std::snprintf(text, sizeof(text), "ID %08lX",
                                  static_cast<unsigned long>(displayed_identity >> 32));
                else
                    std::snprintf(text, sizeof(text), "ID UNAVAILABLE");
                c.text(x + 10, y + 74, text, mint, 1);
            }
            if (!l.portrait)
                c.wrap(x + 10, y + (warning ? 75 : 88),
                       warning                      ? "Repeated tag presence. Movement unconfirmed."
                       : d.rule_count && d.rules[0] ? d.rules[0]->reason
                                                    : "Observation received",
                       23, muted, 1, warning ? 4 : 3);
            else if (warning)
                c.text(x + 10, y + h - 16,
                       warning  ? "PRESENCE CLUE"
                       : d.demo ? "DEMO / TAP TO DISMISS"
                                : "TAP TO DISMISS",
                       mint, 1);
            button(c, l.quiet(), warning ? "REVIEW TAG" : "SNOOZE / IGNORE", true);
        }
        break;
    }
    case Screen::WatchProgress: {
        button(c, {l.w - 108, 32, 96, 25}, "CONTROLS");
        const unsigned count = watch_count(), pages = std::max(1U, (count + 3) / 4);
        const unsigned page = std::min(watch_page, pages - 1);
        unsigned index = 0;
        for (size_t slot = 0; slot < tag_watch.entries.size(); ++slot) {
            const auto &entry = tag_watch.entries[slot];
            if (!entry.fresh(now) || !watch_eligible(entry))
                continue;
            const unsigned item = index++;
            if (item / 4 != page)
                continue;
            const auto r = l.detector(item % 4);
            c.box(r.x, r.y, r.w, r.h, entry.ready(now) ? amber : grid);
            std::snprintf(text, sizeof(text), "%s / %02u", categories[size_t(entry.category)],
                          unsigned(slot + 1));
            c.text(r.x + 10, r.y + 5, text, ink, l.portrait ? 1 : 2);
            if (entry.acknowledged)
                std::snprintf(text, sizeof(text), "ACK");
            else
                std::snprintf(text, sizeof(text), "%u", entry.score);
            c.text(r.x + r.w - 30, r.y + 5, text, mint, 1);
            const auto seconds = std::min<uint64_t>(600, (entry.last - entry.first) / 1000);
            std::snprintf(text, sizeof(text), "%02llu:%02llu/10:00 %u/8 MIN  SEEN %llus",
                          static_cast<unsigned long long>(seconds / 60),
                          static_cast<unsigned long long>(seconds % 60),
                          std::min<unsigned>(8, entry.minutes),
                          static_cast<unsigned long long>((now - entry.last) / 1000));
            c.text(r.x + 10, r.y + (l.portrait ? 25 : 24), text, muted, 1);
            if (l.portrait)
                c.text(r.x + 10, r.y + 44,
                       entry.acknowledged ? "ACKNOWLEDGED / QUIET UNTIL A GAP"
                       : entry.ready(now) ? "QUALIFIED / REVIEW IN CONTROLS"
                                          : "BUILDING A CONTINUOUS WINDOW",
                       mint, 1);
        }
        if (!count) {
            c.text(16, 90, tag_watch.armed ? "NO TAG TIMER YET" : "TRAVEL WATCH IS OFF", mint, 2);
            c.wrap(16, 122, watch_hint(), l.portrait ? 24 : 36, muted, 1, 3);
            c.wrap(16, l.portrait ? 200 : 164,
                   "An ordinary scent alert needs one sighting. Watch needs the same identity for "
                   "ten minutes.",
                   l.portrait ? 24 : 54, muted, 1, 4);
        }
        button(c, l.confirm(false), "BACK TO HOUND");
        std::snprintf(text, sizeof(text), "NEXT / %u OF %u", page + 1, pages);
        button(c, l.confirm(true), text);
        c.text(16, l.h - 34, watch_hint(), mint, 1);
        std::snprintf(text, sizeof(text), "RESETS GAP %lu / FILTER %lu / CLOCK %lu",
                      static_cast<unsigned long>(std::min<uint32_t>(999, tag_watch.gap_resets)),
                      static_cast<unsigned long>(std::min<uint32_t>(999, tag_watch.filter_resets)),
                      static_cast<unsigned long>(std::min<uint32_t>(999, tag_watch.clock_skips)));
        c.text(16, l.h - 20, text, muted, 1);
        break;
    }
    case Screen::TagWatch: {
        button(c, {l.w - 150, 32, 78, 25}, "STATUS");
        c.text(l.w - 66, 44, tag_watch.armed ? "ARMED" : "OFF", tag_watch.armed ? mint : muted, 1);
        button(c, l.row(0), tag_watch.armed ? "END TRAVEL WATCH" : "START TRAVEL WATCH",
               tag_watch.armed);
        button(c, l.row(1),
               settings.reduced_animation ? "RED WARNING: STEADY / REDUCED"
               : tag_watch.flash          ? "RED WARNING: SLOW FLASH"
                                          : "RED WARNING: STEADY");
        const auto *target = tag_watch.find(watch_review);
        const bool reviewable = target && target->ready(now) && watch_eligible(*target);
        if (reviewable)
            std::snprintf(text, sizeof(text), "ACK: %s", categories[size_t(target->category)]);
        else
            std::snprintf(text, sizeof(text),
                          warning ? "REVIEW NEXT WARNING" : "NO WARNING TO ACKNOWLEDGE");
        button(c, l.row(2), text, reviewable);
        button(c, l.row(3), reviewable ? "IGNORE THIS TAG" : "IGNORE: NO TAG SELECTED");
        button(c, l.row(4), "BACK TO HOUND");
        button(c, l.more(), snoozed_until() > now ? "RESUME ALERTS" : "SNOOZE ALERTS: 15 MIN");
        c.text(16, l.h - 34, "STATUS SHOWS EACH TAG TIMER AND RESTARTS", muted, 1);
        c.text(16, l.h - 20,
               notice[0] ? notice.data()
               : demo    ? "DEMO ONLY / WATCH RESETS ON EXIT"
                         : "START WHEN TRAVELLING / RESETS AT REBOOT",
               mint, 1);
        break;
    }
    case Screen::Display: {
        std::snprintf(text, sizeof(text), "BRIGHTNESS: %u", settings.brightness);
        button(c, l.row(0), text);
        button(c, l.row(1), look().inverted ? "PANEL INVERSION: ON" : "PANEL INVERSION: OFF",
               look().inverted);
        button(c, l.row(2), settings.reduced_animation ? "ANIMATION: REDUCED" : "ANIMATION: FULL");
        button(c, l.row(3), "COLOR / TOUCH TEST");
        button(c, l.row(4), "SCREEN SAVER / TIMEOUTS");
        button(c, l.more(), "BACK TO SETTINGS", true);
        c.text(16, l.h - 34, "INVERSION CHANGES THE PANEL COLOR POLARITY", muted, 1);
        c.text(16, l.h - 20,
               demo ? "DEMO INVERSION / NOT SAVED" : "SAVED AUTOMATICALLY / DEFAULT OFF", mint, 1);
        break;
    }
    case Screen::IdleDisplay: {
        const uint8_t minutes[] = {look().dim_minutes, look().saver_minutes, look().off_minutes};
        constexpr const char *labels[] = {"DIM AFTER", "BOUNCE AFTER", "SCREEN OFF AFTER"};
        for (int i = 0; i < 3; ++i) {
            if (minutes[i])
                std::snprintf(text, sizeof(text), "%s: %u MIN", labels[i], minutes[i]);
            else
                std::snprintf(text, sizeof(text), "%s: NEVER", labels[i]);
            button(c, l.row(i), text);
        }
        button(c, l.row(3), "PREVIEW BOUNCING HOUND");
        button(c, l.row(4), "BACK TO DISPLAY");
        button(c, l.more(), "BACK TO HOUND", true);
        c.text(16, l.h - 34, "TRAVEL WATCH ALWAYS BLOCKS SCREEN OFF", mint, 1);
        c.text(16, l.h - 20, "IDLE TIME / SCANNING AND LOGGING CONTINUE", muted, 1);
        break;
    }
    case Screen::Appearance: {
        std::snprintf(text, sizeof(text), "THEME: %s", theme_names[look().theme]);
        button(c, l.row(0), text);
        std::snprintf(text, sizeof(text), "SCENE: %s", scene_names[look().scene]);
        button(c, l.row(1), text);
        std::snprintf(text, sizeof(text), "SPEECH: %s", speech_names[look().speech]);
        button(c, l.row(2), text);
        button(c, l.row(3), look().compact ? "PATROL PANEL: COMPACT" : "PATROL PANEL: DETAILED");
        button(c, l.row(4), "BACK TO SETTINGS");
        button(c, l.more(), "PREVIEW ON HOUND", true);
        c.text(16, l.h - 34,
               demo ? "DEMO APPEARANCE / SESSION ONLY" : "LOOK SAVED FOR YOUR NEXT PATROL", muted,
               1);
        c.text(16, l.h - 20, "LESS MOTION: SETTINGS / ANIMATION REDUCED", muted, 1);
        break;
    }
    case Screen::Follow: {
        const auto status = signal();
        const bool fresh = status == ScentSignal::Fresh;
        const char *labels[] = {"NO SCENT SELECTED", "SNIFFING PAUSED",    "WAITING FOR SIGNAL",
                                "LIVE RECEPTION",    "WAITING FOR REPEAT", "SIGNAL LOST"};
        c.text(16, 72, labels[int(status)], fresh ? mint : amber, 2);
        if (follow.active) {
            std::snprintf(text, sizeof(text), "%s / %s%s", categories[size_t(follow.category)],
                          follow.radio == Radio::Ble ? "BLE" : "WI-FI",
                          follow.demo ? " / DEMO" : "");
            c.text(16, 96, text, muted, 1);
            if (follow.received) {
                std::snprintf(text, sizeof(text), "%s %d DBM", fresh ? "RSSI" : "LAST",
                              follow.rssi);
                c.text(16, 116, text, fresh ? ink : muted, 2);
                std::snprintf(text, sizeof(text), "LAST SEEN %llus AGO",
                              static_cast<unsigned long long>(
                                  now >= follow.last_ms ? (now - follow.last_ms) / 1000 : 0));
                c.text(16, 139, text, muted, 1);
            } else
                c.text(16, 121, "AWAITING A NEW READING", muted, 1);
            int delta = follow.trend(now);
            c.text(16, 158,
                   !fresh        ? "NO FRESH TREND"
                   : delta >= 4  ? "SIGNAL RISING"
                   : delta <= -4 ? "SIGNAL FALLING"
                                 : "STEADY / MORE SAMPLES NEEDED",
                   mint, 1);
            int gx = 16, gy = l.portrait ? 185 : 181;
            int gw = l.portrait ? 288 : 292, gh = l.portrait ? 72 : 37;
            c.box(gx, gy, gw, gh);
            // Fixed 30-second axis; stale history ages out and gaps stay disconnected.
            for (size_t i = 0; i < follow.count; ++i) {
                auto point = [&](const FollowScent::Sample &a) {
                    return display::Point{
                        gx + gw - 3 - int((now - a.ms) * (gw - 6) / 30000),
                        gy + gh - 3 - (std::clamp(int(a.rssi), -100, -30) + 100) * (gh - 6) / 70};
                };
                const auto &a = follow.history[i];
                if (now < a.ms || now - a.ms >= 30000)
                    continue;
                auto p = point(a);
                c.rect(p.x, p.y, 2, 2, fresh ? mint : muted);
                if (i && a.ms - follow.history[i - 1].ms <= 5000 &&
                    now - follow.history[i - 1].ms < 30000) {
                    auto q = point(follow.history[i - 1]);
                    c.line(q.x, q.y, p.x, p.y, fresh ? mint : muted);
                }
            }
            int frame = status == ScentSignal::Paused ? 17
                        : !fresh                      ? 8
                        : follow.rssi >= -55          ? 22
                        : follow.rssi >= -75          ? 4
                                                      : 8;
            if (!settings.reduced_animation)
                frame += int(now / (fresh ? 200 : 700)) % 3;
            int dx = l.portrait ? 96 : 330, dy = l.portrait ? 270 : 94;
            c.dog(dx, dy, settings.character, frame, collection().equipped);
            if (status == ScentSignal::Paused)
                c.text(dx + 90, dy + 12, "ZZZ", mint, 1);
            c.text(16, l.portrait ? 267 : 224, "30S HISTORY / -100 TO -30 DBM", muted, 1);
        } else
            c.wrap(16, 110, "Open a sighting in the log, then tap Follow Scent.",
                   l.portrait ? 24 : 36, muted, 2);
        button(c, l.confirm(false), "BACK TO HOUND");
        button(c, l.confirm(true), "STOP FOLLOWING", true);
        c.text(16, l.h - 38, "RECEPTION ONLY / NO DIRECTION OR DISTANCE", amber, 1);
        c.text(16, l.h - 23, "ADDRESS CHANGES REQUIRE A NEW SELECTION", muted, 1);
        break;
    }
    case Screen::Coverage: {
        const int page = std::clamp(coverage_page, 0, int(std::size(coverage_guide)) - 1);
        const auto &guide = coverage_guide[page];
        c.text(16, 78, guide.heading, mint, 2);
        c.wrap(16, 112, guide.summary, l.portrait ? 24 : 37, ink, 2);
        c.wrap(16, l.portrait ? 244 : 186, guide.detail, l.portrait ? 48 : 74, muted, 1);
        button(c, l.confirm(false), "BACK TO BOOK");
        button(c, l.confirm(true), "NEXT");
        std::snprintf(text, sizeof(text), "PAGE %d OF %u / PASSIVE CLUES", page + 1,
                      unsigned(std::size(coverage_guide)));
        c.text(16, l.h - 33, text, amber, 1);
        break;
    }
    case Screen::ScentBook: {
        std::snprintf(text, sizeof(text), "%u/19 FOUND", collection().discoveries());
        c.text(l.w - 88, 46, text, mint, 1);
        for (int i = 0; i < 6 && book_page * 6 + i < int(category_count); ++i) {
            int index = book_page * 6 + i;
            const auto &entry = collection().scents[index];
            auto r = l.book(i);
            c.box(r.x, r.y, r.w, r.h, entry.observations ? mint : grid);
            c.food(r.x + (r.w - 40) / 2, r.y + 5, Category(index));
            c.text(r.x + 7, r.y + 46, categories[index], entry.observations ? ink : muted, 1);
            std::snprintf(text, sizeof(text), entry.observations ? "SEEN %lu" : "NOT SEEN YET",
                          static_cast<unsigned long>(entry.observations));
            c.text(r.x + 7, r.y + 60, text, entry.observations ? mint : muted, 1);
        }
        button(c, l.confirm(false), "BACK");
        std::snprintf(text, sizeof(text), "NEXT / %d OF 4", book_page + 1);
        button(c, l.confirm(true), text);
        button(c, l.book_coverage(), "COVERAGE / WHAT HOUND CAN HEAR");
        break;
    }
    case Screen::ScentCard: {
        const auto index = std::clamp(scent_index, 0, int(category_count) - 1);
        const auto &entry = collection().scents[index];
        c.food(16, 70, Category(index));
        c.text(70, 75, categories[index], mint, 2);
        c.text(70, 98,
               scent_page == 0   ? "FIELD GUIDE"
               : scent_page == 1 ? "YOUR DISCOVERIES"
                                 : "LATEST EVIDENCE",
               muted, 1);
        if (scent_page == 0) {
            c.wrap(16, 120, scent_guide[index].about, l.portrait ? 46 : 72, ink, 1);
            c.text(16, 171, "WHAT THIS CANNOT TELL YOU", amber, 1);
            c.wrap(16, 190, scent_guide[index].caution, l.portrait ? 46 : 72, muted, 1);
        } else if (scent_page == 1) {
            std::snprintf(text, sizeof(text), "OBSERVATIONS: %lu / NOT UNIQUE DEVICES",
                          static_cast<unsigned long>(entry.observations));
            c.text(16, 120, text, ink, 1);
            std::snprintf(text, sizeof(text), "LAST: %u / BEST: %u / %s", entry.last_score,
                          entry.best_score,
                          entry.observations ? badge(entry.best_score) : "NOT SEEN");
            c.text(16, 141, text, mint, 1);
            char date[24];
            format_utc(entry.first_utc, date);
            std::snprintf(text, sizeof(text), "FIRST: %s", date[0] ? date : "TIME NOT SET");
            c.text(16, 164, text, ink, 1);
            format_utc(entry.last_utc, date);
            std::snprintf(text, sizeof(text), "LAST:  %s", date[0] ? date : "TIME NOT SET");
            c.text(16, 185, text, ink, 1);
            c.text(16, 215,
                   demo ? "DEMO DISCOVERIES / SESSION ONLY" : "TIMES USE MANUAL UTC WHEN AVAILABLE",
                   muted, 1);
        } else {
            const Detection *latest = nullptr;
            for (size_t i = 0; i < recent_count; ++i)
                if (int(recent[i].category) == index && recent[i].demo == demo) {
                    latest = &recent[i];
                    break;
                }
            if (latest) {
                std::snprintf(text, sizeof(text), "%s / %u / %s", badge(latest->score),
                              latest->score, latest->radio == Radio::Ble ? "BLE" : "WI-FI");
                c.text(16, 120, text, amber, 1);
                c.wrap(16, 139,
                       latest->rule_count && latest->rules[0] ? latest->rules[0]->reason
                                                              : "No rule detail received.",
                       l.portrait ? 46 : 72, ink, 1);
                for (unsigned i = 0; i < latest->rule_count && i < latest->rules.size(); ++i)
                    if (latest->rules[i])
                        c.text(16, 174 + i * 13, latest->rules[i]->id, muted, 1);
            } else
                c.wrap(16, 124,
                       "No evidence in the recent log for this category. Discovery totals stay "
                       "saved; live evidence is held only for recent observations.",
                       l.portrait ? 44 : 68, muted, 1);
        }
        button(c, l.confirm(false), "BACK TO BOOK");
        const char *next[] = {"STATS", "EVIDENCE", "GUIDE"};
        button(c, l.confirm(true), next[scent_page]);
        break;
    }
    case Screen::Wardrobe: {
        bool unlocked = collection().unlocked & (1U << wardrobe_index);
        int dog_x = l.portrait ? 96 : 176;
        c.dog(dog_x, 68, settings.character, settings.reduced_animation ? 0 : int(now / 250) % 4,
              wardrobe_index);
        button(c, {12, 96, 44, 50}, "PREV");
        button(c, {l.w - 56, 96, 44, 50}, "NEXT");
        c.text((l.w - int(std::strlen(outfit_names[wardrobe_index])) * 12) / 2, 197,
               outfit_names[wardrobe_index], unlocked ? mint : muted, 2);
        std::snprintf(text, sizeof(text), "%s / XP %lu / SCENTS %u",
                      unlocked ? "UNLOCKED" : outfit_goals[wardrobe_index],
                      static_cast<unsigned long>(demo ? preview_xp : pet.xp),
                      collection().discoveries());
        c.text(16, 219, text, unlocked ? mint : amber, 1);
        if (l.portrait) {
            c.wrap(24, 260, "Preview any outfit. Earn XP and discover scents to unlock more gear.",
                   23, muted, 2);
            c.text(24, 351, demo ? "DEMO REWARDS ARE SESSION ONLY" : "OUTFITS FIT EVERY HOUND",
                   mint, 1);
        }
        button(c, l.confirm(false), "BACK");
        button(c, l.confirm(true),
               !unlocked                                 ? "LOCKED"
               : collection().equipped == wardrobe_index ? "WEARING"
                                                         : "WEAR",
               unlocked);
        break;
    }
    case Screen::AlertActions:
        button(c, l.row(0), "SNOOZE ALL: 5 MIN");
        button(c, l.row(1), "SNOOZE ALL: 15 MIN");
        button(c, l.row(2), "SNOOZE ALL: 60 MIN");
        std::snprintf(text, sizeof(text),
                      displayed_ignored ? "ALREADY IGNORED: %s" : "IGNORE THIS %s",
                      categories[size_t(action_detection.category)]);
        button(c, l.row(3), text);
        button(c, l.row(4), "RESUME SNOOZED ALERTS");
        if (displayed_identity)
            std::snprintf(text, sizeof(text), "ID %08lX / %s",
                          static_cast<unsigned long>(displayed_identity >> 32),
                          displayed_ignored ? "IGNORED" : "NOT IGNORED");
        else
            std::snprintf(text, sizeof(text), "ID UNAVAILABLE");
        c.text(16, l.h - 34, notice[0] ? notice.data() : text, amber, 1);
        button(c, l.more(), play_return_screen != Screen::Home ? "BACK TO PLAY" : "BACK TO HOUND");
        c.text(16, l.h - 21,
               action_detection.category == Category::SAMSUNG_TAG
                   ? (samsung_identity(action_detection) ? "IGNORES BROADCAST ID / ID CAN CHANGE"
                                                         : "IGNORES RADIO ID / ID CAN CHANGE")
                   : "IGNORES CURRENT RADIO ID / ID CAN CHANGE",
               muted, 1);
        break;
    case Screen::IgnoreBackup:
        button(c, l.row(0), backup_pending ? "BACKUP REQUEST PENDING" : "BACK UP IGNORES NOW");
        c.text(16, l.portrait ? 148 : 112, ignore_backup_message(), mint, 1);
        if (sd_checking)
            std::snprintf(text, sizeof(text), "CHECKED %lu RECORDS / %lu FILES",
                          static_cast<unsigned long>(sd_checked_rows),
                          static_cast<unsigned long>(sd_checked_files));
        else
            std::snprintf(text, sizeof(text), "%lu ENTRIES IN LAST SD BACKUP",
                          static_cast<unsigned long>(ignore_backup_count));
        c.text(16, l.portrait ? 169 : 132, demo ? "DEMO LIST STAYS IN MEMORY" : text, muted, 1);
        c.wrap(16, l.portrait ? 205 : 158,
               "Ignores stay saved on this Hound without a card. SD keeps a recovery copy and "
               "updates when your list changes.",
               l.portrait ? 44 : 70, ink, 1);
        c.text(16, l.h - 110, notice.data(), amber, 1);
        button(c, l.more(), "BACK TO IGNORED SCENTS");
        break;
    case Screen::Ignored: {
        const unsigned page = std::min(unsigned(std::max(0, ignored_page)), ignored_pages() - 1);
        for (int i = 0; i < 4; ++i) {
            const auto slot = ignored_slot(page * 4 + i);
            const bool used = slot < collection().ignored.size();
            auto r = l.detector(i);
            c.box(r.x, r.y, r.w, r.h, used ? mint : grid);
            if (used)
                std::snprintf(text, sizeof(text), "%s / ENTRY %02u",
                              categories[size_t(collection().ignored[slot].category)],
                              unsigned(slot + 1));
            else
                std::snprintf(text, sizeof(text), "NO MORE IGNORED SCENTS");
            c.text(r.x + 8, r.y + 6, text, used ? ink : muted, 1);
            c.text(r.x + 8, r.y + (l.portrait ? 34 : 23),
                   used ? "TAP TO RESTORE THIS SCENT'S ALERTS" : "ADD FROM A SCENT'S IGNORE MENU",
                   muted, 1);
        }
        button(c, l.confirm(false), "BACK");
        std::snprintf(text, sizeof(text), "NEXT / %u OF %u", page + 1, ignored_pages());
        button(c, l.confirm(true), text);
        const auto count = collection().ignored_count();
        std::snprintf(text, sizeof(text), "%u / %u USED", count, unsigned(ignore_capacity));
        c.text(16, l.h - 40, text, ink, 1);
        std::snprintf(text, sizeof(text), "%u FREE", unsigned(ignore_capacity) - count);
        c.text(16, l.h - 24, text, mint, 1);
        button(c, {l.w - 148, l.h - 42, 136, 30}, "SD BACKUP");
        break;
    }
    case Screen::Log:
        if (!recent_count)
            c.wrap(
                16, 100,
                "No matching signals observed. Devices can be missed. See Scent Book / Coverage.",
                l.portrait ? 24 : 37);
        for (size_t i = 0; i < 4 && size_t(log_page * 4) + i < recent_count; ++i) {
            const auto &d = recent[log_page * 4 + i];
            auto r = l.log(i);
            c.box(r.x, r.y, r.w, r.h);
            c.text(r.x + 10, r.y + 8, categories[size_t(d.category)], ink, 2);
            std::snprintf(text, sizeof(text), "%s %u / %s%s", badge(d.score), d.score,
                          d.radio == Radio::Ble ? "BLE" : "WI-FI", d.demo ? " / DEMO" : "");
            c.text(r.x + 10, r.y + (l.portrait ? 36 : 26), text, mint, 1);
        }
        std::snprintf(text, sizeof(text), "NEXT PAGE / %d OF %u", log_page + 1,
                      unsigned(std::max<size_t>(1, (recent_count + 3) / 4)));
        button(c, l.more(), text);
        break;
    case Screen::Detectors:
        for (int i = 0; i < 4; ++i) {
            int index = detector_page * 4 + i;
            if (index >= int(category_count))
                break;
            bool enabled = settings.enabled_categories & (1U << index), verified = false;
            for (auto &r : production_rules)
                if (int(r.category) == index)
                    verified = true;
            auto r = l.detector(i);
            c.box(r.x, r.y, r.w, r.h);
            c.text(r.x + 10, r.y + 5, categories[index], ink, 2);
            c.text(r.x + 10, r.y + (l.portrait ? 36 : 26),
                   verified ? (enabled ? "RULES LOADED / ENABLED" : "DISABLED")
                            : "EXPERIMENTAL / NO LIVE RULE",
                   verified ? mint : muted, 1);
        }
        std::snprintf(text, sizeof(text), "NEXT PAGE / %d OF 5", detector_page + 1);
        button(c, l.more(), text);
        break;
    case Screen::Alerts:
        for (int i = 0; i < 4; ++i) {
            int index = alert_page * 4 + i;
            if (index >= int(category_count))
                break;
            bool enabled = settings.alert_categories & (1U << index), verified = false;
            for (auto &rule : production_rules)
                if (int(rule.category) == index)
                    verified = true;
            auto r = l.detector(i);
            c.box(r.x, r.y, r.w, r.h, enabled ? mint : grid);
            c.text(r.x + 10, r.y + 5, categories[index], ink, 2);
            c.text(r.x + r.w - 47, r.y + 5, enabled ? "ON" : "OFF", enabled ? mint : muted, 2);
            c.text(r.x + 10, r.y + (l.portrait ? 36 : 26),
                   verified ? "ALERT OUTPUTS / LOG KEPT" : "DEMO ONLY / NO LIVE RULE", muted, 1);
        }
        std::snprintf(text, sizeof(text), "NEXT PAGE / %d OF 5", alert_page + 1);
        button(c, l.more(), text);
        break;
    case Screen::Settings: {
        if (settings_page == 0)
            button(c, {l.w - 170, 32, 108, 25}, "TAG WATCH", tag_watch.armed);
        constexpr const char *groups[] = {"HOUND", "DISPLAY",     "ALERTS",
                                          "DATA",  "MAINTENANCE", "TOOLS"};
        c.text(l.w - 12 - int(std::strlen(groups[settings_page])) * 6, 44, groups[settings_page],
               mint, 1);
        for (int i = 0; i < 5; ++i) {
            const char *label = "";
            if (settings_page == 0) {
                const char *labels[] = {
                    "DOG WARDROBE", "ATMOSPHERE", "PLAY TOGETHER", "IGNORED SCENTS",
                    snoozed_until() > now ? "RESUME ALERTS" : "SNOOZE ALERTS: 15 MIN"};
                label = labels[i];
            } else if (settings_page == 1) {
                switch (i) {
                case 0:
                    label = settings.rotation_locked ? "ROTATION LOCK: ON" : "ROTATION LOCK: OFF";
                    break;
                case 1:
                    label = settings.portrait ? "VIEW: PORTRAIT" : "VIEW: LANDSCAPE";
                    break;
                case 2:
                    label = "DISPLAY OPTIONS";
                    break;
                case 3:
                    label = settings.reduced_animation ? "ANIMATION: REDUCED" : "ANIMATION: FULL";
                    break;
                case 4:
                    label = "ALERT TYPES";
                    break;
                }
            } else if (settings_page == 2) {
                const char *labels[] = {
                    "SOUND AND VIBRATION",
                    settings.threshold == 80   ? "ALERTS: HIGH"
                    : settings.threshold == 50 ? "ALERTS: MED/HIGH"
                                               : "ALERTS: ALL",
                    settings.region == 0 ? "REGION: US" : "REGION: EU",
                    settings.low_feeding ? "LOW FEEDING: ON" : "LOW FEEDING: OFF",
                    settings.ibeacon_alerts ? "IBEACON ALERTS: ON" : "IBEACON ALERTS: OFF"};
                label = labels[i];
            } else if (settings_page == 3) {
                const char *labels[] = {settings.research ? "PRIVACY: RESEARCH"
                                                          : "PRIVACY: PRIVATE",
                                        "EXPORT HISTORY", "EJECT SD", "DEMO MODE", "DIAGNOSTICS"};
                label = labels[i];
            } else if (settings_page == 5) {
                const char *labels[] = {"SET UTC TIME", "BATTERY SETUP", "CLEAR SD LOGS",
                                        "SELF TEST", "EXPORT HISTORY"};
                label = labels[i];
            } else {
                const char *labels[] = {"CALIBRATE TOUCH", "RESET PROGRESS", "CHANGE HOUND",
                                        "DISPLAY SETTINGS", "BACK TO PATROL"};
                label = labels[i];
            }
            auto r = l.row(i);
            bool export_row = (settings_page == 3 && i == 1) || (settings_page == 5 && i == 4);
            if (export_row && export_status != ExportStatus::Idle) {
                export_message(text);
                auto color = export_status == ExportStatus::Complete ? mint : amber;
                c.box(r.x, r.y, r.w, r.h, color);
                c.text(r.x + (r.w - 14 * 6) / 2, r.y + 4, "EXPORT HISTORY", ink, 1);
                int scale = int(std::strlen(text)) * 12 + 20 <= r.w ? 2 : 1;
                c.text(r.x + (r.w - int(std::strlen(text)) * 6 * scale) / 2,
                       r.y + r.h - 3 - 7 * scale, text, color, scale);
            } else if (settings_page == 3 && i == 2 && eject_status != EjectStatus::Idle) {
                const char *message = eject_message();
                auto color = eject_status == EjectStatus::Safe ? mint : amber;
                c.box(r.x, r.y, r.w, r.h, color);
                c.text(r.x + (r.w - 8 * 6) / 2, r.y + 4, "EJECT SD", ink, 1);
                int scale = int(std::strlen(message)) * 12 + 20 <= r.w ? 2 : 1;
                c.text(r.x + (r.w - int(std::strlen(message)) * 6 * scale) / 2,
                       r.y + r.h - 3 - 7 * scale, message, color, scale);
            } else
                button(c, r, label, settings_page == 1 && i == 0);
            if (settings_page == 1 && i == 1 && settings.rotation_locked)
                c.text(r.x + r.w - 52, r.y + (r.h - 7) / 2, "LOCKED", muted, 1);
        }
        std::snprintf(text, sizeof(text), "MORE: %s / %d OF 6", groups[(settings_page + 1) % 6],
                      settings_page + 1);
        button(c, l.more(), text);
        break;
    }
    case Screen::Clock:
        c.text(16, 68, "UTC YYYYMMDDHHMM - TAP VALUE TO DELETE", muted, 1);
        c.text(16, 88, clock_input.data(), mint, 2);
        for (int i = 0; i < 10; ++i) {
            char digit[] = {char('0' + i), 0};
            button(c, {16 + (i % 5) * (l.w - 32) / 5, 120 + (i / 5) * 48, (l.w - 32) / 5 - 4, 44},
                   digit);
        }
        c.text(16, 222, notice[0] ? notice.data() : "MANUAL TIME RESETS AFTER POWER LOSS",
               notice[0] ? amber : muted, 1);
        button(c, l.confirm(false), "CANCEL");
        button(c, l.confirm(true), "SET TIME", true);
        break;
    case Screen::Battery:
        for (int i = 0; i < 5; ++i) {
            if (i == 0)
                std::snprintf(text, sizeof(text), "CALIBRATION POINT: %d OF 3", battery_point + 1);
            if (i == 1)
                std::snprintf(text, sizeof(text), "LESS / %u MV / MORE",
                              battery_cal.millivolts[battery_point]);
            if (i == 2)
                std::snprintf(text, sizeof(text), "CAPTURE ADC %d / SAVED %u", battery_adc,
                              battery_cal.adc[battery_point]);
            if (i == 3)
                std::snprintf(text, sizeof(text), "BATTERY MODE: %s",
                              battery_cal.enabled          ? "ON"
                              : valid_battery(battery_cal) ? "OFF"
                                                           : "NEEDS 3 POINTS");
            if (i == 4)
                std::snprintf(text, sizeof(text), "CLEAR CALIBRATION");
            button(c, l.row(i), text, i == battery_point);
        }
        button(c, l.more(), "BACK / MEASURE WITH METER");
        break;
    case Screen::ClearWarning:
        c.wrap(16, 85,
               "Permanently delete all observation logs from the SD card? Exports and hound "
               "progress remain.",
               l.portrait ? 24 : 37);
        button(c, l.confirm(false), "CANCEL");
        button(c, l.confirm(true), "DELETE LOGS");
        break;
    case Screen::Feedback:
        button(c, l.row(0),
               !settings.sound        ? "VOLUME: OFF"
               : settings.volume == 1 ? "VOLUME: LOW"
               : settings.volume == 2 ? "VOLUME: MEDIUM"
                                      : "VOLUME: HIGH");
        button(c, l.row(1),
               !settings.vibration       ? "VIBRATION: OFF"
               : settings.vibration == 1 ? "VIBE: ALERTS AND WATCH"
                                         : "VIBE: WATCH ONLY");
        button(c, l.row(2), "TEST SOUND");
        button(c, l.row(3), "TEST VIBRATION", vibration_on());
        c.text(16, l.row(4).y + 2, vibration_status(), muted, 1);
        c.wrap(16, l.row(4).y + 14, notice.data(), l.portrait ? 44 : 70, amber, 1);
        button(c, l.more(), "BACK TO ALERT SETTINGS");
        break;
    case Screen::SelfTest:
        c.text(16, 72, "DISPLAY / TOUCH / COLOR TEST", mint, 1);
        for (int i = 0; i < 3; ++i)
            c.rect(16 + i * (l.w - 32) / 3, 94, (l.w - 32) / 3 - 4, 44,
                   i == 0   ? 0xf800
                   : i == 1 ? 0x07e0
                            : 0x001f);
        c.box(12, 145, l.w - 24, 70, mint);
        std::snprintf(text, sizeof(text), "TAPS %u / X %d Y %d", self_test_taps, touch_x, touch_y);
        c.text(20, 160, text, ink, 1);
        c.text(20, 183, "TOUCH CORNERS AND CHECK ALL COLORS", muted, 1);
        button(c, l.more(), "BACK TO SETTINGS");
        break;
    case Screen::Diagnostics: {
        c.text(l.w - 80, 42, "SAVE SD", mint, 1);
        const char *labels0[] = {"HEAP 8BIT", "MIN HEAP", "WIFI RX",    "BLE RX",
                                 "WIFI OK",   "BLE OK",   "WIFI BAD",   "BLE BAD",
                                 "DROPPED",   "OVERSIZE", "QUEUE HIGH", "RADIO ERR"};
        uint64_t values0[] = {heap,          min_heap,     wifi_count,     ble_count,
                              wifi_accepted, ble_accepted, wifi_malformed, ble_malformed,
                              dropped,       oversized,    queue_high,     radio_errors};
        const char *labels1[] = {"UI STACK",  "RADIO STACK", "BLE STACK",   "SD STACK",
                                 "SD WRITES", "EXPORTS",     "SD FREE KB",  "SD TOTAL KB",
                                 "BAT ADC",   "BAT MV",      "BAT PERCENT", "RESET"};
        uint64_t values1[] = {stack_free,
                              radio_stack,
                              ble_stack,
                              storage_stack,
                              writes,
                              export_count,
                              sd_free / 1024,
                              sd_total / 1024,
                              uint64_t(std::max(0, battery_adc)),
                              uint64_t(std::max(0, battery_millivolts)),
                              uint64_t(std::max(0, battery_level)),
                              boot_reason};
        if (diagnostic_page < 2)
            for (int i = 0; i < 12; ++i) {
                std::snprintf(
                    text, sizeof(text), "%s: %llu", diagnostic_page ? labels1[i] : labels0[i],
                    static_cast<unsigned long long>(diagnostic_page ? values1[i] : values0[i]));
                c.text(l.portrait ? 16 : 16 + (i / 6) * 234,
                       l.portrait ? 90 + i * 23 : 82 + (i % 6) * 24, text, ink, 1);
            }
        else {
            std::snprintf(text, sizeof(text), "SD CHECK: %lu RECORDS / %lu FILES",
                          static_cast<unsigned long>(sd_checked_rows),
                          static_cast<unsigned long>(sd_checked_files));
            c.text(16, 85,
                   sd_checking    ? text
                   : sd_read_only ? "SD READ ONLY / CHECK CARD"
                   : sd_error     ? "SD ERROR"
                   : sd           ? "SD READY"
                                  : "SD UNAVAILABLE",
                   amber, 1);
            c.text(16, 112,
                   battery_cal.enabled ? "BATTERY ESTIMATE / CALIBRATED" : "BATTERY NOT ENABLED",
                   mint, 1);
            char utc[24];
            format_utc(utc_now(), utc);
            c.text(16, 139, utc[0] ? utc : "TIME: UPTIME ONLY", ink, 1);
            c.text(16, 166, signature_pack_version, muted, 1);
            std::snprintf(text, sizeof(text), "LARGEST HEAP BLOCK: %lu B",
                          static_cast<unsigned long>(largest_heap));
            c.text(16, 193, text, muted, 1);
            std::snprintf(text, sizeof(text), "NVS SAVES: %lu",
                          static_cast<unsigned long>(save_count));
            c.text(16, 209, text, ink, 1);
            std::snprintf(text, sizeof(text), "NVS ERRORS: %lu",
                          static_cast<unsigned long>(save_errors));
            c.text(16, 225, text, save_errors ? amber : ink, 1);
        }
        std::snprintf(text, sizeof(text), "NEXT PAGE / %d OF 3", diagnostic_page + 1);
        button(c, l.more(), text);
        break;
    }
    case Screen::Details:
        if (detail_valid || selected < recent_count) {
            const auto &d = detail_valid ? detail_detection : recent[selected];
            button(c, {l.w - 108, 32, 96, 30}, detail_page ? "EVIDENCE" : "MORE");
            button(c, {12, l.h - 40, l.w - 24, 32}, "FOLLOW SCENT", true);
            if (detail_page && d.category == Category::AIRTAG) {
                c.text(16, 80, "APPLE FIND MY / CURRENT ID", mint, 1);
                if (displayed_identity)
                    std::snprintf(text, sizeof(text), "ID %08lX / %s",
                                  static_cast<unsigned long>(displayed_identity >> 32),
                                  displayed_ignored ? "IGNORED" : "NOT IGNORED");
                else
                    std::snprintf(text, sizeof(text), "ID UNAVAILABLE");
                c.text(16, 108, text, ink, 1);
                c.text(16, 132, "IDENTITY: RADIO ADDRESS AND TYPE", ink, 1);
                c.wrap(16, 156, "Find My clue: may be an AirTag or another Apple-network device.",
                       l.portrait ? 46 : 72, muted, 1);
                c.text(16, 193, "CHANGED IDS CAN ALERT AGAIN", amber, 1);
                c.text(16, 211, "IGNORED SIGNALS STILL COUNT AND LOG", muted, 1);
                button(c, l.confirm(false), "BACK TO LOG");
                button(c, l.confirm(true), "SNOOZE / IGNORE");
                break;
            }
            if (detail_page &&
                (d.category == Category::DULT_TAG || d.category == Category::GOOGLE_TAG)) {
                c.text(16, 80, "TRACKER / ADVERTISED STATE", mint, 1);
                const char *state = d.tracker_state == TrackerState::NearOwner   ? "NEAR OWNER"
                                    : d.tracker_state == TrackerState::Separated ? "SEPARATED"
                                    : d.tracker_state == TrackerState::Normal
                                        ? "NORMAL FIND HUB MODE"
                                        : "UNAVAILABLE";
                c.text(16, 108, state, ink, 1);
                c.wrap(16, 132,
                       "Broadcast claim only. Does not prove ownership, movement or unwanted "
                       "tracking.",
                       l.portrait ? 46 : 72, muted, 1);
                c.text(16, 180, "IDENTITY: RADIO ADDRESS AND TYPE", ink, 1);
                c.text(16, 204,
                       tracker_near_owner(d) ? "NEAR-OWNER REPORT: ALERTS QUIET"
                                             : "NORMAL MODE DOES NOT PROVE OWNER NEARBY",
                       amber, 1);
                button(c, l.confirm(false), "BACK TO LOG");
                button(c, l.confirm(true), "SNOOZE / IGNORE");
                break;
            }
            if (detail_page && d.category == Category::SAMSUNG_TAG) {
                c.text(16, 80, "SAMSUNG / ADVERTISED STATE", mint, 1);
                const char *state = "UNAVAILABLE";
                switch (d.samsung.state) {
                case SamsungState::RecentlySeparated:
                    state = "RECENTLY SEPARATED";
                    break;
                case SamsungState::Offline:
                    state = "OFFLINE";
                    break;
                case SamsungState::LongOffline:
                    state = "LONG OFFLINE";
                    break;
                case SamsungState::Connected:
                    state = "OWNER CONNECTED";
                    break;
                case SamsungState::Unknown:
                    state = "UNKNOWN";
                    break;
                default:
                    break;
                }
                std::snprintf(text, sizeof(text), "REPORTED: %s", state);
                c.text(16, 108, text, ink, 1);
                c.text(16, 132,
                       samsung_identity(d) ? "IDENTITY: BROADCAST ID" : "IDENTITY: RADIO ADDRESS",
                       ink, 1);
                c.text(16, 156,
                       samsung_connected(d) ? "CONNECTED REPORT: ALERTS QUIET"
                                            : "NO OWNER-CONNECTION SUPPRESSION",
                       mint, 1);
                c.text(16, 180, is_ignored(d) ? "CURRENT ID: IGNORED" : "CURRENT ID: NOT IGNORED",
                       ink, 1);
                c.text(16, 204, "ID CAN CHANGE / CLAIM NOT VERIFIED", amber, 1);
                button(c, l.confirm(false), "BACK TO LOG");
                button(c, l.confirm(true), "SNOOZE / IGNORE");
                break;
            }
            if (detail_page) {
                c.text(16, 80, "REMOTE ID / LOCAL SNAPSHOT", mint, 1);
                if (d.category != Category::DRONE || !detail_drone.present) {
                    c.wrap(16, 112, "No fresh Remote ID detail for this sighting.",
                           l.portrait ? 24 : 36, muted, 2);
                } else {
                    const auto &t = detail_drone;
                    char serial[21]{};
                    sanitize(t.basic.id, serial);
                    std::snprintf(text, sizeof(text), "BASIC ID: %s",
                                  t.present & 1 ? serial : "NOT RECEIVED");
                    c.text(16, 108, text, ink, 1);
                    if ((t.present & 2) && t.location.location_valid)
                        std::snprintf(text, sizeof(text), "AIRCRAFT: %.5f / %.5f",
                                      t.location.latitude_e7 / 1e7, t.location.longitude_e7 / 1e7);
                    else
                        std::snprintf(text, sizeof(text), "AIRCRAFT LOCATION: UNAVAILABLE");
                    c.text(16, 130, text, ink, 1);
                    if ((t.present & 2) && t.location.altitude_valid)
                        std::snprintf(text, sizeof(text), "ALTITUDE: %.1f M",
                                      t.location.altitude_dm / 10.0);
                    else
                        std::snprintf(text, sizeof(text), "ALTITUDE: UNAVAILABLE");
                    c.text(16, 152, text, ink, 1);
                    if ((t.present & 4) && t.system.location_valid)
                        std::snprintf(text, sizeof(text), "OPERATOR: %.5f / %.5f",
                                      t.system.latitude_e7 / 1e7, t.system.longitude_e7 / 1e7);
                    else
                        std::snprintf(text, sizeof(text), "OPERATOR LOCATION: UNAVAILABLE");
                    c.text(16, 174, text, ink, 1);
                    c.text(16, 210, "BROADCAST CLAIMS / NOT AUTHENTICATED", amber, 1);
                }
                button(c, l.confirm(false), "BACK TO LOG");
                button(c, l.confirm(true), "SNOOZE / IGNORE");
                break;
            }
            c.text(16, 78, categories[size_t(d.category)], mint, 2);
            c.text(l.portrait ? 16 : 250, l.portrait ? 108 : 78, badge(d.score), amber, 2);
            c.wrap(16, l.portrait ? 140 : 110,
                   d.rule_count && d.rules[0] ? d.rules[0]->reason : "No rule details",
                   l.portrait ? 24 : 37, muted, l.portrait ? 2 : 1);
            std::snprintf(text, sizeof(text), "RSSI %d TO %d DBM / SEEN %lu", d.rssi_min,
                          d.rssi_max, static_cast<unsigned long>(d.seen_count));
            c.text(16, l.portrait ? 252 : 154, text, ink, 1);
            for (size_t i = 0; i < d.rule_count; ++i)
                if (d.rules[i])
                    c.text(16, (l.portrait ? 286 : 175) + int(i) * 14, d.rules[i]->id, muted, 1);
            std::snprintf(text, sizeof(text), "CHANNEL %u / FIRST %lluS / LAST %lluS", d.channel,
                          static_cast<unsigned long long>(d.first_ms / 1000),
                          static_cast<unsigned long long>(d.last_ms / 1000));
            c.text(16, l.portrait ? 356 : 222, text, mint, 1);
            button(c, l.confirm(false), "BACK TO LOG");
            button(c, l.confirm(true), "SNOOZE / IGNORE");
        }
        break;
    }
    bool nav = settings.onboarded && (screen == Screen::Home || screen == Screen::Log ||
                                      screen == Screen::Detectors || screen == Screen::Settings ||
                                      screen == Screen::Diagnostics || screen == Screen::Alerts);
    if (nav) {
        constexpr const char *labels[] = {"HOUND", "LOG", "SCAN", "SET"};
        constexpr Screen pages[] = {Screen::Home, Screen::Log, Screen::Detectors, Screen::Settings};
        for (int i = 0; i < 4; ++i) {
            int x = i * l.w / 4;
            c.rect(x, l.h - 44, l.w / 4 - 2, 44, panel);
            if (screen == pages[i])
                c.rect(x, l.h - 44, l.w / 4 - 2, 2, mint);
            c.text(x + (l.w / 4 - int(std::strlen(labels[i])) * 12) / 2, l.h - 28, labels[i],
                   screen == pages[i] ? mint : muted, 2);
        }
    }
}
} // namespace sniffer::ui
