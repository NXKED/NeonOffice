# Taskbar Neon Office

Ein kleines Cyberpunk-Büro in der Windows-11-Taskleiste, das zeigt, was deine [Claude-Code](https://claude.com/claude-code)-Agenten gerade tun. Jedes Projekt ist ein Raum, jeder Agent und Subagent eine Figur.

*[English](README.md)*

<img src="docs/medium.gif" alt="Das Büro in Medium">

<img src="docs/large.gif" alt="Das Büro in Large">

## Was es zeigt

Das Visier ist das Statuslicht:

| | Visier | Bedeutung |
|---|---|---|
| <img src="docs/visor_working.png" width="48" alt=""> | Cyan | arbeitet |
| <img src="docs/visor_reading.png" width="48" alt=""> | Violett | liest oder sucht |
| <img src="docs/visor_waiting.png" width="48" alt=""> | Blinkendes Orange | braucht dich |
| <img src="docs/visor_done.png" width="48" alt=""> | Grün | fertig |
| <img src="docs/visor_break.png" width="48" alt=""> | Dunkel | macht Pause |

<img src="docs/cast.gif" alt="Figuren und Haustiere">

Dazu kommen der freie Kontext, deine Claude-Limits für 5 Stunden und 7 Tage, die Uhrzeit und ein Haustier.

## Installieren

1. `NeonOffice.exe` von der Releases-Seite laden und in einen festen Ordner mit Schreibrechten legen. Die Einstellungen liegen daneben.
2. Starten. Installation und Adminrechte sind nicht nötig.
3. Wenn du magst: Rechtsklick → **Claude-Hooks einrichten…**, dann reagiert das Büro sofort. Das ergänzt nach Rückfrage `~/.claude/settings.json` und legt vorher eine Sicherung an. Entferne die Hooks im selben Menü, bevor du die EXE verschiebst oder löschst.

Die EXE ist nicht signiert, Windows kann deshalb warnen. Nötig sind Windows 11 (64 Bit) und Claude Code.

## Bedienung

Linksklick holt das Fenster des Agenten nach vorne, auf den Limits aktualisiert er sie. Mittelklick wechselt die Größe, Rechtsklick öffnet das Menü, Strg + Ziehen verschiebt das Büro, das Mausrad blättert. Alle Einstellungen stehen in `NeonOffice.ini`.

## Datenschutz

- Das Büro liest lokale Dateien von Claude Code: laufende Sitzungen und Transcripts unter `~/.claude` und die Limits aus `~/.claude.json`. Anmeldedaten liest es nicht, und es verschickt keine Daten.
- Für aktuelle Limits ruft es alle paar Minuten Claudes eigenen Befehl `claude -p /usage` auf. Claude Code fragt dafür bei Anthropic nach, im Test ohne Tokens. `usageMinutes=0` schaltet die Abfrage ab, `usage=0` auch die Anzeige.
- Die Hooks geben nur Projektordner, Werkzeug, Dateiname, Befehl und Beschreibung weiter, nie Prompts oder Dateiinhalte. Alles bleibt auf deinem PC.

## Selbst bauen

Nur nötig, wenn du das Programm ändern willst. Du brauchst [Python 3](https://www.python.org) und den kostenlosen Compiler [llvm-mingw](https://github.com/mstorsjo/llvm-mingw):

```powershell
winget install MartinStorsjo.LLVM-MinGW.UCRT
```

Danach in einem neuen Terminal im Projektordner:

```powershell
pip install pillow
python build.py
```

Das Ergebnis ist `dist\NeonOffice.exe`.

## Lizenz

[MIT](LICENSE) © 2026 NXKED. Inoffizielles Projekt, nicht von Anthropic.
