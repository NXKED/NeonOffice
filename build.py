"""Baut dist/NeonOffice.exe. Braucht Pillow und llvm-mingw (clang für Windows).
Mit --mod entsteht zusätzlich die Windhawk-Variante dist/taskbar-neon-office.wh.cpp."""
import base64, glob, io, os, shutil, subprocess, sys, tempfile
from PIL import Image
import art, settings
R = os.path.dirname(os.path.abspath(__file__)); os.chdir(R)
W = 448
sprites = art.sprites()
x = y = h = 0; place = []
for n, im in sprites:
    if x + im.width > W: x, y, h = 0, y + h, 0
    place.append((n, x, y, im)); x += im.width; h = max(h, im.height)
atlas = Image.new("RGBA", (W, y + h))
for n, px, py, im in place: atlas.paste(im, (px, py))
b = io.BytesIO(); atlas.save(b, "PNG", optimize=True)
s = base64.b64encode(b.getvalue()).decode()
b64 = "\n".join('    "' + s[i:i + 120] + '"' for i in range(0, len(s), 120))
tab = "\n".join(f'    {{"{n}", {px}, {py}, {im.width}, {im.height}}},' for n, px, py, im in place)
src = "".join(open(f"src/{f}.cpp", encoding="utf8").read() for f in ("1_agents", "1b_hooks", "1c_usage", "2_office", "3_taskbar"))
for k, v in (("//@@SETTINGS_YAML@@", settings.yaml()), ("//@@SETTINGS_CPP@@", settings.cpp()), ("//@@ATLAS_B64@@", b64), ("//@@ATLAS_TAB@@", tab),
             ("//@@TOOLMOD@@", open("src/4_windhawk_toolmod.cpp", encoding="utf8").read())):
    assert src.count(k) == 1, k
    src = src.replace(k, v)
os.makedirs("dist", exist_ok=True)
MOD = "--mod" in sys.argv
out = "dist/taskbar-neon-office.wh.cpp" if MOD else os.path.join(tempfile.mkdtemp(), "NeonOffice.cpp")
open(out, "w", encoding="utf8", newline="\n").write(src)
WH = r"C:\Program Files\Windhawk"
CXX = (os.environ.get("CXX") or shutil.which("x86_64-w64-mingw32-clang++")
       or next(iter(glob.glob(WH + r"\Compiler\bin\clang++.exe")), None))
if not CXX:
    sys.exit("No compiler found. Install llvm-mingw, then open a new terminal:\n  winget install MartinStorsjo.LLVM-MinGW.UCRT\nOr set CXX to the path of its x86_64-w64-mingw32-clang++.exe.")
print("Compiler:", CXX)
libs = [l for l in src.split("@compilerOptions")[1].split("\n")[0].split()]
base = [CXX, "-x", "c++", "-std=c++23", "-target", "x86_64-w64-mingw32", "-DUNICODE", "-D_UNICODE", "-DWINVER=0x0A00",
        "-D_WIN32_WINNT=0x0A00", "-D_WIN32_IE=0x0A00", "-DNTDDI_VERSION=0x0A000008", "-D__USE_MINGW_ANSI_STDIO=0", "-O2", "-Wall"]
ok = True
def run(a):
    global ok
    r = subprocess.run(a, capture_output=True, text=True, encoding="utf8", errors="replace"); print((r.stdout + r.stderr)[:6000]); ok &= r.returncode == 0
run(base + ["-DNEON_STANDALONE", out, "-static", "-municode", "-mwindows", "-o", "dist/NeonOffice.exe"] + libs)
lib = MOD and sorted(glob.glob(WH + r"\Engine\*\64\windhawk.lib"))
# Gleiche Schalter wie Windhawk: prüft, dass der Mod dort kompiliert.
if lib: run(base + ["-DWH_MOD", "-DWH_MOD_ID=L\"taskbar-neon-office\"", "-DWH_MOD_VERSION=L\"1.0\"", "-include", "windhawk_api.h", out, "-x", "none", lib[-1], "-shared", "-o", os.path.join(tempfile.gettempdir(), "neon-office-check.dll")] + libs)
print("OK: dist/NeonOffice.exe" if ok else "FAILED"); sys.exit(not ok)
