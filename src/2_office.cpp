
// ───────────────────────────── Grafik ─────────────────────────────

static const char kAtlasB64[] =
//@@ATLAS_B64@@
;
struct Cell { const char* name; int x, y, w, h; };
static const Cell kCells[] = {
//@@ATLAS_TAB@@
};

static vector<u32> g_atlas;  // ARGB
static int g_atlasW = 0;
static std::map<string, Cell> g_cells;

static bool LoadAtlas() {
    vector<BYTE> raw;
    u32 acc = 0;
    int bits = 0;
    for (const char* p = kAtlasB64; *p && *p != '='; p++) {
        char c = *p;
        int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : 63;
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; raw.push_back((BYTE)(acc >> bits)); }
    }
    IStream* st = SHCreateMemStream(raw.data(), (UINT)raw.size());
    if (!st) return false;
    {
        Gdiplus::Bitmap bmp(st);
        int w = (int)bmp.GetWidth(), h = (int)bmp.GetHeight();
        Gdiplus::BitmapData d;
        Gdiplus::Rect r(0, 0, w, h);
        if (w > 0 && bmp.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) == Gdiplus::Ok) {
            g_atlasW = w;
            g_atlas.resize((size_t)(w * h));
            for (int y = 0; y < h; y++) memcpy(&g_atlas[(size_t)(y * w)], (BYTE*)d.Scan0 + y * d.Stride, (size_t)w * 4);
            bmp.UnlockBits(&d);
        }
    }
    st->Release();
    for (auto& c : kCells) g_cells[c.name] = c;
    return !g_atlas.empty();
}

// Bild in Kunstpixeln, vormultipliziertes ARGB.
struct Fb {
    int w = 0, h = 0, cx0 = 0, cx1 = 0;
    vector<u32> p;
    void init(int W, int H) { w = W; h = H; cx0 = 0; cx1 = W; p.assign((size_t)(W * H), 0); }
    void clip(int a, int b) { cx0 = max(0, a); cx1 = min(w, b); }
    void put(int x, int y, u32 c) {  // c: nicht vormultipliziert
        if (x < cx0 || x >= cx1 || y < 0 || y >= h) return;
        u32 a = c >> 24;
        if (!a) return;
        u32& d = p[(size_t)(y * w + x)];
        if (a == 255) { d = c; return; }
        u32 r = 0, ia = 255 - a;
        for (int s = 0; s < 24; s += 8) r |= min<u32>(255, ((c >> s & 255) * a + (d >> s & 255) * ia) / 255) << s;
        d = r | min<u32>(255, a + (d >> 24) * ia / 255) << 24;
    }
    void add(int x, int y, u32 c, int a) {  // Licht aufaddieren, nur wo schon etwas ist
        if (x < cx0 || x >= cx1 || y < 0 || y >= h || a <= 0) return;
        u32& d = p[(size_t)(y * w + x)];
        u32 da = d >> 24, o = d & 0xFF000000;
        for (int s = 0; s < 24; s += 8) o |= min<u32>(da, (d >> s & 255) + (c >> s & 255) * (u32)a / 255) << s;
        d = o;
    }
    void glow(double cx, double cy, double rx, double ry, u32 c, int a) {
        for (int y = (int)(cy - ry); y <= cy + ry; y++)
            for (int x = (int)(cx - rx); x <= cx + rx; x++) {
                double d = hypot((x - cx) / rx, (y - cy) / ry);
                if (d < 1) add(x, y, c, (int)(a * (1 - d) * (1 - d)));
            }
    }
    void rect(int x, int y, int W, int H, u32 c) {
        for (int j = y; j < y + H; j++)
            for (int i = x; i < x + W; i++) put(i, j, c);
    }
};
static u32 Shade(u32 c, double f) {
    u32 r = c & 0xFF000000;
    for (int s = 0; s < 24; s += 8) r |= (u32)min(255.0, max(0.0, (c >> s & 255) * f)) << s;
    return r;
}
static u32 Mix(u32 a, u32 b, double t) {
    u32 r = 0xFF000000;
    for (int s = 0; s < 24; s += 8) r |= (u32)((a >> s & 255) * (1 - t) + (b >> s & 255) * t) << s;
    return r;
}
static u32 Alpha(u32 c, int a) { return (c & 0xFFFFFF) | (u32)a << 24; }

struct Fx {
    double matrix = -1;  // 0..1 = Ein-/Ausblenden als Hologramm
    bool out = false;
    int alpha = 255;
    u32 visor = 0xFF22E6FF;  // ersetzt die Schlüsselfarben des Visiers
};
static void Blit(Fb& f, const Cell& c, int sx, int sy, int sw, int sh, int dx, int dy, bool flip = false, Fx fx = {}) {
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) {
            int ax = c.x + sx + (flip ? sw - 1 - x : x);
            u32 px = g_atlas[(size_t)((c.y + sy + y) * g_atlasW + ax)];
            if (px == 0xFF01FEFD) px = fx.visor;
            else if (px == 0xFF03FCFB) px = Mix(fx.visor, 0xFFFFFFFF, 0.65);
            if (fx.matrix >= 0) {
                double head = (fx.matrix * 1.4 - ((x * 7 + 3) % 5) * 0.08) * sh;
                bool shown = fx.out ? y > head : y <= head;
                if (fabs(y - head) < 1) px = (px >> 24) > 127 ? 0xFFE8FFFF : 0;
                else if (shown && fabs(y - head) < 6 && (px >> 24) > 127) px = (y & 1) ? 0xFF22E6FF : 0xFF1B5E8A;
                else if (!shown) px = 0;
            }
            if (fx.alpha < 255) px = Alpha(px, (int)(px >> 24) * fx.alpha / 255);
            f.put(dx + x, dy + y, px);
        }
}
static const Cell& C(const char* n) { return g_cells[n]; }
static void Spr(Fb& f, const char* n, int x, int y, bool flip = false) {  // y = Unterkante
    const Cell& c = C(n);
    Blit(f, c, 0, 0, c.w, c.h, x, y - c.h, flip);
}
// Breite Möbel in der Mitte kürzen oder strecken, Ränder bleiben.
static void Spr3(Fb& f, const char* n, int x, int y, int w) {
    const Cell& c = C(n);
    int e = min(8, w / 2);
    for (int i = e; i < w - e; i++) Blit(f, c, c.w / 2, 0, 1, c.h, x + i, y - c.h);
    Blit(f, c, 0, 0, e, c.h, x, y - c.h);
    Blit(f, c, c.w - e, 0, e, c.h, x + w - e, y - c.h);
}

// Text in Kunstpixeln. "Small Fonts" ist eine echte Windows-Pixelschrift.
struct TextMask { int w = 0, h = 0; vector<BYTE> m; };
static const TextMask& MaskText(const wstring& s) {
    static std::map<wstring, TextMask> cache;
    auto it = cache.find(s);
    if (it != cache.end()) return it->second;
    if (cache.size() > 400) cache.clear();
    TextMask t;
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = CreateFontW(-8, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, L"Small Fonts");
    HGDIOBJ of = SelectObject(dc, font);
    SIZE z{};
    GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z);
    t.w = max(1L, z.cx); t.h = max(1L, z.cy);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), t.w, -t.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    t.m.resize((size_t)(t.w * t.h));
    if (bm) {
        HGDIOBJ ob = SelectObject(dc, bm);
        SetTextColor(dc, 0xFFFFFF);
        SetBkColor(dc, 0);
        TextOutW(dc, 0, 0, s.c_str(), (int)s.size());
        GdiFlush();
        for (size_t i = 0; i < t.m.size(); i++) t.m[i] = (((u32*)bits)[i] & 0xFF) > 127;
        SelectObject(dc, ob);
        DeleteObject(bm);
    }
    SelectObject(dc, of);
    DeleteObject(font);
    DeleteDC(dc);
    return cache[s] = t;
}
static int Text(Fb& f, int x, int y, wstring s, u32 col, int maxW) {
    if (MaskText(s).w > maxW) {
        while (s.size() > 1 && MaskText(s + L"..").w > maxW) s.pop_back();
        while (!s.empty() && s.back() == L' ') s.pop_back();
        s += L"..";
    }
    const TextMask& t = MaskText(s);
    for (int j = 0; j < t.h; j++)
        for (int i = 0; i < t.w; i++)
            if (t.m[(size_t)(j * t.w + i)]) f.put(x + i, y + j, col);
    return t.w;
}

