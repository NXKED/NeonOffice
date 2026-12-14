# Einzige Quelle aller Einstellungen: daraus entstehen Windhawk-YAML und C++-Tabelle.
A = [("after_left", "Rechts neben Widgets / Media Player"), ("left_edge", "Ganz links"),
     ("before_start", "Links neben dem Startknopf"), ("after_apps", "Rechts neben den App-Symbolen"),
     ("before_tray", "Links neben dem Infobereich")]
CLICK = [("focus", "Fenster des Agenten nach vorne holen"), ("folder", "Projektordner öffnen"),
         ("size", "Größe umschalten"),
         ("menu", "Menü öffnen"), ("none", "Nichts")]
GROUPS = [
 ("Allgemein", "Allgemein", [
  ("language", "auto", "Sprache", "Automatisch = wie Windows.", [("auto", "Automatisch"), ("de", "Deutsch"), ("en", "English")]),
 ]),
 ("Platz", "Größe und Platzierung", [
  ("size", "small", "Größe", "Small: ein Raum ist etwa 1-2 Symbole breit. Medium: ganze Räume mit Möbeln. Large: breite Räume mit Bildschirmen und Statustext.",
     [("small", "Small"), ("medium", "Medium"), ("large", "Large")]),
  ("anchor", "after_left", "Position", "Woran sich das Büro ausrichtet. Es weicht Symbolen und dem Media Player automatisch aus.", A),
  ("offsetX", 0, "Versatz waagerecht (px)", "Positiv = nach rechts. Geht auch mit Strg + Ziehen.", None),
  ("offsetY", 0, "Versatz senkrecht (px)", "Positiv = nach unten.", None),
  ("monitor", 1, "Monitor", "1 = Hauptmonitor. Weitere nur, wenn Windows dort auch eine Taskleiste zeigt.", None),
  ("margin", 2, "Abstand oben und unten (px)", "Kleinere Werte machen das Büro höher.", None),
  ("spacing", 8, "Abstand zu den Nachbarn (px)", "", None),
  ("maxWidth", 0, "Maximale Breite (px, 0 = freier Platz)", "Was nicht passt, lässt sich mit dem Mausrad durchscrollen.", None),
  ("autoShrink", True, "Bei Platzmangel kleinere Größe nehmen", "", None),
  ("pixelScale", 0, "Pixelgröße (0 = automatisch)", "Wie viele Bildschirmpixel ein Kunstpixel groß ist.", None),
 ]),
 ("Raeume", "Räume", [
  ("grouping", "project", "Ein Raum pro", "", [("project", "Projekt"), ("agent", "Agent")]),
  ("roomWidth", 0, "Zusätzliche Raumbreite (Kunstpixel)", "Macht jeden Raum breiter. Negative Werte machen ihn enger.", None),
  ("roomGap", 2, "Lücke zwischen Räumen (Kunstpixel)", "0 = durchgehendes Büro.", None),
  ("seatSeconds", 120, "Freie Plätze behalten (Sekunden)", "So lange bleiben ein freier Schreibtisch oder ein leerer Raum stehen, bevor das Büro schmaler wird. Bei Platzmangel sofort.", None),
  ("maxPeople", 4, "Höchstens so viele Figuren pro Raum", "Der Rest erscheint als +n.", None),
  ("lounge", True, "Pausenraum (Medium und Large)", "Agenten, die fertig sind, gehen dorthin.", None),
  ("showEmpty", True, "Büro auch ohne Agenten zeigen", "", None),
  ("decor", True, "Dekoration", "Skyline, Schilder, Pflanzen, Server, Uhr.", None),
  ("pet", "cat", "Haustier", "", [("none", "Keins"), ("cat", "Katze"), ("dog", "Hund"), ("drone", "Mini-Bot: Drohne"), ("wheel", "Mini-Bot: Einrad"), ("spider", "Mini-Bot: Spinne"), ("all", "Alle zusammen")]),
 ]),
 ("Aussehen", "Aussehen", [
  ("wallColor", "auto", "Wandfarbe", "auto = je Projekt eine eigene, sonst Hex wie 28344B.", None),
  ("floorColor", "auto", "Bodenfarbe", "auto oder Hex.", None),
  ("wallOpacity", 100, "Deckkraft der Wände (%)", "0 = die Taskleiste scheint durch.", None),
  ("corner", 4, "Eckenradius (px)", "", None),
  ("border", True, "Rahmen um Räume", "", None),
  ("borderColor", "10151F", "Rahmenfarbe (Hex)", "", None),
  ("labels", True, "Namen und Status anzeigen", "", None),
  ("contextBar", True, "Kontextbalken", "Zeigt, wie viel Kontext der Agent noch frei hat.", None),
  ("usage", True, "Nutzungslimits anzeigen", "Verbrauch der 5-Stunden- und 7-Tage-Limits deines Claude-Abos.", None),
  ("usageMinutes", 5, "Limits abfragen alle (Minuten)", "Ruft Claudes eigenen Befehl /usage auf, das kostet keine Tokens. 0 = nur lesen, was Claude selbst zwischenspeichert.", None),
 ]),
 ("Agenten", "Agenten", [
  ("subagents", True, "Subagenten als eigene Figuren", "", None),
  ("pulse", True, "Raum blinkt, wenn ein Agent dich braucht", "", None),
  ("doneSeconds", 20, "Fertig-Haken anzeigen (Sekunden)", "", None),
  ("loungeSeconds", 20, "Nach so vielen Sekunden in den Pausenraum", "", None),
  ("staleMinutes", 10, "Agenten ohne Lebenszeichen entfernen nach (Minuten)", "Nur für Sitzungen, deren Prozess sich nicht prüfen lässt.", None),
  ("exclude", "", "Projekte ausblenden", "Ordnernamen oder Teile davon, mit Komma getrennt.", None),
  ("hooks", True, "Sofort-Erkennung über Hooks", "Einrichten im Menü der EXE. Ohne Hooks liest das Büro nur die Transcripts.", None),
 ]),
 ("Bedienung", "Bedienung", [
  ("click", "focus", "Linksklick", "", CLICK),
  ("middleClick", "size", "Mittelklick", "", CLICK),
  ("hoverCard", True, "Infokarte beim Darüberfahren", "", None),
  ("soundDone", False, "Ton, wenn ein Agent fertig ist", "", None),
  ("soundAsk", False, "Ton, wenn ein Agent dich braucht", "", None),
  ("hideFullscreen", True, "Bei Vollbild ausblenden", "", None),
  ("fps", 12, "Bilder pro Sekunde (2-30)", "", None),
 ]),
]
EN = {
"Freie Plätze behalten (Sekunden)": "Keep free seats for (seconds)", "So lange bleiben ein freier Schreibtisch oder ein leerer Raum stehen, bevor das Büro schmaler wird. Bei Platzmangel sofort.": "How long a free desk or an empty room stays before the office gets narrower. Immediately when space is tight.",
"Nutzungslimits anzeigen": "Show usage limits", "Verbrauch der 5-Stunden- und 7-Tage-Limits deines Claude-Abos.": "Usage of the 5-hour and 7-day limits of your Claude plan.",
"Limits abfragen alle (Minuten)": "Query limits every (minutes)", "Ruft Claudes eigenen Befehl /usage auf, das kostet keine Tokens. 0 = nur lesen, was Claude selbst zwischenspeichert.": "Runs Claude's own /usage command, which uses no tokens. 0 = only read what Claude caches itself.",
"Allgemein": "General", "Sprache": "Language", "Automatisch = wie Windows.": "Automatic = same as Windows.", "Automatisch": "Automatic", "Deutsch": "Deutsch", "English": "English",
"Größe und Platzierung": "Size and placement", "Größe": "Size", "Small": "Small", "Medium": "Medium", "Large": "Large",
"Small: ein Raum ist etwa 1-2 Symbole breit. Medium: ganze Räume mit Möbeln. Large: breite Räume mit Bildschirmen und Statustext.": "Small: a room is about 1-2 icons wide. Medium: full rooms with furniture. Large: wide rooms with screens and status text.",
"Position": "Position", "Woran sich das Büro ausrichtet. Es weicht Symbolen und dem Media Player automatisch aus.": "What the office aligns to. It avoids icons and the media player automatically.",
"Rechts neben Widgets / Media Player": "Right of widgets / media player", "Ganz links": "Far left", "Links neben dem Startknopf": "Left of the Start button", "Rechts neben den App-Symbolen": "Right of the app icons", "Links neben dem Infobereich": "Left of the system tray",
"Versatz waagerecht (px)": "Horizontal offset (px)", "Positiv = nach rechts. Geht auch mit Strg + Ziehen.": "Positive = to the right. Ctrl + drag works too.", "Versatz senkrecht (px)": "Vertical offset (px)", "Positiv = nach unten.": "Positive = down.",
"Monitor": "Monitor", "1 = Hauptmonitor. Weitere nur, wenn Windows dort auch eine Taskleiste zeigt.": "1 = main monitor. Others only if Windows shows a taskbar there.",
"Abstand oben und unten (px)": "Margin top and bottom (px)", "Kleinere Werte machen das Büro höher.": "Smaller values make the office taller.", "Abstand zu den Nachbarn (px)": "Distance to neighbours (px)",
"Maximale Breite (px, 0 = freier Platz)": "Maximum width (px, 0 = free space)", "Was nicht passt, lässt sich mit dem Mausrad durchscrollen.": "Scroll with the mouse wheel to see what does not fit.",
"Bei Platzmangel kleinere Größe nehmen": "Use a smaller size when space is tight", "Pixelgröße (0 = automatisch)": "Pixel size (0 = automatic)", "Wie viele Bildschirmpixel ein Kunstpixel groß ist.": "How many screen pixels one art pixel covers.",
"Räume": "Rooms", "Ein Raum pro": "One room per", "Projekt": "Project", "Agent": "Agent", "Zusätzliche Raumbreite (Kunstpixel)": "Extra room width (art pixels)", "Macht jeden Raum breiter. Negative Werte machen ihn enger.": "Makes every room wider. Negative values make it narrower.",
"Lücke zwischen Räumen (Kunstpixel)": "Gap between rooms (art pixels)", "0 = durchgehendes Büro.": "0 = one continuous office.", "Höchstens so viele Figuren pro Raum": "Maximum characters per room", "Der Rest erscheint als +n.": "The rest is shown as +n.",
"Pausenraum (Medium und Large)": "Break room (Medium and Large)", "Agenten, die fertig sind, gehen dorthin.": "Agents that are done go there.", "Büro auch ohne Agenten zeigen": "Show the office without agents", "Dekoration": "Decoration", "Skyline, Schilder, Pflanzen, Server, Uhr.": "Skyline, signs, plants, servers, clock.",
"Haustier": "Pet", "Keins": "None", "Katze": "Cat", "Hund": "Dog", "Mini-Bot: Drohne": "Mini bot: drone", "Mini-Bot: Einrad": "Mini bot: wheel", "Mini-Bot: Spinne": "Mini bot: spider", "Alle zusammen": "All of them",
"Aussehen": "Appearance", "Wandfarbe": "Wall color", "auto = je Projekt eine eigene, sonst Hex wie 28344B.": "auto = one per project, otherwise hex like 28344B.", "Bodenfarbe": "Floor color", "auto oder Hex.": "auto or hex.",
"Deckkraft der Wände (%)": "Wall opacity (%)", "0 = die Taskleiste scheint durch.": "0 = the taskbar shows through.", "Eckenradius (px)": "Corner radius (px)", "Rahmen um Räume": "Border around rooms", "Rahmenfarbe (Hex)": "Border color (hex)",
"Namen und Status anzeigen": "Show names and status", "Kontextbalken": "Context bar", "Zeigt, wie viel Kontext der Agent noch frei hat.": "Shows how much context the agent has left.",
"Agenten": "Agents", "Subagenten als eigene Figuren": "Subagents as their own characters", "Raum blinkt, wenn ein Agent dich braucht": "Room flashes when an agent needs you", "Fertig-Haken anzeigen (Sekunden)": "Show the done check mark (seconds)", "Nach so vielen Sekunden in den Pausenraum": "Go to the break room after (seconds)",
"Agenten ohne Lebenszeichen entfernen nach (Minuten)": "Remove silent agents after (minutes)", "Nur für Sitzungen, deren Prozess sich nicht prüfen lässt.": "Only for sessions whose process cannot be checked.",
"Projekte ausblenden": "Hide projects", "Ordnernamen oder Teile davon, mit Komma getrennt.": "Folder names or parts of them, separated by commas.", "Sofort-Erkennung über Hooks": "Instant detection via hooks",
"Einrichten im Menü der EXE. Ohne Hooks liest das Büro nur die Transcripts.": "Set them up in the menu of the EXE. Without hooks the office only reads transcripts.",
"Bedienung": "Controls", "Linksklick": "Left click", "Mittelklick": "Middle click", "Fenster des Agenten nach vorne holen": "Bring the agent's window to the front", "Projektordner öffnen": "Open project folder",
"Größe umschalten": "Change size", "Menü öffnen": "Open menu", "Nichts": "Nothing", "Infokarte beim Darüberfahren": "Info card on hover", "Ton, wenn ein Agent fertig ist": "Sound when an agent is done", "Ton, wenn ein Agent dich braucht": "Sound when an agent needs you",
"Bei Vollbild ausblenden": "Hide in fullscreen", "Bilder pro Sekunde (2-30)": "Frames per second (2-30)",
}
def q(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
def lit(v): return ('true' if v else 'false') if isinstance(v, bool) else str(v) if isinstance(v, int) else q(v)
def yaml():  # Englisch als Standard, Deutsch als Übersetzung
    o = []
    def both(ind, key, de):
        o.append(f"{ind}${key}: {q(EN[de])}"); o.append(f"{ind}${key}:de-DE: {q(de)}")
    for g, name, items in GROUPS:
        o.append(f"- {g}:")
        for k, d, n, desc, opts in items:
            o.append(f"  - {k}: {lit(d)}"); both("    ", "name", n)
            if desc: both("    ", "description", desc)
            if opts:
                for tag, tr in (("", EN.get), (":de-DE", lambda x: x)):
                    o.append(f"    $options{tag}:"); o += [f"    - {a}: {q(tr(b))}" for a, b in opts]
        both("  ", "name", name)
    return "\n".join(o)
def cpp():
    r = []
    for g, _, items in GROUPS:
        for k, d, n, _desc, opts in items:
            isint = isinstance(d, (bool, int))
            tail = " [" + " | ".join(a for a, _ in opts) + "]" if opts else ""
            r.append(f'    {{L"{k}", L"{g}.{k}", {"true" if isint else "false"}, {int(d) if isint else 0}, L{q("" if isint else d)}, L{q(n + tail)}, L{q(EN[n] + tail)}}},')
    return "\n".join(r)
