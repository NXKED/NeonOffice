
// ───────────────────────────── Eigene Hooks ─────────────────────────────
//
// Claude Code ruft "NeonOffice.exe --hook taskbar-neon-office" auf und gibt das
// Ereignis über stdin. Der Aufruf reicht nur die nötigen Felder über eine Named Pipe an
// das laufende Büro weiter. Er schreibt nie etwas nach stdout und endet immer mit 0,
// damit er Claude weder beeinflussen noch aufhalten kann.

static wstring HookPipeName() {
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return L"\\\\.\\pipe\\taskbar-neon-office-" + std::to_wstring(session);
}

static HANDLE g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

// Wartet auf einen überlappenden Vorgang, bis er fertig ist, g_stopEvent kommt oder die Zeit abläuft.
static bool WaitIo(HANDLE h, OVERLAPPED& ov, DWORD timeout, DWORD& n) {
    HANDLE hs[] = {ov.hEvent, g_stopEvent};
    if (WaitForMultipleObjects(2, hs, FALSE, timeout) != WAIT_OBJECT_0) CancelIoEx(h, &ov);
    return GetOverlappedResult(h, &ov, &n, TRUE) != 0;
}
static void PipeThread() {
    wstring name = HookPipeName();
    OVERLAPPED ov{};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE p = INVALID_HANDLE_VALUE;
    while (!g_stop) {
        if (p == INVALID_HANDLE_VALUE) {
            p = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                 PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0, 1 << 16, 0, nullptr);
            if (p == INVALID_HANDLE_VALUE) {  // z. B. läuft schon ein zweites Büro
                WaitForSingleObject(g_stopEvent, 2000);
                continue;
            }
        }
        DWORD n = 0;
        ResetEvent(ov.hEvent);
        bool ok = ConnectNamedPipe(p, &ov) != 0;
        if (!ok) {
            DWORD e = GetLastError();
            ok = e == ERROR_PIPE_CONNECTED || e == ERROR_NO_DATA || (e == ERROR_IO_PENDING && WaitIo(p, ov, INFINITE, n));
        }
        string d;
        char b[16384];
        while (ok && d.size() < (1u << 20)) {
            ResetEvent(ov.hEvent);
            if (!ReadFile(p, b, sizeof b, nullptr, &ov) && GetLastError() != ERROR_IO_PENDING) break;
            if (!WaitIo(p, ov, 1000, n) || !n) break;
            d.append(b, n);
        }
        DisconnectNamedPipe(p);
        J j;
        if (!d.empty() && ParseJson(d, j)) ProcessHook(j);
    }
    if (p != INVALID_HANDLE_VALUE) CloseHandle(p);
    CloseHandle(ov.hEvent);
}

#ifdef NEON_STANDALONE

// ── JSON schreiben ──

static void WriteStr(string& o, const string& s) {
    o += '"';
    for (char c : s) {
        unsigned char u = (unsigned char)c;
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            case '\b': o += "\\b"; break;
            case '\f': o += "\\f"; break;
            default:
                if (u < 32) { char t[8]; snprintf(t, 8, "\\u%04x", u); o += t; } else o += c;
        }
    }
    o += '"';
}
static void WriteJson(string& o, const J& v, int depth, const string& indent, const string& nl) {
    auto line = [&](int d) { o += nl; for (int i = 0; i < d; i++) o += indent; };
    switch (v.t) {
        case J::Null: o += "null"; break;
        case J::Bool: o += v.n != 0 ? "true" : "false"; break;
        case J::Num: o += v.s; break;  // Originalschreibweise
        case J::Str: WriteStr(o, v.s); break;
        case J::Arr:
            if (v.a.empty()) { o += "[]"; break; }
            o += '[';
            for (size_t i = 0; i < v.a.size(); i++) { if (i) o += ','; line(depth + 1); WriteJson(o, v.a[i], depth + 1, indent, nl); }
            line(depth);
            o += ']';
            break;
        case J::Obj:
            if (v.o.empty()) { o += "{}"; break; }
            o += '{';
            for (size_t i = 0; i < v.o.size(); i++) {
                if (i) o += ',';
                line(depth + 1);
                WriteStr(o, v.o[i].first);
                o += nl.empty() ? ":" : ": ";
                WriteJson(o, v.o[i].second, depth + 1, indent, nl);
            }
            line(depth);
            o += '}';
            break;
    }
}
static J JStr(const string& s) { J j; j.t = J::Str; j.s = s; return j; }
static J* Find(J& o, const char* k) {
    for (auto& kv : o.o) if (kv.first == k) return &kv.second;
    return nullptr;
}