static void Pattern(Fb& f, int x, int y, u32 col, std::initializer_list<const char*> rows) {
    for (const char* r : rows) {
        for (int i = 0; r[i]; i++)
            if (r[i] != ' ') f.put(x + i, y, r[i] == '#' ? col : 0xFF555566);
        y++;
    }
}
// Sprechblasen: ... = Freigabe, Haken = fertig; dazu ? und Denkpunkte.
static void Bubble(Fb& f, int x, int y, char kind, int frame, bool compact) {
    int w = compact ? 9 : 11, h = compact ? 8 : 10, o = compact ? 0 : 1;
    bool ask = kind == '!' || kind == '?', hot = ask && (frame / 5) % 2;
    u32 c = ask ? 0xFFFFB020 : kind == 'v' ? 0xFF53FF9A : 0xFF7C8CC8, ink = hot ? 0xFF1A1030 : c;
    f.rect(x, y, w, h, c);
    f.rect(x + 1, y + 1, w - 2, h - 2, hot ? 0xFFFFD27A : 0xFF120E24);
    if (!compact) { f.rect(x + 4, y + h, 3, 1, c); f.put(x + 5, y + h + 1, c); }
    f.glow(x + w / 2.0, y + h / 2.0, w, h, c, ask ? 70 : 40);
    switch (kind) {
        case '!': f.rect(x + o + 3, y + o + 1, 2, 3, ink); f.rect(x + o + 3, y + o + 5, 2, 1, ink); break;
        case '?': Pattern(f, x + o + 2, y + o + 1, ink, {" ## ", "#  #", "  # ", "    ", "  # "}); break;
        case 'v': Pattern(f, x + o + 2, y + o + 1, ink, {"    #", "    #", "#  # ", "# #  ", " #   "}); break;
        case 't': for (int i = 0; i < 3; i++) f.put(x + o + 2 + i * 2, y + h / 2 - ((frame / 3) % 4 == i), 0xFFC8D4FF); break;
    }
}

// ───────────────────────────── Büro ─────────────────────────────

static const int kCast = 12;  // verschiedene Figuren im Atlas
static const std::pair<PCWSTR, const char*> kPets[] = {{L"cat", "CAT"}, {L"dog", "DOG"}, {L"drone", "DRONE"}, {L"wheel", "WHEEL"}, {L"spider", "SPIDER"}};

enum Size { Small, Medium, Large };
static Size SizeFrom(const wstring& s) { return s == L"large" ? Large : s == L"medium" ? Medium : Small; }

enum class Pose { SeatSmall, SeatSide, SeatDesk, Sofa, Stand };

struct Person {  // bleibt über die Bilder hinweg bestehen
    string place;
    double x = 0, target = 0, rel = 0;  // rel: Platz innerhalb des Raums
    bool walking = false, left = false, seen = false, dying = false;
    ull bornMs = 0, dieMs = 0;
    int pal = 0;
    Pose pose = Pose::Stand;
    bool flip = false;
};
struct View {  // ein Agent oder Subagent für dieses Bild
    string key;
    const Agent* a;
    const Sub* s;
    bool working, reading, ask, question, done;
};
struct Spot { string key; int x; Pose pose; bool flip; int view; };
struct Room {
    string key;
    wstring label;
    vector<int> views;  // -1 = freier Platz
    vector<Spot> spots;
    int more = 0, x = 0, w = 0, theme = 0;
    bool lounge = false, ask = false, moving = false;  // moving: Breite ändert sich gerade
};
// Fester Platz in einem Raum. Wird er frei, bleibt er noch eine Weile stehen (seatSeconds).
struct Seat { string key, prev; bool sub = false; ull freedMs = 0; };
typedef std::map<string, vector<Seat>> Seats;
struct Hit { int x0, x1; string agentSid, roomKey; };

struct Office {
    std::map<string, Person> people;
    vector<Hit> hits;
    Fb fb;
    int frame = 0;
    bool lively = false, resizing = false;
    double frameAcc = 0;
    struct Anim { double w = 0, from = 0, to = -1, t = 0; Room last; ull goneMs = 0; };
    std::map<string, Anim> anims;  // angezeigte Breite je Raum
    Seats seats;
    int avail = 0;  // Platz in Kunstpixeln, 0 = egal
    vector<string> order;
    string layoutKey;
    struct Pet { double x = 10, target = 10; bool left = false; ull nextMs = 0; } pets[5];
};

struct Theme { int floor; u32 floorCol, wallCol, neon; };
static const Theme kThemes[] = {
    {0, 0xFF3A4272, 0xFF232846, 0xFF22E6FF}, {1, 0xFF5A3468, 0xFF33204A, 0xFFFF3FA4}, {2, 0xFF2F5A58, 0xFF1A3438, 0xFF53FF9A}, {0, 0xFF5E4A34, 0xFF38281E, 0xFFFFB13F},
    {1, 0xFF48407E, 0xFF2A2350, 0xFFA46BFF}, {2, 0xFF30567A, 0xFF1B2E4A, 0xFF5CA8FF}, {0, 0xFF6A3344, 0xFF3C1E2C, 0xFFFF5468}, {1, 0xFF585C38, 0xFF2E3022, 0xFFE8F03C},
};
static u32 HexColor(const wstring& s, u32 def) {
    wstring t = s;
    if (!t.empty() && t[0] == L'#') t.erase(0, 1);
    if (t.size() != 6) return def;
    WCHAR* e;
    u32 v = wcstoul(t.c_str(), &e, 16);
    return *e ? def : 0xFF000000 | v;
}

struct Opts {  // einmal je Bild gelesen
    int maxPeople, extraW, gap, wallA, doneMs, loungeMs, seatMs;
    bool lounge, showEmpty, decor, border, labels, ctx, subs, pulse, byAgent, usage;
    wstring wall, floor, pet;
    u32 borderCol;
};
static Opts ReadOpts() {
    return {max(1, I(L"maxPeople")), I(L"roomWidth"), max(0, I(L"roomGap")), min(100, max(0, I(L"wallOpacity"))) * 255 / 100,
            I(L"doneSeconds") * 1000, I(L"loungeSeconds") * 1000, max(0, I(L"seatSeconds")) * 1000, I(L"lounge") != 0, I(L"showEmpty") != 0, I(L"decor") != 0, I(L"border") != 0,
            I(L"labels") != 0, I(L"contextBar") != 0, I(L"subagents") != 0, I(L"pulse") != 0, S(L"grouping") == L"agent", I(L"usage") != 0,
            S(L"wallColor"), S(L"floorColor"), S(L"pet"), HexColor(S(L"borderColor"), 0xFF10151F)};
}

static wstring AgentName(const Agent& a) { return a.title.empty() ? a.project : a.title; }
static wstring StatusText(const Agent& a) {
    switch (a.st) {
        case St::Idle: return T(L"Fertig, wartet auf dich", L"Done, waiting for you");
        case St::Thinking: return T(L"Denkt nach", L"Thinking");
        case St::Permission: return a.status.empty() ? T(L"Braucht deine Freigabe", L"Needs your permission") : T(L"Freigabe? ", L"Allow? ") + a.status;
        default: return a.status;
    }
}

