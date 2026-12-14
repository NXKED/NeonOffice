// ==WindhawkMod==
// @id              taskbar-neon-office
// @name            Taskbar Neon Office
// @description     A tiny cyberpunk office in your taskbar that shows what your Claude Code agents are doing.
// @description:de-DE Ein kleines Cyberpunk-Büro in der Taskleiste, das zeigt, was deine Claude-Code-Agenten gerade tun.
// @version         1.0
// @author          NXKED
// @license         MIT
// @include         windhawk.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -luuid -lgdi32 -lgdiplus -lshell32 -ladvapi32 -lwinmm -luser32 -lshlwapi
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Taskbar Neon Office

Every Claude Code agent gets a character and every project a room, right in the
Windows 11 taskbar. The visor shows the state: cyan = working, violet = reading,
blinking orange = needs you, green = done, dark = taking a break.

**Left click** brings the agent's window to the front, **middle click** changes
the size, **right click** opens the menu, **Ctrl + drag** moves the office and the
**mouse wheel** scrolls when not all rooms fit.

The mod runs in its own process, not in Explorer. It reads `~/.claude/sessions`
and `~/.claude/projects` and changes no Claude settings. For the usage limits it
runs Claude Code's own `/usage` command every few minutes (uses no tokens, can be
turned off); apart from that nothing goes online. Hooks
make it react instantly: set them up with the companion `NeonOffice.exe`.

All artwork was drawn for this project.
Unofficial, not affiliated with Anthropic.

---

# Deutsch

Jeder Claude-Code-Agent bekommt eine Figur, jedes Projekt einen Raum, direkt in
der Windows-11-Taskleiste. Die Figuren tippen, lesen, warten auf dich oder
machen Pause, je nachdem, was der Agent gerade tut.

- **Small**: ein Raum ist etwa 1-2 Taskleistensymbole breit.
- **Medium**: ganze Räume mit Schreibtischen, Deko und Pausenraum.
- **Large**: breite Räume mit Bildschirmen, Namen und Statustext.

**Linksklick** holt das Fenster des Agenten nach vorne, **Mittelklick** schaltet
die Größe um, **Rechtsklick** öffnet das Menü, **Strg + Ziehen** verschiebt das
Büro, das **Mausrad** blättert, wenn nicht alle Räume passen.

Der Mod läuft in einem eigenen Prozess, nicht im Explorer. Er liest
`~/.claude/sessions` und `~/.claude/projects` und ändert
keine Claude-Einstellungen. Für die Nutzungslimits ruft er alle paar Minuten Claudes
eigenen Befehl `/usage` auf (kostet keine Tokens, abschaltbar); sonst geht nichts ins
Internet. Mit Hooks reagiert er sofort, einrichten kann sie die zugehörige `NeonOffice.exe`.

Alle Grafiken sind eigens für dieses Projekt
gezeichnet. Inoffiziell, kein Projekt von Anthropic.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
//@@SETTINGS_YAML@@
*/
// ==/WindhawkModSettings==

// Copyright (c) 2026 NXKED. MIT License, see LICENSE.

#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <objidl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <uiautomation.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using std::max;
using std::min;
#include <gdiplus.h>

using ull = unsigned long long;
using u32 = unsigned int;
using std::string;
using std::vector;
using std::wstring;

// ───────────────────────────── Einstellungen ─────────────────────────────

struct SettingDef {
    PCWSTR key, path;
    bool isInt;
    int defInt;
    PCWSTR defStr, name, nameEn;
};
static const SettingDef kSettings[] = {
//@@SETTINGS_CPP@@
};

static std::atomic<bool> g_english{PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_GERMAN};
static PCWSTR T(PCWSTR de, PCWSTR en) { return g_english ? en : de; }

static std::mutex g_setMx;
static std::map<wstring, wstring> g_set;

