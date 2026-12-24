#include "engine.h"
#include <cstdio>
using namespace kw;
int main() {
    for (double sr : {44100., 48000., 96000.})
        for (int j = 0; j < 15; j++) {
            Engine e;
            Patch p = preset(j);
            p[Order] = ((j * 2) % 24) / 23.;
            e.setup(sr, p);
            for (int k = 0; k < int(sr); k++) {
                double l = std::sin(k * .05) * .35, r = .55 * std::cos(k * .0605);
                e.tick(l, r);
                fwrite(&l, sizeof l, 1, stdout);
                fwrite(&r, sizeof r, 1, stdout);
            }
        }
}
