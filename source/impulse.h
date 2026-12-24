#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <atomic>
namespace kw {
constexpr int taps = 2048;
struct Impulse {
    uint32_t rate = 0, frames = 0;
    float samples[2][taps]{};
    bool valid() const {
        if (frames > taps || (frames && (rate < 8000 || rate > 384000)))
            return false;
        for (auto &c : samples)
            for (float x : c)
                if (!std::isfinite(x) || std::abs(x) > 16)
                    return false;
        return true;
    }
    // Only use PCM or IEEE float RIFF data. No codecs, metadata or external paths.
    bool decode(const unsigned char *b, size_t n) {
        if (n < 44 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4))
            return false;
        auto word = [](const unsigned char *a) { return uint32_t(a[0]) + (uint32_t(a[1]) << 8); };
        auto dword = [&](const unsigned char *a) { return word(a) + (word(a + 2) << 16); };
        size_t end = 8ull + dword(b + 4);
        if (end > n)
            return false;
        unsigned fmt = 0, bits = 0, channels = 0, stride = 0, sr = 0;
        const unsigned char *data = nullptr;
        size_t bytes = 0;
        for (size_t pos = 12; pos + 8 <= end;) {
            auto h = b + pos;
            auto p = h + 8;
            size_t len = dword(h + 4);
            if (len > end - pos - 8)
                return false;
            if (!memcmp(h, "fmt ", 4) && len >= 16) {
                fmt = word(p);
                channels = word(p + 2);
                sr = dword(p + 4);
                stride = word(p + 12);
                bits = word(p + 14);
                if (fmt == 65534 && len >= 40)
                    fmt = word(p + 24);
            }
            if (!memcmp(h, "data", 4)) {
                data = p;
                bytes = len;
            }
            pos += 8 + len + (len & 1);
        }
        if (!data || sr < 8000 || sr > 384000 || (channels != 1 && channels != 2) ||
            !((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32)) ||
            stride != channels * bits / 8 || bytes < stride || bytes % stride)
            return false;
        Impulse tmp;
        tmp.rate = sr;
        tmp.frames = uint32_t(std::min<size_t>(taps, bytes / stride));
        double peak = 0;
        for (unsigned k = 0; k < 2; k++)
            for (unsigned i = 0; i < tmp.frames; i++) {
                auto a = data + i * stride + (k % channels) * (bits / 8);
                float x = 0;
                if (fmt == 3)
                    std::memcpy(&x, a, 4);
                else {
                    uint32_t u = bits == 16   ? word(a) << 16
                                 : bits == 24 ? (word(a) << 8) | (uint32_t(a[2]) << 24)
                                              : dword(a);
                    x = float(int32_t(u) / 2147483648.);
                }
                if (!std::isfinite(x) || std::abs(x) > 16)
                    return false;
                if (bytes / stride > taps && i >= taps - 64)
                    x *= float(taps - 1 - i) / 64;
                peak = std::max(peak, std::abs(double(x)));
                tmp.samples[k][i] = x;
            }
        if (peak < 1.e-9)
            return false;
        *this = tmp;
        return true;
    }
};
struct Kernel {
    int length = 0;
    float h[2][taps]{};
    void build(const Impulse &src, double sr) {
        length = 0;
        if (!src.frames || !src.valid())
            return;
        double ratio = sr / src.rate;
        length = std::clamp(int(std::round(src.frames * ratio)), 1, taps);
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < length; i++) {
                if (sr == src.rate) {
                    h[k][i] = src.samples[k][i];
                    continue;
                }
                double x = i / ratio, total = 0;
                for (int j = std::max(0, int(x) - 15); j < std::min(int(src.frames), int(x) + 17); j++) {
                    double u = x - j;
                    if (std::abs(u) >= 16)
                        continue;
                    double a = 3.141592653589793 * u * std::min(1., ratio);
                    double w = (.5 + .5 * std::cos(u * 3.141592653589793 / 16));
                    total += src.samples[k][j] * w * (std::abs(a) < 1.e-9 ? 1 : std::sin(a) / a);
                }
                if (src.frames * ratio > taps && i >= taps - 64)
                    total *= (taps - 1 - i) / 64.;
                h[k][i] = float(total / std::max(1., ratio));
            }
    }
};
// One UI writer, one audio reader. The callback pins one immutable bank per block.
struct IRBanks {
    Kernel banks[3];
    std::atomic<int> active{0}, busy{-1};
    void publish(const Impulse &ir, double sr) {
        int i = 0;
        int a = active.load(), b = busy.load();
        while (i == a || i == b)
            i++;
        banks[i].build(ir, sr);
        active.store(i);
    }
    const Kernel *begin() {
        int i = active.load();
        busy.store(i);
        if (i != active.load()) {
            busy.store(-1);
            return nullptr;
        }
        return &banks[i];
    }
    void end() { busy.store(-1); }
};
struct FIR {
    float ring[taps * 2]{};
    int pos = 0;
    void push(double x) {
        pos = (pos + taps - 1) % taps;
        ring[pos] = ring[pos + taps] = float(x);
    }
    double tick(double x, const Kernel &kernel, int channel) {
        push(x);
        const float *p = ring + pos;
        const float *h = kernel.h[channel];
        float sum[8]{};
        int n = kernel.length, j = 0;
        for (; j + 8 <= n; j += 8)
            for (int a = 0; a < 8; a++)
                sum[a] += p[j + a] * h[j + a];
        double y = 0;
        for (float v : sum)
            y += v;
        for (; j < n; j++)
            y += p[j] * h[j];
        return y;
    }
};
} // namespace kw
