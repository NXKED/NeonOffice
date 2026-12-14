
// ───────────────────────────── Platz in der Taskleiste ─────────────────────────────

struct BarInfo {  // freie Bereiche, relativ zum linken Rand der Taskleiste
    bool ok = false;
    HWND bar = nullptr;
    int leftEnd = 0, appsL = 0, appsR = 0, rightEnd = 0, trayL = 0;
};
static std::mutex g_barMx;
static BarInfo g_bar;

static HWND FindBar(int monitor) {
    HWND main = FindWindowW(L"Shell_TrayWnd", nullptr);
    for (HWND h = nullptr; monitor > 1 && (h = FindWindowExW(nullptr, h, L"Shell_SecondaryTrayWnd", nullptr));)
        if (--monitor == 1) return h;
    return main;
}

// Fragt über UI Automation ab, wo Symbole, Media Player und Infobereich liegen.
static BarInfo Measure(IUIAutomation* ui, HWND bar) {
    BarInfo b;
    b.bar = bar;
    RECT rc;
    if (!bar || !GetWindowRect(bar, &rc)) return b;
    int W0 = rc.right - rc.left;
    b.appsL = b.appsR = b.trayL = W0;
    if (HWND tray = FindWindowExW(bar, nullptr, L"TrayNotifyWnd", nullptr)) {
        RECT t;
        if (GetWindowRect(tray, &t) && t.right > t.left) b.trayL = t.left - rc.left;
    }
    if (!ui) return b;
    IUIAutomationElement* root = nullptr;
    IUIAutomationCondition* cond = nullptr;
    IUIAutomationCacheRequest* cr = nullptr;
    IUIAutomationElementArray* arr = nullptr;
    VARIANT v;
    v.vt = VT_I4;
    v.lVal = UIA_ButtonControlTypeId;
    struct E { int l, r; wstring id, cls; };
    vector<E> es;
    if (SUCCEEDED(ui->ElementFromHandle(bar, &root)) && root && SUCCEEDED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &cond)) &&
        SUCCEEDED(ui->CreateCacheRequest(&cr))) {
        cr->AddProperty(UIA_BoundingRectanglePropertyId);
        cr->AddProperty(UIA_AutomationIdPropertyId);
        cr->AddProperty(UIA_ClassNamePropertyId);
        if (SUCCEEDED(root->FindAllBuildCache(TreeScope_Descendants, cond, cr, &arr)) && arr) {
            int n = 0;
            arr->get_Length(&n);
            for (int i = 0; i < n; i++) {
                IUIAutomationElement* e = nullptr;
                if (FAILED(arr->GetElement(i, &e)) || !e) continue;
                RECT r{};
                BSTR id = nullptr, cls = nullptr;
                e->get_CachedBoundingRectangle(&r);
                e->get_CachedAutomationId(&id);
                e->get_CachedClassName(&cls);
                if (r.right > r.left) es.push_back({(int)(r.left - rc.left), (int)(r.right - rc.left), id ? id : L"", cls ? cls : L""});
                SysFreeString(id);
                SysFreeString(cls);
                e->Release();
            }
        }
    }
    if (arr) arr->Release();
    if (cr) cr->Release();
    if (cond) cond->Release();
    if (root) root->Release();
    if (es.empty()) return b;
    auto isApp = [](const E& e) {
        return e.id == L"StartButton" || e.id == L"SearchButton" || e.id == L"TaskViewButton" || e.cls.rfind(L"Taskbar.TaskListButton", 0) == 0;
    };
    auto isTray = [](const E& e) { return e.cls.rfind(L"SystemTray.", 0) == 0; };
    int l = W0, r = 0;
    for (auto& e : es) {
        if (isApp(e)) l = min(l, e.l), r = max(r, e.r);
        if (isTray(e)) b.trayL = min(b.trayL, e.l);
    }
    if (r == 0) return b;
    b.appsL = l;
    b.appsR = r;
    b.rightEnd = r;
    for (auto& e : es) {
        if (isApp(e) || isTray(e)) continue;
        if (e.l < l) b.leftEnd = max(b.leftEnd, min(e.r, l));
        else if (e.l >= r && e.l < b.trayL) b.rightEnd = max(b.rightEnd, min(e.r, b.trayL));
    }
    b.ok = true;
    return b;
}
static void BarThread() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    static const CLSID clsid = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}};
    static const IID iid = {0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
    IUIAutomation* ui = nullptr;
    CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, (void**)&ui);
    while (!g_stop) {
        HWND bar = FindBar(I(L"monitor"));
        BarInfo b = Measure(ui, bar);
        {
            std::lock_guard<std::mutex> l(g_barMx);
            // Ein einzelner Fehlversuch soll das Büro nicht springen lassen.
            if (b.ok || g_bar.bar != bar) g_bar = b;
        }
        for (int i = 0; i < 10 && !g_stop; i++) Sleep(100);
    }
    if (ui) ui->Release();
    CoUninitialize();
}

// ───────────────────────────── Fenster und Bedienung ─────────────────────────────

static HWND g_wnd, g_card;
static Office g_office;
static vector<Agent> g_view;  // Kopie für die Oberfläche
static int g_scale = 1, g_srcX = 0, g_winW = 0, g_winH = 0, g_scroll = 0, g_total = 0;
static double g_curX = -1;
static int g_lastTX = INT_MIN;
static bool g_drag = false;
static int g_dragX = 0, g_dragOff = 0;
static string g_hoverRoom;
static ull g_hoverMs = 0;
#ifdef NEON_STANDALONE
static ull g_iniMs = 0;
#endif
static DWORD g_uiThread = 0;

static void Present(HWND h, int x, int y, int w, int ht, const u32* px) {
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -ht, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bm) {
        memcpy(bits, px, (size_t)(w * ht) * 4);
        HGDIOBJ old = SelectObject(dc, bm);
        POINT d{x, y}, s{0, 0};
        SIZE z{w, ht};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(h, nullptr, &d, &z, dc, &s, 0, &bf, ULW_ALPHA);
        SelectObject(dc, old);
        DeleteObject(bm);
    }
    DeleteDC(dc);
}

