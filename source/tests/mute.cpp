// Exercise the complete process() path with the editor's transient tuner flags.
#include "../plugin.cpp"
#include <cassert>
int main() {
    Plugin p;
    ProcessSetup cfg{kRealtime, kSample64, 128, 48000};
    assert(p.setupProcessing(cfg) == kResultOk);
    assert(p.setActive(true) == kResultOk);
    p.tuner.listening = true;
    p.tuner.mute = true;
    double l[128], r[128];
    double *buf[] = {l, r};
    AudioBusBuffers in, out;
    in.channelBuffers64 = out.channelBuffers64 = buf;
    in.numChannels = out.numChannels = 2;
    ProcessData d;
    d.inputs = &in;
    d.outputs = &out;
    d.numInputs = d.numOutputs = 1;
    d.numSamples = 128;
    d.symbolicSampleSize = kSample64;
    for (int k = 0; k < 1100; k++) {
        if (k == 375) {
            unsigned idx = 0;
            assert(std::abs(p.tuner.pitch(idx) - 110) < .1);
            p.tuner.listening = false;
            p.tuner.mute = false;
        }
        for (int j = 0; j < 128; j++)
            l[j] = r[j] = k < 375 ? .6 * std::sin((k * 128 + j) * 110 * 2 * pi / 48000) : 0;
        assert(p.process(d) == kResultOk);
        for (int j = 0; j < 128; j++)
            assert(l[j] == 0 && r[j] == 0);
    }
    l[0] = r[0] = .4;
    p.process(d);
    assert(l[0] > .05);
    puts("Muted dry note detected, no echo or reverb at unmute, output restored OK");
}
