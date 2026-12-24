#include "../plugin.cpp"
#include <cassert>
#include <vector>
#include <cstdio>
using Bytes = std::vector<unsigned char>;
Bytes wave(int bits, int channelCount, int tag, int rate, const std::vector<double> &data) {
    Bytes b;
    auto put = [&](uint32_t v, int n = 4) {
        for (int i = 0; i < n; i++)
            b.push_back((v >> (i * 8)) & 255);
    };
    auto tag4 = [&](const char *q) { b.insert(b.end(), q, q + 4); };
    unsigned size = unsigned(data.size()) * (bits / 8);
    tag4("RIFF");
    put(36 + size + (size & 1));
    tag4("WAVE");
    tag4("fmt ");
    put(16);
    put(tag, 2);
    put(channelCount, 2);
    put(rate);
    put(rate * channelCount * bits / 8);
    put(channelCount * bits / 8, 2);
    put(bits, 2);
    tag4("data");
    put(size);
    for (double x : data) {
        uint32_t u = 0;
        if (tag == 3) {
            float v = float(x);
            std::memcpy(&u, &v, 4);
        } else
            u = uint32_t(int32_t(x * double(1u << (bits - 1))));
        put(u, bits / 8);
    }
    if (size & 1)
        b.push_back(0);
    return b;
}
void makeIR(const char *path, double box, double mic, double distance) {
    Engine e;
    auto p = preset(8);
    p[Cabinet] = box;
    p[Mic] = mic;
    p[Distance] = distance;
    e.setup(48000, p);
    std::vector<double> data;
    for (int n = 0; n < 2048; n++) {
        double x = n == 0 ? 1 : 0;
        e.rig(x, 0);
        data.push_back(x);
    }
    auto b = wave(32, 1, 3, 48000, data);
    auto f = std::fopen(path, "wb");
    assert(f);
    assert(std::fwrite(b.data(), 1, b.size(), f) == b.size());
    std::fclose(f);
    Impulse ir;
    assert(ir.decode(b.data(), b.size()));
    Kernel k;
    k.build(ir, 48000);
    FIR convolve;
    for (int i = 0; i < 2048; i++)
        assert(std::abs(convolve.tick(i == 0 ? 1 : 0, k, 0) - data[i]) < 1e-6);
}
int main(int argc, char **) {
    for (int bits : {16, 24, 32, 33})
        for (int nch : {1, 2}) {
            auto b = wave(bits == 33 ? 32 : bits, nch, bits == 33 ? 3 : 1, 48000, {.5, -.25, 0, .125});
            Impulse ir;
            assert(ir.decode(b.data(), b.size()));
            assert(ir.samples[0][0] == .5f && ir.samples[1][0] == (nch == 1 ? .5f : -.25f));
            Kernel k;
            k.build(ir, 96000);
            assert(k.length == 8 / nch);
            for (size_t n = 0; n < b.size(); n++) {
                Impulse bad;
                assert(!bad.decode(b.data(), n));
            }
        }
    auto err = wave(32, 1, 3, 48000, {NAN, .1});
    Impulse ir;
    assert(!ir.decode(err.data(), err.size()));
    auto b = wave(32, 2, 3, 48000, {.5, .25, 0, 0, -.25, .25, 0, 0});
    assert(ir.decode(b.data(), b.size()));
    Plugin plugin;
    plugin.ir = ir;
    auto p = preset(8);
    p[IR] = 1;
    plugin.apply(p);
    plugin.scenes[3].store(p);
    plugin.learn = Pedal;
    assert(plugin.onLiveMIDIControllerInput(0, 0, 11) == kResultOk);
    ParamID target;
    assert(plugin.getMidiControllerAssignment(0, 15, 11, target) == kResultOk && target == Pedal);
    plugin.map(Count + 3, 64);
    assert(plugin.getMidiControllerAssignment(0, 0, 64, target) == kResultOk && target == Count + 3);
    plugin.apply(preset(17));
    plugin.fire(3, 1);
    assert(plugin.snapshot() == p);
    plugin.fire(3, 0);
    Save a;
    plugin.pack(a);
    Save restored;
    size_t pos = 0;
    assert(restored.load([&](void *block, size_t n) {
        if (pos + n > sizeof a)
            return false;
        std::memcpy(block, ((unsigned char *)&a) + pos, n);
        pos += n;
        return true;
    }));
    Plugin q;
    q.unpack(restored, false);
    assert(q.ir.frames == 4 && q.cc[11] == Pedal + 1);
    q.apply(preset(15));
    q.fire(3, 1);
    assert(q.snapshot() == p);
    ProcessSetup setup{kRealtime, kSample32, 128, 48000};
    q.setupProcessing(setup);
    assert(q.setActive(true) == kResultOk);
    float l[128] = {.5f}, r[128] = {.5f};
    float *ptr[] = {l, r};
    AudioBusBuffers in, out;
    in.channelBuffers32 = out.channelBuffers32 = ptr;
    in.numChannels = out.numChannels = 2;
    ProcessData d;
    d.inputs = &in;
    d.outputs = &out;
    d.numInputs = d.numOutputs = 1;
    d.numSamples = 128;
    d.symbolicSampleSize = kSample32;
    q.process(d);
    assert(l[0] == .25f && r[0] == .125f && l[2] == -.125f && r[2] == .125f);
    assert(l[1] == 0 && r[1] == 0);
    puts("WAV PCM 16/24/32 and float, stereo impulse, rate conversion, invalid files, embedded state OK");
    puts("MIDI CC learn, scene trigger, map and scene restore OK");
    for (int id : {Wah, Sag, Balance, Presence}) {
        auto initPatch = preset(2), test = initPatch;
        test[id] = 1;
        Engine old, now;
        old.setup(48000, initPatch);
        now.setup(48000, test);
        double delta = 0;
        for (int i = 0; i < 16000; i++) {
            double a = .3 * std::sin(.1 * i), b = a, c = a, e = a;
            old.tick(a, b);
            now.tick(c, e);
            delta += std::abs(a - c);
        }
        assert(delta > 1.);
    }
    puts("Auto wah, sag, presence and second microphone alter output OK");
    if (argc > 1) {
        makeIR("Krachwerk-Klein-1x8.wav", .25, 0, .09);
        makeIR("Krachwerk-Warm-4x12.wav", 1, .5, .31);
        puts("Two factory IRs verified against analytic impulse OK");
    }
}
