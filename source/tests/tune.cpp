#include "../tuner.h"
#include <cassert>
#include <cstdio>
using namespace kw;
int main() {
    double worst = 0;
    for (double fs : {32000., 44100., 48000., 88200., 96000., 192000.}) {
        Tuner t;
        for (double f : {30.8677, 41.203, 55., 82.407, 110., 146.83, 196., 246.94, 329.63, 440., 466.164,
                         659.255, 987.767}) {
            t.setup(fs);
            unsigned n = 0;
            for (int j = 0; j < int(fs * .34); j++) {
                double a = 2 * pi * f * j / fs;
                t.feed(.13 * std::exp(-2. * j / fs) *
                       (std::sin(a) + .46 * std::sin(2 * a) + .24 * std::sin(3 * a)));
            }
            double hz = t.pitch(n);
            double error = std::abs(1200 * std::log2(hz / f));
            if (error > 5)
                std::printf("fs %.0f f %.3f result %.3f err %.3f\n", fs, f, hz, error);
            worst = std::max(worst, error);
            for (int j = 0; j < fs * .3; j++)
                t.feed(0);
            assert(t.pitch(n) == 0);
        }
        double a, b;
        for (int j = 0; j < fs * .1; j++) {
            a = b = 1;
            t.fade(a, b, true);
        }
        assert(a == 0 && b == 0);
        for (int j = 0; j < fs * .1; j++) {
            a = b = 1;
            t.fade(a, b, false);
        }
        assert(a == 1 && b == 1);
    }
    printf("78 pitch tests, max error %.3f cents, silence and mute ramp OK\n", worst);
    return worst >= 5;
}
