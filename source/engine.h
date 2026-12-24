#pragma once
#include <algorithm>
#include <array>
#include "impulse.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace kw {
enum ID {
    Fuzz,
    Tone,
    Level,
    Rate,
    Depth,
    ChorusMix,
    Time,
    Feedback,
    DelayMix,
    Room,
    Damp,
    VerbMix,
    FuzzOn,
    ChorusOn,
    DelayOn,
    VerbOn,
    Volume,
    Bypass,
    Order,
    Blend,
    Sync,
    Input,
    Gate,
    Amp,
    Gain,
    Bass,
    Mid,
    High,
    Cabinet,
    Mic,
    Distance,
    Position,
    Angle,
    AmpSlot,
    Width,
    Mode,
    Pressure,
    Attack,
    MakeUp,
    FlRate,
    FlDepth,
    FlMix,
    PhRate,
    PhDepth,
    PhMix,
    TrRate,
    TrDepth,
    Shape,
    CompOn,
    FlOn,
    PhOn,
    TrOn,
    OrderB,
    Pattern,
    AmpLate,
    Wah,
    Pedal,
    Resonance,
    Sense,
    WahMix,
    Sag,
    Presence,
    MicY,
    MicB,
    PosB,
    MicYB,
    AngleB,
    DistB,
    Balance,
    Flip,
    IR,
    IRLevel,
    SideA,
    Count
};
struct Spec {
    const char *name, *unit;
    double init;
    int steps = 0;
};
constexpr Spec specs[Count] = {{"Kreissaege / Fuzz", "%", .36},
                               {"Kreissaege / Ton", "%", .53},
                               {"Kreissaege / Pegel", "dB", .50},
                               {"Strudel / Rate", "Hz", .30},
                               {"Strudel / Tiefe", "%", .48},
                               {"Strudel / Mix", "%", .33},
                               {"Zeitmaschine / Zeit", "ms", .5},
                               {"Zeitmaschine / Echo", "%", .34},
                               {"Zeitmaschine / Mix", "%", .20},
                               {"Bodennebel / Raum", "%", .49},
                               {"Bodennebel / Ton", "%", .53},
                               {"Bodennebel / Mix", "%", .18},
                               {"Kreissaege", "", 0, 1},
                               {"Strudel", "", 1, 1},
                               {"Zeitmaschine", "", 1, 1},
                               {"Bodennebel", "", 1, 1},
                               {"Master", "dB", .8},
                               {"Bypass", "", 0, 1},
                               {"Reihenfolge", "", 0, 23},
                               {"Gesamtmix", "%", 1},
                               {"Tempo", "", 0, 5},
                               {"Eingang", "dB", .5},
                               {"Noise Gate", "dB", 0},
                               {"Amp", "", 0, 3},
                               {"Gain", "%", .42},
                               {"Bass", "dB", .5},
                               {"Mitten", "dB", .5},
                               {"Hoehen", "dB", .5},
                               {"Box", "", 0, 4},
                               {"Mikrofon", "", 0, 2},
                               {"Abstand", "cm", .22},
                               {"Position", "%", .33},
                               {"Winkel", "Grad", .15},
                               {"Amp nach Slot", "", .25, 4},
                               {"Breite", "%", .5},
                               {"Ansicht", "", 0, 1},
                               {"Schraubstock / Druck", "%", .56},
                               {"Schraubstock / Zeit", "ms", .25},
                               {"Schraubstock / Pegel", "dB", .62},
                               {"Tiefflug / Rate", "Hz", .31},
                               {"Tiefflug / Tiefe", "%", .68},
                               {"Tiefflug / Mix", "%", .44},
                               {"Umlauf / Rate", "Hz", .46},
                               {"Umlauf / Tiefe", "%", .78},
                               {"Umlauf / Mix", "%", .51},
                               {"Herzschlag / Rate", "Hz", .55},
                               {"Herzschlag / Tiefe", "%", .70},
                               {"Herzschlag / Form", "%", .2},
                               {"Schraubstock", "", 0, 1},
                               {"Tiefflug", "", 0, 1},
                               {"Umlauf", "", 0, 1},
                               {"Herzschlag", "", 0, 1},
                               {"Reihenfolge II", "", 0, 23},
                               {"Verteilung", "", 0, 69},
                               {"Amp nach Slot 5-8", "", 0, 4},
                               {"Quakwerk", "", 0, 2},
                               {"Pedal", "%", .38},
                               {"Resonanz", "%", .57},
                               {"Empfindlichkeit", "%", .54},
                               {"Wah Mix", "%", .85},
                               {"Amp Sag", "%", 0},
                               {"Presence", "dB", .5},
                               {"Mikro A vertikal", "%", .5},
                               {"Mikro B", "", .5, 2},
                               {"Mikro B horizontal", "%", .64},
                               {"Mikro B vertikal", "%", .5},
                               {"Mikro B Winkel", "Grad", .23},
                               {"Mikro B Abstand", "cm", .45},
                               {"Anteil Mikro B", "%", 0},
                               {"Mikro B Polaritaet", "", 0, 1},
                               {"IR aktiv", "", 0, 1},
                               {"IR Pegel", "dB", .5},
                               {"Mikro A links", "", 0, 1}};
