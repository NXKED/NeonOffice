"""Zeichnet alle Grafiken aus Code.

Figuren: 112 x 96, drei Reihen (vorn, hinten, rechts) mit je 7 Bildern zu 16 x 32:
Laufen 0-2, Tippen 3-4, Lesen 5-6. Zwei Schlüsselfarben (VISOR, VISOR_HI) färbt das
Programm zur Laufzeit um: Das Visier zeigt den Zustand des Agenten."""
from PIL import Image

VISOR, VISOR_HI = (1, 254, 253), (3, 252, 251)
OUT = (13, 10, 26)

def rgb(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def mix(a, b, t): return tuple(round(x + (y - x) * t) for x, y in zip(a, b))

# ── Köpfe, je 12 Zeilen ──
F = {
"swoop": """
......ooooo.....
....oohhHHHoo...
...ohhhHHHhhho..
..ohhhHHhhhhho..
..ohhhhhhhhhko..
..ohhhhsssskko..
..okhsssssssko..
..oVVvvvvvvVVo..
..omvvvvvvvvmo..
..osssssssssso..
...ossssSSsso...
....ooSSSSoo....""",
"mohawk": """
......oHHo......
.....ohHHho.....
....oohHHhoo....
...okkhHHhkko...
..okkkhHHhkkko..
..okkshHHhskko..
..okssshhsssko..
..oVVvvvvvvVVo..
..omvvvvvvvvmo..
..osssssssssso..
...ossssSSsso...
....ooSSSSoo....""",
"long": """
.....oooooo.....
...oohhhHHhoo...
..ohhhhHHHhhho..
..ohhhHHhhhhho..
.ohhhhhhhhhhhho.
.ohhhsshhsshhho.
.ohhssssssssHho.
.ohVVvvvvvvVVho.
.ohmvvvvvvvvmho.
.ohhsssssssshho.
.ohhossssSsohho.
.ohHooSSSSooHho.""",
"hood": """
.....oooooo.....
...oojjjjJJoo...
..ojjjjjJJJjjo..
.ojjjnnnnnnjjjo.
.ojjnkkkkkknjjo.
.ojnkkkkkkkknjo.
.ojnkkkkkkkknjo.
.ojnVvvvvvvVnjo.
.ojnvvvvvvvvnjo.
.ojjnssssssnjjo.
..ojjnsSSsnjjo..
...oojjnnjjoo...""",
"buns": """
..ooo......ooo..
.ohHho....ohHho.
.ohhhoooooohhho.
..oohhhHHhhhoo..
..ohhhHHhhhhho..
..ohhhhhhhhhho..
..ohhsshhsshho..
..oVVvvvvvvVVo..
..omvvvvvvvvmo..
..osssssssssso..
...ossssSSsso...
....ooSSSSoo....""",
"helmet": """
...........n....
....oooooooo....
...ojjjJJJJjoo..
..ojjjjJJJjjjjo.
..ojnnnnnnnnnjo.
..ojjjjjjjjjjjo.
..oVVvvvvvvvVVo.
..oVvvvvvvvvvVo.
..ovvvvvvvvvvvo.
..ojjvvvvvvvjjo.
...ojjnnnnnjjo..
....ooooooooo...""",
}
B = {
"swoop": """
......ooooo.....
....oohhHHHoo...
...ohhhHHHhhho..
..ohhhHHhhhhho..
..ohhHHhhhhhho..
..ohhhhhhhhhho..
..ohhhhhhhhhho..
..omhhhhhhhhmo..
..omkhhhhhhkmo..
..okkkkkkkkkko..
...okkkmmkkko...
....ooSmmSoo....""",
"mohawk": """
......oHHo......
.....ohHHho.....
....oohHHhoo....
...okkhHHhkko...
..okkkhHHhkkko..
..okkkhHHhkkko..
..okkkhHHhkkko..
..omkkhHHhkkmo..
..omkkhHHhkkmo..
..okkkkhhkkkko..
...okkkmmkkko...
....ooSmmSoo....""",
"long": """
.....oooooo.....
...oohhhHHhoo...
..ohhhhHHHhhho..
..ohhhHHhhhhho..
.ohhhHHhhhhhhho.
.ohhhhhhhhhhhho.
.ohhhhhhhhHhhho.
.ohhhhhhhhHhhho.
.ohHhhhhhhHhhho.
.ohHhhhhhhhhhho.
.ohHhhhhhhhhHho.
.ohhhhhhhhhhHho.""",
"hood": """
.....oooooo.....
...oojjjjJJoo...
..ojjjjjJJJjjo..
.ojjjjjJJjjjjjo.
.ojjjjjjjjjjjjo.
.ojjjjnnnnjjjjo.
.ojjjjjnnjjjjjo.
.ojjjjjnnjjjjjo.
.ojjjjjjjjjjjjo.
.ojjjjjjjjjjjjo.
..ojjjjjjjjjjo..
...oojjjjjjoo...""",
"buns": """
..ooo......ooo..
.ohHho....ohHho.
.ohhhoooooohhho.
..oohhhHHhhhoo..
..ohhhHHhhhhho..
..ohhhHhhhhhho..
..ohhhhhhhhhho..
..omhhhhhhhhmo..
..ohhhhhhhhhho..
..okkhhhhhhkko..
...okkkmmkkko...
....ooSmmSoo....""",
"helmet": """
...n............
....oooooooo....
..oojjJJJJjjjo..
.ojjjjJJJjjjjjo.
.ojnnnnnnnnnnjo.
.ojjjjjjjjjjjjo.
.ojjjoooooojjjo.
.ojjjonnnnojjjo.
.ojjjoooooojjjo.
.ojjjjjjjjjjjjo.
..ojjjjjjjjjjo..
...oooooooooo...""",
}
R = {
"swoop": """
.....oooooo.....
...oohhhHHHoo...
..ohhhhHHHhhho..
..ohhhHHhhhhhho.
..okhhhhhhhhho..
..okkkhhhsssso..
..okkkksssssso..
..okkmVvvvvvVVo.
..okkmvvvvvvvVo.
...okksssssso...
....oosssSso....
.....ooSSoo.....""",
"mohawk": """
....oHHHHHo.....
...ohHHHHHhoo...
..ohhHHHHhhhho..
..ohkkkkkkkkho..
..ohkkkkkkkkso..
..ohkkkkksssso..
..ohkkkksssssо..
..ohkmVvvvvvVVo.
..okkmvvvvvvvVo.
...okksssssso...
....oosssSso....
.....ooSSoo.....""",
"long": """
.....oooooo.....
...oohhhHHhoo...
..ohhhhHHHhhho..
..ohhhHHhhhhho..
.ohhhHHhhhhhho..
.ohhhhhhhhssso..
.ohhhhhhhsssso..
.ohhHhmVvvvvVVo.
.ohhHhmvvvvvvVo.
.ohHhhhsssssso..
.ohHhhhosSsso...
.ohhhhooSSoo....""",
"hood": """
.....oooooo.....
...oojjjjJJoo...
..ojjjjjJJJjno..
.ojjjjjJJjjjnko.
.ojjjjjjjjjnkko.
.ojjjjjjjjnkkko.
.ojjjjjjjjnkkko.
.ojjjjjjjnvvvVo.
.ojjjjjjjnvvvVo.
.ojjjjjjjjnssо..
..ojjjjjjjjno...
...oojjjjjoo....""",
"buns": """
..ooo...........
.ohHho..........
.ohhhoooooo.....
..oohhhHHhhoo...
..ohhhHHhhhhho..
..ohhhhhhhssso..
..ohhhhhhsssso..
..okkmVvvvvvVVo.
..okkmvvvvvvvVo.
...okksssssso...
....oosssSso....
.....ooSSoo.....""",
"helmet": """
....n...........
....ooooooo.....
...ojjJJJJjoo...
..ojjjJJJjjjjo..
..ojnnnnnnnnjo..
..ojjjjjjjjjjo..
..ojjjjVvvvvVVo.
..ojjjjvvvvvvVo.
..ojjjjvvvvvvvo.
..ojjjjjvvvvvo..
...ojjjjnnnoo...
....oooooooo....""",
}

# ── Körper ──
T_STAND = """
....oojnnjoo....
..oojjjnnjjjoo..
..ojJjjnnjjJjo..
..ojojjnnjjojo..
..ojojjnnjjojo..
..ogojjnnjjogo..
...oojjjjjjoo..."""
L_STAND = """
....oppppppo....
....oppooppo....
....oppooppo....
....oppooppo....
...obbboobbbo...
...owwwoowwwo..."""
T_TYPE = ["""
....oojnnjoo....
..oojjjnnjjjoo..
..ojJjjnnjjJjo..
..ojjojnnjojjo..
...ojjggjjjjo...
....oojjggoo....
....oppppppo....""", """
....oojnnjoo....
..oojjjnnjjjoo..
..ojJjjnnjjJjo..
..ojjojnnjojjo..
...ojjjjggjjo...
....ooggjjoo....
....oppppppo...."""]
L_SIT = """
...oppppppppo...
...oppooooppo...
...obbo..obbo...
...owwo..owwo..."""
T_READ = ["""
....oojnnjoo....
..oojjjnnjjjoo..
..ojooooooooJo..
..ojodddddDojo..
..ogodDDddDogo..
..ogodddddDogo..
...ooooooooooo..""", """
....oojnnjoo....
..oojjjnnjjjoo..
..ojooooooooJo..
..ojodDddddojo..
..ogoddddDDogo..
..ogodDDDddogo..
...ooooooooooo.."""]
T_BACK = ["""
....oojjjjoo....
..oojjjjjjjjoo..
..ojJjnjjnjJjo..
..ojjjjnnjjjjo..
..ogjjnjjnjjgo..
...oojjjjjjoo...
....ojjjjjjo....""", """
....oojjjjoo....
..oojjjjjjjjoo..
..ojJjnjjnjJjo..
..ogjjjnnjjjjo..
...ojjnjjnjjgo..
...oojjjjjjoo...
....ojjjjjjo...."""]
T_SIDE = """
.....oojjoo.....
....ojjjjjno....
....ojJjjjno....
....ojJJjjno....
....ojjJjjno....
....oojggjno....
.....ojjjjo....."""
L_WALK = ["""
.....oppppo.....
....oppppppo....
...opppooppo....
...oppo..oppo...
..obbo...obbbo..
..owwo...owwwo..""", """
.....oppppo.....
.....opppo......
.....opppo......
.....opppo......
.....obbbbo.....
.....owwwwo.....""", """
.....oppppo.....
.....oppppo.....
....oppoppo.....
....oppoobbo....
...obbbo.owwo...
...owwwo........"""]
T_SIDE_TYPE = ["""
.....oojjoo.....
....ojjjjjno....
....ojJjjjnoo...
....ojJJjjjjggo.
....ojjjjjjjooo.
....oojjjjjo....""", """
.....oojjoo.....
....ojjjjjno....
....ojJjjjno....
....ojJJjjjooo..
....ojjjjjjjggo.
....oojjjjjoo..."""]
T_SIDE_READ = ["""
.....oojjoo.oo..
....ojjjjjnoDdo.
....ojJjjjnoddo.
....ojJJjjjgDdo.
....ojjjjjjgddo.
....oojjjjjooo..""", """
.....oojjoo.oo..
....ojjjjjnoddo.
....ojJjjjnoDdo.
....ojJJjjjgddo.
....ojjjjjjgDdo.
....oojjjjjooo.."""]
L_SIDE_SIT = """
.....oppppppo...
.....opppppppo..
......ooooppo...
.........oppo...
.........obbbo..
.........owwwo.."""

CAST = [  # Haarschnitt, Haar, Glanz, Haut, Jacke, Neonbesatz, Hose
    ("swoop",  "D62E86", "FF86C8", "F0BFA0", "3A4478", "22E6FF", "1E2036"),
    ("long",   "18A9B8", "7CF4F0", "E8B294", "5C3068", "FF3FA4", "241B36"),
    ("mohawk", "E8C21A", "FFF28A", "8A5A44", "3A3F4C", "FF7A1A", "20242E"),
    ("hood",   "303848", "5A6880", "D9A384", "2C6A62", "53FF9A", "1A2A30"),
    ("swoop",  "C9D4EA", "FFFFFF", "B57A5C", "5A1F36", "FFD23F", "26202E"),
    ("long",   "7A48E0", "BDA0FF", "F3CDB4", "364064", "A46BFF", "1C1E34"),
    ("buns",   "FF6A3D", "FFB08A", "F2C6A8", "2F4A6E", "FFD23F", "1E2438"),
    ("helmet", "303848", "5A6880", "D9A384", "6A7396", "FF3FA4", "262A40"),
    ("mohawk", "38E07A", "B8FFD0", "E6B496", "5A2C58", "22E6FF", "24203A"),
    ("hood",   "303848", "5A6880", "8A5A44", "6A2E4C", "FF5468", "2A1C30"),
    ("buns",   "3A3F66", "8A94D8", "A87050", "2E6670", "FF8AD0", "1C2A34"),
    ("helmet", "303848", "5A6880", "D9A384", "B8862E", "22E6FF", "302A28"),
]

def stamp(im, art, ox, oy, pal):
    for y, row in enumerate(art.strip("\n").split("\n")):
        assert len(row) == 16, (len(row), row)
        for x, c in enumerate(row):
            if c != ".": im.putpixel((ox + x, oy + y), pal[c] + (255,))

# Vergrößern, ohne zu verzerren: einzelne, dafür ausgesuchte Zeilen und Spalten doppeln.
GROW_F = {"swoop": (3, 9), "mohawk": (4, 9), "long": (3, 9), "hood": (5, 9), "buns": (4, 9), "helmet": (3, 7)}
GROW_B = {"swoop": (4, 5), "mohawk": (4, 5), "long": (4, 6), "hood": (3, 8), "buns": (4, 5), "helmet": (3, 9)}
def grow(art, rows, cols):
    out = []
    for y, row in enumerate(art.strip("\n").split("\n")):
        wide = "".join(c * (2 if x in cols else 1) for x, c in enumerate(row))
        wide = wide[1:17]  # 16 breit bleiben, links (und rechts) ist Rand
        out += [wide] * (2 if y in rows else 1)
    return "\n".join(out)

def character(spec):
    cut, hair, hi, skin, jacket, neon, pants = spec
    hair, hi, skin, jacket, neon, pants = map(rgb, (hair, hi, skin, jacket, neon, pants))
    pal = {"o": OUT, "о": OUT, "h": hair, "H": hi, "k": mix(hair, OUT, .62), "s": skin, "S": mix(skin, (90, 30, 70), .3),
           "v": VISOR, "V": VISOR_HI, "m": (128, 142, 170), "j": jacket, "J": mix(jacket, (190, 200, 255), .28), "n": neon,
           "g": mix(skin, (60, 70, 110), .55), "p": pants, "b": (52, 56, 78), "w": neon, "d": (40, 150, 190), "D": (170, 250, 255)}
    im = Image.new("RGBA", (112, 96))
    def frame(col, row, *parts):
        for art, y in parts: stamp(im, art, col * 16, row * 32 + y, pal)
    hf, hb, hr = (grow(part[cut], rows, cols) for part, rows, cols in
                  ((F, GROW_F[cut], (5, 10)), (B, GROW_B[cut], (5, 10)), (R, GROW_F[cut], (4, 9))))
    front = lambda art, *rows: grow(art, rows, (5, 10))
    side = lambda art, *rows: grow(art, rows, (6,))
    for c in range(3):  # vorn: stehen, mit leichtem Wippen
        frame(c, 0, (front(L_STAND), 26), (front(T_STAND, 3), 18), (hf, 4 + (c != 1)))
    for i in range(2):
        frame(3 + i, 0, (front(L_SIT), 28), (front(T_TYPE[i], 2), 21), (hf, 7))
        frame(5 + i, 0, (front(L_SIT), 28), (front(T_READ[i], 4), 21), (hf, 7))
        for c in (3, 5): frame(c + i, 1, (front(T_BACK[i if c == 3 else 0], 1), 16), (hb, 2))
        frame(3 + i, 2, (side(L_SIDE_SIT), 26), (side(T_SIDE_TYPE[i]), 20), (hr, 6))
        frame(5 + i, 2, (side(L_SIDE_SIT), 26), (side(T_SIDE_READ[i]), 20), (hr, 6))
    for c in range(3):
        frame(c, 1, (front(L_STAND), 26), (front(T_BACK[0], 1), 18), (hb, 4))
        frame(c, 2, (side(L_WALK[c]), 26), (side(T_SIDE, 3), 18), (hr, 4 + (c != 1)))
    return im

# ── Möbel ──
class Pad:
    def __init__(s, w, h): s.im = Image.new("RGBA", (w, h)); s.w, s.h = w, h
    def r(s, x, y, w, h, c, a=255):
        c = rgb(c) if isinstance(c, str) else c
        for j in range(max(0, y), min(s.h, y + h)):
            for i in range(max(0, x), min(s.w, x + w)): s.im.putpixel((i, j), c + (a,))
    def art(s, x, y, rows, pal):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch in pal: s.r(x + i, y + j, 1, 1, pal[ch])

CY, MG, YE, GR = "22E6FF", "FF3FA4", "FFD23F", "53FF9A"
D0, D1, D2, D3 = "0D0A1A", "1B1D33", "2B3050", "48507C"

def furniture():
    f = {}
    p = Pad(44, 21)  # Schreibtisch: Platte mit Neonkante, Kufen
    p.r(0, 0, 44, 15, D0); p.r(1, 1, 42, 10, "465084"); p.r(1, 1, 42, 1, "8490CC"); p.r(1, 2, 42, 1, "56619A"); p.r(1, 11, 42, 1, CY); p.r(1, 12, 42, 2, D1)
    for x in (3, 37): p.r(x, 15, 4, 6, D0); p.r(x + 1, 15, 2, 5, D3)
    f["DESK_FRONT"] = p
    for i in range(4):  # Holo-Bildschirm von vorn, 0 = aus
        p = Pad(18, 23)
        p.r(7, 15, 4, 3, D3); p.r(5, 17, 8, 1, D0)
        if i:
            p.r(0, 0, 18, 14, "0C3A52", 235); p.r(0, 0, 18, 1, CY); p.r(0, 13, 18, 1, "1798B4"); p.r(0, 0, 1, 14, "1798B4"); p.r(17, 0, 1, 14, "1798B4")
            for k, (x, w, c) in enumerate([(2, 9, CY), (4, 7, GR), (4, 10, "8CF6FF"), (2, 5, MG), (4, 8, GR)]):
                ww = (w + i * 3 + k * 2) % 10 + 4
                p.r(x, 2 + k * 2, min(ww, 15 - x), 1, c)
            p.r(8, 14, 2, 1, "8CF6FF", 150)
        else:
            p.r(0, 0, 18, 14, D0); p.r(1, 1, 16, 12, "171A2C"); p.r(3, 3, 4, 1, D2); p.r(15, 11, 1, 1, MG)
        p.r(1, 19, 13, 3, D0); p.r(2, 20, 11, 1, "6AF0FF" if i else D3); p.r(15, 19, 3, 3, D0); p.r(16, 20, 1, 1, MG)
        f[f"PC_FRONT_ON_{i}" if i else "PC_FRONT_OFF"] = p
    p = Pad(15, 19)  # Bildschirm von der Seite, Figur sitzt links
    p.r(7, 0, 3, 14, D0); p.r(8, 1, 1, 12, "A8B4E0"); p.r(10, 6, 1, 9, "6A76A8"); p.r(7, 15, 7, 2, D0); p.r(0, 16, 6, 2, D0); p.r(1, 16, 4, 1, "6AF0FF")
    f["PC_SIDE"] = p
    p = Pad(11, 22)  # Schwebestuhl, Seite
    p.r(0, 2, 3, 13, D0); p.r(1, 3, 1, 11, MG); p.r(1, 13, 10, 4, D0); p.r(2, 14, 8, 1, D3); p.r(2, 15, 8, 1, D2); p.r(5, 17, 2, 3, D3); p.r(2, 20, 8, 1, MG); p.r(3, 21, 6, 1, "6B1E4A")
    f["WOODEN_CHAIR_SIDE"] = p
    p = Pad(12, 12)  # Schwebestuhl, hinten
    p.r(1, 0, 10, 8, D0); p.r(2, 1, 8, 6, D2); p.r(5, 2, 2, 4, MG); p.r(5, 8, 2, 2, D3); p.r(2, 10, 8, 1, MG); p.r(3, 11, 6, 1, "6B1E4A")
    f["CUSHIONED_BENCH"] = p
    p = Pad(32, 18)  # Sofa
    p.r(0, 0, 32, 17, D0); p.r(1, 1, 30, 8, "3B2460"); p.r(1, 1, 30, 1, "7A4CC8"); p.r(16, 2, 1, 7, D0); p.r(1, 9, 30, 5, "52308A"); p.r(1, 9, 30, 1, "8F62DC"); p.r(1, 14, 30, 1, MG); p.r(3, 17, 26, 1, "6B1E4A", 200)
    f["SOFA_FRONT"] = p
    p = Pad(28, 20)  # Couchtisch
    p.r(0, 0, 28, 13, D0); p.r(1, 1, 26, 9, "16405A"); p.r(1, 1, 26, 1, "6AD8F0"); p.r(4, 3, 8, 1, "2C7898"); p.r(14, 6, 9, 1, "2C7898"); p.r(1, 10, 26, 1, CY); p.r(3, 13, 3, 6, D0); p.r(22, 13, 3, 6, D0)
    f["COFFEE_TABLE"] = p
    p = Pad(6, 8)  # Neon-Getränk
    p.r(0, 1, 6, 7, D0); p.r(1, 2, 4, 5, GR); p.r(1, 2, 4, 1, "D8FFE8"); p.r(4, 0, 1, 3, MG)
    f["COFFEE"] = p
    p = Pad(16, 30)  # Pflanze im Leuchtrohr
    p.r(2, 0, 12, 24, D0); p.r(3, 1, 10, 22, "0E3340"); p.r(3, 1, 1, 22, "3FA8B8"); p.r(1, 23, 14, 7, D0); p.r(2, 24, 12, 5, D2); p.r(2, 24, 12, 1, GR)
    for x, y, w in ((7, 6, 2), (5, 9, 3), (9, 8, 3), (4, 13, 4), (8, 12, 4), (5, 17, 3), (9, 16, 3)): p.r(x, y, w, 2, "2FBF6E"); p.r(x, y, 1, 1, "B6FFD2")
    p.r(7, 8, 2, 15, "1C7F4C")
    f["PLANT"] = p; f["PLANT_2"] = p
    p = Pad(14, 28)  # Server-Schrank
    p.r(0, 0, 14, 28, D0); p.r(1, 1, 12, 25, D1); p.r(1, 1, 12, 1, D3)
    for k in range(6):
        y = 3 + k * 4; p.r(2, y, 10, 3, D2); p.r(3, y + 1, 1, 1, [GR, CY, GR, YE, GR, MG][k]); p.r(5, y + 1, 1, 1, [CY, GR, MG, GR, CY, GR][k]); p.r(7, y + 1, 4, 1, D0)
    f["CACTUS"] = p
    p = Pad(26, 12)  # Neonschild, erfundene Zeichen
    p.r(0, 0, 26, 12, D0); p.r(1, 1, 24, 10, "1A1030")
    pal = {"m": rgb(MG), "c": rgb(CY)}
    p.art(3, 3, ["mmmmm.m..m.ccc.c.c", "..m...m..m...c.c.c", ".mmm..mmmm..c..ccc", "..m......m.c.....c", ".m.......m.cccc..c", "m......mm........c"], pal)
    f["WHITEBOARD"] = p
    p = Pad(14, 14)  # Holo-Poster
    p.r(0, 0, 14, 14, D0); p.r(1, 1, 12, 12, "2A1148"); p.r(4, 3, 6, 6, YE); p.r(4, 5, 6, 1, "2A1148"); p.r(4, 7, 6, 1, "2A1148"); p.r(1, 9, 12, 1, MG); p.r(2, 11, 10, 1, "8A2C80")
    f["SMALL_PAINTING"] = p
    p = Pad(14, 14)
    p.r(0, 0, 14, 14, D0); p.r(1, 1, 12, 12, "08283A")
    p.art(3, 2, ["..cccc..", ".c....c.", "c.cc.c.c", "c.c..c.c", "c.cccc.c", ".c....c.", "..cccc..", "", "cc.c.ccc"], {"c": rgb(CY)})
    f["SMALL_PAINTING_2"] = p
    p = Pad(32, 18)  # Regal mit Datenkristallen
    for y in (8, 17):
        p.r(0, y - 1, 32, 2, D0); p.r(1, y - 1, 30, 1, D3)
        for k in range(9):
            if (k * 5 + y) % 4: p.r(2 + k * 3, y - 6 + (k * y) % 3, 2, 5 - (k * y) % 3, [CY, MG, "5C6A9C", GR, "5C6A9C", YE, "8A5CFF"][(k + y) % 7])
    f["DOUBLE_BOOKSHELF"] = p
    q = Pad(32, 9); q.im.paste(p.im.crop((0, 0, 32, 9)), (0, 0)); f["BOOKSHELF"] = q
    p = Pad(28, 14)  # Skyline-Bild
    p.r(0, 0, 28, 14, D0); p.r(1, 1, 26, 12, "3A1658"); p.r(1, 7, 26, 6, "8A2C80"); p.r(17, 3, 6, 6, "FF8A3D")
    for x, h, w in ((2, 6, 4), (6, 9, 3), (9, 5, 5), (14, 8, 3), (17, 4, 4), (21, 7, 5)): p.r(x, 13 - h, w, h, "140A28"); p.r(x + 1, 14 - h, 1, 1, CY)
    f["LARGE_PAINTING"] = p
    p = Pad(16, 14)  # Kabel und Lampe von der Decke
    for x, h, c in ((2, 8, D3), (5, 12, MG), (8, 6, D3), (11, 10, CY), (14, 5, D3)): p.r(x, 0, 1, h, c); p.r(x - 1, h, 3, 2, D0); p.r(x, h, 1, 1, c)
    f["HANGING_PLANT"] = p
    return {k: v.im for k, v in f.items()}

# ── Haustiere: je 6 Bilder von vorn (16 x 32) und 3 Laufbilder von der Seite (32 x 32) ──
CAT_F = """
.oo........oo...
.ojo......ojo...
.ojjoooooojjo...
.ojjjjjjjjjjo...
.ojvVjjjjvVjo...
.ojvvjjjjvvjo...
.ojjjjnnjjjjo...
..ojjjjjjjjo....
..ojjnnnnjjo.o..
..ojjjjjjjjoojo.
..ojjjjjjjjoojo.
..ojjojjojjjjo..
..oooooooooooo.."""
CAT_S = """
.oo........o......o.....
ojjo......ojo....ojo....
onjo......ojjoooojjo....
.ojo......ojjjjjjjjo....
.ojjo.....ojvVjjvVjo....
..ojjooooojjvvjjvvjo....
..ojjjjjjjjjjjnnjjjo....
...ojnjjnjjjojjjjjo.....
...ojjjjjjjjjooooo......
...ojjjjjjjjjjo........."""
DOG_F = """
..oooooooooo....
.ojjojjjjojjo...
ojjojjjjjjojjo..
ojjojvVvVjojjo..
ojjojvvvvjojjo..
ojooJJJJJJoojo..
.o.oJJooJJo.o...
...oJJnnJJo.....
...oojjjjoo.....
..ojjnnnnjjo....
..ojjjjjjjjooo..
..ojjjjjjjjojo..
..ojjojjojjoo...
..ooooooooo....."""
DOG_S = """
.............ooooooo....
.............ojjjjjjo...
.oo.........oJojjvVjooo.
.ojo........oJojjvvjJJoo
..ojo.......oJojjjjjJJJo
..ojoooooooooJojjjnnnoo.
..ojjjjjjjjjjoojjjjoo...
..ojjnnjjjjnnjjoooo.....
..ojjjjjjjjjjjjo........
..ojjjjjjjjjjjjo........"""
DRONE = """
ooooo......ooooo
.cCco......ocCc.
...o........o...
...oooooooooo...
..ojjjjjjjjjjo..
..ojJvvVVvvJjo..
..ojJvvvvvvJjo..
..ojjjjjjjjjjo..
...oooonnoooo...
......onno......"""
WHEEL = """
.......n........
.......o........
...oooooooooo...
..ojjjjjjjjjjo..
..ojvvvvvvvvjo..
..ojvVvvvVvvjo..
..ojvvvvvvvvjo..
..oJjjjnnjjjJo..
...oooooooooo...
.ogo..oJJo..ogo.
.....ooooooo....
....oddnnnddo...
....odnddddno...
....odnddddno...
....oddnnnddo...
.....ooooooo...."""
SPIDER = """
.....oooooo.....
....ojjjjjjo....
...ojjvVvvjjo...
...ojjvvvvjjo...
...oJjjjjjjJo...
....oonnnnoo....
..oooojjjjoooo..
.ojjoooooooojjo.
.ojo..oJJo..ojo."""
def blit(im, art, ox, oy, pal):
    for y, row in enumerate(art.strip("\n").split("\n")):
        for x, ch in enumerate(row):
            if ch != ".": im.putpixel((ox + x, oy + y), pal[ch] + (255,))
def walker(front, side, legs, pal, base):  # Vierbeiner
    im = Image.new("RGBA", (96, 96))
    fh, sh = (len(a.strip("\n").split("\n")) for a in (front, side))
    for c in range(6): blit(im, front, c * 16, 31 - fh + (c == 4), pal)
    for c in range(3):
        blit(im, side, c * 32 + 4, 64 + 28 - sh, pal)
        for k, x in enumerate(legs):
            dx = [(-1, 1, 1, -1), (0, 0, 0, 0), (1, -1, -1, 1)][c][k]
            for y in range(28, 32):
                for i in range(3):
                    im.putpixel((c * 32 + 4 + x + i + (dx if y > 29 else 0), 64 + y), ((pal["n"] if y == 31 else pal["j"]) if i == 1 else OUT) + (255,))
    return im
def bot(art, pal, hover=False, legs=False, spin=False):
    im = Image.new("RGBA", (96, 96))
    n = len(art.strip("\n").split("\n"))
    for c in range(9):
        a, ox, oy = art, (c * 16 if c < 6 else (c - 6) * 32 + 8), (0 if c < 6 else 64)
        bottom = 22 if hover else 28 if legs else 31
        y0 = oy + bottom - n + (c % 2 if hover or legs else 0)
        blit(im, a, ox, y0, pal)
        if legs:  # Spinnenbeine, abwechselnd gestreckt
            for k, x in enumerate((1, 6, 9, 14)):
                up = (k + c) % 2
                for y in range(y0 + n, oy + 32 - up): im.putpixel((ox + x, y), (pal["n"] if y == oy + 31 - up else OUT) + (255,))
        if spin:  # Speiche dreht sich
            for q in range(3):
                d = [(0, 1), (1, 1), (1, 0)][c % 3]
                im.putpixel((ox + 8 + (q - 1) * d[0], y0 + 12 + (q - 1) * d[1] + (c % 3 == 0)), pal["V"] + (255,))
    return im
def pets():
    def pal(j, hi, n, v): return {"o": OUT, "j": rgb(j), "J": rgb(hi), "n": rgb(n), "v": rgb(v), "V": mix(rgb(v), (255, 255, 255), .75),
                                  "c": (120, 220, 240), "C": (200, 250, 255), "d": (40, 44, 66), "g": rgb(hi)}
    return [("CAT", walker(CAT_F, CAT_S, (3, 6, 9, 12), pal("4A5280", "7C88C0", MG, CY), 0)),
            ("DOG", walker(DOG_F, DOG_S, (2, 5, 10, 13), pal("B4783C", "E8B878", CY, "FFE27A"), 0)),
            ("DRONE", bot(DRONE, pal("5C6690", "94A0CC", YE, GR), hover=True)),
            ("WHEEL", bot(WHEEL, pal("C4CCE4", "8A94B8", MG, CY), spin=True)),
            ("SPIDER", bot(SPIDER, pal("6A3F9A", "A67CE0", GR, "FF5468"), legs=True))]

def floors():
    out = []
    for i in range(9):  # Graustufen, das Programm färbt sie ein
        im = Image.new("RGBA", (16, 16))
        for y in range(16):
            for x in range(16):
                g = 120 + ((x * 7 + y * 13 + i * 5) % 5) * 3
                if i % 3 == 0: g = 70 if x % 8 == 0 or y % 8 == 0 else 165 if x % 8 == 1 or y % 8 == 1 else g
                elif i % 3 == 1: g = 70 if y % 5 == 0 or (x + (y // 5) * 8) % 16 == 0 else g
                else: g = 70 if (x + y) % 8 == 0 else 150 if (x + y) % 8 == 1 else g
                im.putpixel((x, y), (g, g, g, 255))
        out.append(im)
    return out

def sprites():
    s = [(f"CHAR{i}", character(c)) for i, c in enumerate(CAST)] + pets()
    s += [(n, im) for n, im in furniture().items()]
    return s + [(f"FLOOR{i}", im) for i, im in enumerate(floors())]

if __name__ == "__main__":
    s = sprites(); x = y = h = 0; o = Image.new("RGBA", (360, 900), (60, 62, 80, 255))
    for _, im in s:
        if x + im.width > 360: x, y, h = 0, y + h + 2, 0
        o.paste(im, (x, y), im); x += im.width + 2; h = max(h, im.height)
    o = o.crop((0, 0, 360, y + h)); o.resize((o.width * 4, o.height * 4), 0).save("blatt.png")
