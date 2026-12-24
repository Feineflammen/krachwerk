#include "../engine.h"
#include <cassert>
#include <limits>
#include <random>
#include <cstdint>
using namespace kw;
void exercise() {
    for (int i = 0; i < Count; i++)
        for (int j = 0; j <= 100; j++) {
            double v = norm(i, j / 100.);
            assert(std::abs(normalized(i, plain(i, v)) - v) < 1e-8);
            char t[64];
            format(i, v, t);
            assert(*t);
        }
    for (int j = 0; j < 24; j++)
        assert(indexOf(permutation(j)) == j);
    Chain seq = {0, 1, 2, 3, 4, 5, 6, 7};
    int permutations = 0;
    do {
        Patch p = init();
        setRoute(p, seq);
        assert(route(p) == seq);
        permutations++;
    } while (std::next_permutation(seq.begin(), seq.end()));
    assert(permutations == 40320);
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++) {
            Patch p = init();
            moveSlot(p, i, j);
            assert(route(p)[j] == i);
            moveSlot(p, j, i);
            assert(p == init());
        }
    puts("All 40320 routes and 64 slot moves OK");
    Engine d;
    for (double fs : {1234.568, 8000., 44100., 48000., 96000., 192000., 384000., 1234567.8}) {
        auto p = init();
        p[Bypass] = 1;
        d.setup(fs, p);
        for (int n = 0; n < 100; n++) {
            double l = .9, r = -.4;
            d.tick(l, r);
            assert(l == .9 && r == -.4);
        }
        p = preset(8);
        d.setup(fs, p);
        double l = .6, r = -.8;
        d.tick(l, r);
        assert(std::abs(l - .6) < 1e-10 && std::abs(r + .8) < 1e-10);
        l = std::numeric_limits<double>::quiet_NaN();
        r = std::numeric_limits<double>::infinity();
        d.tick(l, r);
        assert(l == 0 && r == 0);
        for (int i = 0; i < Count; i++)
            d.goal[i] = 1;
        d.goal[Bypass] = 0;
        d.goal[Sync] = 0;
        for (int j = 0; j < 6000; j++) {
            l = std::sin(j * .01);
            r = .2;
            d.tick(l, r);
            assert(std::isfinite(l) && std::isfinite(r));
        }
    }
    puts("Mappings, signal order, dry signal, bypass, NaN and extreme rates OK");
    for (int effect = 0; effect < 4; effect++) {
        Patch p = preset(8);
        p[FuzzOn + effect] = 1;
        d.setup(48000, p);
        double energy = 0, tail = 0;
        for (int n = 0; n < 48000; n++) {
            double in = n == 0 ? .7 : 0, l = in, r = in;
            d.tick(l, r);
            energy += std::abs(l - in);
            if (n > 300)
                tail += std::abs(l);
        }
        assert(energy > .01);
        if (effect)
            assert(tail > .01);
    }
    puts("Four independent impulse responses and effect tails OK");
    for (int i = 4; i < 8; i++) {
        auto p = preset(8);
        p[onId(i)] = 1;
        d.setup(48000, p);
        double energy = 0;
        for (int k = 0; k < 48000; k++) {
            double in = .66 * std::sin(.03 * k), l = in, r = in;
            d.tick(l, r);
            energy += (l - in) * (l - in);
        }
        assert(energy > 1.);
    }
    puts("Four new effects change the input independently OK");
    std::mt19937 rnd(49);
    d.setup(44100, init());
    for (int n = 0; n < 240000; n++) {
        if (!(n % 300))
            for (int j = 0; j < Count; j++)
                d.goal[j] = norm(j, (rnd() % 1001) / 1000.);
        double l = std::sin(n * .06), r = std::cos(n * .1);
        d.tick(l, r);
        assert(std::abs(l) <= 1.00001 && std::abs(r) <= 1.00001);
    }
    puts("240000 samples with randomized parameter changes OK");
    Engine b;
    d.setup(48000, preset(7));
    b.setup(48000, preset(7));
    for (int n = 0; n < 96000; n++) {
        double l = std::sin(n * .06) * .3, r = 0, a = l, c = r;
        b.goal[Mode] = int(n / 120) % 2;
        b.tick(a, c);
        d.tick(l, r);
        assert(l == a && r == c);
    }
    puts("View switching preserves bit-identical stereo output OK");
}
// Original physical string approximation for an offline comparison.
void demo() {
    const int fs = 48000, frames = fs * 4;
    std::vector<double> dry(frames);
    std::mt19937 rand(701);
    const double notes[] = {110, 164.81, 220, 261.63, 329.63, 440, 392, 293.66, 220, 164.81};
    const double starts[] = {.05, .075, .10, .46, .74, 1., 1.34, 1.51, 1.74, 2.1};
    for (int j = 0; j < 10; j++) {
        int count = int(fs / notes[j] - .5);
        std::vector<double> str(count);
        double lp = 0;
        for (double &a : str) {
            lp += .46 * ((int(rand() % 20001) - 10000) * .0001 - lp);
            a = lp;
        }
        double mean = 0;
        for (auto a : str)
            mean += a / count;
        for (double &a : str)
            a -= mean;
        int off = int(fs * starts[j]);
        for (int n = 0; n + off < frames; n++) {
            int k = n % count;
            dry[off + n] += .27 * str[k] * std::exp(-4. * n / fs) * std::min(1., n / 80.);
            str[k] = .497 * (str[k] + str[(k + 1) % count]);
        }
    }
    std::vector<int16_t> result;
    for (int j : {8, 15, 16, 17, 18}) {
        Engine e;
        e.setup(fs, preset(j));
        std::vector<double> clip;
        double peak = .01;
        for (int n = 0; n < frames; n++) {
            double l = dry[n], r = l;
            if (j == 18)
                e.goal[Pedal] = .5 + .45 * std::sin(n * 2 * pi * 1.35 / fs);
            e.tick(l, r);
            for (double s : {l, r}) {
                s *= std::min(1., (frames - n) / 12000.);
                clip.push_back(s);
                peak = std::max(peak, std::abs(s));
            }
        }
        double sum = 0;
        for (double s : clip)
            sum += s * s;
        const double scale = std::min(27200. / peak, 1820. / std::sqrt(sum / clip.size()));
        for (double s : clip)
            result.push_back(int16_t(scale * s));
    }
    FILE *f = fopen("Krachwerk-0.3.0-Demo.wav", "wb");
    assert(f);
    auto number = [&](uint32_t x, int n = 4) { fwrite(&x, 1, n, f); };
    fwrite("RIFF", 1, 4, f);
    number(36 + result.size() * 2);
    fwrite("WAVEfmt ", 1, 8, f);
    number(16);
    number(1, 2);
    number(2, 2);
    number(fs);
    number(4 * fs);
    number(4, 2);
    number(16, 2);
    fwrite("data", 1, 4, f);
    number(result.size() * 2);
    fwrite(result.data(), 2, result.size(), f);
    fclose(f);
}
int main(int argc, char **) {
    exercise();
    if (argc > 1)
        demo();
}