// Räume und Plätze für eine Größe bestimmen. Liefert die Gesamtbreite in Kunstpixeln.
// Mit seats behält jeder seinen Platz, freie Plätze bleiben hold Millisekunden stehen.
static int BuildRooms(const vector<Agent>& agents, const vector<View>& views, Size size, const Opts& o, ull now, vector<Room>& rooms, Seats* seats = nullptr, ull hold = 0) {
    rooms.clear();
    bool lounge = o.lounge && size != Small;
    vector<int> idle;
    for (int i = 0; i < (int)views.size(); i++) {
        const View& v = views[(size_t)i];
        string key = o.byAgent ? v.a->sid : U(Lower(v.a->cwd));
        Room* r = nullptr;
        for (auto& x : rooms) if (x.key == key) r = &x;
        if (!r) {
            rooms.push_back({});
            r = &rooms.back();
            r->key = key;
            r->label = o.byAgent ? AgentName(*v.a) : v.a->project;
            r->theme = (int)(Hash(W(key)) % std::size(kThemes));
        }
        if (v.ask) r->ask = true;
        bool resting = lounge && !v.s && v.a->st == St::Idle && v.a->subs.empty() && now > v.a->stMs + (ull)o.loungeMs;
        if (resting) idle.push_back(i);
        else if ((int)r->views.size() >= o.maxPeople) r->more++;
        else r->views.push_back(i);
    }
    // Automatisch benannte Arbeitsordner sagen nichts aus, dann lieber der Sitzungstitel.
    for (auto& r : rooms)
        if (r.label.rfind(L"scratch-", 0) == 0 && !r.views.empty()) r.label = AgentName(*views[(size_t)r.views[0]].a);
    if (lounge || (rooms.empty() && o.showEmpty)) {
        Room l;
        l.key = "lounge";
        l.lounge = true;
        l.theme = 1;
        l.views = idle;
        if ((int)l.views.size() > 6) { l.more = (int)l.views.size() - 6; l.views.resize(6); }
        if (!rooms.empty() || o.showEmpty) rooms.push_back(l);
    }
    if (seats)
        for (auto& r : rooms) {
            auto& st = (*seats)[r.key];
            vector<int> todo = r.views;
            auto keyOf = [&](int v) { return views[(size_t)v].key; };
            for (auto& q : st) {
                auto it = std::find_if(todo.begin(), todo.end(), [&](int v) { return keyOf(v) == q.key; });
                if (it != todo.end()) todo.erase(it);
                else if (!q.key.empty()) { q.prev = q.key; q.key.clear(); q.freedMs = now; }
            }
            auto sit = [&](Seat& q, int v) { q.key = keyOf(v); q.sub = views[(size_t)v].s != nullptr; q.freedMs = 0; };
            std::erase_if(todo, [&](int v) {  // zurück: am liebsten auf den alten Platz
                for (auto& q : st) if (q.key.empty() && q.prev == keyOf(v)) { sit(q, v); return true; }
                return false;
            });
            for (int v : todo) {
                Seat* free = nullptr;
                for (auto& q : st) if (q.key.empty() && q.sub == (views[(size_t)v].s != nullptr)) { free = &q; break; }
                if (!free) for (auto& q : st) if (q.key.empty()) { free = &q; break; }
                if (!free) { st.push_back({}); free = &st.back(); }
                sit(*free, v);
            }
            std::erase_if(st, [&](const Seat& q) { return q.key.empty() && now >= q.freedMs + hold; });
            vector<int> seated;
            for (auto& q : st) {
                int at = -1;
                for (int v : r.views) if (!q.key.empty() && keyOf(v) == q.key) at = v;
                seated.push_back(at);
            }
            r.views = seated;
        }
    int x = 0;
    for (auto& r : rooms) {
        int n = max(1, (int)r.views.size());
        auto spot = [&](int i, int sx, Pose p, bool flip) {
            bool has = i < (int)r.views.size() && r.views[(size_t)i] >= 0;
            r.spots.push_back({has ? views[(size_t)r.views[(size_t)i]].key : "", sx, p, flip, has ? r.views[(size_t)i] : -1});
        };
        int pad = max(0, o.extraW) / 2;
        if (size == Small) {
            if (r.lounge) r.w = 22;
            else {
                for (int i = 0; i < n; i++) spot(i, 3 + pad + i * 15, Pose::SeatSmall, false);
                r.w = 22 + (n - 1) * 15 + (r.more ? 5 : 0);
            }
        } else if (r.lounge) {
            static const int mx[] = {15, 29, 44, 5, 52, 36}, lx[] = {24, 38, 70, 84, 8, 98};
            for (int i = 0; i < (int)r.views.size(); i++) {
                bool sofa = size == Medium ? i < 2 : i < 4;
                spot(i, (size == Medium ? mx[i] : lx[i]) + pad, sofa ? Pose::Sofa : Pose::Stand, false);
            }
            r.w = size == Medium ? 66 : 118;
        } else if (size == Medium) {
            int x0 = (o.decor ? 15 : 5) + pad;
            for (int i = 0; i < n; i++) spot(i, x0 + (i / 2) * 76 + (i % 2) * 51, Pose::SeatSide, i % 2 == 1);
            r.w = x0 - pad + (n - 1) / 2 * 76 + (n % 2 ? 43 : 70) + (r.more ? 12 : 0);
        } else {
            int sx = 6 + pad;
            for (int i = 0; i < n; i++) {
                bool sub = i < (int)r.views.size() && r.views[(size_t)i] >= 0 && views[(size_t)r.views[(size_t)i]].s;
                if (seats && i < (int)r.views.size()) sub = (*seats)[r.key][(size_t)i].sub;
                spot(i, sx + 14, Pose::SeatDesk, false);
                sx += o.labels && !sub ? 128 : 50;
            }
            r.w = sx - pad + (o.decor ? 18 : 2) + (r.more ? 12 : 0);
        }
        r.w = max(size == Small ? 18 : 40, r.w + o.extraW);
        r.x = x;
        x += r.w + o.gap;
    }
    (void)agents;
    return rooms.empty() ? 0 : x - o.gap;
}

