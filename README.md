<p align="center"><img src="docs/boden.webp" alt="Krachwerk pedalboard with the pedals Kreissäge, Strudel, Zeitmaschine and Bodennebel" width="760"></p>

# Krachwerk

*[Deutsche Fassung](README.de.md)*

A pedalboard as a VST3 effect plug-in for Windows x64: eight effects you can re-patch with the mouse, plus wah, amp, speaker cabinets and tuner. *Krachwerk* is German for "noise works". The interface and the manual are in German.

**Download:** [Krachwerk-Windows-x64.zip](https://github.com/Feineflammen/krachwerk/releases/latest/download/Krachwerk-Windows-x64.zip) · [all versions](https://github.com/Feineflammen/krachwerk/releases)

## The pedals

| Pedal | Meaning | Effect |
|---|---|---|
| Kreissäge | circular saw | fuzz |
| Strudel | whirlpool | stereo chorus |
| Zeitmaschine | time machine | tape-style delay |
| Bodennebel | ground fog | reverb |
| Schraubstock | vice | compressor |
| Tiefflug | low-level flight | flanger |
| Umlauf | orbit | phaser |
| Herzschlag | heartbeat | tremolo |
| Quakwerk | quack works | wah, by pedal or automatic |

## Features

- Drag the devices into any order; the cables show the signal path
- Two views of the same chain: pedalboard (*Boden*) or 19-inch rack
- Three amps with gain, three-band tone control and power amp saturation
- Four cabinets with two movable microphones, or your own impulse responses as WAV
- Eight scenes and MIDI learn for foot switches and expression pedals
- Chromatic tuner with silent tuning
- 19 factory sounds, A/B comparison, undo, presets as files
- Tap tempo and host sync

![Second page of the board: Schraubstock, Tiefflug, Umlauf and Herzschlag](docs/boden-2.webp)
![Rack view](docs/rack.webp)

## Installation

1. Download the ZIP and extract it.
2. Close your DAW and copy the whole folder `Krachwerk.vst3` to `C:\Program Files\Common Files\VST3`.
3. Rescan plug-ins in your 64-bit DAW and load Krachwerk as an audio effect.

Start with the monitors turned down. The plug-in is not signed. This is an early version, so try it on a copy of your project first. Switching scenes, amps or the order of the pedals can cause clicks.

The full manual (German) is in [Liesmich.txt](Liesmich.txt).

## Building

With MinGW-w64, from a shell in the `source` folder:

```sh
CXX=g++ RC=windres sh build.sh
```

The plug-in ends up in `source/out/Krachwerk.vst3`. No further libraries are needed. Visual Studio, tests and internals are described in [source/BUILD.md](source/BUILD.md) (German).

Every push to `main` that changes code is built and tested on Windows by GitHub Actions and published as a release. The tests also load the finished plug-in and operate its editor.

## License and origin

Krachwerk is free software under the [GNU General Public License, version 3](LICENSE). Idea, specifications and tests by [Feine Flammen](https://feineflammen.de/windows/Krachwerk/).

A hobby project without any warranty. It contains the interfaces of the Steinberg VST 3 SDK ([MIT license](Steinberg-LICENSE.txt)). VST is a trademark of Steinberg Media Technologies GmbH; Krachwerk is not a Steinberg product.
