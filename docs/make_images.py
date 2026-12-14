"""Baut die Bilder der README aus dem Programm selbst (Beispiel-Agenten, kein Bildschirmfoto).
Aufruf nach build.py: python docs/make_images.py"""
import glob, os, pathlib, subprocess, sys, tempfile
from PIL import Image, ImageDraw
ROOT = pathlib.Path(__file__).resolve().parent.parent; sys.path.insert(0, str(ROOT)); sys.dont_write_bytecode = True
import art
DOCS = ROOT / "docs"; EXE = ROOT / "dist" / "NeonOffice.exe"; tmp = pathlib.Path(tempfile.mkdtemp())
ini = EXE.with_suffix(".ini"); old = ini.read_bytes() if ini.exists() else None
ini.write_bytes("\ufeff[NeonOffice]\r\nlanguage=en\r\n".encode("utf-16-le"))
try: subprocess.run([str(EXE), "--record", str(tmp)], check=True)
finally: ini.write_bytes(old) if old is not None else ini.unlink()
BG = (13, 17, 23)

def bar(w, h=48):  # nachgezeichnete Taskleiste mit erfundenen Symbolen
    im = Image.new("RGB", (w, h), (28, 30, 40)); d = ImageDraw.Draw(im); d.line((0, 0, w, 0), fill=(62, 66, 84)); return im
def icon(im, x, c, start=False):
    d = ImageDraw.Draw(im)
    if start:
        for i in range(4): d.rectangle((x + i % 2 * 11, 13 + i // 2 * 11, x + i % 2 * 11 + 9, 22 + i // 2 * 11), fill=(76, 194, 255))
    else: d.rounded_rectangle((x, 12, x + 23, 35), 6, fill=c); d.rounded_rectangle((x + 6, 18, x + 17, 29), 3, fill=tuple(min(255, v + 70) for v in c))

def gif(frames, name, colors=255, ms=40):
    pick = [frames[i * (len(frames) - 1) // 11] for i in range(12)]
    pal = Image.new("RGB", (frames[0].width, frames[0].height * 12 + 96))
    for i, f in enumerate(pick): pal.paste(f, (0, i * f.height))
    for i, c in enumerate(("FFB020", "FFD27A", "8A3A10", "FF6A1A", "22E6FF", "53FF9A")):  # Signalfarben sicher behalten
        pal.paste(art.rgb(c), (0, pal.height - 96 + i * 16, pal.width, pal.height - 80 + i * 16))
    pal = pal.quantize(colors, dither=0)
    q = [f.quantize(palette=pal, dither=0) for f in frames]
    q[0].save(DOCS / name, save_all=True, append_images=q[1:], duration=ms, loop=0, optimize=True, disposal=1)
    print(name, frames[0].size, (DOCS / name).stat().st_size // 1024, "KB")

for s, name in enumerate(("small", "medium", "large")):
    fs = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(str(tmp / f"{s}_*.png")))]
    w = max(f.width for f in fs); out = []
    for f in fs:
        b = bar(w + 88); b.paste(f, (6, 2), f)
        for i, c in enumerate(((0, 0, 0), (70, 130, 200))): icon(b, w + 22 + i * 34, c, i == 0)
        out.append(b.resize((b.width * 2, b.height * 2), 0))
    gif(out, f"{name}.gif")

# Infokarten: abgerundete Ecken bleiben durchsichtig
for n in ("card_room", "card_sub", "card_usage"): Image.open(tmp / f"{n}.png").save(DOCS / f"{n}.png", optimize=True)

def recolor(im, c):
    im = im.copy(); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            if px[x, y][:3] == art.VISOR: px[x, y] = c + (255,)
            elif px[x, y][:3] == art.VISOR_HI: px[x, y] = art.mix(c, (255, 255, 255), .65) + (255,)
    return im
cast = [art.character(c) for c in art.CAST]
for i, (n, c) in enumerate((("working", "22E6FF"), ("reading", "B98CFF"), ("waiting", "FFB020"), ("done", "53FF9A"), ("break", "3E4C78"))):
    recolor(cast[(0, 4, 6, 1, 3)[i]].crop((16, 3, 32, 19)), art.rgb(c)).resize((48, 48), 0).save(DOCS / f"visor_{n}.png")
out = []
for k in range(24):  # alle Figuren laufen, darunter die Haustiere
    o = Image.new("RGB", (12 * 18 + 6, 70), BG)
    for i, im in enumerate(cast):
        f = recolor(im, art.rgb(("22E6FF", "B98CFF", "53FF9A")[i % 3])).crop(((k // 2 + i) % 3 * 16, 64, (k // 2 + i) % 3 * 16 + 16, 96)); o.paste(f, (4 + i * 18, 1), f)
    for i, (_, im) in enumerate(art.pets()):
        f = im.crop((k % 3 * 32, 64, k % 3 * 32 + 32, 96)); o.paste(f, (15 + i * 40, 36), f)
    out.append(o.resize((o.width * 3, o.height * 3), 0))
gif(out, "cast.gif", ms=80)