// Limit-Anzeige: eigenes Feld ganz rechts im Büro, in allen Größen.
static int UsageWidth(Size size, const Opts& o) { return !o.usage ? 0 : (size == Small ? 15 : size == Medium ? 50 : 72) + o.gap; }
static void DrawUsage(Fb& f, int x, int w, Size size, int frame) {
    Usage u = GetUsage();
    bool stale = UsageStale(u);
    int H = f.h;
    const Limit* ls[] = {&u.five, &u.week};
    static const u32 base[] = {0xFF22E6FF, 0xFFA46BFF};
    f.clip(x, x + w);
    for (int y = 0; y < H; y++) f.rect(x, y, w, 1, Mix(0xFF1A1838, 0xFF0C0A1C, (double)y / H));
    for (int y = 2; y < H; y += 3) f.rect(x + 1, y, w - 2, 1, 0xFF1C1A3A);
    auto col = [&](int i) {
        u32 c = LimitColor(*ls[i], stale, base[i]);
        return LimitKnown(*ls[i]) && !stale && ls[i]->pct >= 90 && (frame / 5) % 2 ? Mix(c, 0xFF0D0A1A, 0.45) : c;
    };
    if (size == Small || H < 38) {  // zwei Säulen, links 5 Stunden, rechts 7 Tage
        int bw = size == Small ? 4 : (w - 9) / 2, top = 3, bh = H - 6;
        for (int i = 0; i < 2; i++) {
            int bx = x + 3 + i * (bw + (size == Small ? 1 : 3));
            u32 c = col(i);
            f.rect(bx, top, bw, bh, 0xFF070612);
            int fill = LimitKnown(*ls[i]) ? (int)(bh * ls[i]->pct / 100 + 0.5) : 0;
            if (LimitKnown(*ls[i]) && ls[i]->pct > 0) fill = max(1, fill);
            f.rect(bx, top + bh, bw, 1, c);
            for (int k = 0; k < fill; k++) f.rect(bx, top + bh - 1 - k, bw, 1, k % 3 == 2 ? Shade(c, 0.55) : c);
            if (fill) f.glow(bx + bw / 2.0, top + bh - fill / 2.0, bw + 1, fill / 2.0 + 3, c, 70);
        }
    } else {
        int row = H / 2 - 3;
        for (int i = 0; i < 2; i++) {
            int y = 2 + i * (row + 1), by = y + row - 5;
            u32 c = col(i);
            bool known = LimitKnown(*ls[i]);
            Text(f, x + 4, y, i ? T(L"7T", L"7d") : L"5h", c, 20);
            wstring pct = known ? std::to_wstring((int)lround(ls[i]->pct)) + L"%" : L"--";
            Text(f, x + 20, y, pct, known && !stale ? 0xFFE6EAFF : 0xFF8A92B8, 30);
            if (size == Large) {
                wstring left = LimitLeft(*ls[i], true);
                if (!left.empty()) Text(f, x + w - 3 - MaskText(left).w, y, left, 0xFF7C86B8, 26);
            }
            int n = (w - 8) / 3, fill = known ? (int)(n * ls[i]->pct / 100 + 0.5) : 0;
            if (known && ls[i]->pct > 0) fill = max(1, fill);
            for (int k = 0; k < n; k++) f.rect(x + 4 + k * 3, by, 2, 4, k < fill ? c : 0xFF2A2850);
            if (fill) f.glow(x + 4 + fill * 1.5, by + 2, fill * 1.5 + 4, 7, c, 60);
        }
    }
    if (g_usageBusy && (frame / 2) % 2) f.put(x + w - 3, 2, 0xFFFFFFFF);
}

static int CharFrame(const View& v, Pose pose, int frame) {
    if (pose == Pose::Sofa) return 3;
    if (pose == Pose::Stand) return 1;
    if (v.reading) return 5 + (frame / 8) % 2;
    if (v.working) return 3 + (frame / 3) % 2;
    return 3;
}
static void DrawCtx(Fb& f, const Agent& a, int x, int y, int w) {
    if (a.ctx <= 0) return;
    double free = 1.0 - min(1.0, (double)a.ctx / (double)a.win);
    u32 c = free > 0.5 ? 0xFF4CC36A : free > 0.2 ? 0xFFE8B93C : 0xFFE5534B;
    f.rect(x, y, w, 1, 0xFF151A24);
    f.rect(x, y, max(1, (int)(w * free + 0.5)), 1, c);
}

// Nächtliche Skyline: Hochhäuser mit Lichtern, Regen und ab und zu ein fliegendes Auto.
static void Skyline(Fb& f, int x0, int y0, int w, int h, u32 seed, u32 neon, int frame) {
    for (int y = 0; y < h; y++) f.rect(x0, y0 + y, w, 1, Mix(0xFF1A1440, Mix(0xFFC23C8E, neon, 0.3), 0.8 * y * y / (h * h)));
    auto rnd = [&](u32 a, u32 b) { u32 v = (a * 374761393u + b * 668265263u) ^ seed; v = (v ^ (v >> 13)) * 1274126177u; return v ^ (v >> 16); };
    for (int layer = 0; layer < 2; layer++) {
        u32 body = layer ? 0xFF100C22 : 0xFF3A2864;
        for (int bx = -(int)(rnd(9, (u32)layer) % 4), i = 0; bx < w; i++) {
            u32 q = rnd((u32)i, 17 + (u32)layer);
            int bw = 4 + (int)(q % 5), bh = h * (layer ? 25 + (int)(q >> 4) % 50 : 50 + (int)(q >> 4) % 45) / 100;
            for (int x = max(0, bx); x < min(w, bx + bw); x++) f.rect(x0 + x, y0 + h - bh, 1, bh, body);
            for (int y = 1; y < bh; y += 2)
                for (int x = 1; x < bw - 1; x += 2) {
                    u32 l = rnd((u32)(i * 31 + x), (u32)(y * 7 + layer));
                    if (l % 5 > 1 || bx + x < 0 || bx + x >= w || (l % 11 == 0 && (frame / 20 + l) % 7 == 0)) continue;
                    f.put(x0 + bx + x, y0 + h - bh + y, Shade(l % 5 ? 0xFFFFD27A : neon, layer ? 1.0 : 0.7));
                }
            if (!(q >> 9 & 3) && bx + bw / 2 > 0 && bx + bw / 2 < w && bh + 3 < h) {
                f.rect(x0 + bx + bw / 2, y0 + h - bh - 2, 1, 2, body);
                if ((frame / 8 + i) % 3 == 0) f.put(x0 + bx + bw / 2, y0 + h - bh - 3, 0xFFFF4A5E);
            }
            bx += bw + (int)(q >> 12) % 2;
        }
    }
    int car = (frame + (int)(seed % 400)) % 400;
    if (car < w && h > 8) { f.put(x0 + car, y0 + 2 + (int)(seed % 3), 0xFFFFFFFF); if (car) f.put(x0 + car - 1, y0 + 2 + (int)(seed % 3), 0xFFFF3FA4); }
    for (int i = 0; i < w / 5; i++) {
        int rx = (int)(rnd((u32)i, 77) % (u32)w), ry = (int)((rnd((u32)i, 78) + (u32)frame * 2) % (u32)(h + 4)) - 2;
        for (int k = 0; k < 2; k++) if (ry + k >= 0 && ry + k < h) f.add(x0 + rx, y0 + ry + k, 0xFF8FB8FF, 70);
    }
}
// Digitaluhr mit der echten Zeit, 12 oder 24 Stunden wie in Windows eingestellt.
static int Clock(Fb& f, int right, int y) {
    static const char* const dig[] = {"####.##.##.####", ".#.##..#..#.###", "###..#####..###", "###..####..####", "#.##.####..#..#",
                                      "####..###..####", "####..####.####", "###..#..#..#..#", "####.#####.####", "####.####..####"};
    SYSTEMTIME t;
    GetLocalTime(&t);
    DWORD h24 = 1;
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ITIME | LOCALE_RETURN_NUMBER, (LPWSTR)&h24, sizeof h24 / sizeof(WCHAR));
    int h = h24 ? t.wHour : (t.wHour + 11) % 12 + 1;
    int v[] = {h / 10, h % 10, t.wMinute / 10, t.wMinute % 10};
    bool lead = v[0] || h24;
    int w = lead ? 21 : 17, x = right - w;
    f.rect(x, y, w, 9, 0xFF0D0A1A);
    int cx = x + 2;
    for (int i = 0; i < 4; i++) {
        if (i == 2) { if (t.wSecond % 2 == 0) { f.put(cx, y + 3, 0xFFFF4A5E); f.put(cx, y + 5, 0xFFFF4A5E); } cx += 2; }
        if (!i && !lead) continue;
        for (int k = 0; k < 15; k++) if (dig[v[i]][k] == '#') f.put(cx + k % 3, y + 2 + k / 3, 0xFFFF4A5E);
        cx += 4;
    }
    f.glow(x + w / 2.0, y + 4.5, w * 0.7, 9, 0xFFFF4A5E, 45);
    return w;
}
static void Frame1(Fb& f, int x, int y, int w, int h, u32 c) {
    f.rect(x, y, w, 1, c); f.rect(x, y + h - 1, w, 1, c); f.rect(x, y, 1, h, c); f.rect(x + w - 1, y, 1, h, c);
}

