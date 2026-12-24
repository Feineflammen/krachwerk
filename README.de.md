<p align="center"><img src="docs/boden.webp" alt="Effektboard von Krachwerk mit den Pedalen Kreissäge, Strudel, Zeitmaschine und Bodennebel" width="760"></p>

# Krachwerk

*[English version](README.md)*

Ein Effektboard als VST3-Plug-in für Windows x64: acht Effekte, die sich per Maus umstecken lassen, dazu Wah, Verstärker, Boxen und Stimmgerät.

**Download:** [Krachwerk-Windows-x64.zip](https://github.com/Feineflammen/krachwerk/releases/latest/download/Krachwerk-Windows-x64.zip) · [alle Versionen](https://github.com/Feineflammen/krachwerk/releases)

## Die Pedale

| Pedal | Effekt |
|---|---|
| Kreissäge | Fuzz |
| Strudel | Stereo-Chorus |
| Zeitmaschine | Bandecho |
| Bodennebel | Hall |
| Schraubstock | Kompressor |
| Tiefflug | Flanger |
| Umlauf | Phaser |
| Herzschlag | Tremolo |
| Quakwerk | Wah, per Wippe oder automatisch |

## Was es kann

- Geräte in beliebiger Reihenfolge anordnen, die Kabel zeigen den Signalweg
- Zwei Ansichten derselben Kette: Boden oder 19-Zoll-Rack
- Drei Verstärker mit Gain, Dreiband-Klangregelung und Endstufensättigung
- Vier Boxen mit zwei verschiebbaren Mikrofonen, oder eigene Impulsantworten als WAV
- Acht Szenen und MIDI-Learn für Fußschalter und Pedale
- Chromatisches Stimmgerät mit Stummschaltung
- 19 Werksklänge, A/B-Vergleich, Undo, Presets als Datei
- Tap-Tempo und Sync zur DAW

![Zweite Seite des Boards: Schraubstock, Tiefflug, Umlauf und Herzschlag](docs/boden-2.webp)
![Rack-Ansicht](docs/rack.webp)

## Installation

1. ZIP laden und entpacken.
2. DAW schließen und den ganzen Ordner `Krachwerk.vst3` nach `C:\Program Files\Common Files\VST3` kopieren.
3. In der 64-Bit-DAW die Plug-ins neu einlesen und Krachwerk als Audioeffekt laden.

Mit leisen Boxen anfangen. Das Plug-in ist nicht signiert. Es ist eine frühe Version, deshalb zuerst mit einer Projektkopie testen. Beim Wechsel von Szenen, Verstärker oder Reihenfolge kann es knacken.

Die ausführliche Anleitung steht in [Liesmich.txt](Liesmich.txt).

## Selbst bauen

Mit MinGW-w64, in einer Shell im Ordner `source`:

```sh
CXX=g++ RC=windres sh build.sh
```

Das Plug-in liegt danach in `source/out/Krachwerk.vst3`. Weitere Bibliotheken braucht es nicht. Visual Studio, Tests und Aufbau beschreibt [source/BUILD.md](source/BUILD.md).

Jeder Push auf `main` mit Code-Änderungen wird von GitHub Actions unter Windows gebaut, getestet und als Release veröffentlicht. Die Tests laden auch das fertige Plug-in und bedienen seine Oberfläche.

## Lizenz und Entstehung

Krachwerk ist freie Software unter der [GNU General Public License, Version 3](LICENSE). Idee, Vorgaben und Tests kommen von [Feine Flammen](https://feineflammen.de/windows/Krachwerk/).

Ein Hobbyprojekt ohne Gewähr. Es enthält Schnittstellen aus dem Steinberg VST 3 SDK ([MIT-Lizenz](Steinberg-LICENSE.txt)). VST ist eine Marke der Steinberg Media Technologies GmbH; Krachwerk ist kein Produkt von Steinberg.