// ── Aufruf durch Claude Code ──

static int HookMain() {
    // Notbremse: Was auch hängt, nach zwei Sekunden ist Schluss.
    std::thread([] { Sleep(2000); TerminateProcess(GetCurrentProcess(), 0); }).detach();
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    if (!in || in == INVALID_HANDLE_VALUE) return 0;
    string d;
    vector<char> b(1 << 16);
    for (DWORD n = 0; ReadFile(in, b.data(), (DWORD)b.size(), &n, nullptr) && n;)
        if (d.size() < (64u << 20)) d.append(b.data(), n);
    J e;
    if (!ParseJson(d, e) || e.t != J::Obj) return 0;
    // Nur weitergeben, was das Büro braucht: keine Prompts, Dateiinhalte oder Ausgaben.
    J out, ti;
    out.t = ti.t = J::Obj;
    auto copy = [](const J& from, J& to, std::initializer_list<const char*> keys) {
        for (const char* k : keys) {
            const J& v = from[k];
            if (v.t != J::Str) continue;
            string s = v.s;
            if (s.size() > 4000) {
                s.resize(4000);
                while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
                if (!s.empty() && (unsigned char)s.back() >= 0xC0) s.pop_back();
            }
            to.o.emplace_back(k, JStr(s));
        }
    };
    copy(e, out, {"hook_event_name", "session_id", "cwd", "agent_id", "agent_type", "tool_name", "notification_type"});
    copy(e["tool_input"], ti, {"file_path", "command", "description"});
    if (!ti.o.empty()) out.o.emplace_back("tool_input", ti);
    string msg;
    WriteJson(msg, out, 0, "", "");
    wstring name = HookPipeName();
    for (int i = 0; i < 20; i++) {
        HANDLE p = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
        if (p != INVALID_HANDLE_VALUE) {
            DWORD n;
            WriteFile(p, msg.data(), (DWORD)msg.size(), &n, nullptr);
            CloseHandle(p);
            break;
        }
        if (GetLastError() != ERROR_PIPE_BUSY) break;  // kein Büro aktiv
        WaitNamedPipeW(name.c_str(), 200);
    }
    return 0;
}

// ── Einrichten und Entfernen in settings.json ──

static const char kHookMark[] = " --hook taskbar-neon-office";
static const char* const kHookEvents[] = {"SessionStart", "SessionEnd", "UserPromptSubmit", "PreToolUse", "PostToolUse", "PostToolUseFailure",
                                          "PermissionRequest", "Notification", "Stop", "SubagentStart", "SubagentStop"};

static wstring SettingsPath() {
    wstring p = ClaudeDir() + L"\\settings.json";
    // Ein Symlink (z. B. auf ein Dotfiles-Repo) soll einer bleiben: das Ziel ändern.
    HANDLE h = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        WCHAR b[2048];
        DWORD n = GetFinalPathNameByHandleW(h, b, 2048, 0);
        CloseHandle(h);
        if (n && n < 2048) p = b;
    }
    return p;
}
static wstring SelfPath() {
    WCHAR b[2048];
    DWORD n = GetModuleFileNameW(nullptr, b, 2048);
    return wstring(b, n < 2048 ? n : 0);
}
static string HookCommand() {
    string p = U(SelfPath());
    for (auto& c : p) if (c == '\\') c = '/';  // Claude Code startet Hooks über eine Shell
    return "\"" + p + "\"" + kHookMark;
}
static bool IsOurs(const J& hook) { return hook["command"].t == J::Str && hook["command"].s.find(kHookMark) != string::npos; }

enum class HookState { None, Ok, Broken };  // Broken: unvollständig oder anderer Pfad
static HookState OwnHookState() {
    J s;
    if (!ParseJson(ReadRange(SettingsPath(), 0, 4 << 20), s)) return HookState::None;
    int good = 0, any = 0;
    string want = HookCommand();
    for (auto& ev : s["hooks"].o)
        for (auto& g : ev.second.a)
            for (auto& h : g["hooks"].a)
                if (IsOurs(h)) { any++; good += h["command"].s == want; }
    return !any ? HookState::None : good == (int)std::size(kHookEvents) && any == good ? HookState::Ok : HookState::Broken;
}