static void DrawBack(Fb& f, const Room& r, Size size, const Opts& o, const vector<View>& views, int frame) {
    const Theme& t = kThemes[r.lounge ? 4 : r.theme];
    u32 wall = HexColor(o.wall, t.wallCol), fcol = HexColor(o.floor, t.floorCol), neon = t.neon;
    int H = f.h, x = r.x, w = r.w, fh = size == Small ? 6 : size == Medium ? 15 : 20;
    int fy = H - fh;
    u32 seed = Hash(W(r.key));
    f.clip(x, x + w);
    for (int y = 0; y < fy; y++) f.rect(x, y, w, 1, Alpha(Shade(wall, 1.25 - 0.5 * y / fy), o.wallA));
    const Cell& tile = g_cells["FLOOR" + std::to_string(r.lounge ? 1 : t.floor)];
    for (int y = fy; y < H; y++)
        for (int i = 0; i < w; i++) {
            u32 g = g_atlas[(size_t)((tile.y + (y - fy) % 16) * g_atlasW + tile.x + i % 16)] & 255;
            // Nasser Glanz: der Boden spiegelt die Neonleiste
            f.put(x + i, y, Alpha(Mix(Shade(fcol, 0.25 + g / 300.0), neon, max(0.0, 0.28 - 0.035 * (y - fy))), max(o.wallA, 150)));
        }
    if (size == Small) {  // ganzer Hintergrund ist Fenster
        if (o.decor) Skyline(f, x + 1, 1, w - 2, fy, seed, neon, frame);
        if (r.lounge) { f.rect(x, fy, w, 1, neon); f.glow(x + w / 2.0, fy, w / 2.0, 5, neon, 70); }
        return;
    }
    if (o.decor) {
        int wx = x + (size == Medium ? 16 : 3), ww = w - (size == Medium ? 20 : 6), wy = size == Medium ? 10 : 3, wh = fy - 4 - wy;
        if (r.lounge) { wx = x + 22; ww = w - 44; }
        if (wh > 4 && ww > 8) {
            Skyline(f, wx, wy, ww, wh, seed, neon, frame);
            Frame1(f, wx - 1, wy - 1, ww + 2, wh + 2, 0xFF0D0A1A);
            for (int i = 34; i < ww - 8; i += 34) f.rect(wx + i, wy, 1, wh, 0xFF0D0A1A);
        }
    }
    f.rect(x, fy - 2, w, 1, 0xFF0D0A1A);
    f.rect(x, fy - 1, w, 1, (seed % 5 == 0 && frame % 90 < 3) ? Shade(neon, 0.4) : neon);  // manche Röhre flackert
    for (int i = 0; i < w; i++) for (int k = 1; k < 5; k++) { f.add(x + i, fy - 2 - k, neon, 60 - k * 13); f.add(x + i, fy - 1 + k, neon, 50 - k * 10); }
    if (r.lounge) {
        int pad = max(0, o.extraW) / 2;
        if (o.decor) {
            Spr(f, "SMALL_PAINTING", x + 4, 22);
            if (size == Large) { Spr(f, "WHITEBOARD", x + w / 2 - 13, 16); f.glow(x + w / 2.0, 10, 22, 12, 0xFFFF3FA4, 70); }
            Clock(f, x + w - 2, 2);
        }
        Spr(f, "SOFA_FRONT", x + (size == Medium ? 14 : 23) + pad, H - 4);
        if (size == Large) Spr(f, "SOFA_FRONT", x + 69 + pad, H - 4);
        if (o.decor) Spr(f, "PLANT_2", x + w - 17, H - 2);
        return;
    }
    if (o.decor) {
        if (size == Medium) {
            Spr(f, seed & 2 ? "PLANT" : "CACTUS", x + 1, H - 2);
        } else {
            for (auto& s : r.spots)
                if (s.view < 0) { Spr(f, "WHITEBOARD", x + s.x + 36, 17); Spr(f, "SMALL_PAINTING_2", x + s.x + 74, 18); }
            Spr(f, seed & 2 ? "PLANT" : "CACTUS", x + w - 17, H - 2);
            if (seed & 4) Spr(f, "HANGING_PLANT", x + 3, 14);
        }
    }
    (void)views;
}

static void DrawStation(Fb& f, const Room& r, const Spot& s, size_t idx, const View* v, Size size, const Opts& o, int frame, bool present) {
    int H = f.h, x = r.x + s.x;
    f.clip(r.x, r.x + r.w);
    bool on = v && present && (v->working || v->ask);
    string pc = on ? "PC_FRONT_ON_" + std::to_string(1 + (frame / 4) % 3) : "PC_FRONT_OFF";
    if (size == Medium) {
        bool pairNext = idx + 1 < r.spots.size();
        if (!s.flip) {  // linker Platz zeichnet den (gemeinsamen) Tisch
            Spr3(f, "DESK_FRONT", x + 12, H - 1, pairNext ? 43 : 28);
        }
        Spr(f, "WOODEN_CHAIR_SIDE", s.flip ? x + 5 : x, H - 2, s.flip);
        int px = s.flip ? x - 20 : x + 21;
        Spr(f, "PC_SIDE", px, H - 11, s.flip);
        if (on) {  // Holo-Bild schwebt zur Figur hin
            int gx = s.flip ? px + 9 : px + 1;
            for (int k = 0; k < 12; k++) {
                f.rect(gx, H - 29 + k, 5, 1, Alpha(0xFF1FB4DC, 190));
                if (k % 2 && (k + frame / 4) % 5) f.rect(gx + 1, H - 29 + k, 1 + (k * 3 + frame / 4) % 3, 1, k % 4 == 1 ? 0xFF9CF8FF : 0xFF53FF9A);
            }
            f.glow(gx + 2, H - 23, 14, 12, 0xFF22C8FF, 90);
        }
    } else if (size == Large) {
        Spr(f, "DESK_FRONT", x - 14, H - 7);
        Spr(f, pc.c_str(), x - 1, H - 17);
        if (on) f.glow(x + 8, H - 32, 22, 16, 0xFF22C8FF, 60);
        if (idx % 2 == 0) Spr(f, "COFFEE", x + 18, H - 19);
        if (!v || !present) Spr(f, "CUSHIONED_BENCH", x + 2, H - 1);
        if (o.labels && v && !v->s) {
            int tx = x + 34, tw = 72;
            const Agent& a = *v->a;
            int th = max(H - 16, 24);
            u32 nc = v->ask ? 0xFFFFB020 : kThemes[r.theme].neon;
            f.rect(tx - 2, 2, tw + 4, th, nc);
            f.rect(tx - 1, 3, tw + 2, th - 2, 0xFF0E0C20);
            for (int k = 4; k < th; k += 2) f.rect(tx - 1, k, tw + 2, 1, 0xFF14122C);
            f.glow(tx + tw / 2.0, th / 2.0, tw * 0.7, th, nc, 22);
            Text(f, tx + 1, 3, AgentName(a), Mix(nc, 0xFFFFFFFF, 0.45), tw - 2);
            wstring st = StatusText(a);
            u32 col = v->ask ? 0xFFFFC860 : a.st == St::Idle ? 0xFF7DFFB2 : 0xFFB4BEE6;
            // Status auf bis zu zwei Zeilen umbrechen
            wstring l1 = st, l2;
            if (MaskText(st).w > tw - 2) {
                size_t cut = st.size();
                while (cut > 1 && MaskText(st.substr(0, cut)).w > tw - 2) cut--;
                size_t sp = st.rfind(L' ', cut);
                if (sp != wstring::npos && sp > 3) { l1 = st.substr(0, sp); l2 = st.substr(sp + 1); }
                else { l1 = st.substr(0, cut); l2 = st.substr(cut); }
            }
            Text(f, tx + 1, 12, l1, col, tw - 2);
            if (!l2.empty() && H >= 40) Text(f, tx + 1, 20, l2, col, tw - 2);
        }
    }
}

