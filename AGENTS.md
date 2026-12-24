# Regeln für KIs in diesem Repo

Code lesbar halten: eine Anweisung pro Zeile, kurze Funktionen,
sprechende Namen. Keine Zeilen über 120 Zeichen. Lesbarkeit geht
vor Kürze, außer bei ausdrücklichen Größenlimits.

- Der Build prüft das mit `tools/zeilen-pruefen.py` und `clang-format` 18.1.3 (`source/.clang-format`). Ist er rot, nacharbeiten.
- `source/pluginterfaces/` stammt unverändert von Steinberg. Nicht anfassen, nicht formatieren.
- Jeder Push auf `main` mit Code-Änderungen veröffentlicht automatisch eine Release. Nur pushen, was baut.
- Version erhöhen: in `source/plugin.cpp` (daraus liest der Workflow), dazu `source/editor.h` und `Liesmich.txt`.
- Plug-in-ID, Parameter-IDs und Wertebereiche nie ändern, sonst gehen gespeicherte Projekte kaputt.
- `README.md` (Englisch) und `README.de.md` (Deutsch) immer zusammen ändern.