#ifdef NEON_STANDALONE
static wstring IniPath() {
    WCHAR p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    wstring s = p;
    return s.substr(0, s.rfind(L'\\') + 1) + L"NeonOffice.ini";
}
static void WriteDefaultIni() {
    wstring path = IniPath();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    wstring t = wstring(L"\xFEFF") + T(L"; Taskbar Neon Office. Speichern genügt, Änderungen gelten sofort.", L"; Taskbar Neon Office. Just save, changes apply immediately.") + L"\r\n[NeonOffice]\r\n";
    for (auto& d : kSettings)
        t += wstring(L"; ") + T(d.name, d.nameEn) + L"\r\n" + d.key + L"=" + (d.isInt ? std::to_wstring(d.defInt) : wstring(d.defStr)) + L"\r\n";
    DWORD n;
    WriteFile(h, t.data(), (DWORD)(t.size() * 2), &n, nullptr);
    CloseHandle(h);
}
static wstring ReadSetting(const SettingDef& d) {
    WCHAR buf[1024];
    wstring def = d.isInt ? std::to_wstring(d.defInt) : wstring(d.defStr);
    GetPrivateProfileStringW(L"NeonOffice", d.key, def.c_str(), buf, 1024, IniPath().c_str());
    return buf;
}
static void StoreSetting(const SettingDef& d, const wstring& v) {
    WritePrivateProfileStringW(L"NeonOffice", d.key, v.c_str(), IniPath().c_str());
}
#else
static wstring BaseSetting(const SettingDef& d) {
    if (d.isInt) return std::to_wstring(Wh_GetIntSetting(d.path));
    PCWSTR s = Wh_GetStringSetting(d.path);
    wstring r = s;
    Wh_FreeStringSetting(s);
    return r;
}
// Im Menü geänderte Werte liegen im Mod-Speicher, zusammen mit dem Windhawk-Wert,
// den sie ersetzen. Ändert man ihn in Windhawk, gilt wieder Windhawk.
static wstring ReadSetting(const SettingDef& d) {
    wstring base = BaseSetting(d);
    WCHAR o[1024] = L"", b[1024] = L"";
    Wh_GetStringValue((wstring(L"o.") + d.key).c_str(), o, 1024);
    Wh_GetStringValue((wstring(L"b.") + d.key).c_str(), b, 1024);
    return o[0] == L'=' && b[0] == L'=' && base == b + 1 ? wstring(o + 1) : base;
}
static void StoreSetting(const SettingDef& d, const wstring& v) {
    Wh_SetStringValue((wstring(L"o.") + d.key).c_str(), (L"=" + v).c_str());
    Wh_SetStringValue((wstring(L"b.") + d.key).c_str(), (L"=" + BaseSetting(d)).c_str());
}
#endif

static void LoadSettings() {
    std::map<wstring, wstring> m;
    for (auto& d : kSettings) m[d.key] = ReadSetting(d);
    const wstring& lang = m[L"language"];
    g_english = lang == L"en" || (lang != L"de" && PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_GERMAN);
    std::lock_guard<std::mutex> l(g_setMx);
    g_set = std::move(m);
}
static wstring S(PCWSTR k) {
    std::lock_guard<std::mutex> l(g_setMx);
    return g_set[k];
}
static int I(PCWSTR k) { return _wtoi(S(k).c_str()); }
static void SetSetting(PCWSTR k, const wstring& v) {
    for (auto& d : kSettings)
        if (!wcscmp(d.key, k)) StoreSetting(d, v);
    LoadSettings();
}

// ───────────────────────────── Hilfen ─────────────────────────────

static std::atomic<bool> g_stop{false};

static wstring W(const string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring r(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n);
    return r;
}
static string U(const wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n, nullptr, nullptr);
    return r;
}
static ull FtMs(FILETIME f) { return (((ull)f.dwHighDateTime << 32 | f.dwLowDateTime) - 116444736000000000ULL) / 10000; }
static ull EpochMs() {
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return FtMs(f);
}
static wstring Lower(wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}
static wstring Clip(wstring s, size_t n) {
    for (auto& c : s)
        if (c < 32) c = L' ';
    if (s.size() > n) s = s.substr(0, n - 1) + L"…";
    return s;
}
static wstring BaseName(wstring p) {
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/')) p.pop_back();
    size_t i = p.find_last_of(L"\\/");
    return i == wstring::npos ? p : p.substr(i + 1);
}
static u32 Hash(const wstring& s) {
    u32 h = 2166136261u;
    for (WCHAR c : s) h = (h ^ c) * 16777619u;
    return h;
}
static bool Ends(const wstring& s, const wstring& e) {
    return s.size() >= e.size() && !s.compare(s.size() - e.size(), e.size(), e);
}
static wstring Home() {
    static wstring h = [] {
        WCHAR b[MAX_PATH] = L"";
        GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH);
        return wstring(b);
    }();
    return h;
}

static wstring ClaudeDir() {  // wie Claude Code selbst: CLAUDE_CONFIG_DIR geht vor
    static wstring d = [] {
        WCHAR b[MAX_PATH] = L"";
        DWORD n = GetEnvironmentVariableW(L"CLAUDE_CONFIG_DIR", b, MAX_PATH);
        return n && n < MAX_PATH ? wstring(b) : Home() + L"\\.claude";
    }();
    return d;
}