static void DrawSmallDesk(Fb& f, const Room& r, const Opts& o, const vector<View>& views, const std::map<string, Person>& people, int frame) {
    int H = f.h;
    f.clip(r.x, r.x + r.w);
    u32 neon = kThemes[r.theme].neon;
    f.rect(r.x, H - 4, r.w, 1, neon);
    f.rect(r.x, H - 3, r.w, 3, 0xFF1B1D33);
    for (int i = 0; i < r.w; i++) { f.add(r.x + i, H - 5, neon, 50); f.add(r.x + i, H - 3, neon, 45); }
    for (auto& s : r.spots) {
        if (s.view < 0) continue;
        const View& v = views[(size_t)s.view];
        auto it = people.find(s.key);
        bool here = it != people.end() && !it->second.walking;
        int x = r.x + s.x + 3;
        if (here && v.reading) {  // liest vom Blatt, kein Laptop
            int up = (frame / 12) % 3 == 0;
            f.rect(x, H - 7 - up, 10, 5, 0xFF12506E);
            f.rect(x + 1, H - 6 - up, 7, 1, 0xFF8CF6FF);
            f.rect(x + 1, H - 4 - up, 5, 1, 0xFF8CF6FF);
        }
        else if (here && (v.working || v.ask)) {  // Laptop von hinten, Logo in der Farbe der Tätigkeit
            u32 logo = v.ask ? 0xFFFFB020 : v.s ? 0xFFB58CFF : neon;
            f.rect(x, H - 7, 10, 4, 0xFF2B3050);
            f.rect(x, H - 7, 10, 1, 0xFF5A6494);
            f.rect(x + 4, H - 6, 2, 2, (frame / 3) % 4 ? logo : Shade(logo, 0.7));
            f.rect(x - 1, H - 3, 12, 1, 0xFF0D0A1A);
        } else f.rect(x, H - 4, 10, 1, 0xFF5A6494);
        if (o.ctx && !v.s) DrawCtx(f, *v.a, x - 1, H - 1, 12);
    }
    if (r.more) Text(f, r.x + r.w - 9, 0, L"+" + std::to_wstring(r.more), 0xFFFFFFFF, 9);
}

static void DrawPerson(Fb& f, const View* v, const Person& p, Size size, int frame, ull now, const Opts& o) {
    int H = f.h, x = (int)lround(p.x);
    Cell c = g_cells["CHAR" + std::to_string(p.pal)];
    Fx fx;
    if (p.dying) { fx.matrix = min(1.0, (double)(now - p.dieMs) / 450); fx.out = true; }
    else if (now < p.bornMs + 450) fx.matrix = (double)(now - p.bornMs) / 450;
    if (v) {
        bool blink = (frame / 5) % 2;
        fx.visor = v->ask ? (blink ? 0xFFFFB020 : 0xFFFF6A1A) : v->reading ? 0xFFB98CFF : v->working ? 0xFF22E6FF : v->done ? 0xFF53FF9A : 0xFF3E4C78;
        if (v->working && !v->reading && (frame / 9) % 6 == 0) fx.visor = 0xFF8CF6FF;
    }
    if (p.walking) {
        static const int walk[] = {0, 1, 2, 1};
        int k = walk[(frame / 2) % 4];
        Blit(f, c, k * 16, 64, 16, 32, x, size == Small ? H - 30 : H - 33, p.left, fx);
        return;
    }
    if (!v) {  // geht gerade: in der letzten Haltung auflösen
        switch (p.pose) {
            case Pose::SeatSmall: Blit(f, c, 48, 7, 16, H - 4, x, 0, false, fx); break;
            case Pose::SeatSide: Blit(f, c, 48, 64, 16, 32, x, H - 34, p.flip, fx); break;
            case Pose::SeatDesk: Blit(f, c, 48, 32, 16, 32, x, H - 26, false, fx); break;
            case Pose::Sofa: Blit(f, c, 48, 0, 16, 32, x, H - 38, false, fx); break;
            case Pose::Stand: Blit(f, c, 16, 0, 16, 32, x, H - 33, false, fx); break;
        }
        return;
    }
    int k = CharFrame(*v, p.pose, frame);
    int top = 0;  // Oberkante des Kopfes, für Blasen
    switch (p.pose) {
        case Pose::SeatSmall: {
            int bob = v->working && !v->reading && (frame / 6) % 4 == 0;
            Blit(f, c, k * 16, 7, 16, H - 4, x, bob, false, fx);
            break;
        }
        case Pose::SeatSide: Blit(f, c, k * 16, 64, 16, 32, x, H - 34, p.flip, fx); top = H - 31; break;
        case Pose::SeatDesk: Blit(f, c, k * 16, 32, 16, 32, x, H - 26, false, fx); top = H - 24; break;
        case Pose::Sofa: Blit(f, c, k * 16, 0, 16, 32, x, H - 38, false, fx); top = H - 32; break;
        case Pose::Stand: Blit(f, c, k * 16, 0, 16, 32, x, H - 33, false, fx); top = H - 31; break;
    }
    if (p.dying) return;
    if (p.pose != Pose::SeatDesk && (v->working || v->ask || v->done))
        f.glow(x + 8 + (p.pose == Pose::SeatSide ? (p.flip ? -4 : 4) : 0), size == Small ? 9 : top + 10, size == Small ? 10 : 11, size == Small ? 4 : 6, fx.visor, size == Small ? 34 : 50);
    char b = v->question ? '?' : v->ask ? '!' : v->done ? 'v' : 0;
    if (!b && size != Small && !v->s && v->a->st == St::Thinking) b = 't';
    if (size == Small) {
        if (b) Bubble(f, x + 9, 1, b, frame, true);
    } else if (b) Bubble(f, p.pose == Pose::SeatDesk ? x + 14 : x + (p.flip ? -4 : 9), max(0, top - 11), b, frame, false);
    if (!b && !v->working && v->a->st == St::Idle && now > v->a->stMs + 60000 && p.pose != Pose::SeatDesk) {
        int z = (frame / 6) % 6;
        int zx = x + 12 + z / 3, zy = max(0, (size == Small ? 6 : top + 2) - z);
        if (z < 5) Pattern(f, zx, zy, 0xFFBFD4FF, {"###", " # ", "###"});
    }
    if (o.ctx && !v->s && size != Small) DrawCtx(f, *v->a, x + 1, H - 1, 14);
}

static bool PetStep(Office::Pet& p, int lo, int hi, ull now, double dt) {
    if (hi <= lo) return false;
    p.x = min((double)hi, p.x);  // der Raum ist geschrumpft
    p.target = min((double)hi, max((double)lo, p.target));
    if (fabs(p.x - p.target) > 1) {
        p.left = p.target < p.x;
        p.x += (p.left ? -1 : 1) * min(32 * dt, fabs(p.x - p.target));
        p.nextMs = now + 3000 + (ull)(rand() % 12000);
        return true;
    }
    if (now > p.nextMs) p.target = lo + rand() % (hi - lo + 1);
    return false;
}