// Entfernt unsere Einträge; Gruppen und Ereignisse, die dadurch leer werden, gleich mit.
static bool StripOurs(J& root) {
    J* hooks = Find(root, "hooks");
    if (!hooks) return false;
    bool changed = false;
    std::erase_if(hooks->o, [&](auto& ev) {
        bool hit = false;
        if (ev.second.t != J::Arr) return false;
        std::erase_if(ev.second.a, [&](J& g) {
            J* l = Find(g, "hooks");
            if (!l || !std::erase_if(l->a, IsOurs)) return false;
            hit = true;
            return l->a.empty();
        });
        changed |= hit;
        return hit && ev.second.a.empty();
    });
    if (changed && hooks->o.empty()) std::erase_if(root.o, [](auto& kv) { return kv.first == "hooks"; });
    return changed;
}

// Liefert eine Fehlermeldung oder "" bei Erfolg.
static wstring ChangeHooks(bool install, wstring& backup) {
    wstring path = SettingsPath(), self = SelfPath();
    if (GetFileAttributesW(ClaudeDir().c_str()) == INVALID_FILE_ATTRIBUTES) return T(L"Den Claude-Ordner gibt es nicht: ", L"The Claude folder does not exist: ") + ClaudeDir();
    if (install && (self.empty() || self.find_first_of(L"$`\"%!") != wstring::npos)) return T(L"Der Pfad der EXE enthält Sonderzeichen, mit denen Hooks nicht funktionieren.", L"The path of the EXE contains special characters that hooks cannot handle.");
    bool exists = Stat(path).ok;
    if (exists && Stat(path).size > (4 << 20)) return T(L"settings.json ist ungewöhnlich groß.", L"settings.json is unusually large.");
    string old = exists ? ReadRange(path, 0, 4 << 20) : "";
    if (exists && old.size() != Stat(path).size) return T(L"settings.json lässt sich nicht vollständig lesen.", L"settings.json could not be read completely.");
    bool bom = old.rfind("\xEF\xBB\xBF", 0) == 0;
    string body = bom ? old.substr(3) : old;
    J root;
    if (body.find_first_not_of(" \t\r\n") == string::npos) root.t = J::Obj;
    else {
        JsonParser p{body.data(), body.data() + body.size()};
        p.strict = true;
        root = p.val(0);
        p.ws();
        if (p.bad || p.p != p.e || root.t != J::Obj) return T(L"settings.json ist kein gültiges JSON. Ich ändere nichts daran.", L"settings.json is not valid JSON. Nothing was changed.");
    }
    if (J* h = Find(root, "hooks")) {
        if (h->t != J::Obj) return T(L"Der Eintrag „hooks“ in settings.json hat ein unbekanntes Format.", L"The hooks entry in settings.json has an unknown format.");
        for (auto& ev : h->o) if (ev.second.t != J::Arr) return T(L"Ein Hook-Eintrag in settings.json hat ein unbekanntes Format.", L"A hook entry in settings.json has an unknown format.");
    }
    bool changed = StripOurs(root);
    if (install) {
        if (!Find(root, "hooks")) { J h; h.t = J::Obj; root.o.emplace_back("hooks", h); }
        J* hooks = Find(root, "hooks");
        for (const char* ev : kHookEvents) {
            J cmd, list, group, to;
            cmd.t = group.t = J::Obj;
            list.t = J::Arr;
            to.t = J::Num;
            to.s = "5";
            cmd.o = {{"type", JStr("command")}, {"command", JStr(HookCommand())}, {"timeout", to}};
            list.a.push_back(cmd);
            group.o = {{"matcher", JStr("")}, {"hooks", list}};
            J* l = Find(*hooks, ev);
            if (!l) { J a; a.t = J::Arr; hooks->o.emplace_back(ev, a); l = &hooks->o.back().second; }
            l->a.push_back(group);
        }
    } else if (!changed) return L"";
    string nl = body.find("\r\n") != string::npos ? "\r\n" : "\n", indent = "  ";
    size_t q = body.find('"');
    size_t ls = q == string::npos ? string::npos : body.rfind('\n', q);
    if (ls != string::npos && q > ls + 1 && q - ls < 10) indent = body.substr(ls + 1, q - ls - 1);
    if (indent.find_first_not_of(" \t") != string::npos) indent = "  ";
    string out = bom ? "\xEF\xBB\xBF" : "";
    WriteJson(out, root, 0, indent, nl);
    if (body.empty() || body.back() == '\n') out += nl;
    if (out == old) return L"";

    SYSTEMTIME t;
    GetLocalTime(&t);
    WCHAR stamp[40];
    swprintf_s(stamp, 40, L"%04d%02d%02d-%02d%02d%02d-%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    if (exists) {
        backup = path + L".neon-office-backup-" + stamp;
        if (!CopyFileW(path.c_str(), backup.c_str(), TRUE)) { backup.clear(); return T(L"Die Sicherung ließ sich nicht anlegen. Ich habe nichts geändert.", L"The backup could not be created. Nothing was changed."); }
    }
    wstring tmp = path + L".neon-office-tmp-" + stamp;
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return T(L"Im Claude-Ordner lässt sich nicht schreiben. Ich habe nichts geändert.", L"The Claude folder is not writable. Nothing was changed.");
    DWORD n = 0;
    bool ok = WriteFile(h, out.data(), (DWORD)out.size(), &n, nullptr) && n == out.size() && FlushFileBuffers(h);
    CloseHandle(h);
    // Hat Claude die Datei inzwischen geändert, lieber abbrechen als überschreiben.
    if (ok && exists && ReadRange(path, 0, 4 << 20) != old) {
        DeleteFileW(tmp.c_str());
        return T(L"settings.json wurde gerade von einem anderen Programm geändert. Bitte noch einmal versuchen.", L"Another program just changed settings.json. Please try again.");
    }
    ok = ok && (exists ? ReplaceFileW(path.c_str(), tmp.c_str(), nullptr, 0, nullptr, nullptr) : MoveFileExW(tmp.c_str(), path.c_str(), 0));
    if (!ok) { DeleteFileW(tmp.c_str()); return T(L"settings.json ließ sich nicht ersetzen. Ich habe nichts geändert.", L"settings.json could not be replaced. Nothing was changed."); }
    return L"";
}

