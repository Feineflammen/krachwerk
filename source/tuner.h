#pragma once
#include "engine.h"
#include <atomic>
#include <cstdint>
namespace kw {
// Only decimation and a fixed-size ring run in process(). The pitch search runs on the editor timer.
struct Tuner {
    static constexpr unsigned length = 2048, window = 1408;
    std::atomic<float> buffer[length]{};
    std::atomic<unsigned> published{0};
    std::atomic<double> frequency{8000};
    std::atomic<bool> listening{false}, mute{false};
    int div = 1, count = 0;
    double lp = 0, lp2 = 0, alpha = 0, out = 1, slew = 1;
    unsigned end = 0;
    void setup(double fs) {
        div = std::max(1, int(fs / 8000.));
        frequency = fs / div;
        end = count = published = 0;
        lp = lp2 = 0;
        out = 1;
        alpha = 1 - std::exp(-2 * pi * 1900 / fs);
        slew = 1 - std::exp(-1. / (.004 * fs));
    }
    void feed(double x) {
        lp += alpha * (clean(x) - lp);
        lp2 += alpha * (lp - lp2);
        if (++count < div)
            return;
        count = 0;
        buffer[end % length].store(float(lp2), std::memory_order_relaxed);
        published.store(++end, std::memory_order_release);
    }
    void fade(double &l, double &r, bool quiet) {
        double dest = quiet ? 0. : 1.;
        out += slew * (dest - out);
        if (std::abs(out - dest) < 1e-8)
            out = dest;
        l *= out;
        r *= out;
    }
    double pitch(unsigned &last) const {
        unsigned head = published.load(std::memory_order_acquire);
        if (head == last)
            return -1;
        last = head;
        double sr = frequency;
        if (head < window || sr < 6000)
            return 0;
        double s[window], energy = 0, mean = 0;
        for (unsigned k = 0; k < window; k++) {
            s[k] = buffer[(head - 1 - k) % length].load(std::memory_order_relaxed);
            mean += s[k];
        }
        if (published.load(std::memory_order_acquire) - head > length - window)
            return 0;
        mean /= window;
        for (unsigned k = 0; k < window; k++) {
            s[k] -= mean;
            if (k < 480)
                energy += s[k] * s[k];
        }
        if (energy < .00005)
            return 0;
        // Normalized autocorrelation. Select the first convincing local maximum
        // near the best match to avoid locking to integer multiples of the period.
        int low = std::max(3, int(sr / 1150.)), high = std::min(630, int(sr / 27.));
        double corr[640]{}, best = 0;
        for (int lag = low - 1; lag <= high + 1; lag++) {
            double xy = 0, xx = 0, yy = 0;
            for (int k = 0; k < 720; k++) {
                double x = s[k], y = s[k + lag];
                xy += x * y;
                xx += x * x;
                yy += y * y;
            }
            corr[lag] = xy / std::sqrt(xx * yy + 1e-24);
            if (lag >= low && lag <= high)
                best = std::max(best, corr[lag]);
        }
        if (best < .77)
            return 0;
        for (int n = low; n <= high; n++) {
            double a = corr[n - 1], b = corr[n], c = corr[n + 1];
            if (b < best - .045 || b <= a || b < c)
                continue;
            double period = n + std::clamp(.5 * (a - c) / (a - 2 * b + c), -.5, .5);
            for (int q = std::min(6, int((high - 2) / period)); q >= 2; q--) {
                int lag = int(std::round(q * period));
                if (lag < 3 || lag + 2 > high)
                    continue;
                int i = lag;
                for (int z = lag - 2; z <= lag + 2; z++)
                    if (corr[z] > corr[i])
                        i = z;
                if (corr[i] < best - .04 || corr[i] <= corr[i - 1] || corr[i] <= corr[i + 1])
                    continue;
                period =
                    (i + .5 * (corr[i - 1] - corr[i + 1]) / (corr[i - 1] - 2 * corr[i] + corr[i + 1])) / q;
                break;
            }
            double f = sr / period;
            return f >= 27 && f <= 1120 ? f : 0;
        }
        return 0;
    }
};
} // namespace kw