using Patch = std::array<double, Count>;
inline Patch init() {
    Patch p{};
    for (int i = 0; i < Count; i++)
        p[i] = specs[i].init;
    return p;
}
inline double norm(int i, double v) {
    if (!std::isfinite(v))
        return specs[i].init;
    v = std::clamp(v, 0., 1.);
    int n = specs[i].steps;
    return n ? std::round(v * n) / n : v;
}
inline double plain(int i, double v) {
    if (specs[i].steps)
        return std::round(v * specs[i].steps);
    switch (i) {
    case Attack:
        return .5 + 49.5 * v * v;
    case Presence:
    case IRLevel:
    case MakeUp:
        return v * 24 - 12;
    case TrRate:
        return .5 + 14.5 * v * v;
    case FlRate:
    case PhRate:
    case Rate:
        return .06 * std::pow(100., v);
    case Time:
        return 20. + 1180 * v * v;
    case Volume:
        return 30 * v - 24;
    case Level:
        return 36 * v - 30;
    case Input:
        return 36 * v - 18;
    case Gate:
        return 60 * v - 80;
    case Bass:
    case Mid:
    case High:
        return 24 * v - 12;
    case DistB:
    case Distance:
        return 2 + 98 * v;
    case AngleB:
    case Angle:
        return 75 * v;
    case Width:
        return 200 * v;
    default:
        return v * 100;
    }
}
inline double normalized(int i, double v) {
    if (i == Attack || i == TrRate)
        return norm(i, std::sqrt(std::max(0., (v - .5) / (i == Attack ? 49.5 : 14.5))));
    if (i == Rate || i == FlRate || i == PhRate)
        return norm(i, std::log(std::max(.06, v) / .06) / std::log(100.));
    if (i == Time)
        return norm(i, std::sqrt(std::max(0., (v - 20) / 1180)));
    return norm(i, (v - plain(i, 0)) / (plain(i, 1) - plain(i, 0)));
}
inline std::array<int, 4> permutation(int n) {
    std::array<int, 4> a{0, 1, 2, 3};
    while (n-- > 0)
        std::next_permutation(a.begin(), a.end());
    return a;
}
inline int indexOf(std::array<int, 4> a) {
    for (int i = 0; i < 24; i++)
        if (permutation(i) == a)
            return i;
    return 0;
}
// Separate group order and interleaving preserve the old automatable Order ID and its 24 values.
using Chain = std::array<int, 8>;
constexpr auto masks = []() {
    std::array<int, 70> m{};
    int n = 0;
    for (int k = 255; k >= 0; k--) {
        int t = 0;
        for (int j = 0; j < 8; j++)
            t += (k >> j) & 1;
        if (t == 4)
            m[n++] = k;
    }
    return m;
}();
inline int onId(int j) { return j < 4 ? FuzzOn + j : CompOn + j - 4; }
inline int knobId(int j) { return j < 4 ? 3 * j : Pressure + 3 * (j - 4); }
inline int slotOf(const Patch &p) {
    return p[AmpLate] > 0 ? 4 + int(plain(AmpLate, p[AmpLate])) : int(plain(AmpSlot, p[AmpSlot]));
}
inline Chain route(const Patch &p) {
    auto x = permutation(int(plain(Order, p[Order]))), y = permutation(int(plain(OrderB, p[OrderB])));
    int mask = masks[int(plain(Pattern, p[Pattern]))];
    Chain a{};
    int i = 0, k = 0;
    for (int n = 0; n < 8; n++)
        a[n] = ((mask >> n) & 1) ? y[k++] + 4 : x[i++];
    return a;
}
inline void setRoute(Patch &p, const Chain &a) {
    std::array<int, 4> x{}, y{};
    int i = 0, k = 0, mask = 0;
    for (int n = 0; n < 8; n++)
        if (a[n] < 4)
            x[i++] = a[n];
        else {
            y[k++] = a[n] - 4;
            mask |= 1 << n;
        }
    p[Order] = indexOf(x) / 23.;
    p[OrderB] = indexOf(y) / 23.;
    p[Pattern] = (std::find(masks.begin(), masks.end(), mask) - masks.begin()) / 69.;
}
inline void moveSlot(Patch &p, int from, int to) {
    auto a = route(p);
    int j = a[from];
    int step = to > from ? 1 : -1;
    for (int n = from; n != to; n += step)
        a[n] = a[n + step];
    a[to] = j;
    setRoute(p, a);
}
constexpr const char *labels[][6] = {{"Frei", "1/16", "1/8", "1/8.", "1/4", "1/2"},
                                     {"Aus", "Sahneschnitte", "Dampfhammer", "Basswerk"},
                                     {"Aus", "1x8", "1x12", "2x12", "4x12"},
                                     {"Dynamisch", "Band", "Kondensator"},
                                     {"Boden", "Rack"}};