// Räume wachsen und schrumpfen weich, statt zu springen. Verschwundene Räume bleiben dafür
// kurz leer stehen, und geschrumpft wird erst, wenn die Figur ganz weg ist.
static int AnimateRooms(Office& of, vector<Room>& rooms, Size size, const Opts& o, double dt, ull now, ull keep) {
    of.resizing = false;
    if (of.anims.empty()) {  // neu gestartet oder umgestellt: ohne Animation
        for (auto& r : rooms) of.anims[r.key] = {(double)r.w, (double)r.w, (double)r.w, 0, r};
    }
    std::set<string> seated, hold, alive;
    for (auto& r : rooms) { alive.insert(r.key); for (auto& s : r.spots) if (s.view >= 0) seated.insert(s.key); }
    for (auto& p : of.people) if (!seated.count(p.first)) hold.insert(p.second.place);
    for (size_t i = 0; i < of.order.size(); i++) {
        if (alive.count(of.order[i])) continue;
        Office::Anim& ga = of.anims[of.order[i]];
        if (!ga.goneMs) ga.goneMs = now;
        Room g = ga.last;
        g.views.clear();
        g.more = 0;
        g.ask = false;
        for (auto& s : g.spots) { s.view = -1; s.key.clear(); }
        size_t at = 0;  // hinter dem Raum, der auch vorher links davon lag
        if (i) for (size_t k = 0; k < rooms.size(); k++) if (rooms[k].key == of.order[i - 1]) at = k + 1;
        rooms.insert(rooms.begin() + (int)min(at, rooms.size()), g);
    }
    for (auto& r : rooms) {
        Office::Anim& a = of.anims[r.key];
        if (alive.count(r.key)) a.goneMs = 0;
        double want = a.goneMs ? now < a.goneMs + keep ? a.last.w : 0 : r.w;
        if (a.w != want) {
            r.moving = of.resizing = true;
            if (a.w < want || !hold.count(r.key)) {
                if (a.to != want) { a.from = a.w; a.to = want; a.t = 0; }
                a.t = min(1.0, a.t + min(dt, 0.1) / 0.6);  // 0,6 Sekunden, weich an und aus
                a.w = a.t >= 1 ? want : a.from + (a.to - a.from) * a.t * a.t * (3 - 2 * a.t);
                if (a.t >= 1) a.to = -1;
            }
        }
        if (a.w <= want) a.last = r;
        else if (want > 0)  // die alten Tische bleiben stehen, bis die Wand sie erreicht
            for (size_t i = r.spots.size(); i < a.last.spots.size(); i++) {
                Spot s = a.last.spots[i];
                if (!r.spots.empty() && s.x <= r.spots.back().x) continue;
                s.view = -1;
                s.key.clear();
                r.spots.push_back(s);
            }
        r.w = max(alive.count(r.key) ? 1 : 0, (int)lround(a.w));
    }
    std::erase_if(rooms, [&](const Room& r) {
        if (alive.count(r.key) ? r.w > 0 : of.anims[r.key].w > 0.5) return false;
        if (!alive.count(r.key)) { of.anims.erase(r.key); of.seats.erase(r.key); }
        return true;
    });
    of.order.clear();
    int x = 0, gap = 0;
    for (auto& r : rooms) {
        of.order.push_back(r.key);
        r.x = x;
        gap = r.w < 12 ? o.gap * r.w / 12 : o.gap;
        x += r.w + gap;
    }
    if (of.resizing) of.lively = true;
    return rooms.empty() ? 0 : x - gap;
}

