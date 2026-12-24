# Krachwerk 0.3.0

## Windows x64

Die Grafikdateien und die minimalen Steinberg-Schnittstellen sind im Paket enthalten. Es wird kein Paketmanager benötigt. Das Plug-in nutzt C++20, Win32, GDI für die Anzeige und GDI+ zum Einlesen der eingebetteten PNGs. Alle Audioroutinen sind eigener Code. Für den Klang wird keine fremde DSP-Bibliothek geladen.

- Mit Visual Studio Build Tools und Windows SDK in der **x64 Native Tools Command Prompt** aus dem Quellordner `build.bat` ausführen. Anschließend kann `tests\test.bat` das erzeugte Modul lokal laden und einen Editorwechsel prüfen. Diese beiden MSVC-Skripte sind für lokale Tests vorgesehen und wurden hier nicht ausgeführt.
- Die Releases baut GitHub Actions unter Windows mit MinGW-w64 über `CXX=g++ RC=windres sh build.sh`, siehe `.github/workflows/build.yml`. Unter Linux geht es mit `CXX=x86_64-w64-mingw32-g++-posix sh build.sh`. Gegebenenfalls die Umgebungsvariablen CXX und RC auf die eigenen Programme setzen.
- Das Bundle landet in `out/Krachwerk.vst3`. Die PNGs sind eingebettet. Nachträgliche Änderungen an den Grafiken erfordern einen neuen Build und gegebenenfalls angepasste Koordinaten in `panel.h`.

## Aufbau

- `engine.h` enthält Parameter, Presets und Stereo-DSP. Der DSP reserviert die Verzögerungsspeicher beim Aktivieren. Die eigentliche Audioverarbeitung kommt ohne Heap-Allokationen und GUI-Aufrufe aus.
- `plugin.cpp` implementiert die VST3-Factory und eine kombinierte Komponente. Ein eigener Host erhält den Controller über `IComponent::queryInterface(IEditController_iid, ...)`. Es gibt keine zweite Controller-Klasse. Mono/Mono oder Stereo/Stereo, Float32 und Float64, 73 Parameter inklusive Ansicht und Bypass sowie acht Szenentaster (IDs 73 bis 80). Die Klasse behält ihre ID für die Projekterkennung.
- `panel.h` setzt die Geräte aus der Bildvorlage zusammen und liefert die Trefferflächen. `editor.h` erledigt unter Windows Texte, Mausereignisse, Menüs und Dialoge. Die Ansichten verändern die Reihenfolge der DSP-Module nur beim Ziehen.
- KRW3 speichert Kennung, Parameteranzahl und 73 normalisierte Double-Werte in Little Endian. Danach folgen acht Patches, 128 CC-Zuordnungen (Ziel-ID plus eins oder null) und eine eingebettete Stereo-IR als Float32 mit Abtastrate und Länge. KRW1 mit 36 und KRW2 mit 55 Werten werden gelesen. Bisherige IDs und Wertebereiche bleiben unverändert.
- `impulse.h` liest WAV, konvertiert die Abtastrate und faltet direkt im Zeitbereich. Die Audioberechnung reserviert eine der drei vorbereiteten Filterbänke pro Block. Im Audiothread gibt es weder Dateizugriffe noch eine zusätzliche Blockverzögerung. Der Import und das Aktivieren des Prozessors bereiten den Filter vor.
- Für Controllerdaten bietet die kombinierte Komponente `IMidiLearn` und `IMidiMapping` am Event-Eingang 0. Nach einer Änderung der Zuordnung lädt der Host sie über `kMidiCCAssignmentChanged` neu. Der optionale Direktanschluss im geöffneten Editor nutzt die Windows-Systembibliothek winmm.dll.
- Drei diskrete Parameter kodieren die vollständige Reihenfolge. Die ersten beiden beschreiben die 24 möglichen Anordnungen jeder Vierergruppe. Ein Bitmuster wählt eine von 70 möglichen Verteilungen der Gruppen auf die acht Plätze. Der ursprüngliche Parameter AmpSlot gilt für die Plätze 0 bis 4, ein zusätzlicher Parameter AmpLate wählt bei Bedarf die Plätze 5 bis 8.
- `tuner.h` enthält den Ringpuffer und die Tonhöhensuche. Der Audiothread schreibt bei geöffnetem Tuner ein gefiltertes Eingangssignal mit reduzierter Abtastrate. Die aufwendigere Autokorrelation mit Interpolation läuft im Timer des Editors. Die Tuner-Stummschaltung wird nie mit dem Projekt gespeichert.
- `pluginterfaces/` ist das unveränderte Steinberg-Interfacepaket aus https://github.com/steinbergmedia/vst3_pluginterfaces mit SDK-Version 3.8.1. Lizenz siehe `pluginterfaces/LICENSE.txt`.