struct FileInfo {
    bool ok = false;
    ull size = 0, mtime = 0;
};
static FileInfo Stat(const wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    FileInfo f;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return f;
    f.ok = true;
    f.size = (ull)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    f.mtime = FtMs(d.ftLastWriteTime);
    return f;
}
static string ReadRange(const wstring& p, ull off, size_t len) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    SetFilePointerEx(h, li, nullptr, FILE_BEGIN);
    string r(len, 0);
    DWORD n = 0;
    if (!ReadFile(h, r.data(), (DWORD)len, &n, nullptr)) n = 0;
    CloseHandle(h);
    r.resize(n);
    return r;
}
static vector<std::pair<wstring, bool>> ListDir(const wstring& dir) {
    vector<std::pair<wstring, bool>> r;
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L".."))
            r.push_back({f.cFileName, (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return r;
}

// ───────────────────────────── JSON ─────────────────────────────

struct J {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    double n = 0;
    string s;
    vector<J> a;
    vector<std::pair<string, J>> o;
    const J& operator[](const char* k) const {
        static const J none;
        for (auto& kv : o)
            if (kv.first == k) return kv.second;
        return none;
    }
    bool is(const char* v) const { return t == Str && s == v; }
    bool truthy() const { return t == Bool && n != 0; }
};
struct JsonParser {
    const char *p, *e;
    bool bad = false, strict = false;  // strict: zum Zurückschreiben, nichts Unklares schlucken
    void ws() {
        while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    }
    static void put(string& o, u32 c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) o += (char)(0xC0 | c >> 6), o += (char)(0x80 | (c & 63));
        else if (c < 0x10000) o += (char)(0xE0 | c >> 12), o += (char)(0x80 | (c >> 6 & 63)), o += (char)(0x80 | (c & 63));
        else o += (char)(0xF0 | c >> 18), o += (char)(0x80 | (c >> 12 & 63)), o += (char)(0x80 | (c >> 6 & 63)), o += (char)(0x80 | (c & 63));
    }
    u32 hex4() {
        u32 v = 0;
        for (int i = 0; i < 4; i++) {
            if (p >= e) { bad = true; return 0; }
            char c = *p++;
            v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
        }
        return v;
    }
    string str() {
        string o;
        p++;
        while (p < e && *p != '"') {
            if (*p != '\\') { o += *p++; continue; }
            if (++p >= e) break;
            char c = *p++;
            switch (c) {
                case 'n': o += '\n'; break;
                case 't': o += '\t'; break;
                case 'r': o += '\r'; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'u': {
                    u32 v = hex4();
                    if (v >= 0xD800 && v < 0xDC00 && p + 6 <= e && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        v = 0x10000 + ((v - 0xD800) << 10) + ((hex4() - 0xDC00) & 0x3FF);
                    }
                    if (strict && v >= 0xD800 && v < 0xE000) bad = true;
                    put(o, v);
                    break;
                }
                default: o += c;
            }
        }
        if (p >= e) bad = true; else p++;
        return o;
    }
    J val(int depth) {
        J v;
        ws();
        if (p >= e || depth > 100) { bad = true; return v; }
        if (*p == '"') { v.t = J::Str; v.s = str(); }
        else if (*p == '{' || *p == '[') {
            bool obj = *p == '{';
            char close = obj ? '}' : ']';
            v.t = obj ? J::Obj : J::Arr;
            p++; ws();
            if (p < e && *p == close) { p++; return v; }
            while (!bad) {
                string k;
                if (obj) {
                    ws();
                    if (p >= e || *p != '"') { bad = true; break; }
                    k = str(); ws();
                    if (p >= e || *p != ':') { bad = true; break; }
                    p++;
                }
                J c = val(depth + 1);
                if (obj) v.o.emplace_back(std::move(k), std::move(c)); else v.a.push_back(std::move(c));
                ws();
                if (p >= e) { bad = true; break; }
                if (*p == ',') { p++; continue; }
                if (*p == close) { p++; break; }
                bad = true;
            }
        } else if (*p == 't' || *p == 'f' || *p == 'n') {
            v.t = *p == 'n' ? J::Null : J::Bool;
            v.n = *p == 't';
            const char* w = p;
            while (p < e && *p >= 'a' && *p <= 'z') p++;
            string lit(w, p);
            if (strict && lit != "true" && lit != "false" && lit != "null") bad = true;
        } else {
            char b[48]; int i = 0;
            while (p < e && i < 47 && (isdigit((unsigned char)*p) || (*p && strchr("+-.eE", *p)))) b[i++] = *p++;
            b[i] = 0;
            if (!i) bad = true;
            v.t = J::Num; v.n = strtod(b, nullptr); v.s = b;
        }
        return v;
    }
};
static bool ParseJson(const string& s, J& out) {
    JsonParser p{s.data(), s.data() + s.size()};
    out = p.val(0);
    return !p.bad;
}

// ───────────────────────────── Agenten-Modell ─────────────────────────────

enum class St { Idle, Thinking, Tool, Permission, Question };

struct Sub {
    string id, toolUseId;
    wstring name, status, path;
    string tool;
    bool perm = false;
    ull off = 0, lastMs = 0, endTurnMs = 0;
    string carry;
};
struct Agent {
    int uid = 0;
    string sid;
    DWORD pid = 0;
    wstring cwd, project, title, path, status;
    string tool;
    int titleRank = 0;
    bool hook = false, registry = false, seeded = false, gone = false;
    St st = St::Idle;
    ull stMs = 0, doneMs = 0, lastMs = 0, regMs = 0, pathTryMs = 0;
    long long ctx = 0, win = 1000000;
    ull off = 0;
    string carry;
    std::map<string, std::pair<string, wstring>> open;  // tool_use_id → Werkzeug, Status
    std::set<string> spawns, endedSpawns;
    std::map<string, ull> endedSubs;  // Agent-ID → Dateigröße beim Ende
    vector<Sub> subs;
    bool needsYou() const {
        if (st == St::Permission || st == St::Question) return true;
        for (auto& s : subs) if (s.perm) return true;
        return false;
    }
};

static std::mutex g_mx;
static vector<Agent> g_agents;
static int g_nextUid = 1;
static vector<wstring> g_recentDirs;
static std::atomic<int> g_sound{0};  // 1 = fertig, 2 = braucht dich
static bool g_demo = false;

static wstring FormatTool(const string& t, const J& in) {
    auto base = [&](const char* k) { return BaseName(W(in[k].s)); };
    if (t == "Read") return T(L"Liest ", L"Reading ") + base("file_path");
    if (t == "Edit" || t == "MultiEdit") return T(L"Bearbeitet ", L"Editing ") + base("file_path");
    if (t == "Write") return T(L"Schreibt ", L"Writing ") + base("file_path");
    if (t == "Bash" || t == "PowerShell") {
        wstring d = W(in["description"].s);
        return d.empty() ? T(L"Führt aus: ", L"Running: ") + Clip(W(in["command"].s), 60) : Clip(d, 70);
    }
    if (t == "Glob") return T(L"Sucht Dateien", L"Searching files");
    if (t == "Grep") return T(L"Durchsucht Code", L"Searching code");
    if (t == "WebFetch") return T(L"Lädt eine Webseite", L"Fetching a web page");
    if (t == "WebSearch") return T(L"Sucht im Web", L"Searching the web");
    if (t == "Task" || t == "Agent") return T(L"Unteraufgabe: ", L"Subtask: ") + Clip(W(in["description"].s), 50);
    if (t == "AskUserQuestion") return T(L"Hat eine Frage an dich", L"Has a question for you");
    if (t == "EnterPlanMode") return T(L"Plant", L"Planning");
    if (t == "ExitPlanMode") return T(L"Plan wartet auf dein OK", L"Plan needs your OK");
    if (t == "NotebookEdit") return T(L"Bearbeitet Notebook", L"Editing notebook");
    if (t == "SendMessage") return T(L"Schickt eine Nachricht", L"Sending a message");
    size_t i = t.rfind("__");
    return T(L"Nutzt ", L"Using ") + W(i == string::npos ? t : t.substr(i + 2));
}
static bool IsSpawn(const string& t) { return t == "Task" || t == "Agent"; }
static bool IsQuestion(const string& t) { return t == "AskUserQuestion" || t == "ExitPlanMode"; }
static bool IsReading(const string& t) {
    return t == "Read" || t == "Grep" || t == "Glob" || t == "WebFetch" || t == "WebSearch";
}

static void SetState(Agent& a, St st, bool live) {
    if (st == a.st) return;
    if (live && st == St::Idle) { a.doneMs = EpochMs(); g_sound = 1; }
    if (live && (st == St::Permission || st == St::Question)) g_sound = 2;
    if (st != St::Idle) a.doneMs = 0;
    a.st = st;
    a.stMs = EpochMs();
    if (st == St::Idle || st == St::Thinking) { a.tool.clear(); a.status.clear(); }
}
static void StartTool(Agent& a, const string& tool, const wstring& status, bool live) {
    SetState(a, IsQuestion(tool) ? St::Question : St::Tool, live);
    a.tool = tool;
    a.status = status;
}
static void EndSub(Agent& a, const string& id) {
    for (size_t i = 0; i < a.subs.size(); i++)
        if (a.subs[i].id == id) {
            a.endedSubs[id] = Stat(a.subs[i].path).size;
            a.subs.erase(a.subs.begin() + (int)i);
            return;
        }
    a.endedSubs.emplace(id, ~0ULL);
}
static void EndSpawn(Agent& a, const string& toolUse) {
    a.endedSpawns.insert(toolUse);
    for (auto& s : a.subs)
        if (s.toolUseId == toolUse) { EndSub(a, string(s.id)); return; }
}
static string ResultText(const J& c) {
    if (c.t == J::Str) return c.s;
    string r;
    for (auto& b : c.a) r += b["text"].s + "\n";
    return r;
}
static vector<string> TagValues(const string& s, const string& tag) {
    vector<string> r;
    string o = "<" + tag + ">", c = "</" + tag + ">";
    for (size_t i = 0; (i = s.find(o, i)) != string::npos;) {
        i += o.size();
        size_t j = s.find(c, i);
        if (j == string::npos) break;
        r.push_back(s.substr(i, j - i));
        i = j;
    }
    return r;
}
static long long ContextWindow(const string& m) {
    auto has = [&](const char* x) { return m.find(x) != string::npos; };
    bool small = has("haiku") || has("claude-1") || has("claude-2") || has("claude-3") || has("-4-0-") || has("-4-1-") ||
                 Ends(W(m), L"-4-0") || Ends(W(m), L"-4-1");
    return small ? 200000 : 1000000;
}

// Eine Transcript-Zeile. Treffen Hooks ein, bestimmen sie den Zustand, das
// Transcript liefert dann nur noch Titel, Kontext, Subagenten und Abbrüche.
static void ProcessLine(Agent& a, const J& r, bool live) {
    const string& type = r["type"].s;
    auto title = [&](const J& v, int rank) {
        if (v.t == J::Str && !v.s.empty() && rank >= a.titleRank) { a.title = Clip(W(v.s), 80); a.titleRank = rank; }
    };
    if (type == "custom-title") return title(r["customTitle"], 3);
    if (type == "ai-title") return title(r["aiTitle"], 2);
    if (type == "last-prompt") return title(r["lastPrompt"], 1);
    if (type == "queue-operation") {
        if (!r["operation"].is("enqueue")) return;
        const string& c = r["content"].s;
        for (size_t i = c.find("<task-notification>"); i != string::npos;) {
            size_t j = c.find("<task-notification>", i + 5);
            string n = c.substr(i, j == string::npos ? string::npos : j - i);
            i = j;
            if (n.find("is waiting on its own background work") != string::npos || n.find("may be interim") != string::npos) continue;
            for (auto& id : TagValues(n, "tool-use-id")) EndSpawn(a, id);
            for (auto& id : TagValues(n, "task-id")) EndSub(a, id);
        }
        return;
    }
    if (r["isSidechain"].truthy()) return;
    const J& msg = r["message"];
    const J& content = msg["content"];
    bool drive = !a.hook;
    if (type == "assistant") {
        const J& u = msg["usage"];
        long long c = (long long)(u["input_tokens"].n + u["cache_creation_input_tokens"].n + u["cache_read_input_tokens"].n);
        if (c > 0) {
            a.ctx = c;
            if (!msg["model"].is("<synthetic>")) a.win = max(ContextWindow(msg["model"].s), c);
        }
        bool tool = false;
        for (auto& b : content.a) {
            if (!b["type"].is("tool_use")) continue;
            tool = true;
            const string& name = b["name"].s;
            wstring st = FormatTool(name, b["input"]);
            a.open[b["id"].s] = {name, st};
            if (IsSpawn(name)) a.spawns.insert(b["id"].s);
            if (drive) StartTool(a, name, st, live);
        }
        if (!tool && drive && a.open.empty())
            SetState(a, msg["stop_reason"].is("end_turn") ? St::Idle : St::Thinking, live);
    } else if (type == "user") {
        bool prompt = content.t == J::Str && !content.s.empty();
        string text = content.s;
        for (auto& b : content.a) {
            if (b["type"].is("tool_result")) {
                const string& id = b["tool_use_id"].s;
                a.open.erase(id);
                if (a.spawns.count(id)) {
                    string t = ResultText(b["content"]);
                    if (t.rfind("Async agent launched", 0) && t.find("agent_id: ") == string::npos) EndSpawn(a, id);
                }
                if (drive) {
                    if (a.open.empty()) SetState(a, St::Thinking, live);
                    else { auto o = a.open.begin()->second; StartTool(a, o.first, o.second, live); }
                }
            } else if (b["type"].is("text")) {
                prompt = true;
                text = b["text"].s;
            }
        }
        if (prompt && !r["isMeta"].truthy()) {
            a.open.clear();
            if (text.rfind("[Request interrupted", 0) == 0) SetState(a, St::Idle, live);
            else if (text.rfind("<local-command", 0) && text.rfind("<command-name", 0) && (drive || a.st == St::Idle))
                SetState(a, St::Thinking, live);
        }
    } else if (type == "system" && r["subtype"].is("turn_duration")) {
        a.open.clear();
        if (drive) SetState(a, St::Idle, live);
    }
}

// Liest neue Zeilen einer Transcript-Datei und ruft fn je Datensatz auf.
template <class F>
static void Tail(const wstring& path, ull& off, string& carry, ull& lastMs, size_t seedBytes, F fn) {
    FileInfo f = Stat(path);
    if (!f.ok) return;
    lastMs = max(lastMs, f.mtime);
    bool cut = false;
    if (off == 0 && f.size > seedBytes) { off = f.size - seedBytes; cut = true; }
    if (f.size < off) { off = 0; carry.clear(); }
    for (int guard = 0; off < f.size && guard < 64; guard++) {
        string chunk = ReadRange(path, off, (size_t)min<ull>(f.size - off, 1 << 20));
        if (chunk.empty()) break;
        off += chunk.size();
        carry += chunk;
        size_t i = 0;
        if (cut) {
            size_t nl = carry.find('\n');
            if (nl == string::npos) { carry.clear(); continue; }
            i = nl + 1;
            cut = false;
        }
        for (size_t nl; (nl = carry.find('\n', i)) != string::npos; i = nl + 1) {
            if (nl - i < 2 || nl - i > (8 << 20)) continue;
            J r;
            if (ParseJson(carry.substr(i, nl - i), r)) fn(r);
        }
        carry.erase(0, i);
        if (carry.size() > (16 << 20)) carry.clear();
    }
}

static wstring ProjectsRoot() { return ClaudeDir() + L"\\projects"; }
static wstring FindTranscript(const string& sid, const wstring& cwd) {
    wstring n = cwd, f = W(sid) + L".jsonl";
    for (auto& c : n)
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'))) c = L'-';
    wstring p = ProjectsRoot() + L"\\" + n + L"\\" + f;
    if (Stat(p).ok) return p;
    for (auto& d : ListDir(ProjectsRoot()))
        if (d.second && Stat(ProjectsRoot() + L"\\" + d.first + L"\\" + f).ok) return ProjectsRoot() + L"\\" + d.first + L"\\" + f;
    return L"";
}
static bool ValidId(const string& s) {
    if (s.empty() || s.size() > 80) return false;
    for (char c : s) if (!isalnum((unsigned char)c) && c != '-' && c != '_') return false;
    return true;
}
static bool Excluded(const wstring& cwd) {
    wstring x = Lower(S(L"exclude")), c = Lower(cwd);
    for (size_t i = 0; i < x.size();) {
        size_t j = x.find(L',', i);
        if (j == wstring::npos) j = x.size();
        wstring t = x.substr(i, j - i);
        while (!t.empty() && t[0] == L' ') t.erase(0, 1);
        while (!t.empty() && t.back() == L' ') t.pop_back();
        if (!t.empty() && c.find(t) != wstring::npos) return true;
        i = j + 1;
    }
    return false;
}
static Agent* FindAgent(const string& sid) {
    for (auto& a : g_agents) if (a.sid == sid) return &a;
    return nullptr;
}
static Agent* AddAgent(const string& sid, const wstring& cwd) {
    Agent a;
    a.uid = g_nextUid++;
    a.sid = sid;
    a.cwd = cwd;
    a.project = BaseName(cwd);
    a.lastMs = a.stMs = EpochMs();
    g_agents.push_back(a);
    return &g_agents.back();
}

// Ein Hook-Ereignis von Claude Code, gemeldet über die eigenen Hooks.
static void ProcessHook(const J& e) {
    const string &sid = e["session_id"].s, &ev = e["hook_event_name"].s;
    if (!ValidId(sid) || !I(L"hooks")) return;
    std::lock_guard<std::mutex> l(g_mx);
    Agent* a = FindAgent(sid);
    if (!a) {
        // Eine Sitzung zählt erst ab dem ersten Ereignis nach SessionStart.
        if (ev == "SessionStart" || ev == "SessionEnd" || e["cwd"].s.empty()) return;
        a = AddAgent(sid, W(e["cwd"].s));
    }
    a->hook = true;
    a->lastMs = EpochMs();
    const string& aid = e["agent_id"].s;
    Sub* sub = nullptr;
    if (!aid.empty() && ev != "SubagentStop") {
        if (!ValidId(aid)) return;
        for (auto& s : a->subs) if (s.id == aid) sub = &s;
        if (!sub) {
            if (a->endedSubs.count(aid)) return;
            a->subs.push_back({});
            sub = &a->subs.back();
            sub->id = aid;
            sub->name = W(e["agent_type"].s);
        }
        sub->lastMs = EpochMs();
    }
    if (ev == "UserPromptSubmit") {
        if (!sub) SetState(*a, St::Thinking, true);
    } else if (ev == "PreToolUse") {
        const string& tool = e["tool_name"].s;
        wstring st = FormatTool(tool, e["tool_input"]);
        if (sub) { sub->tool = tool; sub->status = st; sub->perm = false; }
        else StartTool(*a, tool, st, true);
    } else if (ev == "PostToolUse" || ev == "PostToolUseFailure") {
        if (sub) { sub->tool.clear(); sub->status.clear(); sub->perm = false; }
        else if (a->st != St::Idle) SetState(*a, St::Thinking, true);
    } else if (ev == "PermissionRequest" || (ev == "Notification" && e["notification_type"].is("permission_prompt"))) {
        if (sub) { if (!sub->perm) g_sound = 2; sub->perm = true; }
        else if (a->st != St::Question) {
            string t = a->tool;
            wstring s = a->status;
            SetState(*a, St::Permission, true);
            a->tool = t; a->status = s;
        }
    } else if ((ev == "Stop" && !sub) || (ev == "Notification" && e["notification_type"].is("idle_prompt"))) {
        a->open.clear();
        SetState(*a, St::Idle, true);
    } else if (ev == "SubagentStop") {
        if (!aid.empty()) EndSub(*a, aid);
    } else if (ev == "SessionEnd") {
        a->gone = true;
    }
}

static const WCHAR kUsageDir[] = L"taskbar-neon-office-usage";

static bool ProcAlive(DWORD pid, ull start) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD code = 0;
    FILETIME c, x, k, u;
    bool ok = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
    if (ok && start && GetProcessTimes(h, &c, &x, &k, &u)) ok = ((ull)c.dwHighDateTime << 32 | c.dwLowDateTime) == start;
    CloseHandle(h);
    return ok;
}

