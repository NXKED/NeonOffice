"""Prüft Einrichten/Entfernen der Hooks in einem Wegwerf-Ordner (CLAUDE_CONFIG_DIR), nie an den echten Einstellungen.
Die echte settings.json wird nur gelesen und als Vorlage kopiert."""
import json, os, pathlib, subprocess, sys, tempfile, time

EXE = str(pathlib.Path("dist/NeonOffice.exe").resolve())
MARK = "--hook taskbar-neon-office"
real = pathlib.Path(os.environ.get("CLAUDE_CONFIG_DIR") or pathlib.Path.home() / ".claude") / "settings.json"
before_real = real.read_bytes() if real.exists() else b""
fails = 0

def check(name, ok):
    global fails
    fails += not ok
    print("ok    " if ok else "FEHLER", name)

def run(arg, d):
    return subprocess.run([EXE, arg], env={**os.environ, "CLAUDE_CONFIG_DIR": str(d)}).returncode

def ours(o):
    return [(e, h) for e, gs in o.get("hooks", {}).items() for g in gs for h in g["hooks"] if MARK in h.get("command", "")]

def without(o):
    o = json.loads(json.dumps(o))
    for e in list(o.get("hooks", {})):
        for g in o["hooks"][e]:
            g["hooks"] = [h for h in g["hooks"] if MARK not in h.get("command", "")]
        o["hooks"][e] = [g for g in o["hooks"][e] if g["hooks"]]
        if not o["hooks"][e]: del o["hooks"][e]
    if "hooks" in o and not o["hooks"]: del o["hooks"]
    return o

tricky = {"a": 1.50, "big": 12345678901234567890, "u": "Ä 😀 \b\f\u0001 \"x\" \\ /", "e": [], "o": {}, "n": None, "t": True,
          "hooks": {"Stop": [{"matcher": "x", "hooks": [{"type": "command", "command": "echo 1"}]}]}}
cases = {
    "echte Einstellungen": before_real,
    "leere Datei": b"", "fehlt": None, "nur {}": b"{}\n",
    "Sonderfälle": json.dumps(tricky, indent=2, ensure_ascii=False).encode(),
    "Tabs + CRLF + BOM": b"\xef\xbb\xbf" + json.dumps(tricky, indent="\t", ensure_ascii=False).replace("\n", "\r\n").encode() + b"\r\n",
}
for name, data in cases.items():
    d = pathlib.Path(tempfile.mkdtemp()); f = d / "settings.json"
    if data is not None: f.write_bytes(data)
    orig = json.loads((data or b"").decode("utf-8-sig") or "{}")
    check(f"{name}: einrichten", run("--install-hooks", d) == 0)
    new = json.loads(f.read_bytes().decode("utf-8-sig"))
    check(f"{name}: 11 Einträge, Rest gleich", len(ours(new)) == 11 and without(new) == orig)
    if data: check(f"{name}: Sicherung identisch", [p.read_bytes() for p in d.glob("*backup*")] == [data])
    b1 = f.read_bytes(); run("--install-hooks", d)
    check(f"{name}: zweimal einrichten ändert nichts", f.read_bytes() == b1)
    check(f"{name}: entfernen", run("--uninstall-hooks", d) == 0 and json.loads(f.read_bytes().decode("utf-8-sig")) == orig)
    if data and len(data) > 5: check(f"{name}: danach bytegleich", f.read_bytes() == data)
    check(f"{name}: keine Temp-Reste", not list(d.glob("*tmp*")))

for name, data in {"Kommentar": b'{ // x\n "a": 1 }', "abgeschnitten": b'{"a": [1', "hooks ist Liste": b'{"hooks": []}', "Müll dahinter": b'{} x'}.items():
    d = pathlib.Path(tempfile.mkdtemp()); f = d / "settings.json"; f.write_bytes(data)
    check(f"{name}: abgelehnt und unverändert", run("--install-hooks", d) == 1 and f.read_bytes() == data)

# Aufruf ohne laufendes Büro: still, Rückgabe 0, schnell
for inp in (b"", b"kein json", b'{"session_id":"x","hook_event_name":"Stop"}'):
    t = time.perf_counter(); r = subprocess.run([EXE, "--hook", "taskbar-neon-office"], input=inp, capture_output=True)
    check(f"--hook mit {inp[:12]!r}: still, 0, {int((time.perf_counter() - t) * 1000)} ms", r.returncode == 0 and not r.stdout and not r.stderr)
check("echte settings.json unberührt", (real.read_bytes() if real.exists() else b"") == before_real)
sys.exit(fails > 0)