## Reproduzierbare Tests unter Linux

Die folgenden Befehle im Quellordner bauen eine Testkomponente ohne Windows-Editor. Für die letzte Zeile wird Steinbergs separat gebauter Validator benötigt.

```sh
set -e
mkdir -p out/Krachwerk.vst3/Contents/x86_64-linux
so=out/Krachwerk.vst3/Contents/x86_64-linux/Krachwerk.so
g++ -std=c++20 -O2 -I. -fPIC -shared -fvisibility=hidden plugin.cpp -o "$so"
g++ -std=c++20 -O2 tests/audio.cpp -o out/audio
./out/audio demo
g++ -std=c++20 -O2 -I. tests/stage.cpp -o out/stage
./out/stage export
g++ -std=c++20 -O2 -I. tests/tune.cpp -o out/tune
./out/tune
g++ -std=c++20 -O2 -I. tests/mute.cpp -o out/mute
./out/mute
g++ -std=c++20 -I. tests/host.cpp -o out/host -ldl
./out/host "$PWD/$so"
validator "$PWD/out/Krachwerk.vst3"
```

Der Zusatz `demo` erzeugt eine 20-sekündige Stereo-WAV mit einer synthetisch gezupften Folge. Die fünf Abschnitte dauern jeweils vier Sekunden und werden separat im Pegel angeglichen. In Reihenfolge erklingen Direkt, Federdruck, Quakwerk, Kupferdraht und Nachtbus mit bewegtem Wah. Der Test `stage` prüft MIDI, Szenen, WAV und Audioverarbeitung. Der Zusatz `export` erzeugt außerdem zwei synthetische Boxen-IRs und prüft das Faltungsergebnis.

Für den Vergleich mit Version 0.2.0 jeweils `tests/compare.cpp` mit `-std=c++20 -O3` kompilieren und per `-I` das alte bzw. neue Verzeichnis mit `engine.h` wählen. Die Binärausgaben auf stdout unter Linux in zwei Dateien umleiten und mit `cmp` vergleichen. Der Test wählt für jeden Werksklang dieselbe feste Reihenfolge in beiden Versionen.

Der separate Grafiktest nutzt ImageMagick ausschließlich zum Dekodieren der vier Vorlagen für den Test unter Linux. Im Plug-in wird dafür Windows GDI+ verwendet.

```sh
magick live.png -depth 8 BGRA:live.raw
magick extra.png -depth 8 BGRA:extra.raw
magick front.png -depth 8 BGRA:front.raw
magick amp.png -resize '836x558!' -depth 8 BGRA:amp.raw
g++ -std=c++20 -O1 -fsanitize=address,undefined tests/panel_test.cpp -o out/panel
./out/panel
```

Der Test prüft die Positionen exemplarischer Bedienelemente in 151 Anordnungen. Die Rohbilder enthalten die Grafik vor dem Windows-Textdurchlauf. Die Testergebnisse aus der Entwicklungsumgebung liegen in `tests/Protokoll.txt`.