// ~/.claude/sessions/<pid>.json: Claudes eigene Liste laufender Sitzungen.
static void ScanRegistry() {
    wstring dir = ClaudeDir() + L"\\sessions";
    std::set<string> live;
    bool exists = GetFileAttributesW(dir.c_str()) != INVALID_FILE_ATTRIBUTES;
    vector<J> entries;
    for (auto& f : ListDir(dir)) {
        if (f.second || !Ends(f.first, L".json")) continue;
        J j;
        string raw = ReadRange(dir + L"\\" + f.first, 0, 1 << 16);
        if (!ParseJson(raw, j)) {
            // Gerade im Schreiben: die Sitzung dieser PID nicht wegen eines halben Lesens entfernen.
            DWORD pid = wcstoul(f.first.c_str(), nullptr, 10);
            std::lock_guard<std::mutex> l(g_mx);
            for (auto& a : g_agents) if (a.pid == pid) live.insert(a.sid);
            continue;
        }
        if (!ValidId(j["sessionId"].s) || j["pid"].n <= 0) continue;
        if (Ends(Lower(W(j["cwd"].s)), kUsageDir)) continue;  // eigene Limit-Abfrage, kein Agent
        if (!ProcAlive((DWORD)j["pid"].n, strtoull(j["procStart"].s.c_str(), nullptr, 10))) continue;
        entries.push_back(std::move(j));
    }
    std::lock_guard<std::mutex> l(g_mx);
    for (auto& j : entries) {
        const string& sid = j["sessionId"].s;
        DWORD pid = (DWORD)j["pid"].n;
        live.insert(sid);
        Agent* a = FindAgent(sid);
        if (!a)
            for (auto& x : g_agents)
                if (x.pid == pid) {  // /clear oder /resume: gleiche Figur, neue Sitzung
                    Agent n;
                    n.uid = x.uid;
                    n.sid = sid;
                    n.stMs = n.lastMs = EpochMs();
                    x = n;
                    a = &x;
                    break;
                }
        if (!a) a = AddAgent(sid, W(j["cwd"].s));
        a->pid = pid;
        a->registry = true;
        a->gone = false;
        if (!j["cwd"].s.empty()) { a->cwd = W(j["cwd"].s); a->project = BaseName(a->cwd); }
        if (!j["name"].s.empty()) { a->title = Clip(W(j["name"].s), 80); a->titleRank = 4; }
        const string& s = j["status"].s;
        ull ms = (ull)j["statusUpdatedAt"].n;
        if (!s.empty() && ms > a->regMs && a->seeded) {
            bool first = !a->regMs;
            a->regMs = ms;
            if (first || ms + 500 >= a->stMs) {
                if (s == "idle") SetState(*a, St::Idle, !first);
                else if (s == "busy" && (a->st == St::Idle || a->st == St::Permission || a->st == St::Question)) SetState(*a, St::Thinking, !first);
                else if (s == "waiting" && a->st != St::Question && a->st != St::Permission)
                    SetState(*a, IsQuestion(a->tool) ? St::Question : St::Permission, true);
            }
        }
    }
    ull now = EpochMs(), stale = (ull)max(1, I(L"staleMinutes")) * 60000;
    for (auto& a : g_agents) {
        if (a.registry && !live.count(a.sid)) a.gone = true;
        // Hooks kommen auch aus Sitzungen, die (noch) nicht in der Liste stehen.
        if (!a.registry && now > a.lastMs + (exists ? min<ull>(stale, 60000) : stale)) a.gone = true;
    }
    std::erase_if(g_agents, [](const Agent& a) { return a.gone; });
}