static void AfterHookRemoval() {  // ohne Hooks wieder den Transcripts glauben
    std::lock_guard<std::mutex> l(g_mx);
    for (auto& a : g_agents) a.hook = false;
}
static void HooksDialog(HWND wnd, bool install) {
    static const WCHAR title[] = L"Taskbar Neon Office";
    wstring q, files = T(L"\n\nDatei: ", L"\n\nFile: ") + SettingsPath();
    if (install) {
        q = T(L"Soll das Büro eigene Hooks in Claude Code eintragen?", L"Add the office's own hooks to Claude Code?") + files + T(L"\nProgramm: ", L"\nProgram: ") + SelfPath() +
            T(L"\n\nClaude Code meldet dann jedes Werkzeug, jede Freigabe und jedes Ende sofort an das Büro. Deine Prompts und Dateiinhalte werden nicht weitergegeben, und nichts verlässt deinen PC. Andere Hooks bleiben unverändert, vorher entsteht eine Sicherung.\n\nVerschiebe oder lösche die EXE danach nicht, ohne die Hooks vorher zu entfernen.",
              L"\n\nClaude Code will then report every tool, permission request and finished turn to the office right away. Your prompts and file contents are not passed on, and nothing leaves your PC. Other hooks stay as they are, and a backup is made first.\n\nDo not move or delete the EXE afterwards without removing the hooks first.");
        if (Lower(SelfPath()).find(L"\\appdata\\") != wstring::npos)
            q += T(L"\n\nAchtung: Die EXE liegt in einem Ordner unter AppData, der gelöscht werden könnte. Besser zuerst an einen festen Platz kopieren und von dort einrichten.",
                   L"\n\nWarning: The EXE is in a folder under AppData that might get deleted. Better copy it to a permanent place first and set up the hooks from there.");
    } else q = T(L"Soll das Büro seine Hooks wieder aus Claude Code entfernen?", L"Remove the office's hooks from Claude Code?") + files +
               T(L"\n\nAndere Hooks bleiben unverändert, vorher entsteht eine Sicherung.", L"\n\nOther hooks stay as they are, and a backup is made first.");
    if (MessageBoxW(wnd, q.c_str(), title, MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | (install ? 0 : MB_DEFBUTTON2)) != IDYES) return;
    wstring backup, err = ChangeHooks(install, backup);
    if (!err.empty()) { MessageBoxW(wnd, err.c_str(), title, MB_OK | MB_ICONWARNING | MB_TOPMOST); return; }
    if (!install) AfterHookRemoval();
    wstring m = install ? T(L"Die Hooks sind eingerichtet. Laufende Claude-Sitzungen übernehmen sie eventuell erst nach einem Neustart.", L"The hooks are set up. Running Claude sessions may only pick them up after a restart.") : T(L"Die Hooks sind entfernt.", L"The hooks have been removed.");
    if (!backup.empty()) m += T(L"\n\nSicherung: ", L"\n\nBackup: ") + backup;
    MessageBoxW(wnd, m.c_str(), title, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

#endif
