#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <objidl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include "panel.h"
namespace {
bool readPNG(int id, Surface &pic, int width, int height) {
    HMODULE dll = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&readPNG), &dll))
        return false;
    auto r = FindResourceW(dll, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!r)
        return false;
    DWORD n = SizeofResource(dll, r);
    void *data = LockResource(LoadResource(dll, r));
    if (!data || !n)
        return false;
    auto b = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!b)
        return false;
    void *dest = GlobalLock(b);
    if (!dest) {
        GlobalFree(b);
        return false;
    }
    std::memcpy(dest, data, n);
    GlobalUnlock(b);
    IStream *s = nullptr;
    if (FAILED(CreateStreamOnHGlobal(b, TRUE, &s))) {
        GlobalFree(b);
        return false;
    }
    bool ok = false;
    {
        Gdiplus::Bitmap src(s);
        if (src.GetLastStatus() == Gdiplus::Ok) {
            pic.size(width, height);
            Gdiplus::Bitmap decoded(width, height, width * 4,
                                    id == 104 ? PixelFormat32bppARGB : PixelFormat32bppRGB,
                                    reinterpret_cast<BYTE *>(pic.px.data()));
            Gdiplus::Graphics g(&decoded);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            ok = g.DrawImage(&src, 0, 0, width, height) == Gdiplus::Ok;
        }
    }
    s->Release();
    return ok;
}
void wide(const char *txt, wchar_t *buf) { MultiByteToWideChar(CP_UTF8, 0, txt, -1, buf, 160); }
struct Editor final : IPlugView {
    LIFETIME
    Plugin *plug;
    Panel ui;
    HWND win = nullptr;
    int width = 1003, height = 658, drag = -1, oldY = 0;
    double start = 0.;
    unsigned tuningIndex = 0, stale = 0;
    void tune(bool on) {
        ui.pitch = 0;
        ui.quiet = false;
        ui.tuning = on;
        stale = 0;
        tuningIndex = plug->tuner.published;
        plug->tuner.mute = false;
        plug->tuner.listening = on;
    }
    ULONGLONG tapped = 0, until = 0;
    Patch second = init(), last{};
    std::vector<Patch> undo, redo;
    explicit Editor(Plugin *p) : plug(p) {
        plug->addRef();
        second = p->snapshot();
    }
    ~Editor() {
        removed();
        plug->release();
    }
    tresult PLUGIN_API queryInterface(const TUID id, void **out) override {
        if (!out)
            return kInvalidArgument;
        *out = nullptr;
        if (eq(id, FUnknown_iid) || eq(id, IPlugView_iid)) {
            *out = static_cast<IPlugView *>(this);
            addRef();
            return kResultOk;
        }
        return kNoInterface;
    }
    void refresh() {
        if (win)
            InvalidateRect(win, nullptr, FALSE);
    }
    void say(const char *t) {
        std::snprintf(ui.status, sizeof ui.status, "%s", t);
        until = GetTickCount64() + 2400;
        refresh();
    }
    void remember() {
        if (undo.size() >= 48)
            undo.erase(undo.begin());
        undo.push_back(plug->snapshot());
        redo.clear();
    }
    void swapHistory(bool back) {
        auto &a = back ? undo : redo;
        auto &b = back ? redo : undo;
        if (a.empty()) {
            say("Speicher leer");
            return;
        }
        b.push_back(plug->snapshot());
        plug->apply(a.back());
        a.pop_back();
        say(back ? "Zurück" : "Wiederholt");
    }
    HMIDIIN inputPort = nullptr;
    unsigned revision = 0;
    int draggingMic = -1;
    void closeMidi() {
        if (inputPort) {
            midiInStop(inputPort);
            midiInReset(inputPort);
            midiInClose(inputPort);
            inputPort = nullptr;
        }
        std::strcpy(ui.midiText, "MIDI über DAW   /   Eingang wählen");
    }
    int popup(HMENU m) {
        POINT pt;
        GetCursorPos(&pt);
        int item = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, win, nullptr);
        DestroyMenu(m);
        return item;
    }
    void selectPort() {
        HMENU m = CreatePopupMenu();
        AppendMenuW(m, MF_STRING, 1, L"Nur DAW / Windows-Port schließen");
        for (UINT n = 0; n < midiInGetNumDevs(); n++) {
            MIDIINCAPSW cap{};
            if (!midiInGetDevCapsW(n, &cap, sizeof cap))
                AppendMenuW(m, MF_STRING, n + 2, cap.szPname);
        }
        int j = popup(m);
        if (!j)
            return;
        closeMidi();
        if (j == 1)
            return;
        if (midiInOpen(&inputPort, j - 2, (DWORD_PTR)win, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) {
            inputPort = nullptr;
            say("MIDI-Port belegt oder nicht verfügbar");
            return;
        }
        if (midiInStart(inputPort) != MMSYSERR_NOERROR) {
            closeMidi();
            say("MIDI-Start fehlgeschlagen");
            return;
        }
        MIDIINCAPSW cap{};
        midiInGetDevCapsW(j - 2, &cap, sizeof cap);
        WideCharToMultiByte(CP_UTF8, 0, cap.szPname, -1, ui.midiText, sizeof ui.midiText, nullptr, nullptr);
    }
    void mappings() {
        HMENU m = CreatePopupMenu();
        int used = 0;
        for (int k = 0; k < 128; k++) {
            int t = plug->cc[k] - 1;
            if (t < 0)
                continue;
            char s[120];
            wchar_t text[160];
            if (t < Count)
                std::snprintf(s, sizeof s, "CC %d  /  %s entfernen", k, specs[t].name);
            else
                std::snprintf(s, sizeof s, "CC %d  /  Szene %d entfernen", k, t - Count + 1);
            wide(s, text);
            AppendMenuW(m, MF_STRING, k + 1, text);
            used++;
        }
        if (!used) {
            DestroyMenu(m);
            say("Noch keine Controller zugeordnet");
            return;
        }
        int n = popup(m);
        if (n)
            plug->map(plug->cc[n - 1] - 1, -1);
    }
    void directMidi(DWORD data) {
        if ((data & 240) != 176)
            return;
        int n = (data >> 8) & 127, value = (data >> 16) & 127;
        if (plug->learn >= 0) {
            plug->onLiveMIDIControllerInput(0, data & 15, n);
            refresh();
            return;
        }
        int target = plug->cc[n] - 1;
        if (target < 0)
            return;
        if (target >= Count) {
            if (value >= 64)
                plug->recall(target - Count, true);
        } else
            plug->change(target, value / 127.);
        refresh();
    }
    bool arm(int id) {
        if (id >= SceneBtn && id < SceneBtn + 8)
            id = Count + id - SceneBtn;
        else if (id < 0 || id >= Count)
            return false;
        ui.choosing = false;
        ui.saveArmed = false;
        plug->learn = id;
        refresh();
        return true;
    }
    void openIR() {
        wchar_t name[1024]{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof dialog;
        dialog.hwndOwner = win;
        dialog.lpstrFile = name;
        dialog.nMaxFile = 1024;
        dialog.lpstrFilter = L"Boxen-IR (*.wav)\0*.wav\0\0";
        dialog.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (!GetOpenFileNameW(&dialog))
            return;
        FILE *file = _wfopen(name, L"rb");
        if (!file) {
            say("WAV konnte nicht geöffnet werden");
            return;
        }
        bool ok = false;
        Impulse temp;
        if (std::fseek(file, 0, SEEK_END) == 0) {
            long n = std::ftell(file);
            if (n >= 44 && n <= 16 * 1024 * 1024) {
                std::rewind(file);
                try {
                    std::vector<unsigned char> b(n);
                    ok = std::fread(b.data(), 1, b.size(), file) == b.size() &&
                         temp.decode(b.data(), b.size());
                } catch (...) {
                    ok = false;
                }
            }
        }
        std::fclose(file);
        if (!ok) {
            say("WAV ungültig, stumm oder zu groß (maximal 16 MiB)");
            return;
        }
        plug->ir = temp;
        plug->banks.publish(temp, plug->sr);
        plug->change(IR, 1);
        plug->dirty();
        say("Boxen-IR geladen   ·   bis zu 2048 Samples pro Kanal");
    }
    void place(int x, int y) {
        bool b = draggingMic == 1;
        double dx = std::clamp((x - (b ? 620 : 214)) / 137., -1., 1.);
        if (!b)
            plug->edit(SideA, dx < 0);
        plug->edit(b ? PosB : Position, b ? .5 + .5 * dx : std::abs(dx));
        plug->edit(b ? MicYB : MicY, .5 + (y - 454) / 172.);
        refresh();
    }
    void saveLoad(bool save) {
        wchar_t name[1024]{};
        OPENFILENAMEW of{};
        of.lStructSize = sizeof of;
        of.hwndOwner = win;
        of.lpstrFile = name;
        of.nMaxFile = 1024;
        of.lpstrFilter = L"Krachwerk (*.krw)\0*.krw\0\0";
        of.lpstrDefExt = L"krw";
        of.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        if (!(save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of)))
            return;
        FILE *f = _wfopen(name, save ? L"wb" : L"rb");
        if (!f) {
            say("Datei nicht verfügbar");
            return;
        }
        Save s;
        bool ok;
        if (save) {
            plug->pack(s);
            ok = std::fwrite(&s, 1, sizeof s, f) == sizeof s;
        } else
            ok = s.load([&](void *p, size_t bytes) { return std::fread(p, 1, bytes, f) == bytes; });
        if (std::fclose(f) || !ok) {
            say("Dateifehler oder inkompatibles Preset");
            return;
        }
        if (!save) {
            undo.clear();
            redo.clear();
            plug->unpack(s, true);
            second = plug->snapshot();
            ui.alt = false;
        }
        say(save ? "Preset gespeichert" : "Preset geladen");
    }
    int menu(int id) {
        HMENU m = CreatePopupMenu();
        if (!m)
            return -1;
        int n = id == Presets    ? int(std::size(sounds))
                : id == FileMenu ? 2
                : id == AmpMenu  ? 9
                                 : specs[id].steps + 1;
        for (int j = 0; j < n; j++) {
            wchar_t t[160];
            char v[64];
            if (id == Presets)
                wide(sounds[j], t);
            else if (id == AmpMenu) {
                std::snprintf(v, 64, "Nach Slot %d", j);
                wide(j ? v : "Vor allen Effekten", t);
            } else if (id == FileMenu)
                wide(j ? "Speichern ..." : "Öffnen ...", t);
            else {
                format(id, double(j) / (n - 1), v);
                wide(v, t);
            }
            AppendMenuW(m,
                        MF_STRING | (((id == AmpMenu && slotOf(plug->snapshot()) == j) ||
                                      (id < Count && int(plain(id, plug->values[id])) == j))
                                         ? MF_CHECKED
                                         : 0),
                        j + 1, t);
        }
        POINT pt;
        GetCursorPos(&pt);
        int sel = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, win, nullptr);
        DestroyMenu(m);
        return sel - 1;
    }
    void paint(HDC target) {
        last = plug->snapshot();
        for (size_t j = 0; j < std::size(sounds); j++) {
            Patch p = preset(int(j));
            p[Mode] = last[Mode];
            if (p == last) {
                std::strcpy(ui.presetName, sounds[j]);
                break;
            }
            std::strcpy(ui.presetName, "Eigener Klang");
        }
        ui.learnId = plug->learn;
        ui.activeScene = plug->selected;
        ui.irFrames = plug->ir.frames;
        ui.render(last);
        auto dc = CreateCompatibleDC(target);
        auto bm = CreateCompatibleBitmap(target, ui.w, ui.h);
        auto old = SelectObject(dc, bm);
        BITMAPINFO b{};
        auto &h = b.bmiHeader;
        h.biSize = sizeof h;
        h.biWidth = ui.w;
        h.biHeight = -ui.h;
        h.biPlanes = 1;
        h.biBitCount = 32;
        h.biCompression = BI_RGB;
        SetDIBitsToDevice(dc, 0, 0, ui.w, ui.h, 0, 0, 0, ui.h, ui.px.data(), &b, DIB_RGB_COLORS);
        SetBkMode(dc, TRANSPARENT);
        HFONT f = CreateFontW(-20, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY,
                              0, L"Segoe UI");
        HFONT big = CreateFontW(-98, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                                L"Segoe UI");
        HFONT small = CreateFontW(-17, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                  ANTIALIASED_QUALITY, 0, L"Segoe UI");
        auto prev = SelectObject(dc, f);
        for (int i = 0; i < ui.count; i++) {
            const auto &a = ui.hits[i];
            if (!a.text[0])
                continue;
            RECT r{a.x, a.y, a.x + a.w, a.y + a.h};
            wchar_t text[160];
            wide(a.text, text);
            SelectObject(dc, a.style == -5 ? big : (a.id >= Slot && a.id < Slot + 8) ? small : f);
            SetTextColor(dc, a.style == 2    ? RGB(255, 195, 112)
                             : a.style == -2 ? RGB(198, 189, 169)
                             : a.style == -4 ? RGB(252, 182, 91)
                                             : RGB(250, 238, 216));
            DrawTextW(dc, text, -1, &r,
                      (a.style == -4 ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX |
                          DT_END_ELLIPSIS);
        }
        SelectObject(dc, prev);
        DeleteObject(f);
        DeleteObject(big);
        DeleteObject(small);
        SetStretchBltMode(target, HALFTONE);
        SetBrushOrgEx(target, 0, 0, nullptr);
        StretchBlt(target, 0, 0, width, height, dc, 0, 0, ui.w, ui.h, SRCCOPY);
        SelectObject(dc, old);
        DeleteObject(bm);
        DeleteDC(dc);
    }
    void click(int id, int x, int y, bool reset) {
        if (id == Learn) {
            ui.choosing = !(ui.choosing || plug->learn >= 0);
            plug->learn = -1;
            ui.saveArmed = false;
            refresh();
            return;
        }
        if (ui.choosing && arm(id))
            return;
        if (id == Live) {
            if (ui.tuning)
                tune(false);
            ui.rig = false;
            ui.live = !ui.live;
            refresh();
            return;
        }
        if (id == StoreScene) {
            ui.saveArmed = !ui.saveArmed;
            ui.choosing = false;
            plug->learn = -1;
            refresh();
            return;
        }
        if (id >= SceneBtn && id < SceneBtn + 8) {
            int j = id - SceneBtn;
            if (ui.saveArmed) {
                plug->scenes[j].store(plug->snapshot());
                plug->selected = j;
                plug->dirty();
                ui.saveArmed = false;
                say("Szene gespeichert");
            } else {
                remember();
                plug->recall(j, true);
            }
            refresh();
            return;
        }
        if (id == MidiPort) {
            selectPort();
            refresh();
            return;
        }
        if (id == ClearLearn) {
            mappings();
            refresh();
            return;
        }
        if (id == LoadIR) {
            openIR();
            refresh();
            return;
        }
        if (id == IR && !plug->ir.frames) {
            openIR();
            return;
        }
        if (id == MicSelectA || id == MicSelectB) {
            ui.secondMic = id == MicSelectB;
            refresh();
            return;
        }
        if (id == MicDragA || id == MicDragB) {
            remember();
            bool b = id == MicDragB;
            ui.secondMic = b;
            draggingMic = b ? 1 : 0;
            plug->begin(b ? PosB : Position);
            plug->begin(b ? MicYB : MicY);
            if (!b)
                plug->begin(SideA);
            SetCapture(win);
            place(x, y);
            return;
        }
        if (id == Tune || id == Board || id == Rack || id == Rig || (id >= Slot && id < Slot + 8)) {
            ui.live = false;
            ui.saveArmed = false;
        }

        if (id < 0)
            return;
        if (id == Tune) {
            ui.rig = false;
            tune(!ui.tuning);
            refresh();
            return;
        }
        if (id == Quiet) {
            ui.quiet = !ui.quiet;
            plug->tuner.mute = ui.quiet;
            refresh();
            return;
        }
        if (id == AmpMenu) {
            int n = menu(id);
            if (n >= 0) {
                remember();
                if (n <= 4)
                    plug->change(AmpSlot, n / 4.);
                plug->change(AmpLate, n <= 4 ? 0. : (n - 4) / 4.);
            }
            refresh();
            return;
        }
        if (id >= Slot && id < Slot + 8) {
            if (ui.tuning)
                tune(false);
            ui.rig = false;
            ui.page = ((id - Slot) / 4) * 4;
            ui.moving = id - Slot;
            SetCapture(win);
            refresh();
            return;
        }
        if (id == Board || id == Rack || id == Rig) {
            if (ui.tuning)
                tune(false);
            ui.rig = id == Rig;
            if (!ui.rig)
                plug->change(Mode, id == Rack);
            refresh();
            return;
        }
        if (id >= Move) {
            ui.moving = id - Move;
            SetCapture(win);
            return;
        }
        if (id == Help) {
            MessageBoxW(
                win,
                L"WAH / LIVE / MIDI öffnet acht Szenen. Sichern drücken, dann eine Szene "
                L"wählen.\nRechtsklick auf ein Ziel und einen MIDI-CC bewegen.\nAMP + BOX lädt eine "
                L"Impulsantwort und zeigt zwei verschiebbare Mikrofone.\n\n"
                L"Die acht Namen zeigen den Signalweg. Namen ziehen zum Sortieren, anklicken zum "
                L"Seitenwechsel.\nTUNER misst das Eingangssignal. Beim Verlassen wird Stumm aufgehoben.\n\n"
                L"Regler ziehen oder Mausrad · Umschalt für Feinschritte\nStrg + Klick setzt den "
                L"Regler zurück.\n\nGehäuse ziehen zum Sortieren. LED oder Schalter zum Ein- und "
                L"Ausschalten.\nAMP + BOX öffnet die Verstärkerstufe. Nach Slot 0 bedeutet vor dem "
                L"Board.\nTAP zweimal für die Echozeit. SYNC folgt dem Projekttempo.\nA/B wechselt "
                L"zwischen zwei Vergleichen. A > B kopiert die Einstellung.\nDATEI speichert und "
                L"lädt lokale Presets.\n\nKrachwerk 0.3.0   ·   VST3   ·   Offline",
                L"Krachwerk  ·  Bedienung", MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (id == Presets || id == FileMenu) {
            int j = menu(id);
            if (j < 0)
                return;
            if (id == Presets) {
                remember();
                plug->apply(preset(j));
                if (!ui.tuning) {
                    ui.rig = false;
                    ui.live = (j == 16 || j == 18);
                    ui.page = j >= 9 && j <= 12 ? 4 : 0;
                }
            } else
                saveLoad(j == 1);
        } else if (id == AB) {
            auto old = plug->snapshot();
            plug->apply(second);
            second = old;
            ui.alt = !ui.alt;
        } else if (id == Clone) {
            second = plug->snapshot();
            say("Vergleich kopiert");
        } else if (id == Undo || id == Redo)
            swapHistory(id == Undo);
        else if (id == Tap) {
            auto now = GetTickCount64();
            auto ms = now - tapped;
            if (tapped && ms >= 70 && ms <= 1200) {
                remember();
                plug->change(Sync, 0);
                plug->change(Time, normalized(Time, double(ms)));
                char s[64];
                std::snprintf(s, 64, "Zeitmaschine    %d ms", int(ms));
                say(s);
            } else
                say("Für Echozeit nochmals tippen");
            tapped = now;
        } else if (id >= 0 && id < Count) {
            int n = specs[id].steps;
            if (reset) {
                remember();
                plug->change(id, specs[id].init);
            } else if (n == 1) {
                remember();
                plug->change(id, 1. - plug->values[id].load());
            } else if (n > 1) {
                int j = menu(id);
                if (j >= 0) {
                    remember();
                    plug->change(id, double(j) / n);
                }
            } else {
                remember();
                if (id == Time && plug->values[Sync] != 0)
                    plug->change(Sync, 0);
                drag = id;
                oldY = y;
                start = plug->values[id];
                plug->begin(id);
                SetCapture(win);
            }
        }
        refresh();
    }
    void stop(bool commit) {
        if (draggingMic >= 0) {
            bool b = draggingMic == 1;
            draggingMic = -1;
            plug->end(b ? PosB : Position);
            plug->end(b ? MicYB : MicY);
            if (!b)
                plug->end(SideA);
        }
        if (drag >= 0) {
            int i = drag;
            drag = -1;
            plug->end(i);
        }
        if (commit && ui.moving >= 0 && ui.drop >= 0 && ui.moving != ui.drop) {
            Patch p = plug->snapshot();
            moveSlot(p, ui.moving, ui.drop);
            remember();
            for (int id : {Order, OrderB, Pattern})
                if (plug->values[id] != p[id])
                    plug->change(id, p[id]);
            ui.page = (ui.drop / 4) * 4;
        }
        ui.moving = ui.drop = -1;
        if (win && GetCapture() == win)
            ReleaseCapture();
        refresh();
    }
    void move(int x, int y, bool fine) {
        if (draggingMic >= 0) {
            place(x, y);
            return;
        }
        if (drag >= 0) {
            start = norm(drag, start + (oldY - y) / (fine ? 1800. : 190.));
            oldY = y;
            plug->edit(drag, start);
            ui.hover = drag;
            refresh();
            return;
        }
        if (ui.moving >= 0) {
            ui.drop = y >= 650 && y <= 705 && x >= 14 && x < 1118 ? (x - 14) / 138
                      : y < 86 || y > 643 || x < 0 || x >= 1254
                          ? -1
                          : ui.page + std::clamp(last[Mode] > .5 ? (y - 96) / 131 : (x - 20) / 303, 0, 3);
            refresh();
            return;
        }
        int id = ui.find(x, y);
        if (id != ui.hover) {
            ui.hover = id;
            refresh();
        }
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(id < 0                           ? 32512
                                                        : id < Count && !specs[id].steps ? 32645
                                                        : id >= Move                     ? 32646
                                                                                         : 32649)));
    }
    bool wheel(float distance) {
        int i = ui.hover;
        if (i < 0 || i >= Count || specs[i].steps || drag >= 0)
            return false;
        remember();
        if (i == Time && plug->values[Sync] != 0)
            plug->change(Sync, 0);
        plug->change(i, plug->values[i] + distance * ((GetKeyState(VK_SHIFT) & 0x8000) ? .002 : .02));
        refresh();
        return true;
    }
    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        auto e = reinterpret_cast<Editor *>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (!e)
            return DefWindowProcW(w, m, wp, lp);
        int x = GET_X_LPARAM(lp) * 1254 / e->width, y = GET_Y_LPARAM(lp) * Panel::height / e->height;
        auto &u = e->ui;
        switch (m) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            auto dc = BeginPaint(w, &ps);
            e->paint(dc);
            EndPaint(w, &ps);
            return 0;
        }
        case MM_MIM_DATA:
            if (e->inputPort && (HMIDIIN)wp == e->inputPort)
                e->directMidi(DWORD(lp));
            return 0;
        case WM_RBUTTONDOWN:
            e->arm(u.find(x, y));
            return 0;
        case WM_MOUSEMOVE:
            e->move(x, y, wp & MK_SHIFT);
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            e->click(u.find(x, y), x, y, wp & MK_CONTROL);
            return 0;
        case WM_LBUTTONUP:
            e->stop(true);
            return 0;
        case WM_CAPTURECHANGED:
            e->stop(false);
            return 0;
        case WM_MOUSEWHEEL:
            if (e->wheel(GET_WHEEL_DELTA_WPARAM(wp) / 120.f))
                return 0;
            break;
        case WM_TIMER: {
            bool dirty = e->last != e->plug->snapshot() || u.activeScene != e->plug->selected;
            if (e->revision != e->plug->learnRevision) {
                e->revision = e->plug->learnRevision;
                e->say("MIDI / Speicher aktualisiert");
                dirty = true;
            }
            if (u.tuning) {
                double hz = e->plug->tuner.pitch(e->tuningIndex);
                if (hz < 0) {
                    if (++e->stale >= 5)
                        u.pitch = 0;
                } else {
                    e->stale = 0;
                    u.pitch = hz;
                }
                dirty = true;
            }
            for (int j = 0; j < 10; j++) {
                float next = std::max(u.meters[j] * .84f, e->plug->peaks[j].exchange(0));
                if (next < .002f)
                    next = 0;
                if (next != u.meters[j])
                    dirty = true;
                u.meters[j] = next;
            }
            if (u.status[0] && GetTickCount64() > e->until) {
                u.status[0] = 0;
                dirty = true;
            }
            if (dirty)
                e->refresh();
            return 0;
        }
        case WM_NCDESTROY:
            e->closeMidi();
            e->plug->learn = -1;
            if (u.tuning)
                e->tune(false);
            e->win = nullptr;
            SetWindowLongPtrW(w, GWLP_USERDATA, 0);
            break;
        }
        return DefWindowProcW(w, m, wp, lp);
    }
    tresult PLUGIN_API isPlatformTypeSupported(FIDString s) override {
        return s && !strcmp(s, kPlatformTypeHWND) ? kResultOk : kResultFalse;
    }
    tresult PLUGIN_API attached(void *parent, FIDString t) override {
        if (win || !parent || isPlatformTypeSupported(t) != kResultOk)
            return kResultFalse;
        Gdiplus::GdiplusStartupInput cfg;
        ULONG_PTR token;
        if (Gdiplus::GdiplusStartup(&token, &cfg, nullptr) != Gdiplus::Ok)
            return kResultFalse;
        bool loaded = false;
        try {
            loaded = readPNG(101, ui.front, 1254, 1254) && readPNG(102, ui.amp, 836, 558) &&
                     readPNG(103, ui.extra, 1254, 1254) && readPNG(104, ui.gear, 1536, 1024);
            if (loaded)
                ui.render(plug->snapshot());
        } catch (...) {
            loaded = false;
        }
        Gdiplus::GdiplusShutdown(token);
        if (!loaded)
            return kResultFalse;
        win = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_CLIPSIBLINGS | SS_NOTIFY, 0, 0, width, height,
                              (HWND)parent, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!win)
            return kResultFalse;
        SetWindowLongPtrW(win, GWLP_USERDATA, (LONG_PTR)this);
        SetWindowLongPtrW(win, GWLP_WNDPROC, (LONG_PTR)proc);
        SetTimer(win, 1, 42, nullptr);
        ShowWindow(win, SW_SHOW);
        return kResultOk;
    }
    tresult PLUGIN_API removed() override {
        closeMidi();
        plug->learn = -1;
        if (ui.tuning)
            tune(false);
        if (win) {
            stop(false);
            KillTimer(win, 1);
            DestroyWindow(win);
            win = nullptr;
        }
        return kResultOk;
    }
    tresult PLUGIN_API onWheel(float d) override { return wheel(d) ? kResultOk : kResultFalse; }
    tresult PLUGIN_API onKeyDown(Steinberg::char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API onKeyUp(Steinberg::char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API getSize(ViewRect *r) override {
        if (!r)
            return kInvalidArgument;
        *r = ViewRect(0, 0, width, height);
        return kResultOk;
    }
    tresult PLUGIN_API onSize(ViewRect *r) override {
        if (!r || r->getWidth() < 1 || r->getHeight() < 1)
            return kInvalidArgument;
        width = r->getWidth();
        height = r->getHeight();
        if (win)
            MoveWindow(win, 0, 0, width, height, TRUE);
        refresh();
        return kResultOk;
    }
    tresult PLUGIN_API onFocus(TBool) override { return kResultOk; }
    tresult PLUGIN_API setFrame(IPlugFrame *) override { return kResultOk; }
    tresult PLUGIN_API canResize() override { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect *r) override {
        if (!r)
            return kInvalidArgument;
        int x = std::clamp<int>(r->getWidth(), 760, 2508);
        r->right = r->left + x;
        r->bottom = r->top + int(x * double(Panel::height) / 1254 + .5);
        return kResultOk;
    }
};
IPlugView *Plugin::createView(FIDString n) {
    return n && !std::strcmp(n, "editor") ? new (std::nothrow) Editor(this) : nullptr;
}
} // namespace
