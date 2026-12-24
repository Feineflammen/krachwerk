#include "../panel.h"
#include <cassert>
#include <fstream>
using namespace kw;
void load(Surface &f, const char *path, int w, int h) {
    f.size(w, h);
    std::ifstream in(path, std::ios::binary);
    in.read((char *)f.px.data(), w * h * 4);
    assert(in);
}
int main() {
    Panel f;
    load(f.front, "front.raw", 1254, 1254);
    load(f.amp, "amp.raw", 836, 558);
    load(f.extra, "extra.raw", 1254, 1254);
    load(f.gear, "live.raw", 1536, 1024);
    int total = 0;
    for (int page : {0, 4})
        for (int i = 0; i < 24; i++)
            for (int k = 0; k < 3; k++) {
                Patch p = init();
                p[Order] = p[OrderB] = i / 23.;
                p[Mode] = k == 1;
                f.rig = k == 2;
                f.page = page;
                if (i != 0)
                    p[Pattern] = (i * 3) / 69.;
                for (int j = 0; j < 8; j++)
                    p[onId(j)] = 1.;
                f.render(p);
                total++;
                assert(f.find(575, 41) == Board && f.find(690, 38) == Rack);
                assert(f.find(1168, 680) == Tune);
                auto seq = route(p);
                for (int j = 0; j < 8; j++)
                    assert(f.find(60 + 138 * j, 670) == Slot + j);
                for (int j = 0; j < 4; j++) {
                    int id = seq[page + j];
                    if (!k) {
                        assert(f.find(112 + j * 305, 180) == knobId(id));
                        assert(f.find(172 + j * 305, 524) == onId(id));
                    } else if (k == 1) {
                        assert(f.find(555, 160 + j * 130) == knobId(id));
                        assert(f.find(110, 160 + j * 130) == onId(id));
                    } else
                        assert(f.find(210, 218) == Gain);
                }
                if (i == 0 || i == 11) {
                    std::ofstream o("new" + std::to_string(page * 100 + i * 3 + k) + ".raw",
                                    std::ios::binary);
                    o.write((char *)f.px.data(), f.px.size() * 4);
                }
            }
    f.rig = false;
    f.tuning = true;
    for (double hz : {0., 27.5, 440., 1000.}) {
        f.pitch = hz;
        f.render(init());
        assert(f.find(500, 530) == Quiet);
        total++;
    }
    f.tuning = false;
    f.live = true;
    f.activeScene = 1;
    f.render(preset(16));
    assert(f.find(123, 355) == Pedal && f.find(1115, 350) == SceneBtn + 7);
    total++;
    {
        std::ofstream o("live3.raw", std::ios::binary);
        o.write((char *)f.px.data(), f.px.size() * 4);
    }
    f.live = false;
    f.rig = true;
    f.render(preset(15));
    assert(f.find(200, 460) == MicDragA && f.find(635, 441) == MicDragB && f.find(1100, 320) == LoadIR);
    total++;
    {
        std::ofstream o("amp3.raw", std::ios::binary);
        o.write((char *)f.px.data(), f.px.size() * 4);
    }
    f.irFrames = 512;
    Patch p = preset(15);
    p[IR] = 1;
    f.render(p);
    assert(f.find(200, 460) < 0);
    total++;
    printf("%d panel layouts and controls OK\n", total);
}