static void ScanOldStyle() {  // Claude-Versionen ohne Sitzungsliste: frische Transcripts
    if (GetFileAttributesW((ClaudeDir() + L"\\sessions").c_str()) != INVALID_FILE_ATTRIBUTES) return;
    for (auto& d : ListDir(ProjectsRoot())) {
        if (!d.second) continue;
        wstring dir = ProjectsRoot() + L"\\" + d.first;
        for (auto& f : ListDir(dir)) {
            if (f.second || !Ends(f.first, L".jsonl")) continue;
            if (Stat(dir + L"\\" + f.first).mtime + 120000 < EpochMs()) continue;
            string sid = U(f.first.substr(0, f.first.size() - 6));
            std::lock_guard<std::mutex> l(g_mx);
            if (ValidId(sid) && !FindAgent(sid)) AddAgent(sid, d.first)->path = dir + L"\\" + f.first;
        }
    }
}

static void UpdateSubs(Agent& a) {
    ull now = EpochMs();
    if (a.path.size() < 6) return;
    wstring dir = a.path.substr(0, a.path.size() - 6) + L"\\subagents";
    for (auto& f : ListDir(dir)) {
        if (f.second || f.first.rfind(L"agent-", 0) || !Ends(f.first, L".jsonl")) continue;
        string id = U(f.first.substr(6, f.first.size() - 12));
        if (a.endedSubs.count(id)) continue;
        wstring path = dir + L"\\" + f.first;
        Sub* s = nullptr;
        for (auto& x : a.subs) if (x.id == id) s = &x;
        if (!s) {
            ull m = Stat(path).mtime;
            if (m + 60000 < now) continue;
            a.subs.push_back({});
            s = &a.subs.back();
            s->id = id;
            s->lastMs = m;
        }
        if (s->path.empty()) {
            s->path = path;
            J m;
            if (ParseJson(ReadRange(path.substr(0, path.size() - 6) + L".meta.json", 0, 1 << 16), m)) {
                s->toolUseId = m["toolUseId"].s;
                wstring n = W(m["name"].s.empty() ? m["description"].s : m["name"].s);
                if (n.empty()) n = W(m["agentType"].s);
                if (!n.empty()) s->name = Clip(n, 60);
            }
        }
    }
    vector<string> over;
    for (auto& s : a.subs) {
        if (!s.path.empty())
            Tail(s.path, s.off, s.carry, s.lastMs, 1 << 18, [&](const J& r) {
                const J& m = r["message"];
                s.endTurnMs = 0;
                if (!r["type"].is("assistant")) return;
                if (!a.hook) s.tool.clear(), s.status.clear();
                for (auto& b : m["content"].a)
                    if (b["type"].is("tool_use") && !a.hook) { s.tool = b["name"].s; s.status = FormatTool(s.tool, b["input"]); }
                if (m["stop_reason"].is("end_turn")) s.endTurnMs = EpochMs();
            });
        if ((!s.toolUseId.empty() && a.endedSpawns.count(s.toolUseId)) || (s.endTurnMs && now > s.endTurnMs + 5000) || now > s.lastMs + 600000)
            over.push_back(s.id);
    }
    for (auto& id : over) EndSub(a, id);
}

