#pragma once
#include "engine.h"
#include <cstdint>
namespace kw {
using Pix = std::uint32_t;
struct Surface {
    int w = 0, h = 0;
    std::vector<Pix> px;
    void size(int x, int y) {
        w = x;
        h = y;
        px.resize(w * h);
    }
    Pix &at(int x, int y) { return px[y * w + x]; }
    Pix get(int x, int y) const { return px[std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1)]; }
    static Pix mix(Pix a, Pix b, int v) {
        auto ch = [&](int i) { return ((((a >> i) & 255) * (256 - v) + ((b >> i) & 255) * v) >> 8) << i; };
        return ch(16) | ch(8) | ch(0);
    }
    Pix sample(double x, double y) const {
        int i = int(x), j = int(y), u = int(256 * (x - i)), v = int(256 * (y - j));
        return mix(mix(get(i, j), get(i + 1, j), u), mix(get(i, j + 1), get(i + 1, j + 1), u), v);
    }
    void rect(int x, int y, int dx, int dy, Pix c) {
        for (int j = std::max(0, y); j < std::min(h, y + dy); j++)
            std::fill_n(&at(x, j), dx, c);
    }
    void tint(int x, int y, int dx, int dy, Pix c, int a) {
        for (int j = y; j < y + dy; j++)
            for (int i = x; i < x + dx; i++)
                at(i, j) = mix(at(i, j), c, a);
    }
    void disc(int x, int y, int r, Pix c) {
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++)
                if (i * i + j * j <= r * r)
                    at(x + i, y + j) = c;
    }
    void copy(const Surface &src, int x, int y, int sx, int sy, int width, int height) {
        for (int j = 0; j < height; j++)
            std::memcpy(&at(x, y + j), &src.px[(j + sy) * src.w + sx], 4 * width);
    }
};
enum Cmd {
    Board = 100,
    Rack,
    Rig,
    Presets,
    AB,
    Clone,
    Undo,
    Redo,
    Tap,
    FileMenu,
    Help,
    Tune,
    Quiet,
    AmpMenu,
    Live,
    Learn,
    MidiPort,
    StoreScene,
    MicSelectA,
    MicSelectB,
    MicDragA,
    MicDragB,
    LoadIR,
    ClearLearn,
    SceneBtn = 140,
    Slot = 130,
    Move = 200
};
struct Hit {
    int x, y, w, h, id;
    char text[100];
    int style;
    bool inside(int i, int j) const { return i >= x && i < x + w && j >= y && j < y + h; }
};
struct Panel : Surface {
    Surface front, amp, extra, gear;
    bool live = false, secondMic = false, saveArmed = false, choosing = false;
    int activeScene = -1, learnId = -1, irFrames = 0;
    char midiText[96] = "MIDI über DAW";
    std::array<Hit, 80> hits;
    int count = 0;
    bool rig = false, alt = false;
    int moving = -1, drop = -1, hover = -1;
    float meters[10]{};
    bool tuning = false, quiet = false;
    double pitch = 0;
    int page = 0;
    static constexpr int height = 822;
    char presetName[64] = "Freier Flug";
    char status[96] = "";
    void add(int x, int y, int dx, int dy, int id, const char *text = "", int style = 0) {
        Hit &a = hits[count++];
        a = {x, y, dx, dy, id, {}, style};
        std::snprintf(a.text, 100, "%s", text);
        if (style > 0) {
            rect(x, y, dx, dy, 0x100f0e);
            rect(x + 1, y + 1, dx - 2, dy - 2, style == 2 ? 0xd78430 : 0x524e48);
            rect(x + 2, y + 2, dx - 4, dy - 4, style == 2 ? 0x412711 : 0x242323);
            if (hover == id)
                tint(x + 2, y + 2, dx - 4, dy - 4, 0xffd597, 27);
        }
    }
    int find(int x, int y) const {
        for (int j = count - 1; j >= 0; j--)
            if (hits[j].id >= 0 && hits[j].inside(x, y))
                return hits[j].id;
        return -1;
    }
    void knob(int id, const Patch &p, int x, int y, int sx, int sy, int radius, double start) {
        const double a = (p[id] - .5) * 4.8 - start * pi / 180, cs = std::cos(a), sn = std::sin(a);
        for (int j = -radius; j <= radius; j++)
            for (int i = -radius; i <= radius; i++) {
                double r = std::sqrt(double(i * i + j * j));
                if (r >= radius)
                    continue;
                Pix src = front.sample(sx + i * cs + j * sn, sy + j * cs - i * sn);
                at(x + i, y + j) = mix(at(x + i, y + j), src, int(256 * std::min(1., radius - r)));
            }
        add(x - radius - 6, y - radius - 6, 2 * radius + 12, 2 * radius + 12, id);
    }
    void dial(int id, const Patch &p, int x, int y, int dx, const char *label) {
        char val[64], str[100];
        format(id, p[id], val);
        std::snprintf(str, 100, "%s  %s %s", label, val, specs[id].unit);
        add(x, y, dx, 46, id, str, 1);
        if (!specs[id].steps)
            rect(x + 3, y + 42, int((dx - 6) * p[id]), 2, 0xe89c49);
    }
    void sprite(int sx, int sy, int sw, int sh, int x, int y, int width, int height) {
        if (!gear.w)
            return;
        for (int j = 0; j < height; j++)
            for (int i = 0; i < width; i++) {
                int b = x + i, a = y + j;
                if (b < 0 || b >= w || a < 0 || a >= h)
                    continue;
                Pix v = gear.get(sx + sw * i / width, sy + sh * j / height);
                auto alpha = v >> 24;
                if (alpha)
                    at(b, a) = mix(at(b, a), v, int(alpha) + 1);
            }
    }
    void drawLive(const Patch &p) {
        rect(0, 86, w, 558, 0x151515);
        rect(16, 101, 506, 524, 0x302a25);
        rect(18, 103, 502, 520, 0x201e1c);
        sprite(0, 0, 480, 1024, 27, 118, 226, 488);
        add(27, 118, 226, 488, Pedal);
        rect(255, 132, 5, 449, 0x080808);
        rect(253, 132 + int(436 * (1 - p[Pedal])), 10, 13, 0xffb042);
        add(281, 121, 217, 40, -1, "QUAKWERK", -1);
        dial(Wah, p, 280, 173, 218, "WAH");
        dial(Pedal, p, 280, 232, 218, "PEDAL");
        dial(Resonance, p, 280, 291, 218, "RESONANZ");
        dial(Sense, p, 280, 350, 218, "AUTO");
        dial(WahMix, p, 280, 409, 218, "MIX");
        add(275, 494, 230, 33, -1, "VOR DER KETTE", -2);
        add(275, 528, 230, 33, -1, "Pedal vertikal ziehen", -2);
        add(540, 115, 421, 45, -1, "LIVE   /   SZENEN", -1);
        add(970, 115, 251, 45, StoreScene, saveArmed ? "ZIEL WÄHLEN" : "SZENE SICHERN", saveArmed ? 2 : 1);
        for (int j = 0; j < 8; j++) {
            int x = 550 + (j % 4) * 170, y = 185 + (j / 4) * 111;
            char name[24];
            std::snprintf(name, 24, "S Z E N E   %d", j + 1);
            add(x, y, 157, 96, SceneBtn + j, name, activeScene == j ? 2 : 1);
            disc(x + 78, y + 18, 5, j == activeScene ? 0xffbe4a : 0x534c42);
        }
        rect(550, 426, 670, 1, 0x534b40);
        add(550, 446, 670, 42, MidiPort, midiText, 1);
        add(550, 503, 326, 50, Learn, learnId >= 0 || choosing ? "LERNEN ABBRECHEN" : "MIDI LEARN",
            choosing || learnId >= 0 ? 2 : 1);
        add(888, 503, 332, 50, ClearLearn, "ZUORDNUNGEN", 1);
        add(540, 568, 694, 37, -1,
            learnId >= 0 ? "Jetzt am Controller bewegen"
            : choosing   ? "Klicke auf einen Regler, Schalter oder eine Szene"
                         : "Rechtsklick auf ein Ziel startet MIDI Learn",
            -2);
    }
    void drawMic(const Patch &p, bool b) {
        int kind = int(plain(b ? MicB : Mic, p[b ? MicB : Mic]));
        int x = b ? 620 + int(137 * (2 * p[PosB] - 1)) : 214 + int((p[SideA] ? -137 : 137) * p[Position]);
        int y = 454 + int(172 * (p[b ? MicYB : MicY] - .5));
        int size = 99 - int(32 * p[b ? DistB : Distance]);
        constexpr int left[] = {490, 740, 1190}, widths[] = {246, 438, 340};
        int width = widths[kind] * size / 856;
        sprite(left[kind], 72, widths[kind], 912, x - width / 2, y - 9, width, size);
        disc(x, y, 7, 0x121212);
        disc(x, y, 5, b ? 0x4bdddb : 0xffb946);
        add(x - 34, y - 27, 68, size + 30, b ? MicDragB : MicDragA);
    }
    void drawRig(const Patch &p) {
        copy(amp, 0, 86, 0, 0, 836, 558);
        rect(836, 86, 418, 558, 0x181818);
        if (!p[Amp])
            tint(63, 207, 35, 34, 0x140c04, 221);
        add(60, 200, 45, 54, Amp);
        const char *tone[] = {"GAIN", "BASS", "MITTEN", "HÖHEN"};
        for (int k = 0; k < 4; k++) {
            int x = 210 + k * 147;
            disc(x, 218, 30, 0x271706);
            knob(Gain + k, p, x, 218, 667, 774, 28, 20);
            add(x - 55, 248, 110, 21, -1, tone[k], -1);
        }
        dial(Sag, p, 858, 93, 183, "SAG");
        dial(Presence, p, 1050, 93, 183, "PRESENCE");
        dial(Amp, p, 858, 145, 375, "AMP");
        char title[80];
        std::snprintf(title, 80, "NACH SLOT    %d", slotOf(p));
        add(858, 197, 375, 46, AmpMenu, title, 1);
        dial(Input, p, 858, 249, 183, "IN");
        dial(Gate, p, 1050, 249, 183, "GATE");
        dial(Cabinet, p, 858, 301, 183, "BOX");
        add(1050, 301, 183, 46, LoadIR, "WAV LADEN", 1);
        char label[64];
        std::snprintf(label, 64, irFrames ? "IR  %d" : "IR LEER", irFrames);
        add(858, 353, 183, 46, IR, label, (irFrames && p[IR]) ? 2 : 1);
        dial(IRLevel, p, 1050, 353, 183, "IR");
        add(858, 405, 85, 46, MicSelectA, "MIK A", secondMic ? 1 : 2);
        add(949, 405, 85, 46, MicSelectB, "MIK B", secondMic ? 2 : 1);
        dial(secondMic ? MicB : Mic, p, 1040, 405, 193, "");
        dial(secondMic ? AngleB : Angle, p, 858, 457, 183, "WINKEL");
        dial(secondMic ? DistB : Distance, p, 1050, 457, 183, "DIST.");
        dial(Balance, p, 858, 509, 183, "MIK B");
        add(1050, 509, 183, 46, Flip, p[Flip] ? "B INVERTIERT" : "B NORMAL", p[Flip] ? 2 : 1);
        dial(Width, p, 858, 561, 375, "STEREOBREITE");
        rect(100, 582, 636, 40, 0x151412);
        if (irFrames && p[IR]) {
            add(110, 585, 616, 34, -1, "IR aktiv   /   Box und Mikrofone überbrückt", -1);
        } else {
            add(110, 585, 616, 34, -1,
                p[Cabinet] ? "A   ·   Mikrofone auf dem Gitter ziehen   ·   B"
                           : "Für die Mikrofone eine Box auswählen",
                -1);
            if (p[Cabinet]) {
                add(55, 330, 330, 245, MicDragA);
                add(450, 330, 330, 245, MicDragB);
                drawMic(p, false);
                drawMic(p, true);
            }
        }
    }
    void tunerScreen() {
        rect(0, 86, 1254, 558, 0x151617);
        rect(60, 121, 1134, 483, 0x44403a);
        rect(62, 123, 1130, 479, 0x111315);
        add(85, 143, 1084, 34, -1, "CHROMATISCH    /    A4 = 440 Hz    /    EINGANG", -2);
        double value = pitch > 0 ? 69. + 12 * std::log2(pitch / 440.) : 69;
        int n = (int)std::round(value);
        double cent = 100 * (value - n);
        const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H"};
        char note[60], detail[80];
        if (pitch > 0) {
            std::snprintf(note, 60, "%s%d", names[n % 12], n / 12 - 1);
            std::snprintf(detail, 80, "%.2f Hz       /       %+.1f Cent       /       %s", pitch, cent,
                          std::abs(cent) <= 3 ? "STIMMT"
                          : cent < 0          ? "ZU TIEF"
                                              : "ZU HOCH");
        } else {
            std::strcpy(note, "--");
            std::strcpy(detail, "Einzelne Saite anschlagen und ausklingen lassen");
        }
        add(140, 184, 974, 121, -1, note, -5);
        for (int j = -25; j <= 25; j++) {
            int y = (j % 5 == 0) ? 303 : 323;
            int x = 627 + j * 19;
            bool lit = pitch > 0 && std::abs(j - std::round(cent / 2)) < 1.6;
            rect(x - 6, y, 12, 383 - y,
                 lit ? (std::abs(cent) <= 3 ? 0x88fa8f : 0xff9f40) : (std::abs(j) < 2 ? 0x335743 : 0x393834));
            if (j % 5 == 0) {
                char t[16];
                std::snprintf(t, 16, "%+d", j * 2);
                add(x - 35, 386, 70, 34, -1, j ? t : "0", -2);
            }
        }
        add(90, 433, 1074, 39, -1, detail, -1);
        add(447, 506, 360, 61, Quiet, quiet ? "STUMM   /   TON EIN" : "TON AN   /   STUMM", quiet ? 2 : 1);
    }
    void render(const Patch &p) {
        if (w != 1254)
            size(1254, height);
        count = 0;
        bool rack = p[Mode] > .5;
        int top = rack ? 610 : 0;
        copy(front, 0, 0, 0, top, 1254, 86);
        if (rig || tuning || live)
            tint(545, 11, 190, 67, 0x141211, 155);
        add(541, 8, 96, 66, Board);
        add(638, 8, 96, 66, Rack);
        add(748, 19, 111, 48, Rig, "AMP + BOX", (rig || p[Amp] || p[Cabinet] || (p[IR] && irFrames)) ? 2 : 1);
        const int mx = 1164;
        knob(Volume, p, mx, 43, mx, top + 43, 34, rack ? 26 : 24);
        for (int k = 0; k < 2; k++) {
            int y = (rack ? 20 : 19) + 28 * k;
            rect(902, y, 178, 24, 0x0c100c);
            double db = 20 * std::log10(std::max(.00001f, meters[k + 8]));
            for (int a = 0; a < 15; a++) {
                bool lit = db > -45 + a * 3.1;
                Pix c = lit ? (a > 13 ? 0xf44525 : a > 10 ? 0xeed141 : 0x94e126) : 0x243021;
                rect(909 + 11 * a, y + 5, 9, 14, c);
                if (lit)
                    rect(911 + 11 * a, y + 8, 5, 8, 0xfffeae);
            }
        }
        auto seq = route(p);
        if (live)
            drawLive(p);
        else if (tuning)
            tunerScreen();
        else if (rig)
            drawRig(p);
        else if (!rack) {
            copy(front, 0, 86, 0, 86, 1254, 524);
            constexpr int cx[] = {172, 476, 777, 1084};
            constexpr int knobX[] = {109, 227, 170, 419, 535, 478, 725, 842, 784, 1029, 1151, 1087};
            constexpr int knobY[] = {178, 178, 264, 178, 178, 265, 178, 178, 264, 179, 179, 265};
            constexpr int start[] = {5, 2, 3, 13, 9, 13, 1, 1, 1, 7, 10, 6};
            // Keep the patch leads fixed to the slots while replacing the units.
            for (int k = 0; k < 4; k++) {
                int device = seq[k + page], j = device % 4, x = cx[k], dx = x - cx[j];
                const Surface &art = device >= 4 ? extra : front;
                copy(art, x - 119, 98, cx[j] - 119, 98, 238, 486);
                add(x - 120, 98, 240, 480, Move + k + page);
                for (int q = j * 3; q < j * 3 + 3; q++)
                    knob(knobId(device) + q % 3, p, knobX[q] + dx, knobY[q], knobX[q], knobY[q], 32,
                         start[q]);
                if (!p[onId(device)]) {
                    int x = cx[k] + (j == 3 ? 2 : j == 2 ? 2 : j == 1 ? 1 : 0);
                    disc(x, 407, 15, 0x28180c);
                    disc(x, 407, 10, 0x49332b);
                    disc(x - 3, 403, 3, 0x967f63);
                }
                add(x - 51, 386, 102, 40, onId(device));
                add(x - 49, 484, 98, 84, onId(device));
                if (k + page == drop && moving >= 0)
                    rect(x - 115, 100, 230, 4, 0xffac4a);
            }
            rect(0, 610, w, 34, 0x151515);
            for (int k = 0; k < 4; k++) {
                char s[42];
                std::snprintf(s, sizeof s, "%02d   %s", k + page + 1,
                              (slotOf(p) == k + page + 1 && (p[Amp] || p[Cabinet] || (p[IR] && irFrames)))
                                  ? "+ AMP / BOX"
                                  : "");
                add(cx[k] - 101, 610, 202, 34, Move + k + page, s, -2);
            }
        } else {
            copy(front, 0, 86, 0, 696, 1254, 558);
            constexpr int ry[] = {771, 901, 1031, 1161};
            constexpr int kx[4][3] = {{551, 667, 784}, {551, 667, 784}, {551, 667, 784}, {551, 667, 784}};
            for (int k = 0; k < 4; k++) {
                int device = seq[k + page], j = device % 4, cy = ry[k] - 610;
                const Surface &art = device >= 4 ? extra : front;
                copy(art, 39, cy - 64, 39, ry[j] - 64, 1176, 130);
                add(45, cy - 66, 1164, 132, Move + k + page);
                for (int m = 0; m < 3; m++)
                    knob(knobId(device) + m, p, kx[j][m], cy + 3, kx[j][m], ry[j] + 3, 30, j == 3 ? 26 : 21);
                if (!p[onId(device)])
                    tint(98, cy - 18, 37, 39, 0x130c04, 230);
                add(75, cy - 40, 81, 80, onId(device));
                // Clear the pictured needle below the printed scale, then draw a live pointer.
                for (int a = -2; a <= 33; a++) {
                    int x = 1022 - int((a + 2) * .64);
                    for (int b = -5; b < 6; b++)
                        at(x + b, cy + a) = art.get(x - 7, ry[j] + a);
                }
                double v = std::clamp((20 * std::log10(std::max(meters[device], .0001f)) + 40) / 40., 0., 1.);
                for (int a = 0; a < 39; a++) {
                    double x = 980 + (v - .5) * (39 + 1.66 * a);
                    int y = cy + 33 - a + int((v - .5) * (v - .5) * a * .9);
                    rect(int(x), y, 2, 2, 0x211810);
                }
                if (k + page == drop && moving >= 0)
                    rect(53, cy - 66, 1145, 4, 0xffac4a);
            }
        }
        rect(0, 644, w, 178, 0x181817);
        const char *tags[] = {"Kreissäge",    "Strudel",  "Zeitmaschine", "Bodennebel",
                              "Schraubstock", "Tiefflug", "Umlauf",       "Herzschlag"};
        constexpr Pix colors[] = {0xff7822, 0x38ceb9, 0xfcc234, 0x7bb3ee,
                                  0xff6469, 0xc0e95a, 0xd18dea, 0xf3dbba};
        for (int i = 0; i < 8; i++) {
            int x = 14 + 138 * i, j = seq[i];
            add(x, 654, 134, 48, Slot + i, tags[j],
                (drop == i || (!rig && !live && !tuning && (i / 4) * 4 == page)) ? 2 : 1);
            rect(x + 3, 698, 128, 3, p[onId(j)] ? colors[j] : 0x403832);
            if ((p[Amp] || p[Cabinet] || (p[IR] && irFrames)) && i == slotOf(p))
                rect(x - 3, 654, 3, 48, 0xffcc66);
        }
        if ((p[Amp] || p[Cabinet] || (p[IR] && irFrames)) && slotOf(p) == 8)
            rect(1115, 654, 3, 48, 0xffcc66);
        add(1127, 654, 112, 48, Tune, tuning ? "ZURÜCK" : "TUNER", tuning ? 2 : 1);
        rect(0, 707, w, 1, 0x47423d);
        rect(0, 645, w, 1, 0x62584d);
        add(16, 721, 238, 46, Presets, presetName, 1);
        add(261, 721, 94, 46, FileMenu, "DATEI", 1);
        add(367, 721, 61, 46, AB, alt ? "B" : "A", 2);
        add(433, 721, 75, 46, Clone, alt ? "B > A" : "A > B", 1);
        add(518, 721, 82, 46, Undo, "UNDO", 1);
        add(604, 721, 82, 46, Redo, "REDO", 1);
        add(699, 721, 72, 46, Tap, "TAP", 1);
        dial(Sync, p, 779, 721, 135, "SYNC");
        dial(Blend, p, 925, 721, 161, "MIX");
        add(1096, 721, 141, 46, Bypass, "BYPASS", p[Bypass] ? 2 : 1);
        char info[100];
        const char *msg = rig      ? "AMP + BOX    /    Modell anklicken, Regler vertikal ziehen"
                          : tuning ? "TUNER    /    Einzeltöne am Eingang    ·    A4 = 440 Hz"
                          : page   ? "05 – 08    /    Namen anklicken oder zum Sortieren ziehen"
                                   : "01 – 04    /    Namen anklicken oder zum Sortieren ziehen";
        if (hover >= 0 && hover < Count) {
            char b[64];
            format(hover, p[hover], b);
            std::snprintf(info, 100, "%s     %s %s", specs[hover].name, b, specs[hover].unit);
            msg = info;
        } else if (status[0])
            msg = status;
        else if (moving >= 0)
            msg = "Auf den gewünschten Platz ziehen und loslassen";
        if (live && hover >= Count && !status[0])
            msg = "Szenen anklicken zum Abrufen   ·   Sichern und Ziel wählen";
        if (choosing)
            msg = "MIDI Learn   /   Ziel anklicken";
        if (learnId >= 0) {
            if (learnId < Count)
                std::snprintf(info, 100, "MIDI Learn   /   %s   ·   CC bewegen", specs[learnId].name);
            else
                std::snprintf(info, 100, "MIDI Learn   /   Szene %d   ·   CC bewegen", learnId - Count + 1);
            msg = info;
        }
        add(17, 776, 750, 36, -1, msg, -4);
        add(773, 774, 264, 40, Live, live ? "ZURÜCK" : "WAH   /   LIVE   /   MIDI", live || p[Wah] ? 2 : 1);
        add(1047, 774, 190, 40, Help, "HILFE   ?", 1);
    }
};
} // namespace kw