// Zeichnet das ganze Büro. availArt = Platz in Kunstpixeln; liefert die Breite.
static int RenderOffice(Office& of, const vector<Agent>& agents, Size size, int H, const Opts& o, ull now, double dt) {
    vector<View> views;
    for (auto& a : agents) {
        bool ask = a.st == St::Permission || a.st == St::Question;
        bool working = a.st == St::Tool || a.st == St::Thinking;
        views.push_back({a.sid, &a, nullptr, working, a.st == St::Tool && IsReading(a.tool), ask, a.st == St::Question,
                         a.st == St::Idle && a.doneMs && now < a.doneMs + (ull)o.doneMs});
        if (o.subs)
            for (auto& s : a.subs) views.push_back({a.sid + "/" + s.id, &a, &s, !s.perm, IsReading(s.tool), s.perm, false, false});
    }
    vector<Room> rooms;
    string layout;
    for (int v : {(int)size, H, o.extraW, o.gap, (int)o.decor, (int)o.labels, (int)o.byAgent, (int)o.lounge, o.maxPeople}) layout += std::to_string(v) + ",";
    if (of.layoutKey != layout) { of.layoutKey = layout; of.anims.clear(); of.order.clear(); of.seats.clear(); }
    ull keep = agents.empty() && !o.showEmpty ? 0 : (ull)o.seatMs;
    int total = BuildRooms(agents, views, size, o, now, rooms, &of.seats, keep);
    auto empty = [&](const std::pair<const string, Office::Anim>& a) {  // gerade leerer Raum, der noch stehen bleibt
        for (auto& r : rooms) if (r.key == a.first) return false;
        return !a.second.goneMs || now < a.second.goneMs + keep;
    };
    if (keep && of.avail) {  // wird es eng, gehen freie Plätze sofort
        int need = total + UsageWidth(size, o);
        for (auto& a : of.anims) if (empty(a)) need += a.second.last.w + o.gap;
        if (need > of.avail) { keep = 0; total = BuildRooms(agents, views, size, o, now, rooms, &of.seats, 0); }
    }
    if (keep && size == Small && rooms.size() == 1 && rooms[0].lounge)  // das Haustierzimmer wartet, bis der letzte Raum zu ist
        for (auto& a : of.anims) if (a.first != "lounge" && empty(a)) { rooms.clear(); break; }
    of.hits.clear();
    of.lively = false;
    total = AnimateRooms(of, rooms, size, o, dt, now, keep);
    // Die Figuren tippen gleich schnell, auch wenn mehr Bilder je Sekunde kommen.
    of.frameAcc += dt;
    if (of.frameAcc >= 1 / 14.0 || !of.frame) { of.frame++; of.frameAcc = 0; }
    if (!total) { of.fb.init(0, 0); of.people.clear(); return 0; }
    int uw = UsageWidth(size, o);
    of.fb.init(total + uw, H);
    Fb& f = of.fb;
    int frame = of.frame;

    // Figuren ihren Plätzen zuordnen; wer den Platz wechselt, läuft hin.
    for (auto& p : of.people) p.second.seen = false;
    std::set<int> used;
    for (auto& p : of.people) used.insert(p.second.pal);
    for (auto& r : rooms)
        for (auto& s : r.spots) {
            if (s.view < 0) continue;
            const View& v = views[(size_t)s.view];
            bool fresh = !of.people.count(s.key);
            Person& p = of.people[s.key];
            p.seen = true;
            p.dying = false;
            double tx = r.x + s.x;
            string place = r.lounge ? "lounge" : r.key;
            if (fresh) {
                p.bornMs = now;
                p.x = tx;
                p.rel = s.x;
                auto parent = of.people.find(v.a->sid);
                if (v.s && parent != of.people.end()) p.pal = parent->second.pal;  // Subagenten sehen aus wie ihr Chef
                else {
                    p.pal = (int)(Hash(W(s.key)) % kCast);
                    for (int i = 0; i < kCast && used.count(p.pal); i++) p.pal = (p.pal + 1) % kCast;
                }
                used.insert(p.pal);
            } else if (p.place != place && size != Small) p.walking = true;
            else if (!p.walking) {
                if (p.place != place) p.rel = s.x;
                if (fabs(p.rel - s.x) > 1) {  // Platz im selben Raum gewechselt
                    if (size == Small) { p.rel += (p.rel < s.x ? 1 : -1) * min(60 * dt, fabs(p.rel - s.x)); of.lively = of.resizing = true; }
                    else p.walking = true;
                } else p.rel = s.x;
                p.x = r.x + p.rel;
            }
            p.place = place;
            p.target = tx;
            p.pose = s.pose;
            p.flip = s.flip;
            if (p.walking) {
                double d = p.target - p.x, step = 48 * dt;
                p.left = d < 0;
                if (fabs(d) <= step) { p.x = p.target; p.rel = s.x; p.walking = false; } else p.x += d < 0 ? -step : step;
            }
            if (p.walking || v.working || v.ask || now < p.bornMs + 500) of.lively = true;
            of.hits.push_back({(int)p.x, (int)p.x + 16, v.a->sid, r.key});
        }
    for (auto it = of.people.begin(); it != of.people.end();) {
        Person& p = it->second;
        const Room* home = nullptr;
        for (auto& r : rooms) if ((r.lounge ? "lounge" : r.key) == p.place) home = &r;
        if (!p.seen && !p.dying) { p.dying = true; p.dieMs = now; if (p.walking && home) p.rel = p.x - home->x; p.walking = false; }
        if (p.dying && home) p.x = home->x + p.rel;
        if (p.dying) of.lively = true;
        if (p.dying && now > p.dieMs + 450) it = of.people.erase(it); else ++it;
    }

    for (auto& r : rooms) {
        DrawBack(f, r, size, o, views, frame);
        if (!r.lounge && size != Small)
            for (size_t i = 0; i < r.spots.size(); i++) {
                const View* v = r.spots[i].view < 0 ? nullptr : &views[(size_t)r.spots[i].view];
                bool present = v && !of.people[v->key].walking;
                // Wer im Pausenraum ist, lässt seinen Platz leer zurück.
                DrawStation(f, r, r.spots[i], i, v, size, o, frame, present);
            }
        of.hits.push_back({r.x, r.x + r.w, "", r.key});
    }
    if (o.labels && size == Medium)
        for (auto& r : rooms) {
            if (r.lounge || H < 38 || r.w < 24) continue;
            f.clip(r.x, r.x + r.w);
            Text(f, r.x + 3, 0, r.label, Mix(kThemes[r.theme].neon, 0xFFFFFFFF, 0.4), r.w - 6);
        }
    f.clip(0, f.w);
    auto draw = [&](bool walking) {
        for (auto& kv : of.people) {
            if (kv.second.walking != walking) continue;
            const View* v = nullptr;
            for (auto& x : views) if (x.key == kv.first) v = &x;
            f.clip(0, f.w);
            if (!walking) for (auto& r : rooms) if (r.moving && (r.lounge ? "lounge" : r.key) == kv.second.place) f.clip(r.x, r.x + r.w);
            DrawPerson(f, v, kv.second, size, frame, now, o);
        }
    };
    draw(false);
    f.clip(0, f.w);
    if (size == Small) for (auto& r : rooms) if (!r.lounge) DrawSmallDesk(f, r, o, views, of.people, frame);
    for (auto& r : rooms) {
        f.clip(r.x, r.x + r.w);
        if (r.lounge && size == Large) { Spr(f, "COFFEE_TABLE", r.x + 48 + max(0, o.extraW) / 2 - 2, H + 9); Spr(f, "COFFEE", r.x + 58 + max(0, o.extraW) / 2, H - 8); }
        if (r.more && size != Small) Text(f, r.x + r.w - 12, H - 12, L"+" + std::to_wstring(r.more), 0xFFFFFFFF, 12);
    }
    draw(true);  // wer läuft, läuft vor den Möbeln vorbei
    f.clip(0, f.w);
    if (of.frame == 1)
        for (int i = 0; i < 5; i++) of.pets[i].x = of.pets[i].target = 10 + i * max(12, (total - 40) / 5);
    if (o.pet != L"none") {
        const Room* home = nullptr;
        for (auto& r : rooms) if (r.lounge) home = &r;
        for (int i = 0; i < (int)std::size(kPets); i++) {
            if (o.pet != L"all" && o.pet != kPets[i].first) continue;
            if (size == Small && (!home || (o.pet == L"all" && i != (int)(now / 20000 % std::size(kPets))))) continue;
            Office::Pet& p = of.pets[i];
            const Cell& c = C(kPets[i].second);
            bool moves = size == Small ? PetStep(p, home->x - 2, home->x + home->w - 18, now, dt) : PetStep(p, 2, total - 30, now, dt);
            if (moves) of.lively = true;
            // Blatt: obere Reihe 6 x 16 px (3 Lauf-, 3 Ruhebilder), untere Reihe 3 x 32 px Seitenansicht
            int hover = i == 2 && size != Small ? 2 + (frame / 6) % 2 : 0;
            if (size == Small) Blit(f, c, 48 + (frame / 8 % 3) * 16, 8, 16, 24, (int)p.x + 2, H - 24);
            else if (moves) Blit(f, c, (frame / 2 % 3) * 32, 64, 32, 32, (int)p.x, H - 32 - hover, p.left);
            else Blit(f, c, 48 + (frame / 8 % 3) * 16, 0, 16, 32, (int)p.x + 8, H - 32 - hover);
        }
    }
    for (auto& r : rooms) {
        f.clip(r.x, r.x + r.w);
        bool pulse = r.ask && o.pulse;
        if (pulse || o.border) {
            u32 c = o.borderCol;
            if (pulse) c = (frame / 5) % 2 ? 0xFFFFB020 : 0xFF8A3A10;
            f.rect(r.x, 0, r.w, 1, c); f.rect(r.x, H - 1, size == Small || !o.ctx ? 1 : 1, 1, c);
            f.rect(r.x, 0, 1, H, c); f.rect(r.x + r.w - 1, 0, 1, H, c);
            if (pulse) f.rect(r.x, H - 1, r.w, 1, c);
        }
    }
    f.clip(0, f.w);
    if (uw) {
        int ux = total + o.gap;
        DrawUsage(f, ux, uw - o.gap, size, frame);
        Frame1(f, ux, 0, uw - o.gap, H, o.border ? o.borderCol : 0xFF2A2850);
        f.clip(0, f.w);
        of.hits.push_back({ux, ux + uw - o.gap, "", "usage"});
    }
    return total + uw;
}

// Vergrößert das Bild auf Bildschirmpixel und rundet die Außenecken.
static void Upscale(const Fb& f, int scale, int srcX, u32* dst, int dw, int dh, int radius) {
    for (int y = 0; y < dh; y++) {
        int sy = min(f.h - 1, y / scale);
        for (int x = 0; x < dw; x++) {
            int sx = srcX + x / scale;
            dst[y * dw + x] = sx >= 0 && sx < f.w ? f.p[(size_t)(sy * f.w + sx)] : 0;
        }
    }
    radius = min(radius, min(dw, dh) / 2);
    for (int y = 0; y < radius; y++)
        for (int x = 0; x < radius; x++) {
            double d = radius - hypot(radius - x - 0.5, radius - y - 0.5) + 0.5;
            if (d >= 1) continue;
            int a = d <= 0 ? 0 : (int)(d * 255);
            for (int k = 0; k < 4; k++) {
                u32& p = dst[(k & 1 ? dh - 1 - y : y) * dw + (k & 2 ? dw - 1 - x : x)];
                u32 r = 0;
                for (int s = 0; s < 32; s += 8) r |= (p >> s & 255) * (u32)a / 255 << s;
                p = r;
            }
        }
}
static int ScaleFor(Size s, int h) {
    int f = I(L"pixelScale");
    if (f > 0) return min(f, max(1, h / 18));
    return max(1, h / (s == Small ? 20 : 32));
}