static void ScanRecentDirs() {
    vector<std::pair<ull, wstring>> v;
    for (auto& d : ListDir(ProjectsRoot())) {
        if (!d.second) continue;
        ull best = 0;
        wstring bf, dir = ProjectsRoot() + L"\\" + d.first;
        for (auto& f : ListDir(dir))
            if (Ends(f.first, L".jsonl")) {
                ull m = Stat(dir + L"\\" + f.first).mtime;
                if (m > best) best = m, bf = dir + L"\\" + f.first;
            }
        if (best) v.push_back({best, bf});
    }
    std::sort(v.rbegin(), v.rend());
    vector<wstring> out;
    for (auto& x : v) {
        if (out.size() >= 8) break;
        string h = ReadRange(x.second, 0, 1 << 17);
        for (size_t i = 0, nl; (nl = h.find('\n', i)) != string::npos; i = nl + 1) {
            J r;
            if (!ParseJson(h.substr(i, nl - i), r) || r["cwd"].s.empty()) continue;
            wstring c = W(r["cwd"].s);
            if (GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES && std::find(out.begin(), out.end(), c) == out.end()) out.push_back(c);
            break;
        }
    }
    std::lock_guard<std::mutex> l(g_mx);
    g_recentDirs = out;
}

static void WorkerThread() {
    for (int tick = 0; !g_stop; tick++) {
        if (tick % 2 == 0) { ScanRegistry(); ScanOldStyle(); }
        {
            std::lock_guard<std::mutex> l(g_mx);
            ull now = EpochMs();
            for (auto& a : g_agents) {
                if (a.path.empty() && now > a.pathTryMs + 3000) { a.pathTryMs = now; a.path = FindTranscript(a.sid, a.cwd); }
                if (!a.path.empty())
                    Tail(a.path, a.off, a.carry, a.lastMs, 1 << 20, [&](const J& r) { ProcessLine(a, r, a.seeded); });
                a.seeded = true;
                // Ohne Hooks und ohne Sitzungsstatus bleibt nur Raten: ein Werkzeug, das
                // sieben Sekunden still ist, wartet vermutlich auf eine Freigabe.
                if (!a.hook && !a.regMs && a.st == St::Tool && !IsSpawn(a.tool) && now > max(a.stMs, a.lastMs) + 7000)
                    SetState(a, St::Permission, true);
                if (tick % 2 == 0) UpdateSubs(a);
            }
        }
        if (tick % 240 == 0) ScanRecentDirs();
        for (int i = 0; i < 5 && !g_stop; i++) Sleep(100);
    }
}