inline const char *choice(int i, int v) {
    if (i == Wah)
        return v == 0 ? "Aus" : v == 1 ? "Pedal" : "Auto";
    if (i == MicB)
        return labels[3][v];
    int k = i == Sync ? 0 : i == Amp ? 1 : i == Cabinet ? 2 : i == Mic ? 3 : i == Mode ? 4 : -1;
    if (k >= 0)
        return labels[k][v];
    if (specs[i].steps == 1)
        return v ? "An" : "Aus";
    return nullptr;
}
inline void format(int i, double v, char *s) {
    double x = plain(i, norm(i, v));
    if (auto q = choice(i, (int)x)) {
        std::snprintf(s, 64, "%s", q);
        return;
    }
    if (i == Pattern) {
        for (int k = 0; k < 8; k++)
            s[k] = ((masks[int(x)] >> k) & 1) ? 'B' : 'A';
        s[8] = 0;
        return;
    }
    if (i == Order || i == OrderB) {
        int k = 0;
        for (int a : permutation(int(x)))
            s[k++] = (i == Order ? "FCDR" : "KPGT")[a];
        s[k] = 0;
        return;
    }
    if (i == Gate && v <= 0) {
        std::strcpy(s, "Aus");
        return;
    }
    std::snprintf(s, 64,
                  (i == Rate || i == TrRate || i == PhRate || i == FlRate || i == Attack || i == MakeUp)
                      ? "%.2f"
                  : (i == Volume || i == Input || i == Level || i == Bass || i == High || i == Mid) ? "%.1f"
                                                                                                    : "%.0f",
                  x);
}
constexpr const char *sounds[] = {
    "Freier Flug", "Garagenbrett", "Glas & Draht", "Basskeller",  "Nachtfahrt", "Stimme nah", "Bandraum",
    "Wolkenmeer",  "Direkt",       "Drahtseil",    "Düsenflug",   "Sternwarte", "Herzkammer", "Nachtschicht",
    "Funkstrecke", "Federdruck",   "Quakwerk",     "Kupferdraht", "Nachtbus"};