static bool FullscreenOn(HMONITOR mon) {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == g_wnd || fg == g_card || MonitorFromWindow(fg, MONITOR_DEFAULTTONULL) != mon) return false;
    WCHAR c[64] = L"";
    GetClassNameW(fg, c, 64);
    for (PCWSTR n : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"XamlExplorerHostIslandWindow", L"Windows.UI.Core.CoreWindow"})
        if (!wcscmp(c, n)) return false;
    MONITORINFO mi{sizeof mi};
    RECT r;
    if (!GetMonitorInfoW(mon, &mi) || !GetWindowRect(fg, &r)) return false;
    // Maximierte Fenster mit Titelleiste ragen bei automatisch ausgeblendeter Leiste auch über alles.
    if ((GetWindowLongW(fg, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && IsZoomed(fg)) return false;
    return r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
}
static void Raise() {  // über der Taskleiste bleiben, ohne unnötig umzusortieren
    HWND bar = FindBar(I(L"monitor"));
    for (HWND h = GetTopWindow(nullptr); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (h == g_wnd) return;
        if (h == bar) break;
    }
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static vector<Agent> Snapshot() {
    vector<Agent> r;
    std::lock_guard<std::mutex> l(g_mx);
    for (auto& a : g_agents) {
        if (!a.seeded || Excluded(a.cwd)) continue;
        Agent c;
        c.uid = a.uid; c.sid = a.sid; c.pid = a.pid; c.cwd = a.cwd; c.project = a.project; c.title = a.title; c.status = a.status;
        c.tool = a.tool; c.st = a.st; c.stMs = a.stMs; c.doneMs = a.doneMs; c.ctx = a.ctx; c.win = a.win;
        for (auto& s : a.subs) {
            Sub t;
            t.id = s.id; t.name = s.name; t.status = s.status; t.tool = s.tool; t.perm = s.perm;
            c.subs.push_back(t);
        }
        r.push_back(std::move(c));
    }
    return r;
}

static void Chime(bool ask) {  // zwei kurze Töne, aufsteigend = fertig, absteigend = braucht dich
    static vector<BYTE> wav[2];
    vector<BYTE>& w = wav[ask];
    if (w.empty()) {
        const int rate = 22050, n = rate * 45 / 100;
        w.resize(44 + (size_t)n * 2);
        auto u32le = [&](int o, u32 v) { memcpy(&w[(size_t)o], &v, 4); };
        memcpy(&w[0], "RIFF", 4); u32le(4, 36 + n * 2); memcpy(&w[8], "WAVEfmt ", 8); u32le(16, 16); u32le(20, 0x00010001);
        u32le(24, rate); u32le(28, rate * 2); u32le(32, 0x00100002); memcpy(&w[36], "data", 4); u32le(40, n * 2);
        for (int i = 0; i < n; i++) {
            double t = (double)i / rate, f = (t < 0.13) == !ask ? 659.25 : 987.77, lt = t < 0.13 ? t : t - 0.13;
            short v = (short)(5000 * sin(6.28318 * f * t) * exp(-lt * 11));
            memcpy(&w[44 + (size_t)i * 2], &v, 2);
        }
    }
    PlaySoundW((PCWSTR)w.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static void HideCard() {
    if (IsWindowVisible(g_card)) ShowWindow(g_card, SW_HIDE);
}
static void Frame(double dt) {
    HWND bar = FindBar(I(L"monitor"));
    RECT rc;
    BarInfo b;
    { std::lock_guard<std::mutex> l(g_barMx); b = g_bar; }
    HMONITOR mon = bar ? MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST) : nullptr;
    bool hide = !bar || b.bar != bar || !IsWindowVisible(bar) || !GetWindowRect(bar, &rc) || (I(L"hideFullscreen") && FullscreenOn(mon));
    if (!g_demo) g_view = Snapshot();
    int snd = g_sound.exchange(0);
    if ((snd == 1 && I(L"soundDone")) || (snd == 2 && I(L"soundAsk"))) Chime(snd == 2);
    if (hide) {
        if (IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_HIDE);
        HideCard();
        return;
    }
    UINT dpi = GetDpiForWindow(bar);
    auto px = [&](int v) { return MulDiv(v, (int)dpi, 96); };
    int barW = rc.right - rc.left, barH = rc.bottom - rc.top;
    wstring anchor = S(L"anchor");
    int sp = px(I(L"spacing"));
    int L, R;  // freier Bereich
    bool fromRight = false;
    if (anchor == L"after_apps" || anchor == L"before_tray") { L = b.rightEnd + sp; R = b.trayL - sp; fromRight = anchor == L"before_tray"; }
    else {
        L = (anchor == L"left_edge" ? 0 : b.leftEnd) + sp;
        R = b.appsL - sp;
        fromRight = anchor == L"before_start";
        // Linksbündige Symbole: links ist kein Platz, also hinter die Symbole.
        if (b.ok && R - L < px(40)) { L = b.rightEnd + sp; R = b.trayL - sp; fromRight = false; }
    }
    int off = g_drag ? g_dragOff : px(I(L"offsetX"));
    int avail = fromRight ? R - L + min(0, off) : R - L - max(0, off);
    if (int mw = I(L"maxWidth")) avail = min(avail, px(mw));
    avail = max(px(22), avail);

    int h = max(18, barH - 2 * px(I(L"margin")));
    Opts o = ReadOpts();
    ull now = EpochMs();
    Size size = SizeFrom(S(L"size"));
    static Size lastSize = size;
    for (;; size = (Size)(size - 1)) {
        g_scale = ScaleFor(size, h);
        if (size == Small || !I(L"autoShrink")) break;
        vector<View> vs;
        for (auto& a : g_view) {
            vs.push_back({a.sid, &a, nullptr, false, false, false, false, false});
            if (o.subs) for (auto& s : a.subs) vs.push_back({a.sid + "/" + s.id, &a, &s, false, false, false, false, false});
        }
        vector<Room> rs;
        if ((BuildRooms(g_view, vs, size, o, now, rs) + UsageWidth(size, o)) * g_scale <= avail) break;
    }
    if (size != lastSize) { g_office.people.clear(); g_scroll = 0; lastSize = size; }
    int H = h / g_scale;
    g_office.avail = avail / g_scale;
    int total = RenderOffice(g_office, g_view, size, H, o, now, dt) * g_scale;
    if (!total) {
        if (IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_HIDE);
        HideCard();
        return;
    }
    g_total = total;
    int w = min(total, avail);
    w -= w % g_scale;
    g_scroll = max(0, min(g_scroll, total - w));
    g_srcX = g_scroll / g_scale;
    int ph = H * g_scale;
    static vector<u32> buf;
    buf.resize((size_t)(w * ph));
    Upscale(g_office.fb, g_scale, g_srcX, buf.data(), w, ph, px(I(L"corner")));
    int tx = (fromRight ? R - w : L) + off;
    tx = max(0, min(tx, barW - w));
    // Sanft nachrücken, wenn Nachbarn (Media Player, Symbole) ihre Breite ändern.
    static int lastW = w;
    if (fromRight && g_curX >= 0) g_curX += lastW - w;  // rechte Kante bleibt beim Wachsen stehen
    lastW = w;
    if (g_curX < 0 || g_drag || abs(g_curX - tx) < 1) g_curX = tx; else g_curX += (tx - g_curX) * min(1.0, dt * 9);
    if (abs(g_curX - tx) >= 1) g_office.lively = true;
    g_winW = w; g_winH = ph;
    g_lastTX = tx;
    Present(g_wnd, rc.left + (int)lround(g_curX), rc.top + (barH - ph) / 2 + px(I(L"offsetY")), w, ph, buf.data());
    if (!IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    Raise();
}

// ── Infokarte ──

static wstring Ago(ull ms) {
    ull s = (EpochMs() - min(EpochMs(), ms)) / 1000;
    if (s < 60) return std::to_wstring(s) + L" s";
    if (s < 3600) return std::to_wstring(s / 60) + L" min";
    return std::to_wstring(s / 3600) + L" h " + std::to_wstring(s / 60 % 60) + L" min";
}
static string RoomKeyOf(const Agent& a) { return S(L"grouping") == L"agent" ? a.sid : U(Lower(a.cwd)); }

static void (*g_cardSink)(const vector<u32>&, int, int) = nullptr;  // nur für --record
static void ShowCard(const string& room, int anchorX) {
    vector<const Agent*> list;
    for (auto& a : g_view)
        if (room == "lounge" ? g_office.people.count(a.sid) && g_office.people[a.sid].place == "lounge" : RoomKeyOf(a) == room) list.push_back(&a);
    RECT wr;
    GetWindowRect(g_wnd, &wr);
    double k = g_cardSink ? 2 : GetDpiForWindow(g_wnd) / 96.0;
    auto d = [&](double v) { return (int)lround(v * k); };
    int rows = 4;
    for (auto* a : list) rows += 46 + (int)a->subs.size() * 18;
    bool usage = room == "usage";
    if (usage) rows = 4 + 2 * 46 + 18;
    int w = d(310), h = d(34 + max(rows, 22) + 6);
    vector<u32> px((size_t)(w * h));
    {
        using namespace Gdiplus;
        Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px.data());
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        GraphicsPath p;
        REAL r = (REAL)d(16), W1 = (REAL)w - 1, H1 = (REAL)h - 1;
        p.AddArc(0.f, 0.f, r, r, 180, 90); p.AddArc(W1 - r, 0.f, r, r, 270, 90);
        p.AddArc(W1 - r, H1 - r, r, r, 0, 90); p.AddArc(0.f, H1 - r, r, r, 90, 90); p.CloseFigure();
        u32 neon = usage ? 0xFF22E6FF : room == "lounge" ? kThemes[4].neon : kThemes[Hash(W(room)) % std::size(kThemes)].neon;
        for (auto* a : list) if (a->needsYou()) neon = 0xFFFFB020;
        SolidBrush bg(Color(250, 14, 12, 32));
        Pen pen(Color((ARGB)neon), (REAL)(1.5 * k)), soft(Color((ARGB)Alpha(neon, 60)), (REAL)(4 * k));
        g.FillPath(&bg, &p);
        SolidBrush scan(Color(16, 140, 160, 255));
        for (int sy = d(6); sy < h - d(6); sy += max(2, d(3))) g.FillRectangle(&scan, d(3), sy, w - d(6), max(1, d(1)));
        g.DrawPath(&soft, &p);
        g.DrawPath(&pen, &p);
        SolidBrush line(Color((ARGB)Alpha(neon, 110)));
        g.FillRectangle(&line, d(12), d(28), w - d(24), max(1, d(1)));
        Font bold(L"Segoe UI", (REAL)(12.5 * k), FontStyleBold, UnitPixel), norm(L"Segoe UI", (REAL)(12 * k), FontStyleRegular, UnitPixel);
        StringFormat sf(StringFormatFlagsNoWrap);
        sf.SetTrimming(StringTrimmingEllipsisCharacter);
        auto text = [&](const wstring& s, Font& f, u32 c, int x, int y, int tw) {
            SolidBrush b((Color((ARGB)c)));
            g.DrawString(s.c_str(), -1, &f, RectF((REAL)d(x), (REAL)d(y), (REAL)d(tw), (REAL)d(18)), &sf, &b);
        };
        text(usage ? T(L"Claude-Nutzungslimits", L"Claude usage limits") : room == "lounge" ? T(L"Pausenraum", L"Break room") : list.empty() ? g_office.anims.count(room) ? g_office.anims[room].last.label : L"" : list[0]->project, bold, Mix(neon, 0xFFFFFFFF, 0.35), 12, 8, 286);
        int y = 36;
        if (usage) {
            Usage u = GetUsage();
            bool stale = UsageStale(u);
            for (int i = 0; i < 2; i++, y += 46) {
                const Limit& l = i ? u.week : u.five;
                bool known = LimitKnown(l);
                u32 c = LimitColor(l, stale, i ? 0xFFA46BFF : 0xFF22E6FF);
                text(i ? T(L"7 Tage", L"7 days") : T(L"5 Stunden", L"5 hours"), bold, 0xFFF2F4FA, 12, y - 1, 90);
                text(known ? std::to_wstring((int)lround(l.pct)) + T(L" % verbraucht", L"% used") : T(L"noch unbekannt", L"not known yet"), norm, known ? c : 0xFF868C9E, 100, y - 1, 200);
                SolidBrush b1(Color(255, 42, 40, 80)), b2((Color((ARGB)c)));
                int fill = known ? max(l.pct > 0 ? 1 : 0, (int)(35 * l.pct / 100 + 0.5)) : 0;
                for (int q = 0; q < 35; q++) g.FillRectangle(q < fill ? &b2 : &b1, d(13 + q * 8), d(y + 17), d(6), d(6));
                if (known && l.resetMs) {
                    FILETIME ft, lf;
                    ULARGE_INTEGER v;
                    v.QuadPart = l.resetMs * 10000 + 116444736000000000ull + 300000000ull;  // auf die Minute gerundet
                    ft = {v.LowPart, v.HighPart};
                    SYSTEMTIME st;
                    WCHAR tb[40] = L"", db[40] = L"";
                    FileTimeToLocalFileTime(&ft, &lf);
                    FileTimeToSystemTime(&lf, &st);
                    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, nullptr, tb, 40);
                    if (l.resetMs > EpochMs() + 20 * 3600000ull) GetDateFormatEx(g_english ? L"en-US" : L"de-DE", 0, &st, g_english ? L"ddd, MMM d, " : L"ddd, d. MMM, ", db, 40, nullptr);
                    text(T(L"Reset in ", L"Resets in ") + LimitLeft(l, false) + L" (" + db + tb + L")", norm, 0xFFB8BCC8, 12, y + 25, 286);
                }
            }
            text(g_usageBusy ? T(L"Wird aktualisiert…", L"Updating…") : !u.atMs ? T(L"Noch keine Werte. Klick aktualisiert.", L"No values yet. Click to refresh.")
                 : T(L"Stand: vor ", L"Updated ") + Ago(u.atMs) + T(L" · Klick aktualisiert", L" ago · click to refresh"), norm, stale ? 0xFFFFB84D : 0xFF868C9E, 12, y, 286);
        } else if (list.empty()) text(T(L"Gerade ist niemand da.", L"Nobody is here right now."), norm, 0xFFB8BCC8, 12, y, 286);
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        for (auto* a : list) {
            auto pp = g_office.people.find(a->sid);
            const Cell& c = g_cells["CHAR" + std::to_string(pp == g_office.people.end() ? 0 : pp->second.pal)];
            for (int sy = 0; sy < 18; sy++)
                for (int sx = 0; sx < 16; sx++) {
                    u32 q = g_atlas[(size_t)((c.y + 4 + sy) * g_atlasW + c.x + 16 + sx)];
                    if (q >> 24 < 128) continue;
                    u32 vis = a->st == St::Permission || a->st == St::Question ? 0xFFFFB020 : a->st == St::Idle ? 0xFF53FF9A : IsReading(a->tool) ? 0xFFB98CFF : 0xFF22E6FF;
                    if (q == 0xFF01FEFD) q = vis;
                    else if (q == 0xFF03FCFB) q = Mix(vis, 0xFFFFFFFF, 0.65);
                    SolidBrush b((Color((ARGB)q)));
                    g.FillRectangle(&b, (REAL)d(10 + sx * 2), (REAL)d(y + sy * 2), (REAL)(d(12 + sx * 2) - d(10 + sx * 2)), (REAL)(d(y + sy * 2 + 2) - d(y + sy * 2)));
                }
            bool ask = a->st == St::Permission || a->st == St::Question;
            text(AgentName(*a), bold, 0xFFF2F4FA, 48, y - 1, 250);
            text(StatusText(*a), norm, ask ? 0xFFFFB84D : a->st == St::Idle ? 0xFF7FD79A : 0xFFB8BCC8, 48, y + 14, 196);
            text(Ago(a->stMs), norm, 0xFF868C9E, 246, y + 14, 56);
            if (a->ctx > 0) {
                double fr = 1 - min(1.0, (double)a->ctx / (double)a->win);
                SolidBrush b1(Color(255, 58, 62, 76)), b2(fr > 0.5 ? Color(255, 76, 195, 106) : fr > 0.2 ? Color(255, 232, 185, 60) : Color(255, 229, 83, 75));
                for (int q = 0; q < 16; q++)  // Segmente wie ein Akku
                    g.FillRectangle(q < (int)(fr * 16 + 0.5) ? &b2 : &b1, d(50 + q * 8), d(y + 34), d(6), d(5));
                text(std::to_wstring((int)lround(fr * 100)) + T(L" % Kontext frei", L"% context left"), norm, 0xFF868C9E, 186, y + 28, 116);
            }
            y += 46;
            for (auto& s : a->subs) {
                text(L"↳ " + (s.name.empty() ? L"Subagent" : s.name) + (s.perm ? T(L": braucht Freigabe", L": needs permission") : s.status.empty() ? L"" : L": " + s.status), norm,
                     s.perm ? 0xFFFFB84D : 0xFFB9A6E8, 48, y, 252);
                y += 18;
            }
        }
    }
    if (g_cardSink) return g_cardSink(px, w, h);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    int x = max((int)mi.rcMonitor.left + d(8), min(anchorX - w / 2, (int)mi.rcMonitor.right - w - d(8)));
    int y = wr.top - h - d(10);
    if (y < mi.rcMonitor.top) y = wr.bottom + d(10);
    Present(g_card, x, y, w, h, px.data());
    SetWindowPos(g_card, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// ── Aktionen ──

static const Agent* ViewAgent(const string& sid) {
    for (auto& a : g_view) if (a.sid == sid) return &a;
    return nullptr;
}
struct FindWin { DWORD pid; wstring hint; HWND best; int score; };
static BOOL CALLBACK FindWinCb(HWND h, LPARAM lp) {
    FindWin& f = *(FindWin*)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    WCHAR t[256] = L"";
    if ((f.pid && pid != f.pid) || !IsWindowVisible(h) || GetWindow(h, GW_OWNER) || !GetWindowTextW(h, t, 256)) return TRUE;
    if (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    int s = 1 + (!f.hint.empty() && Lower(t).find(Lower(f.hint)) != wstring::npos ? 2 : 0);
    if (s > f.score) { f.score = s; f.best = h; }
    return TRUE;
}
// Vom Claude-Prozess die Elternkette hoch bis zum Programm mit Fenster (Terminal, VS Code, Claude-App).
static HWND AgentWindow(const Agent& a) {
    if (!a.pid) return nullptr;
    std::map<DWORD, std::pair<DWORD, wstring>> ps;
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    if (sn != INVALID_HANDLE_VALUE) {
        for (BOOL ok = Process32FirstW(sn, &pe); ok; ok = Process32NextW(sn, &pe)) ps[pe.th32ProcessID] = {pe.th32ParentProcessID, pe.szExeFile};
        CloseHandle(sn);
    }
    DWORD pid = a.pid;
    for (int i = 0; i < 12 && pid && ps.count(pid); i++) {
        if (!_wcsicmp(ps[pid].second.c_str(), L"explorer.exe")) break;
        FindWin f{pid, a.project, nullptr, 0};
        EnumWindows(FindWinCb, (LPARAM)&f);
        if (f.best) return f.best;
        pid = ps[pid].first;
    }
    // Als Standard-Terminal gestartetes Windows Terminal ist kein Elternprozess.
    return FindWindowW(L"CASCADIA_HOSTING_WINDOW_CLASS", nullptr);
}
static void OpenFolder(const wstring& p) {
    DWORD at = GetFileAttributesW(p.c_str());
    if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) ShellExecuteW(nullptr, L"explore", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void LaunchClaude(const wstring& dir) {
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    WCHAR cmd[] = L"cmd.exe /k claude";
    if (CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}
static void PickAndLaunch() {
    IFileDialog* fd = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileDialog, (void**)&fd))) return;
    fd->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    fd->SetTitle(T(L"Ordner für den neuen Claude-Agenten", L"Folder for the new Claude agent"));
    IShellItem* it = nullptr;
    PWSTR p = nullptr;
    if (SUCCEEDED(fd->Show(nullptr)) && SUCCEEDED(fd->GetResult(&it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
        LaunchClaude(p);
        CoTaskMemFree(p);
    }
    if (it) it->Release();
    fd->Release();
}
static void Menu(const string& sid, const string& room);
static void Act(const wstring& what, const string& sid, const string& room) {
    const Agent* a = ViewAgent(sid);
    if (!a)
        for (auto& x : g_view) if (RoomKeyOf(x) == room && (!a || x.needsYou())) a = &x;
    if (what == L"size") {
        Size s = SizeFrom(S(L"size"));
        SetSetting(L"size", s == Small ? L"medium" : s == Medium ? L"large" : L"small");
        HideCard();
    } else if (what == L"menu") Menu(sid, room);
    else if (a && what == L"folder") OpenFolder(a->cwd);
    else if (a && what == L"focus") {
        if (HWND h = AgentWindow(*a)) {
            if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
            SetForegroundWindow(h);
        }
    }
}
static void Menu(const string& sid, const string& room) {
    HideCard();
    vector<wstring> dirs;
    { std::lock_guard<std::mutex> l(g_mx); dirs = g_recentDirs; }
    vector<Agent> agents = g_view;
    HMENU m = CreatePopupMenu(), sz = CreatePopupMenu(), an = CreatePopupMenu(), ag = CreatePopupMenu(), nw = CreatePopupMenu(), pt = CreatePopupMenu(), sh = CreatePopupMenu();
    auto add = [](HMENU h, int id, const wstring& t, bool on = false, bool dis = false) {
        wstring e;
        for (WCHAR c : t) { e += c; if (c == L'&') e += c; }
        AppendMenuW(h, MF_STRING | (on ? MF_CHECKED : 0) | (dis ? MF_GRAYED : 0), (UINT_PTR)id, e.c_str());
    };
    auto sub = [&](HMENU s, PCWSTR t) { AppendMenuW(m, MF_POPUP, (UINT_PTR)s, t); };
    auto sep = [](HMENU h) { AppendMenuW(h, MF_SEPARATOR, 0, nullptr); };
    static const std::pair<PCWSTR, PCWSTR> sizes[] = {{L"small", L"Small"}, {L"medium", L"Medium"}, {L"large", L"Large"}};
    const std::pair<PCWSTR, PCWSTR> anchors[] = {{L"after_left", T(L"Rechts neben Widgets / Media Player", L"Right of widgets / media player")}, {L"left_edge", T(L"Ganz links", L"Far left")},
        {L"before_start", T(L"Links neben dem Startknopf", L"Left of the Start button")}, {L"after_apps", T(L"Rechts neben den App-Symbolen", L"Right of the app icons")}, {L"before_tray", T(L"Links neben dem Infobereich", L"Left of the system tray")}};
    const std::pair<PCWSTR, PCWSTR> pets[] = {{L"none", T(L"Keins", L"None")}, {L"cat", T(L"Katze", L"Cat")}, {L"dog", T(L"Hund", L"Dog")}, {L"drone", T(L"Mini-Bot: Drohne", L"Mini bot: drone")},
        {L"wheel", T(L"Mini-Bot: Einrad", L"Mini bot: wheel")}, {L"spider", T(L"Mini-Bot: Spinne", L"Mini bot: spider")}, {L"all", T(L"Alle zusammen", L"All of them")}};
    const std::pair<PCWSTR, PCWSTR> toggles[] = {{L"lounge", T(L"Pausenraum", L"Break room")}, {L"decor", T(L"Dekoration", L"Decoration")}, {L"labels", T(L"Namen und Status", L"Names and status")},
        {L"usage", T(L"Nutzungslimits (5 h / 7 Tage)", L"Usage limits (5 h / 7 days)")}, {L"contextBar", T(L"Kontextbalken", L"Context bar")}, {L"subagents", T(L"Subagenten", L"Subagents")}, {L"hoverCard", T(L"Infokarte", L"Info card")}, {L"showEmpty", T(L"Auch ohne Agenten zeigen", L"Show without agents")},
        {L"soundDone", T(L"Ton: Agent fertig", L"Sound: agent done")}, {L"soundAsk", T(L"Ton: Agent braucht dich", L"Sound: agent needs you")}};
    int i = 0;
    for (auto& s : sizes) add(sz, 100 + i++, s.second, S(L"size") == s.first);
    i = 0;
    for (auto& s : anchors) add(an, 200 + i++, s.second, S(L"anchor") == s.first);
    sep(an);
    add(an, 250, T(L"Versatz zurücksetzen", L"Reset offset"));
    i = 0;
    for (auto& s : pets) add(pt, 300 + i++, s.second, S(L"pet") == s.first);
    i = 0;
    for (auto& s : toggles) add(sh, 400 + i++, s.second, I(s.first) != 0);
    sep(sh);
    AppendMenuW(sh, MF_POPUP, (UINT_PTR)pt, T(L"Haustier", L"Pet"));
    i = 0;
    for (auto& a : agents) { if (i < 90) add(ag, 500 + i, AgentName(a) + L"\t" + Clip(StatusText(a), 40), a.sid == sid); i++; }
    i = 0;
    for (auto& d : dirs) add(nw, 600 + i++, d);
    if (!dirs.empty()) sep(nw);
    add(nw, 699, T(L"Anderer Ordner…", L"Other folder…"));
    if (!agents.empty()) sub(ag, T(L"Zum Agenten springen", L"Jump to agent"));
    sub(nw, T(L"Neuen Claude-Agenten starten", L"Start new Claude agent"));
    const Agent* a = nullptr;
    for (auto& x : agents) if (x.sid == sid || (sid.empty() && RoomKeyOf(x) == room)) { a = &x; break; }
    if (a) add(m, 1, T(L"Projektordner öffnen: ", L"Open project folder: ") + a->project);
    sep(m);
    const std::pair<PCWSTR, PCWSTR> langs[] = {{L"auto", T(L"Automatisch", L"Automatic")}, {L"de", L"Deutsch"}, {L"en", L"English"}};
    HMENU lg = CreatePopupMenu();
    i = 0;
    for (auto& s : langs) add(lg, 350 + i++, s.second, S(L"language") == s.first);
    sub(sz, T(L"Größe", L"Size"));
    sub(an, L"Position");
    sub(sh, T(L"Anzeigen", L"Show"));
    sub(lg, T(L"Sprache", L"Language"));
#ifdef NEON_STANDALONE
    add(m, 3, T(L"Alle Einstellungen (NeonOffice.ini)…", L"All settings (NeonOffice.ini)…"));
    HookState hs = OwnHookState();
    if (hs != HookState::Ok) add(m, 5, hs == HookState::None ? T(L"Claude-Hooks einrichten…", L"Set up Claude hooks…") : T(L"Claude-Hooks reparieren…", L"Repair Claude hooks…"));
    if (hs != HookState::None) add(m, 6, T(L"Claude-Hooks entfernen…", L"Remove Claude hooks…"));
    sep(m);
    add(m, 4, T(L"Beenden", L"Quit"));
#else
    add(m, 3, T(L"Alle Einstellungen in Windhawk…", L"All settings in Windhawk…"));
#endif
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g_wnd);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, p.x, p.y, 0, g_wnd, nullptr);
    DestroyMenu(m);
    if (c == 1 && a) OpenFolder(a->cwd);
    else if (c == 3) {
#ifdef NEON_STANDALONE
        ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + IniPath() + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
#else
        WCHAR e[MAX_PATH];
        GetModuleFileNameW(nullptr, e, MAX_PATH);
        wstring dir = e;
        ShellExecuteW(nullptr, L"open", (dir.substr(0, dir.rfind(L'\\') + 1) + L"windhawk.exe").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
    } else if (c == 4) PostQuitMessage(0);
#ifdef NEON_STANDALONE
    else if (c == 5 || c == 6) HooksDialog(g_wnd, c == 5);
#endif
    else if (c >= 100 && c < 103) SetSetting(L"size", sizes[c - 100].first);
    else if (c >= 200 && c < 205) { SetSetting(L"anchor", anchors[c - 200].first); SetSetting(L"offsetX", L"0"); }
    else if (c == 250) { SetSetting(L"offsetX", L"0"); SetSetting(L"offsetY", L"0"); }
    else if (c >= 300 && c < 300 + (int)std::size(pets)) SetSetting(L"pet", pets[c - 300].first);
    else if (c >= 350 && c < 353) SetSetting(L"language", langs[c - 350].first);
    else if (c >= 400 && c < 400 + (int)std::size(toggles)) SetSetting(toggles[c - 400].first, I(toggles[c - 400].first) ? L"0" : L"1");
    else if (c >= 500 && c < 500 + (int)agents.size()) Act(L"focus", agents[(size_t)c - 500].sid, "");
    else if (c >= 600 && c < 600 + (int)dirs.size()) LaunchClaude(dirs[(size_t)c - 600]);
    else if (c == 699) PickAndLaunch();
}

static bool HitAt(int px, string& sid, string& room, int& cx) {
    int ax = g_srcX + px / max(1, g_scale);
    for (auto& h : g_office.hits) {
        if (ax < h.x0 || ax >= h.x1) continue;
        if (!h.agentSid.empty()) { if (sid.empty()) sid = h.agentSid; }
        else { room = h.roomKey; cx = ((h.x0 + h.x1) / 2 - g_srcX) * g_scale; }
    }
    return !room.empty();
}
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    string sid, room;
    int cx = 0;
    switch (msg) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
        case WM_MOUSEMOVE: {
            if (g_drag) {
                POINT p;
                GetCursorPos(&p);
                g_dragOff += p.x - g_dragX;
                g_dragX = p.x;
                Frame(0);
                return 0;
            }
            TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            if (HitAt(GET_X_LPARAM(lp), sid, room, cx) && room != g_hoverRoom) {
                g_hoverRoom = room;
                g_hoverMs = EpochMs() - (IsWindowVisible(g_card) ? 1000 : 0);
            }
            return 0;
        }
        case WM_MOUSELEAVE: g_hoverRoom.clear(); HideCard(); return 0;
        case WM_MOUSEWHEEL:
            if (g_total > g_winW) g_scroll -= GET_WHEEL_DELTA_WPARAM(wp) / 2;
            return 0;
        case WM_LBUTTONDOWN:
            if (GetKeyState(VK_CONTROL) < 0) {
                POINT p;
                GetCursorPos(&p);
                g_dragX = p.x;
                g_dragOff = MulDiv(I(L"offsetX"), (int)GetDpiForWindow(h), 96);
                g_drag = true;
                HideCard();
                SetCapture(h);
            }
            return 0;
        case WM_LBUTTONUP:
            if (g_drag) {
                SetSetting(L"offsetX", std::to_wstring(MulDiv(g_dragOff, 96, (int)GetDpiForWindow(h))));
                ReleaseCapture();
            } else {
                HitAt(GET_X_LPARAM(lp), sid, room, cx);
                if (room == "usage") g_usageNow = true;
                else Act(S(L"click"), sid, room);
            }
            return 0;
        case WM_CAPTURECHANGED: g_drag = false; return 0;
        case WM_MBUTTONUP: HitAt(GET_X_LPARAM(lp), sid, room, cx); Act(S(L"middleClick"), sid, room); return 0;
        case WM_RBUTTONUP: HitAt(GET_X_LPARAM(lp), sid, room, cx); Menu(sid, room); return 0;
#ifdef NEON_STANDALONE
        case WM_CLOSE: PostQuitMessage(0); return 0;
#else
        case WM_CLOSE: return 0;
#endif
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void CALLBACK OnForeground(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    if (IsWindowVisible(g_wnd)) Raise();
}

static void UiThread() {
    g_uiThread = GetCurrentThreadId();
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt = 0;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    if (HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        auto setMode = (int(WINAPI*)(int))(void*)GetProcAddress(ux, MAKEINTRESOURCEA(135));
        auto flush = (void(WINAPI*)())(void*)GetProcAddress(ux, MAKEINTRESOURCEA(136));
        if (setMode && flush) { setMode(2); flush(); }
    }
    if (LoadAtlas()) {
        HINSTANCE inst = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (PCWSTR)WndProc, &inst);
        WNDCLASSW wc{};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = inst;
        wc.lpszClassName = L"TaskbarNeonOffice";
        RegisterClassW(&wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.lpszClassName = L"TaskbarNeonOfficeCard";
        RegisterClassW(&wc);
        DWORD ex = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
        g_wnd = CreateWindowExW(ex, L"TaskbarNeonOffice", L"Neon Office", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
        g_card = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"TaskbarNeonOfficeCard", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
        HWINEVENTHOOK hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnForeground, 0, 0, WINEVENT_OUTOFCONTEXT);
        HWINEVENTHOOK hook2 = SetWinEventHook(EVENT_OBJECT_REORDER, EVENT_OBJECT_REORDER, nullptr, OnForeground, 0, 0, WINEVENT_OUTOFCONTEXT);
        ull last = GetTickCount64(), next = 0;
        int cardTick = 0;
        for (bool run = true; run && !g_stop;) {
            MSG m;
            while (run && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) { run = false; break; }
                if (!m.hwnd && m.message == WM_APP) { LoadSettings(); g_office.people.clear(); continue; }
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            if (!run || g_stop) break;
            ull t = GetTickCount64();
            if (t >= next) {
#ifdef NEON_STANDALONE
                ull im = Stat(IniPath()).mtime;
                if (im != g_iniMs) { if (g_iniMs) LoadSettings(); g_iniMs = im; }
#endif
                if (!g_drag) Frame(min(0.5, (double)(t - last) / 1000));
                last = t;
                int fps = min(30, max(2, I(L"fps")));
                next = t + (ull)(1000 / (g_office.resizing ? max(fps, 30) : g_office.lively ? fps : min(fps, 6)));
                if (!g_hoverRoom.empty() && I(L"hoverCard") && IsWindowVisible(g_wnd) && EpochMs() > g_hoverMs + 350) {
                    if (!IsWindowVisible(g_card) || ++cardTick % 5 == 0 || EpochMs() < g_hoverMs + 1200) {
                        POINT p;
                        GetCursorPos(&p);
                        RECT w;
                        GetWindowRect(g_wnd, &w);
                        string s, r;
                        int cx = p.x - w.left;
                        if (PtInRect(&w, p)) HitAt(p.x - w.left, s, r, cx);
                        if (r == g_hoverRoom) ShowCard(g_hoverRoom, w.left + cx);
                    }
                }
            }
            t = GetTickCount64();
            if (next > t) MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)(next - t), QS_ALLINPUT);
        }
        UnhookWinEvent(hook);
        UnhookWinEvent(hook2);
        DestroyWindow(g_card);
        DestroyWindow(g_wnd);
        UnregisterClassW(L"TaskbarNeonOffice", inst);
        UnregisterClassW(L"TaskbarNeonOfficeCard", inst);
    }
    Gdiplus::GdiplusShutdown(gt);
    CoUninitialize();
}

// ───────────────────────────── Start und Ende ─────────────────────────────

static std::thread g_threads[5];
static void StartAll() {
    LoadSettings();
    if (!g_demo) {
        g_threads[0] = std::thread(WorkerThread);
        g_threads[1] = std::thread(PipeThread);
        g_threads[4] = std::thread(UsageThread);
    }
    g_threads[2] = std::thread(BarThread);
    g_threads[3] = std::thread(UiThread);
}
static void StopAll() {
    g_stop = true;
    SetEvent(g_stopEvent);
    if (g_uiThread) PostThreadMessageW(g_uiThread, WM_QUIT, 0, 0);
    for (auto& t : g_threads) if (t.joinable()) t.join();
}

#ifdef NEON_STANDALONE

static vector<Agent> DemoAgents(int step) {
    ull now = EpochMs();
    auto mk = [&](const char* id, PCWSTR cwd, PCWSTR title, St st, const char* tool, PCWSTR status, double used) {
        Agent a;
        a.sid = id; a.cwd = cwd; a.project = BaseName(cwd); a.title = title; a.st = st; a.tool = tool; a.status = status;
        a.ctx = (long long)(used * 1e6); a.stMs = now - 5000; a.seeded = true;
        return a;
    };
    vector<Agent> v;
    v.push_back(mk("demo-1", L"C:\\p\\webshop", T(L"Checkout umbauen", L"Rework checkout"), St::Tool, "Edit", T(L"Bearbeitet checkout.tsx", L"Editing checkout.tsx"), 0.3));
    v.push_back(mk("demo-2", L"C:\\p\\webshop", T(L"Tests reparieren", L"Fix tests"), step ? St::Permission : St::Tool, "Bash", T(L"Führt die Testsuite aus", L"Running the test suite"), 0.62));
    v.push_back(mk("demo-3", L"C:\\p\\bot", T(L"Discord-Bot", L"Discord bot"), St::Tool, "Read", T(L"Liest commands.py", L"Reading commands.py"), 0.15));
    v.push_back(mk("demo-4", L"C:\\p\\notes", T(L"Notizen sortieren", L"Sort notes"), St::Idle, "", L"", 0.88));
    if (step) { v[3].stMs = now - 120000; }
    else v[3].doneMs = now;
    Sub s;
    s.id = "s1"; s.name = L"Explore"; s.tool = "Grep"; s.status = T(L"Durchsucht Code", L"Searching code");
    v[2].subs.push_back(s);
    return v;
}
static void DemoUsage(double five, double week) {
    ull now = EpochMs();
    std::lock_guard<std::mutex> l(g_usageMx);
    g_usage = {{true, five, now + 130 * 60000}, {true, week, now + 4 * 86400000ull}, now};
}
// --shots <Ordner>: rendert alle Größen in Dateien, zum Prüfen der Grafik.
static int Shots(const wstring& dir, int barH) {
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    LoadSettings();
    if (!LoadAtlas()) return 2;
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    for (int s = 0; s < 3; s++)
        for (int step = 0; step < 3; step++) {
            Office of;
            if (step == 2) g_usage.atMs = 1;  // veralteter Stand
            else DemoUsage(step ? 92 : 42, step ? 78 : 18);
            auto ag = step == 2 ? vector<Agent>{} : DemoAgents(step);
            Opts o = ReadOpts();
            int h = barH - 4, sc = ScaleFor((Size)s, h), w = 0;
            ull now = EpochMs();
            for (int i = 0; i < 14; i++) w = RenderOffice(of, ag, (Size)s, h / sc, o, now + (ull)i * 80, 0.08) * sc;
            if (!w) continue;
            int ph = h / sc * sc;
            vector<u32> px((size_t)(w * ph));
            Upscale(of.fb, sc, 0, px.data(), w, ph, 4);
            Gdiplus::Bitmap b(w, ph, w * 4, PixelFormat32bppPARGB, (BYTE*)px.data());
            b.Save((dir + L"\\" + std::to_wstring(barH) + L"_" + std::to_wstring(s) + L"_" + std::to_wstring(step) + L".png").c_str(), &png, nullptr);
        }
    return 0;
}

// --record <Ordner>: kleine Beispielszene als Einzelbilder (24 je Sekunde) und Infokarten,
// daraus baut docs/make_images.py die Bilder der README.
static wstring g_recordFile;
static void SavePng(const vector<u32>& px, int w, int h) {
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    Gdiplus::Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)px.data());
    b.Save(g_recordFile.c_str(), &png, nullptr);
}
static int Record(const wstring& dir, int leave) {  // zum Prüfen: 1 = Abschiede, 2 = Abschiede bei Platzmangel, 3 = alle gehen
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt;
    Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    LoadSettings();
    if (!LoadAtlas()) return 2;
    const ull t0 = EpochMs();
    for (int s = 0; s < 3; s++) {
        srand(5);
        Office of;
        Opts o = ReadOpts();
        o.doneMs = 2000;
        o.loungeMs = 2000;
        if (leave == 1 || leave == 3) o.seatMs = 2000;
        if (leave == 2) of.avail = 1;
        if (s == Large) o.lounge = false;
        int h = 44, sc = ScaleFor((Size)s, h);
        DemoUsage(64, 31);
        for (int i = -48; i < 264; i++) {  // zwei Sekunden Vorlauf, dann elf Sekunden Szene
            double t = i / 24.0;
            ull now = t0 + (ull)((t + 2) * 1000);
            auto ag = DemoAgents(0);
            for (auto& a : ag) a.stMs = t0;
            if (t >= 3 && t < 6.5) ag[1].st = St::Permission;
            if (t < 1.5 || t >= 9.5) ag[2].subs.clear();
            if (t < 1 || t >= 9) { ag[3].st = St::Thinking; ag[3].status = T(L"Denkt nach", L"Thinking"); ag[3].doneMs = 0; }
            else ag[3].stMs = ag[3].doneMs = t0 + 3000;
            if (s == Large) ag.resize(leave ? 3 : 2);
            if (leave && t >= 6 && t < 8.5) ag.erase(ag.begin() + 2);  // ganzer Raum geht und kommt wieder
            if (leave && t >= 3) ag.erase(ag.begin());                // linker Platz wird frei
            if (leave == 3 && t >= 3) ag.clear();
            int w = RenderOffice(of, ag, (Size)s, h / sc, o, now, 1 / 24.0) * sc;
            if (i < 0) continue;
            if (!w) return 3;  // darf nie kurz verschwinden
            vector<u32> px((size_t)(w * h));
            Upscale(of.fb, sc, 0, px.data(), w, h, 4);
            WCHAR name[40];
            swprintf_s(name, 40, L"\\%d_%03d.png", s, i);
            g_recordFile = dir + name;
            SavePng(px, w, h);
        }
    }
    g_cardSink = SavePng;
    g_view = DemoAgents(1);
    RenderOffice(g_office, g_view, Medium, 44, ReadOpts(), t0, 0.08);
    for (auto& c : {std::pair<PCWSTR, string>{L"\\card_room.png", RoomKeyOf(g_view[0])}, {L"\\card_sub.png", RoomKeyOf(g_view[2])}, {L"\\card_usage.png", "usage"}}) {
        g_recordFile = dir + c.first;
        ShowCard(c.second, 0);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int n;
    LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n);
    if (n >= 2 && !wcscmp(v[1], L"--hook")) return HookMain();
    if (n >= 2 && (!wcscmp(v[1], L"--install-hooks") || !wcscmp(v[1], L"--uninstall-hooks"))) {
        wstring backup;
        return ChangeHooks(!wcscmp(v[1], L"--install-hooks"), backup).empty() ? 0 : 1;
    }
    if (n >= 2 && !wcscmp(v[1], L"--usage")) {  // Limits einmal abfragen und ausgeben, zum Prüfen
        LoadSettings();
        ScanRegistry();
        FetchUsage();
        ReadUsage();
        Usage u = GetUsage();
        char b[200];
        int len = snprintf(b, sizeof b, "5h %.0f%% reset %llu\n7d %.0f%% reset %llu\nage %llu s\n", u.five.ok ? u.five.pct : -1, u.five.resetMs / 1000, u.week.ok ? u.week.pct : -1,
                           u.week.resetMs / 1000, (EpochMs() - min(EpochMs(), u.atMs)) / 1000);
        DWORD w;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), b, (DWORD)len, &w, nullptr);
        return u.atMs ? 0 : 1;
    }
    if (n >= 3 && !wcscmp(v[1], L"--shots")) return Shots(v[2], n > 3 ? _wtoi(v[3]) : 48);
    if (n >= 3 && !wcscmp(v[1], L"--record")) return Record(v[2], n > 3 ? _wtoi(v[3]) : 0);
    g_demo = n >= 2 && !wcscmp(v[1], L"--demo");
    HANDLE mx = CreateMutexW(nullptr, TRUE, L"TaskbarNeonOffice.Standalone");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    WriteDefaultIni();
    if (g_demo) { g_view = DemoAgents(1); DemoUsage(42, 78); }
    StartAll();
    g_threads[3].join();  // Oberfläche beendet = Programm beendet
    StopAll();
    CloseHandle(mx);
    return 0;
}

#else

BOOL WhTool_ModInit() {
    StartAll();
    return TRUE;
}
void WhTool_ModSettingsChanged() {
    if (g_uiThread) PostThreadMessageW(g_uiThread, WM_APP, 0, 0);
}
void WhTool_ModUninit() { StopAll(); }

//@@TOOLMOD@@

#endif