inline Patch preset(int j) {
    Patch p = init();
    switch (j) {
    case 1:
        p[FuzzOn] = 1;
        p[Fuzz] = .24;
        p[Level] = .46;
        p[ChorusOn] = p[DelayOn] = 0;
        p[VerbMix] = .12;
        p[Amp] = 2. / 3;
        p[Cabinet] = 1;
        p[Gate] = .34;
        break;
    case 2:
        p[Amp] = 1. / 3;
        p[Cabinet] = .5;
        p[Depth] = .26;
        p[High] = .62;
        p[Time] = .26;
        p[DelayMix] = .12;
        break;
    case 3:
        p[Amp] = 1;
        p[Cabinet] = .75;
        p[ChorusOn] = p[VerbOn] = p[DelayOn] = 0;
        p[Bass] = .57;
        p[Mid] = .57;
        p[Blend] = .74;
        break;
    case 4:
        p[Sync] = .6;
        p[Feedback] = .54;
        p[ChorusMix] = .16;
        p[DelayMix] = .33;
        p[Room] = .68;
        p[Width] = .61;
        break;
    case 5:
        p[ChorusOn] = 0;
        p[Time] = .236;
        p[Feedback] = .06;
        p[DelayMix] = .1;
        p[VerbMix] = .12;
        p[Room] = .28;
        break;
    case 6:
        p[ChorusOn] = p[DelayOn] = 0;
        p[Room] = .20;
        p[VerbMix] = .25;
        p[Damp] = .68;
        break;
    case 7:
        p[Rate] = .14;
        p[Depth] = .78;
        p[DelayMix] = .36;
        p[Feedback] = .64;
        p[Room] = .91;
        p[VerbMix] = .49;
        break;
    case 9:
        p = preset(8);
        p[CompOn] = 1;
        p[Pressure] = .79;
        p[Attack] = .09;
        p[MakeUp] = .77;
        break;
    case 10:
        p = preset(8);
        p[FlOn] = 1;
        p[FlDepth] = .96;
        p[FlRate] = .48;
        break;
    case 11:
        p = preset(8);
        p[PhOn] = 1;
        p[PhRate] = .57;
        p[PhDepth] = .92;
        break;
    case 12:
        p = preset(8);
        p[TrOn] = 1;
        p[TrDepth] = .87;
        p[Shape] = .68;
        p[TrRate] = .47;
        break;
    case 13:
        p = preset(7);
        p[TrOn] = p[PhOn] = 1;
        p[TrDepth] = .55;
        p[TrRate] = .37;
        setRoute(p, {4, 0, 1, 6, 5, 7, 2, 3});
        break;
    case 14:
        p = preset(2);
        p[ChorusOn] = 0;
        p[CompOn] = p[PhOn] = 1;
        p[PhDepth] = .63;
        p[PhMix] = .35;
        setRoute(p, {4, 0, 6, 1, 5, 7, 2, 3});
        p[AmpSlot] = .5;
        break;
    case 15:
        p = preset(2);
        p[Sag] = .53;
        p[Presence] = .6;
        p[Balance] = .38;
        p[Gain] = .54;
        break;
    case 16:
        p = preset(8);
        p[Wah] = 1;
        p[WahMix] = .87;
        p[Sense] = .41;
        p[Resonance] = .64;
        break;
    case 17:
        p = preset(1);
        p[FuzzOn] = 0;
        p[Sag] = .78;
        p[Gain] = .37;
        p[Presence] = .65;
        p[Balance] = .31;
        break;
    case 18:
        p = preset(14);
        p[Wah] = .5;
        p[Pedal] = .57;
        p[Sag] = .42;
        p[DelayMix] = .25;
        break;
    case 8:
        p[ChorusOn] = p[DelayOn] = p[VerbOn] = 0;
        break;
    }
    return p;
}
constexpr double pi = 3.141592653589793;
inline double db(double x) { return std::exp(x * .11512925464970229); }
inline double sat(double x) {
    x = std::clamp(x, -3., 3.);
    return x * (27 + x * x) / (27 + 9 * x * x);
}
inline double clean(double x) {
    return std::isfinite(x) && std::abs(x) > 1e-24 ? std::clamp(x, -16., 16.) : 0;
}
inline double blend(double a, double b, double t) { return a + t * (b - a); }
struct Line {
    std::vector<double> data;
    int pos = 0;
    void setup(int size) {
        data.assign(size, 0);
        pos = 0;
    }
    void push(double x) {
        data[pos] = clean(x);
        if (++pos == (int)data.size())
            pos = 0;
    }
    double read(double n) const {
        int k = (int)n;
        int a = pos - k;
        if (a < 0)
            a += (int)data.size();
        int b = a ? a - 1 : (int)data.size() - 1;
        return blend(data[a], data[b], n - k);
    }
};
struct LP {
    double z = 0;
    double tick(double x, double a) {
        z += a * (x - z);
        if (std::abs(z) < 1e-24)
            z = 0;
        return z;
    }
};
struct MicFilter {
    LP one, two, air;
    double process(double x, double type, double distance, double k, double bright) {
        double z = two.tick(one.tick(x, k), k);
        double hi = z - air.tick(z, bright);
        return (z + hi * (type == 0 ? .58 : type == 1 ? -.42 : 1.04)) * (1.12 - .45 * distance);
    }
};
struct Channel {
    LP supply, edge, blocking, power;
    MicFilter second;
    double band = 0, low = 0, prevTube = 0;
    FIR fir;
    Line chorus, tape, comb;
    double ap[6]{}, resonant = 0;
    LP dc, tone, feedback, lo, hi, body, cab1, cab2, air, pre;
    double prev = 0, last = 0;
};
struct Engine {
    const Kernel *impulse = nullptr;
    double wahEnvelope = 0;
    Channel ch[2];
    // Four decorrelated delay lines, orthogonal feedback and high-frequency damping.
    Line room[4];
    LP dark[4];
    double fs = 48000, phase = 0, wow = 0, dt = 0, env = 0, gate = 1, slew = 0, release = 0;
    double cut[8]{}, meter[10]{}, tempo = 120;
    Patch p{}, goal{};
    int order = -1;
    Chain path{};
    double motion[3]{}, follower = 0;
    double hz(double f) const { return 1 - std::exp(-2 * pi * f / fs); }
    void setup(double sr, const Patch &initial) {
        fs = sr;
        wahEnvelope = 0;
        impulse = nullptr;
        phase = wow = env = 0;
        gate = 1;
        slew = hz(30);
        release = hz(3);
        order = -1;
        dt = 0;
        follower = 0;
        std::fill_n(motion, 3, 0.);
        p = goal = initial;
        for (auto &c : ch) {
            c = Channel{};
            c.comb.setup(int(.012 * fs) + 8);
            c.chorus.setup(int(.065 * fs) + 8);
            c.tape.setup(int(2.51 * fs) + 8);
        }
        constexpr double delays[] = {.03013, .03791, .04259, .05317};
        for (int j = 0; j < 4; j++) {
            room[j].setup(int(fs * delays[j]) | 1);
            dark[j] = {};
        }
        constexpr double f[] = {24, 190, 1900, 5200, 110, 3300, 6500, 65};
        for (int j = 0; j < 8; j++)
            cut[j] = hz(f[j]);
        std::fill_n(meter, 10, 0.);
    }
    void fuzz(double &x, int k) {
        auto &c = ch[k];
        double h = x - c.dc.tick(x, cut[0]);
        const double drive = 3 + 65 * p[Fuzz] * p[Fuzz];
        auto shape = [&](double v) { return sat(v * drive + .12) - sat(.12); };
        double y = .5 * (shape(.5 * (h + c.prev)) + shape(h));
        c.prev = h;
        x = c.tone.tick(y, hz(430 + 11500 * p[Tone] * p[Tone])) * db(plain(Level, p[Level]));
    }
    void space(double *s) {
        double v[4], sum = 0;
        double damp = hz(1150 + 11500 * p[Damp] * p[Damp]);
        for (int i = 0; i < 4; i++) {
            v[i] = dark[i].tick(room[i].data[room[i].pos], damp);
            sum += v[i] * .5;
        }
        double feed = .54 + .436 * p[Room];
        for (int i = 0; i < 4; i++)
            room[i].push(.38 * (i < 2 ? 1 : -1) * s[i % 2] + feed * (v[i] - sum));
        s[0] = blend(s[0], .65 * (v[0] + v[1] - v[2]), p[VerbMix]);
        s[1] = blend(s[1], .65 * (v[1] + v[2] - v[3]), p[VerbMix]);
    }
    // Compact amp, three-band tone stack and analytic speaker/mic approximation.
    void rig(double &x, int k) {
        auto &c = ch[k];
        int a = int(plain(Amp, goal[Amp])), box = int(plain(Cabinet, goal[Cabinet]));
        if (a) {
            double y = x - c.pre.tick(x, hz(a == 3 ? 27 : 74));
            double g = 1 + p[Gain] * p[Gain] * (a == 2 ? 70 : a == 1 ? 7 : 14);
            double t = .5 * (sat((c.last + y) * .5 * g) + sat(y * g));
            c.last = y;
            if (a == 2)
                t = sat(t * 2.35);
            double low = c.lo.tick(t, cut[1]), high = t - c.hi.tick(t, cut[2]);
            x = .5 * sat(low * db(plain(Bass, p[Bass])) + (t - low - high) * db(plain(Mid, p[Mid])) +
                         high * db(plain(High, p[High])));
        }
        if (a && p[Sag] > 0) {
            double strength = p[Sag];
            double supply = c.supply.tick(std::abs(x), hz(std::abs(x) > c.supply.z ? 20 : 2.7));
            double drive = (1.45 + 2.7 * strength) / (1 + strength * 2.9 * supply);
            double bias = .085 * strength;
            auto tube = [&](double v) { return std::tanh(v * drive + bias) - std::tanh(bias); };
            double y = (tube(x) + tube(.5 * (c.prevTube + x))) * .5;
            c.prevTube = x;
            y -= c.blocking.tick(y, hz(19));
            y = c.power.tick(y, hz(9400));
            x = blend(x, .64 * y, strength);
        }
        if (a && p[Presence] != .5)
            x += (x - c.edge.tick(x, hz(2800))) * (db(plain(Presence, p[Presence])) - 1);
        double irSample = 0;
        bool useIR = impulse && impulse->length > 0;
        if (useIR) {
            if (p[IR] > 0)
                irSample = c.fir.tick(x, *impulse, k) * db(plain(IRLevel, p[IRLevel]));
            else
                c.fir.push(x); // Keep history ready while the cabinet IR is bypassed.
        }
        if (box) {
            double y = x - c.body.tick(x, hz(155 - 27 * box));
            auto cutoff = [&](double horiz, double vert, double angle) {
                double radius = std::min(1., std::sqrt(horiz * horiz + 4 * (vert - .5) * (vert - .5)));
                return (6450 - 380 * box) * (1 - .37 * radius) * (1 - .29 * angle);
            };
            double f = cutoff(p[Position], p[MicY], p[Angle]);
            double z = c.cab2.tick(c.cab1.tick(y, hz(f)), hz(f));
            double bright = z - c.air.tick(z, cut[2]);
            double m = plain(Mic, goal[Mic]);
            x = (z + bright * (m == 0 ? .58 : m == 1 ? -.42 : 1.04)) * (1.12 - .45 * p[Distance]);
            if (p[Balance] > 0) {
                double fb = cutoff(std::abs(2 * p[PosB] - 1), p[MicYB], p[AngleB]);
                double other = c.second.process(y, plain(MicB, goal[MicB]), p[DistB], hz(fb), cut[2]);
                x = blend(x, other * (1 - 2 * p[Flip]), p[Balance]);
            }
        }
        if (useIR && p[IR] > 0)
            x = blend(x, irSample, p[IR]);
    }
    void quack(double *s) {
        double level = std::max(std::abs(s[0]), std::abs(s[1]));
        wahEnvelope += hz(level > wahEnvelope ? 24 : 1.8) * (level - wahEnvelope);
        if (wahEnvelope < 1e-22)
            wahEnvelope = 0;
        double autoPos = std::clamp(p[Pedal] * .45 + wahEnvelope * (.5 + 17 * p[Sense] * p[Sense]), 0., 1.);
        double pos = blend(p[Pedal], autoPos, std::clamp(2 * p[Wah] - 1., 0., 1.));
        double g = std::tan(pi * std::min(.39, 310 * std::pow(8.1, pos) / fs));
        double k = 1. / (1.05 + 9 * p[Resonance] * p[Resonance]);
        double amount = p[WahMix] * std::min(1., 2 * p[Wah]);
        for (int i = 0; i < 2; i++) {
            auto &c = ch[i];
            double x = s[i];
            double band = (c.band + g * (x - c.low)) / (1 + g * (g + k)), low = c.low + g * band;
            c.band = clean(2 * band - c.band);
            c.low = clean(2 * low - c.low);
            s[i] = blend(x, .34 * x + 1.5 * std::sqrt(k) * band, amount);
        }
    }
    void extra(int j, double *wet) {
        if (j == 4) {
            // Stereo-linked detector. Attack and release follow one time control.
            double peak = std::max(std::abs(wet[0]), std::abs(wet[1]));
            double ms = plain(Attack, p[Attack]);
            double tau = peak > follower ? ms : 55 + 5 * ms;
            follower += (1 - std::exp(-1000 / (fs * tau))) * (peak - follower);
            if (follower < 1e-22)
                follower = 0;
            double strength = p[Pressure], threshold = db(-3 - 37 * strength);
            double correction =
                follower <= threshold ? 1. : std::pow(threshold / follower, 1. - 1. / (1 + 9 * strength));
            double g = correction * db(plain(MakeUp, p[MakeUp]));
            wet[0] *= g;
            wet[1] *= g;
            return;
        }
        int id = knobId(j);
        double &phase = motion[j - 5];
        phase += plain(id, p[id]) / fs;
        phase -= std::floor(phase);
        if (j == 7) {
            double v = std::sin(2 * pi * phase);
            double shape = 1. + p[Shape] * p[Shape] * 11;
            double g = 1. - .5 * p[TrDepth] * (1. - std::tanh(v * shape) / std::tanh(shape));
            wet[0] *= g;
            wet[1] *= g;
            return;
        }
        for (int k = 0; k < 2; k++) {
            auto &c = ch[k];
            double wave = std::sin(2 * pi * (phase + k * .115));
            double x = wet[k];
            if (j == 5) {
                double delay = std::max(1., fs * (.0032 + .00295 * p[FlDepth] * wave));
                double y = c.comb.read(delay);
                c.comb.push(x + (.28 + .40 * p[FlDepth]) * sat(y));
                wet[k] = blend(x, .78 * y, p[FlMix]);
            } else {
                // Six first-order all-pass sections and gently limited feedback.
                double f = std::min(.39 * fs, 660 * std::exp(1.86 * p[PhDepth] * wave));
                double t = std::tan(pi * f / fs), a = (t - 1) / (t + 1);
                double y = x + .36 * sat(c.resonant);
                for (auto &z : c.ap) {
                    double out = a * y + z;
                    z = clean(y - a * out);
                    y = out;
                }
                c.resonant = clean(y);
                wet[k] = blend(x, y, p[PhMix]);
            }
        }
    }
    void tick(double &l, double &r) {
        for (int i = 0; i < Count; i++) {
            p[i] += slew * (goal[i] - p[i]);
            if (std::abs(goal[i] - p[i]) < 1e-12)
                p[i] = goal[i];
        }
        int perm = int(plain(Order, goal[Order])) + 24 * int(plain(OrderB, goal[OrderB])) +
                   576 * int(plain(Pattern, goal[Pattern]));
        if (order != perm) {
            path = route(goal);
            order = perm;
        }
        double raw[2] = {clean(l), clean(r)}, gain = db(plain(Input, p[Input]));
        double s[2] = {raw[0] * gain, raw[1] * gain};
        env = std::max(std::max(std::abs(s[0]), std::abs(s[1])), env * (1 - release));
        gate += ((goal[Gate] == 0 || env > db(plain(Gate, p[Gate]))) ? slew * (1 - gate) : -release * gate);
        for (double &x : s)
            x *= gate;
        if (p[Wah] > 0)
            quack(s);
        phase += plain(Rate, p[Rate]) / fs;
        if (phase >= 1)
            phase -= 1;
        wow += .47 / fs;
        if (wow >= 1)
            wow -= 1;
        constexpr double beats[] = {0, .25, .5, .75, 1, 2};
        int sync = (int)plain(Sync, goal[Sync]);
        double ms = sync ? 60000 * beats[sync] / tempo : plain(Time, p[Time]);
        double target = fs * .001 * std::clamp(ms, 20., 2500.);
        if (!dt)
            dt = target;
        dt += .16 * slew * (target - dt);
        int slot = slotOf(goal);
        for (int n = 0; n < 9; n++) {
            if (n == slot)
                for (int k = 0; k < 2; k++)
                    rig(s[k], k);
            if (n == 8)
                break;
            int j = path[n];
            double on = p[onId(j)];
            double wet[2] = {s[0] * on, s[1] * on};
            if (j >= 4)
                extra(j, wet);
            else if (j == 3)
                space(wet);
            else
                for (int k = 0; k < 2; k++) {
                    auto &c = ch[k];
                    double &x = wet[k];
                    if (!j)
                        fuzz(x, k);
                    if (j == 1) {
                        double y = c.chorus.read(
                            fs * (.014 + .008 * p[Depth] * std::sin(2 * pi * (phase + k * .28))));
                        c.chorus.push(x);
                        x = blend(x, y, p[ChorusMix]);
                    }
                    if (j == 2) {
                        double y = c.tape.read(dt + fs * .00024 * std::sin(2 * pi * wow));
                        c.tape.push(x + .91 * p[Feedback] * sat(c.feedback.tick(y, cut[3])));
                        x = blend(x, y, p[DelayMix]);
                    }
                }
            for (int k = 0; k < 2; k++) {
                s[k] = blend(s[k], wet[k], on);
                meter[j] = std::max(meter[j], std::abs(s[k]));
            }
        }
        const double mono = (s[0] + s[1]) * .5, vol = db(plain(Volume, p[Volume]));
        for (int k = 0; k < 2; k++) {
            double y = vol * blend(raw[k], blend(mono, s[k], 2 * p[Width]), p[Blend]);
            if (std::abs(y) > .95 && std::abs(y - raw[k]) > 1e-12)
                y = std::copysign(.95 + .05 * sat((std::abs(y) - .95) * 20), y);
            s[k] = p[Bypass] == 1 ? raw[k] : clean(blend(y, raw[k], p[Bypass]));
            meter[8 + k] = std::max(meter[8 + k], std::abs(s[k]));
        }
        l = s[0];
        r = s[1];
    }
};
} // namespace kw
