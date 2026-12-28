// pad_view.h - внешний вид и касания CerroPad. Размеры в логических точках.
// Элементы управления регистрируют зону касания там же, где рисуются: рисунок и нажатие не расходятся.
#pragma once
static const float kMinR = .035f, kMaxR = .28f, kMinS = .4f, kMaxS = 4.f, kMinO = .25f, kMaxO = .95f;
enum { Z_BLOCK = 1, Z_HANDLE, Z_NEW, Z_DROP, Z_PREV, Z_NEXT, Z_OPAC, Z_EDIT, Z_HIDE, Z_HUB, Z_OFF, Z_DONE, Z_GRIP, Z_HOLD, Z_LATCH, Z_SIZE, Z_SENS, Z_DEL, Z_CLOSE,
       Z_TAB_GAME = 20, Z_TAB_PAD, Z_BRIGHT, Z_VOL, Z_PERF, Z_MON, Z_TEMP, Z_FIT, Z_ROT, Z_KB,
       Z_ADD = 30, Z_SLOT = 40, Z_ESC = 50, Z_ALTENT, Z_SHOT, Z_KILLGAME, Z_HZ = 60, Z_CHIP = 100, Z_KEY = 1000 };
struct Zone { int id; R r; }; static std::vector<Zone> g_zones;
static Spring g_hotS, g_inspS, g_fadeS; static int g_hot = 0, g_ui = 0; static UINT32 g_uiPtr = 0, g_dragPtr = 0; static float g_ox, g_oy, g_ux, g_uy, g_tx = 0, g_ty = 0; static bool g_moved = false; static double g_sure = 0, g_killSure = 0, g_shotAt = 0; static R g_opacR, g_sizeR, g_sensR, g_brightR, g_volR, g_panel;
static int g_keys[128], g_nkeys = 0; static bool g_holeRight = false;
static struct { int bright = 80, vol = 70, hz = 120, perf = 0, mon = 0, temp = 0, fit = 0, rot = 0; double at = -9; } g_gs;
static void RefreshGameState(bool force = false) {
#ifdef CUI_SHOT
    if (g_gs.at < 0) { g_gs = { 82, 65, 120, 1, 1, 80, 0, 1, 1 }; } (void)force; return;
#endif
    if (!force && now() - g_gs.at < .4) return;
    g_gs.at = now();
    int b = pgame::getBright(); if (b >= 0) g_gs.bright = b;
    int v = pgame::getVol(); if (v >= 0) g_gs.vol = v;
    g_gs.hz = pgame::getHz();
    g_gs.perf = (int)regGet(L"GameMode", 0);
    g_gs.mon = (int)regGet(L"TempOverlay", 0);
    g_gs.temp = pgame::getCpuTemp();
    int hf = (int)regGet(L"HubFit", 0); g_gs.fit = hf > 0 ? hf - 1 : 0;
    g_gs.rot = (int)regGet(L"RotLock", 0);
}

static ID2D1PathGeometry* Cross() {   // крестовина единичного размера со скруглёнными углами
    ID2D1PathGeometry* g = nullptr; ID2D1GeometrySink* s = nullptr; const float t = .34f; const D2D1_POINT_2F p[12] = { { -t, -1 }, { t, -1 }, { t, -t }, { 1, -t }, { 1, t }, { t, t }, { t, 1 }, { -t, 1 }, { -t, t }, { -1, t }, { -1, -t }, { -t, -t } };
    if (FAILED(g_d2d->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return g;
    auto to = [](D2D1_POINT_2F a, D2D1_POINT_2F b, float d) { float x = b.x - a.x, y = b.y - a.y, l = std::sqrt(x * x + y * y); return D2D1_POINT_2F{ a.x + x / l * d, a.y + y / l * d }; };
    for (int i = 0; i < 12; i++) { float d = i % 3 == 2 ? .08f : .16f; auto a = to(p[i], p[(i + 11) % 12], d), b = to(p[i], p[(i + 1) % 12], d); if (!i) s->BeginFigure(a, D2D1_FIGURE_BEGIN_FILLED); else s->AddLine(a); s->AddQuadraticBezier({ p[i], b }); }
    s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); s->Release(); return g;
}
static std::wstring KeyCap(int vk) {   // подпись клавиши в редакторе
    switch (vk) { case 0: return TR(L"None", L"Нет"); case -1: return TR(L"LMB", L"ЛКМ"); case -2: return TR(L"RMB", L"ПКМ"); case -3: return TR(L"MMB", L"СКМ"); case -4: return TR(L"Wheel ↑", L"Колесо ↑"); case -5: return TR(L"Wheel ↓", L"Колесо ↓"); case VK_UP: return L"↑"; case VK_DOWN: return L"↓"; case VK_LEFT: return L"←"; case VK_RIGHT: return L"→";
    case VK_SPACE: return TR(L"Space", L"Пробел"); case VK_LSHIFT: case VK_RSHIFT: return L"Shift"; case VK_LCONTROL: case VK_RCONTROL: return L"Ctrl"; case VK_LMENU: return L"Alt"; case VK_TAB: return L"Tab"; case VK_ESCAPE: return L"Esc"; case VK_RETURN: return L"Enter"; case VK_BACK: return L"Bksp"; case VK_CAPITAL: return L"Caps"; case VK_INSERT: return L"Ins"; case VK_DELETE: return L"Del"; case VK_HOME: return L"Home"; case VK_END: return L"End"; case VK_PRIOR: return L"PgUp"; case VK_NEXT: return L"PgDn"; }
    return KeyLabel(vk);
}
static R HudRect() { HWND h = FindWindowW(L"CerroTemps", nullptr); RECT r; return h && IsWindowVisible(h) && GetWindowRect(h, &r) ? R{ r.left / g_sc, r.top / g_sc, (r.right - r.left) / g_sc, (r.bottom - r.top) / g_sc } : R{}; }
static void Layout() { static double at = -9; if (now() - at > 2) { at = now(); DEVMODEW d = {}; d.dmSize = sizeof(d); g_holeRight = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) && d.dmDisplayOrientation == DMDO_90; } }

// ---- кнопки, стики, крестовина ----
static void Fit(const std::wstring& s, float x, float y, float room, float size, C c, int weight = 600) { float w = K.width(s, Text, size, weight); if (w > room) size = std::max(8.f, std::floor(size * room / w * 2) / 2); K.text(s, { x - room, y - size, room * 2, size * 2 }, Text, size, weight, c, Center); }
static bool Arrowish(const Control& c) { return (c.dir[0] == VK_UP || c.dir[0] == 'W') && (c.dir[2] == VK_LEFT || c.dir[2] == 'A'); }
static void DrawControl(const Control& c, bool sel) {
    float x = c.nx * W, y = c.ny * H, r = Rad(c), o = g_edit ? std::max(.8f, g_op) : g_op, p = c.press.x; C line = fade(White, .3f * o), body = hex(0x0A0A0B, .46f * o); K.disc(x, y, r + 6, fade(Black, .007f));   // невидимый запас вокруг для пальца
    if (c.type == BUTTON) {
        K.disc(x, y, r, mix(body, fade(T1, .94f * o), p)); K.circle(x, y, r - .7f, mix(line, fade(T1, o), p), 1.4f); C t = mix(fade(T1, .94f * o), OnT, p); std::wstring k = KeyCap(c.vk); bool two = g_edit && _wcsicmp(c.label.c_str(), KeyLabel(c.vk).c_str());
        Fit(two ? c.label : (c.label.empty() ? k : c.label), x, y - (two ? r * .16f : 0), r * 1.5f, std::clamp(r * .44f, 11.f, 21.f), t); if (two) Fit(k, x, y + r * .36f, r * 1.2f, std::clamp(r * .3f, 9.f, 13.f), fade(T2, .95f), 500);
        if (c.toggle) K.disc(x, y - r + 8, 2.4f, mix(fade(T1, .7f * o), OnT, p));
    } else if (c.type == STICK) {
        K.disc(x, y, r, fade(body, .8f)); K.circle(x, y, r - .7f, mix(line, fade(T1, .75f * o), p), 1.4f); for (int i = 0; i < 4; i++) { static const int dx[] = { 0, 0, -1, 1 }, dy[] = { -1, 1, 0, 0 }; float q = r * .83f, s = r * .055f, a = x + dx[i] * q, b = y + dy[i] * q; C k = fade(T1, (c.down[i] ? .95f : .34f) * o); if (dx[i]) K.chevron(a, b, s, dx[i], k, 1.8f); else { K.line(a - s, b - dy[i] * s * .45f, a, b + dy[i] * s * .55f, k, 1.8f); K.line(a, b + dy[i] * s * .55f, a + s, b - dy[i] * s * .45f, k, 1.8f); } }
        float kx = x + c.kx.x * r * .56f, ky = y + c.ky.x * r * .56f, kr = r * .4f; K.disc(kx, ky, kr, mix(fade(hex(0x5A5A60), .8f * o), fade(T1, .94f * o), p)); K.circle(kx, ky, kr - .7f, fade(White, .5f * o), 1.4f); if (c.down[4]) K.circle(x, y, r + 3, fade(T1, .8f * o), 2);
    } else if (c.type == DPAD) {
        D2D1_MATRIX_3X2_F m; K.rt->GetTransform(&m); float s = r * .94f; auto z = D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(x, y) * *D2D1::Matrix3x2F::ReinterpretBaseType(&m); K.disc(x, y, r, fade(Black, .007f)); K.rt->SetTransform(z); if (g_cross) { K.rt->FillGeometry(g_cross, K.ink(body)); K.rt->DrawGeometry(g_cross, K.ink(line), 1.4f / s); } K.rt->SetTransform(m); bool arrows = Arrowish(c);
        static const int dx[] = { 0, 0, -1, 1 }, dy[] = { -1, 1, 0, 0 }; for (int i = 0; i < 4; i++) { float q = s * .66f, a = x + dx[i] * q, b = y + dy[i] * q, h = s * .29f; if (c.down[i]) K.box({ a - h, b - h, 2 * h, 2 * h }, h * .45f, fade(T1, .94f * o)); C k = c.down[i] ? OnT : fade(T1, .92f * o); if (!arrows || g_edit) { Fit(KeyCap(c.dir[i]), a, b, h * 1.9f, std::clamp(h, 10.f, 17.f), k); continue; } float t = s * .1f; if (dx[i]) K.chevron(a, b, t, dx[i], k, 2); else { K.line(a - t, b - dy[i] * t * .45f, a, b + dy[i] * t * .55f, k, 2); K.line(a, b + dy[i] * t * .55f, a + t, b - dy[i] * t * .45f, k, 2); } }
    } else {
        K.disc(x, y, r, fade(White, g_edit ? .06f : .012f + .02f * o + .03f * p * o)); K.circle(x, y, r - .7f, fade(White, g_edit ? .34f : (.1f + .16f * p) * o), g_edit ? 1.4f : 1.f); if (g_edit) { K.glyph(0xE7C2, x, y - 10, 24, fade(T1, .85f)); K.text(TR(L"Camera", L"Камера"), { x - r, y + 10, 2 * r, 20 }, Text, 13, 500, T2, Center); }
    }
    if (sel) K.circle(x, y, r + 5, T1, 2.4f);
}

// ---- части панелей ----
static bool Hot(int id) { return g_hot == id; }
static void Reg(int id, const R& r, bool live = true) { if (live) g_zones.push_back({ id, r }); }
static void Btn(int id, const R& q, const std::wstring& s, wchar_t g, int style, float a, bool live, float size = 15) {   // style: 0 обычная, 1 выбранная, 2 опасная
    Reg(id, q, live); R r = Hot(id) ? q.scaled(1 - .04f * g_hotS.x) : q; C c = style == 1 ? OnT : style == 2 ? Red : T1; K.box(r, 12, style == 1 ? fade(T1, a) : fade(White, (.085f + (Hot(id) ? .08f * g_hotS.x : 0)) * a));
    if (s.empty()) { K.glyph(g, r.cx(), r.cy(), 18, fade(c, a)); return; } if (!g) { K.text(s, r.in(8, 0), Text, size, 600, fade(c, a), Center); return; } float w = std::min(K.width(s, Text, size, 600), r.w - 46), x = r.cx() - (w + 26) / 2; K.glyph(g, x + 8, r.cy(), 16, fade(c, a)); K.text(s, { x + 26, r.y, w + 4, r.h }, Text, size, 600, fade(c, a));
}
static void Slide(int id, R& keep, const R& r, PCWSTR name, const std::wstring& val, float t, float a, bool live) { K.text(name, { r.x, r.y, r.w, 20 }, Text, 13, 500, fade(T2, a)); K.text(val, { r.x, r.y, r.w, 20 }, Text, 13, 600, fade(T1, a), Right); keep = { r.x, r.y + 20, r.w, 32 }; Reg(id, keep.in(-6, -2), live); if (a > .5f) K.slider(keep, t); }
static void Panel(const R& r, float a, bool live) { Reg(Z_BLOCK, r, live); K.box(r.in(-1), 23, fade(Black, .3f * a)); K.box(r, 22, fade(hex(0x121214), .97f * a)); K.ring(r.in(.5f), 22, fade(White, .11f * a)); }

static void DrawMenu() {
    float hy = std::clamp(g_hy * H, 60.f, H - 60), t = g_menuS.x;
    if (g_editS.x < .98f) { float a = 1 - g_editS.x, x = g_right ? W - 9 : 5; R z = { g_right ? W - 24 : 0, hy - 46, 24, 92 }; K.fill(z, fade(Black, .007f)); K.box({ x - 1, hy - 25, 6, 50 }, 3, fade(Black, .35f * a)); K.box({ x, hy - 24, 4, 48 }, 2, fade(T1, (g_hidden && !g_menu ? .42f : .62f + .38f * t) * a)); Reg(Z_HANDLE, z, !g_edit); }
    if (t < .004f) return; bool live = g_menu; float a = smooth(t), w = 340;
    const int per = 8; int n = (int)g_profs.size() + 1, pages = (n + per - 1) / per; g_page = std::clamp(g_page, 0, pages - 1); int from = g_page * per, cnt = std::min(per, n - from), rows = (cnt + 1) / 2;
    float h = g_mtab == 0 ? 494.f : (14 + 38 + 12 + 30 + rows * 46 + 6 + 50 + 10 + 44 + 8 + 44 + 14);
    bool hole = g_right == g_holeRight && W > H; float x0 = hole ? 66 : 20;
    R p = { g_right ? W - x0 - w : x0, std::clamp(hy - 84, 14.f, std::max(14.f, H - h - 14)), w, h };
    R hud = HudRect(); if (hud.w > 0 && hud.x < p.r() && hud.r() > p.x && hud.y < p.b() && hud.b() > p.y && hud.b() + 8 + h < H - 8) p.y = hud.b() + 8;
    p.x += (1 - t) * (g_right ? 60 : -60);
    Panel(p, a, live); float x = p.x + 14, y = p.y + 14, iw = w - 28;
    // Переключатель вкладок: Игра | Кнопки
    R seg = { x, y, iw, 38 }; K.box(seg, 12, fade(White, .06f * a));
    R t0 = { seg.x + 3, seg.y + 3, seg.w / 2 - 3, 32 }, t1 = t0.mv(t0.w, 0);
    K.box(g_mtab == 0 ? t0 : t1, 9, fade(T1, a));
    Reg(Z_TAB_GAME, t0, live); Reg(Z_TAB_PAD, t1, live);
    K.text(TR(L"Game", L"Игра"), t0, Text, 13.5f, 600, fade(g_mtab == 0 ? OnT : T2, a), Center);
    K.text(TR(L"Gamepad", L"Кнопки"), t1, Text, 13.5f, 600, fade(g_mtab == 1 ? OnT : T2, a), Center);
    y += 48;

    if (g_mtab == 0) {
        RefreshGameState();
        Slide(Z_BRIGHT, g_brightR, { x, y, iw, 48 }, TR(L"Brightness", L"Яркость"), std::to_wstring(g_gs.bright) + L" %", (g_gs.bright - 5) / 95.f, a, live); y += 52;
        Slide(Z_VOL, g_volR, { x, y, iw, 48 }, TR(L"Volume", L"Громкость"), std::to_wstring(g_gs.vol) + L" %", g_gs.vol / 100.f, a, live); y += 54;

        // Частота экрана: 60 / 90 / 120 / 144 Гц
        static const int hzs[4] = { 60, 90, 120, 144 }; float hw = (iw - 18) / 4.f;
        for (int i = 0; i < 4; i++) {
            R hr = { x + i * (hw + 6), y, hw, 34 };
            Btn(Z_HZ + i, hr, std::to_wstring(hzs[i]) + TR(L" Hz", L" Гц"), 0, g_gs.hz == hzs[i] ? 1 : 0, a, live, 12.5f);
        }
        y += 42;

        // Игровой режим | Монитор
        float bw = (iw - 8) / 2.f;
        Btn(Z_PERF, { x, y, bw, 40 }, TR(L"Performance", L"Игровой"), 0xE945, g_gs.perf ? 1 : 0, a, live, 13);
        Btn(Z_MON, { x + bw + 8, y, bw, 40 }, TR(L"Monitor", L"Монитор"), 0xE9D9, g_gs.mon ? 1 : 0, a, live, 13);
        y += 48;

        // Карточка трёх быстрых переключателей: Предел CPU, Окно, Поворот
        R card = { x, y, iw, 114 }; K.box(card, 14, fade(White, .055f * a));
        auto stepRow = [&](int idx, int id, PCWSTR lbl, const std::wstring& val) {
            R rr = { x, y + idx * 38.f, iw, 38 }; Reg(id, rr, live);
            if (Hot(id)) K.box(rr, 12, fade(White, .07f * g_hotS.x * a));
            if (idx) K.line(x + 12, rr.y, x + iw - 12, rr.y, fade(White, .07f * a));
            K.text(lbl, { x + 12, rr.y, iw * .48f, rr.h }, Text, 13, 500, fade(T2, a));
            K.text(val, { x + iw * .46f, rr.y, iw * .54f - 26, rr.h }, Text, 13, 600, fade(T1, a), Right);
            K.chevron(rr.r() - 14, rr.cy(), 4.5f, 1, fade(T3, a), 1.6f);
        };
        std::wstring tStr = g_gs.temp ? std::to_wstring(g_gs.temp) + L"°" : TR(L"Off", L"Нет");
        static PCWSTR fe[] = { L"Auto", L"As is", L"Full", L"16:9", L"4:3", L"Zoom", L"Stretch" };
        static PCWSTR fr[] = { L"Авто", L"Как есть", L"Весь экран", L"16:9", L"4:3", L"Увелич.", L"Растян." };
        int fi = std::clamp(g_gs.fit, 0, 6);
        static PCWSTR re[] = { L"Auto", L"Landscape", L"Portrait" };
        static PCWSTR rr_[] = { L"Авто", L"Горизонт.", L"Вертик." };
        int ri = std::clamp(g_gs.rot, 0, 2);
        stepRow(0, Z_TEMP, TR(L"CPU limit", L"Предел CPU"), tStr);
        stepRow(1, Z_FIT, TR(L"Window", L"Окно"), TR(fe[fi], fr[fi]));
        stepRow(2, Z_ROT, TR(L"Rotation", L"Поворот"), TR(re[ri], rr_[ri]));
        y += 122;

        // 4 быстрых действия: Клавиатура, Esc, Alt+Enter, Снимок
        float aw = (iw - 18) / 4.f;
        auto qact = [&](int i, int id, wchar_t g, PCWSTR cap, bool hi = false) {
            R qr = { x + i * (aw + 6), y, aw, 46 }; Reg(id, qr, live);
            R dr = Hot(id) ? qr.scaled(.95f) : qr;
            K.box(dr, 12, hi ? fade(T1, a) : fade(White, (.085f + (Hot(id) ? .08f * g_hotS.x : 0)) * a));
            C fg = hi ? OnT : T1;
            K.glyph(g, dr.cx(), dr.y + 16, 15, fade(fg, a));
            K.text(cap, { dr.x + 2, dr.y + 27, dr.w - 4, 16 }, Text, 10.5f, 600, fade(hi ? OnT : T2, a), Center);
        };
        qact(0, Z_KB, 0xE765, TR(L"Keys", L"Клавиатура"));
        qact(1, Z_ESC, 0xE711, L"Esc");
        qact(2, Z_ALTENT, 0xE740, L"Alt+↵");
        qact(3, Z_SHOT, 0xE722, now() - g_shotAt < 1.5 ? TR(L"Saved", L"Готово") : TR(L"Shot", L"Снимок"), now() - g_shotAt < 1.5);
        y += 54;

        // Нижний ряд: CerroHub | Закрыть игру (с подтверждением)
        Btn(Z_HUB, { x, y, bw, 44 }, L"CerroHub", 0xE80F, 0, a, live, 13.5f);
        bool ks = now() < g_killSure;
        Btn(Z_KILLGAME, { x + bw + 8, y, bw, 44 }, ks ? TR(L"Tap again", L"Ещё раз?") : TR(L"Close game", L"Закрыть игру"), 0xE711, 2, a, live, 13.5f);
        return;
    }

    // Вкладка «Кнопки» (раскладки и редактор)
    K.text(TR(L"Layout", L"Раскладка"), { x, y - 2, iw, 22 }, Text, 13, 500, fade(T2, a)); if (pages > 1) { Reg(Z_PREV, { p.r() - 88, y - 12, 40, 40 }, live); Reg(Z_NEXT, { p.r() - 48, y - 12, 40, 40 }, live); K.chevron(p.r() - 68, y + 9, 5, -1, fade(g_page ? T1 : T3, a)); K.chevron(p.r() - 28, y + 9, 5, 1, fade(g_page < pages - 1 ? T1 : T3, a)); } y += 30;
    for (int i = 0; i < cnt; i++) { int k = from + i; R c = { x + (i % 2) * (iw / 2 + 4), y + (i / 2) * 46.f, iw / 2 - 4, 38 }; if (k == n - 1) { Btn(Z_NEW, c, TR(L"New", L"Новая"), 0xE710, 0, a, live, 13.5f); continue; } bool cur = !g_barOnly && g_profs[k] == g_prof, own = !g_profs[k].compare(0, 7, L"custom_"); if (cur && own) { Reg(Z_CHIP + k, c, live); K.box(c, 12, fade(T1, a)); K.text(PadName(g_profs[k]), { c.x + 14, c.y, c.w - 50, c.h }, Text, 13.5f, 600, fade(OnT, a)); R d = { c.r() - 40, c.y, 40, c.h }; Reg(Z_DROP, d, live); K.glyph(0xE74D, d.cx(), d.cy(), 15, fade(now() < g_sure ? hex(0xD22B2B) : OnT, a)); } else Btn(Z_CHIP + k, c, PadName(g_profs[k]), 0, cur, a, live, 13.5f); } y += rows * 46 + 6;
    Slide(Z_OPAC, g_opacR, { x, y, iw, 50 }, TR(L"Opacity", L"Непрозрачность"), std::to_wstring((int)std::lround(g_op * 100)) + L" %", (g_op - kMinO) / (kMaxO - kMinO), a, live); y += 60; float bw = iw / 2 - 4;
    Btn(Z_EDIT, { x, y, bw, 44 }, TR(L"Edit", L"Изменить"), 0xE70F, 0, a, live, 13.5f); Btn(Z_HIDE, { x + bw + 8, y, bw, 44 }, g_hidden ? TR(L"Show", L"Показать") : TR(L"Hide", L"Скрыть"), g_hidden ? 0xE7B3 : 0xED1A, 0, a, live, 13.5f); y += 52;
    Btn(Z_HUB, { x, y, bw, 44 }, L"CerroHub", 0xE80F, 0, a, live, 13.5f); Btn(Z_OFF, { x + bw + 8, y, bw, 44 }, TR(L"Turn off", L"Выключить"), 0xE7E8, 2, a, live, 13.5f);
}
static void Slot(int i, const R& r, int vk, float a, bool live) { bool on = g_slot == i; Reg(Z_SLOT + i, r, live); K.box(r, 10, on ? fade(T1, a) : fade(White, (.1f + (Hot(Z_SLOT + i) ? .1f * g_hotS.x : 0)) * a)); Fit(KeyCap(vk), r.cx(), r.cy(), r.w - 12, 15, fade(on ? OnT : vk ? T1 : T3, a)); }
static void DrawEditor() {   // одна панель посередине: там раскладки почти всегда пусты. Её можно оттащить за ручку
    float t = g_editS.x; if (t < .004f) return; float a = smooth(t) * lerp(1, .22f, g_fadeS.x), e = g_sel >= 0 && g_sel < (int)g_c.size() ? g_inspS.x : g_inspS.x; bool live = g_edit && g_slot < 0 && g_fadeS.to == 0; const float w = 528, h0 = 80, h1 = 146; float h = h0 + h1 * e; g_tx = std::clamp(g_tx, -(W - w) / 2 + 8, (W - w) / 2 - 8); float cy = std::clamp(H * .38f + g_ty, h0 / 2 + 8, H - h0 / 2 - 8 - h1 * e);
    R p = { W / 2 - w / 2 + g_tx, cy - h0 / 2 + (1 - t) * 14, w, h }; g_panel = p; Panel(p, a, live); Reg(Z_GRIP, { p.x, p.y, 34, h0 }, live); for (int i = 0; i < 6; i++) K.disc(p.x + 15 + (i % 2) * 6, p.y + h0 / 2 - 7 + (i / 2) * 7, 1.5f, fade(T3, a));
    static PCWSTR n[4]; n[0] = TR(L"Button", L"Кнопка"); n[1] = TR(L"Stick", L"Стик"); n[2] = TR(L"D-pad", L"Крестовина"); n[3] = TR(L"Camera", L"Камера"); float x = p.x + 34;
    for (int i = 0; i < 4; i++) { R q = { x, p.y + 10, 88, 60 }; Reg(Z_ADD + i, q, live); if (Hot(Z_ADD + i)) K.box(q, 14, fade(White, .1f * g_hotS.x * a)); float cx = q.cx(), iy = q.y + 22; C c = fade(T1, a);
        if (i == 0) K.circle(cx, iy, 10, c, 1.8f); else if (i == 1) { K.circle(cx, iy, 10, c, 1.8f); K.disc(cx, iy, 4.5f, c); } else if (i == 2) { D2D1_MATRIX_3X2_F m; K.rt->GetTransform(&m); K.rt->SetTransform(D2D1::Matrix3x2F::Scale(10, 10) * D2D1::Matrix3x2F::Translation(cx, iy) * *D2D1::Matrix3x2F::ReinterpretBaseType(&m)); if (g_cross) K.rt->DrawGeometry(g_cross, K.ink(c), .18f); K.rt->SetTransform(m); } else K.glyph(0xE7C2, cx, iy, 20, c);
        K.text(n[i], { q.x, q.y + 38, q.w, 18 }, Text, 12.5f, 500, fade(T2, a), Center); x += 90; }
    Btn(Z_DONE, { p.r() - 122, p.y + 17, 106, 46 }, TR(L"Done", L"Готово"), 0, 1, a, live);
    if (e < .02f || g_sel < 0 || g_sel >= (int)g_c.size()) return; Control& c = g_c[g_sel]; float b = a * smooth(e * 1.6f - .6f); bool lv = live && g_inspS.to == 1; K.line(p.x + 18, p.y + h0, p.r() - 18, p.y + h0, fade(White, .09f * a)); float lx = p.x + 18, rx = p.x + w / 2 + 12, y = p.y + h0 + 14, cw = w / 2 - 30;
    if (c.type == BUTTON) { K.text(TR(L"Key", L"Клавиша"), { lx, y, 100, 46 }, Text, 14, 500, fade(T2, b)); Slot(5, { lx + cw - 124, y, 124, 46 }, c.vk, b, lv); R s = { lx, y + 60, cw, 44 }; K.box(s, 13, fade(White, .06f * b)); R l = { s.x + 3, s.y + 3, s.w / 2 - 3, 38 }, r = l.mv(l.w, 0); K.box(c.toggle ? r : l, 10, fade(White, .17f * b)); Reg(Z_HOLD, l, lv); Reg(Z_LATCH, r, lv); K.text(TR(L"Hold", L"Держать"), l, Text, 14, 600, fade(c.toggle ? T2 : T1, b), Center); K.text(TR(L"Toggle", L"Залипать"), r, Text, 14, 600, fade(c.toggle ? T1 : T2, b), Center); }
    else if (c.type == LOOK) { wchar_t v[16]; swprintf(v, 16, L"%.2f", c.sens); Slide(Z_SENS, g_sensR, { lx, y - 2, cw, 52 }, TR(L"Sensitivity", L"Чувствительность"), v, (c.sens - kMinS) / (kMaxS - kMinS), b, lv); K.text(TR(L"Swipe here to look around", L"Движение здесь поворачивает камеру"), { lx, y + 66, cw, 36 }, Text, 13, 400, fade(T3, b)); }
    else { float q = 54, g = 5, x0 = lx; Slot(0, { x0 + q + g, y, q, 48 }, c.dir[0], b, lv); Slot(2, { x0, y + 53, q, 48 }, c.dir[2], b, lv); Slot(1, { x0 + q + g, y + 53, q, 48 }, c.dir[1], b, lv); Slot(3, { x0 + 2 * (q + g), y + 53, q, 48 }, c.dir[3], b, lv); if (c.type == STICK) { K.text(TR(L"Run", L"Бег"), { lx + cw - 50, y + 25, 50, 24 }, Text, 13, 500, fade(T2, b), Center); Slot(4, { lx + cw - 50, y + 53, 50, 48 }, c.dir[4], b, lv); } }
    Slide(Z_SIZE, g_sizeR, { rx, y - 2, cw, 52 }, TR(L"Size", L"Размер"), std::to_wstring((int)std::lround(c.nr * 1000)), (c.nr - kMinR) / (kMaxR - kMinR), b, lv); Btn(Z_DEL, { rx, y + 60, cw, 44 }, TR(L"Delete", L"Удалить"), 0xE74D, 2, b, lv, 14);
}
static void DrawPicker() {   // клавиатура и мышь: клавиша назначается одним касанием
    float t = g_pickS.x; if (t < .004f) return; float a = smooth(t); bool live = g_slot >= 0, port = H > W; K.fill({ 0, 0, W, H }, fade(Black, .5f * a)); if (live) Reg(Z_CLOSE, { 0, 0, W, H });
    float cols = port ? 15 : 21.8f, u = std::min((W - 72) / cols, 56.f), kh = std::min(u * .92f, (H - 120) / 6.4f), w = cols * u + 36, h = 62 + (port ? 10.9f : 6.f) * kh + 16; R p = { (W - w) / 2, (H - h) / 2 + (1 - t) * 24, w, h }; Panel(p, a, live); K.text(TR(L"Choose a key", L"Выберите клавишу"), { p.x + 22, p.y + 14, w - 90, 36 }, Display, 19, 600, fade(T1, a)); Reg(Z_CLOSE, { p.r() - 60, p.y + 6, 52, 52 }, live); K.glyph(0xE711, p.r() - 34, p.y + 32, 15, fade(T2, a));
    int cur = -999; if (g_sel >= 0 && g_sel < (int)g_c.size() && g_slot >= 0) cur = g_slot == 5 ? g_c[g_sel].vk : g_c[g_sel].dir[g_slot]; g_nkeys = 0; float X = p.x + 18, Y = p.y + 62;
    auto key = [&](float cx, float cy, float cwu, int vk) { int i = g_nkeys++; g_keys[i] = vk; R r = { X + cx * u + 2.5f, Y + cy * kh + 2.5f, cwu * u - 5, kh - 5 }; Reg(Z_KEY + i, r.in(-2.5f), live); bool on = vk == cur, hot = Hot(Z_KEY + i); K.box(r, 8, on || hot ? fade(T1, a) : fade(White, .09f * a)); std::wstring s = KeyCap(vk); Fit(s, r.cx(), r.cy(), r.w - 6, s.size() < 2 ? 16.f : 13.f, fade(on || hot ? OnT : T1, a), 500); };
    float x = 0; key(0, 0, 1, VK_ESCAPE); x = 2; for (int i = 0; i < 12; i++) { key(x, 0, 1, VK_F1 + i); x += i == 3 || i == 7 ? 1.5f : 1; } key(0, 1, 1, VK_OEM_3); for (int i = 0; i < 10; i++) key(1 + i, 1, 1, '0' + (i + 1) % 10); key(11, 1, 1, VK_OEM_MINUS); key(12, 1, 1, VK_OEM_PLUS); key(13, 1, 2, VK_BACK);
    key(0, 2, 1.5f, VK_TAB); for (int i = 0; i < 10; i++) key(1.5f + i, 2, 1, "QWERTYUIOP"[i]); key(11.5f, 2, 1, VK_OEM_4); key(12.5f, 2, 1, VK_OEM_6); key(13.5f, 2, 1.5f, VK_OEM_5); key(0, 3, 1.75f, VK_CAPITAL); for (int i = 0; i < 9; i++) key(1.75f + i, 3, 1, "ASDFGHJKL"[i]); key(10.75f, 3, 1, VK_OEM_1); key(11.75f, 3, 1, VK_OEM_7); key(12.75f, 3, 2.25f, VK_RETURN);
    key(0, 4, 2.25f, VK_LSHIFT); for (int i = 0; i < 7; i++) key(2.25f + i, 4, 1, "ZXCVBNM"[i]); key(9.25f, 4, 1, VK_OEM_COMMA); key(10.25f, 4, 1, VK_OEM_PERIOD); key(11.25f, 4, 1, VK_OEM_2); key(12.25f, 4, 2.75f, VK_RSHIFT); key(0, 5, 1.5f, VK_LCONTROL); key(1.5f, 5, 1.5f, VK_LMENU); key(3, 5, 10.5f, VK_SPACE); key(13.5f, 5, 1.5f, VK_RCONTROL);
    float nx = port ? 0 : 15.4f, ny = port ? 6.2f : 1, mx = port ? 7.f : 18.8f, k = port ? 1.5f : 1, m = port ? 4.f : 1.5f, ar = port ? ny + 2.2f : 4; const int nav[] = { VK_INSERT, VK_HOME, VK_PRIOR, VK_DELETE, VK_END, VK_NEXT }; for (int i = 0; i < 6; i++) key(nx + (i % 3) * k, ny + i / 3, k, nav[i]); key(nx + k, ar, k, VK_UP); key(nx, ar + 1, k, VK_LEFT); key(nx + k, ar + 1, k, VK_DOWN); key(nx + 2 * k, ar + 1, k, VK_RIGHT);
    key(mx, ny, m, -1); key(mx + m, ny, m, -2); key(mx, ny + 1, m * 2, -3); key(mx, ny + (port ? 2.2f : 2), m, -4); key(mx + m, ny + (port ? 2.2f : 2), m, -5); key(mx, port ? ar + 1 : 5, m * 2, 0);
}
static void Draw(const R& clip) {
    g_zones.clear(); float dim = std::max(.62f * smooth(g_editS.x), .34f * smooth(g_menuS.x)); if (dim > 0 || g_menu || g_edit) K.fill({ 0, 0, W, H }, fade(Black, std::max(dim, .02f)));
    if (g_edit) { if (g_gx >= 0) K.line(g_gx, 0, g_gx, H, fade(T1, .55f), 1); if (g_gy >= 0) K.line(0, g_gy, W, g_gy, fade(T1, .55f), 1); }
    if (!g_hidden || g_edit) for (int pass = 0; pass < 2; pass++) for (int i = 0; i < (int)g_c.size(); i++) { if ((g_c[i].type == LOOK) != (pass == 0)) continue; R b = Box(g_c[i]); if (b.x < clip.r() && b.r() > clip.x && b.y < clip.b() && b.b() > clip.y) DrawControl(g_c[i], g_edit && i == g_sel); }
    DrawEditor(); DrawPicker(); DrawMenu();
}

// ---- касания ----
static int HitZone(float x, float y) { for (int i = (int)g_zones.size() - 1; i >= 0; i--) if (g_zones[i].r.has(x, y)) return g_zones[i].id; return 0; }
static int HitControl(float x, float y) { if (g_hidden && !g_edit) return -1; for (int pass = 0; pass < 2; pass++) { int best = -1; float bd = 1e9f; for (int i = 0; i < (int)g_c.size(); i++) { Control& c = g_c[i]; if ((c.type == LOOK) != (pass == 1)) continue; float dx = x - c.nx * W, dy = y - c.ny * H, d = std::sqrt(dx * dx + dy * dy) - Rad(c); if (d <= 6 && d < bd) { bd = d; best = i; } } if (best >= 0) return best; } return -1; }
static bool Solid(float x, float y) { return g_edit || g_menu || HitZone(x, y) || HitControl(x, y) >= 0; }
static void SlideTo(float x) {
    auto f = [&](const R& r) { return sat((x - r.x - 9) / std::max(1.f, r.w - 18)); };
    if (g_ui == Z_OPAC) g_op = lerp(kMinO, kMaxO, f(g_opacR));
    if (g_ui == Z_BRIGHT) { int b = std::clamp((int)std::lround(lerp(5.f, 100.f, f(g_brightR))), 5, 100); if (b != g_gs.bright) { g_gs.bright = b; pgame::setBright(b); } }
    if (g_ui == Z_VOL) { int v = std::clamp((int)std::lround(lerp(0.f, 100.f, f(g_volR))), 0, 100); if (v != g_gs.vol) { g_gs.vol = v; pgame::setVol(v); } }
    if (g_sel >= 0) { if (g_ui == Z_SIZE) g_c[g_sel].nr = lerp(kMinR, kMaxR, f(g_sizeR)); if (g_ui == Z_SENS) g_c[g_sel].sens = std::round(lerp(kMinS, kMaxS, f(g_sensR)) * 20) / 20; }
    MarkAll();
}
static void Add(Type t) {   // новый элемент встаёт на свободное место рядом с серединой
    Control c; c.type = t; if (t == BUTTON) { c.label = L"SPACE"; c.nx = .5f; c.ny = .74f; } if (t == STICK) { c.label = L"MOVE"; c.nx = .25f; c.ny = .55f; c.nr = .13f; } if (t == DPAD) { c.label = L"DPAD"; c.nx = .35f; c.ny = .8f; c.nr = .1f; c.dir[0] = VK_UP; c.dir[1] = VK_DOWN; c.dir[2] = VK_LEFT; c.dir[3] = VK_RIGHT; c.dir[4] = 0; } if (t == LOOK) { c.label = L"LOOK"; c.nx = .7f; c.ny = .5f; c.nr = .18f; }
    for (int k = 0; k < 24; k++) { bool hit = false; for (auto& o : g_c) if (o.type != LOOK || t == LOOK) { float dx = (o.nx - c.nx) * W, dy = (o.ny - c.ny) * H; hit |= std::sqrt(dx * dx + dy * dy) < (Rad(o) + Rad(c)) * .8f; } if (!hit) break; c.nx += .055f; if (c.nx > .94f) { c.nx = .08f; c.ny = c.ny > .8f ? .3f : c.ny + .12f; } } g_c.push_back(c); g_sel = (int)g_c.size() - 1;
}
static void Act(int z) {
    if (z >= Z_KEY) { int vk = g_keys[z - Z_KEY]; if (g_sel >= 0 && g_slot >= 0) { Control& c = g_c[g_sel]; if (g_slot == 5) { c.vk = vk; c.label = KeyLabel(vk); } else c.dir[g_slot] = vk; } g_slot = -1; return; }
    if (z >= Z_CHIP) { g_barOnly = false; g_hidden = false; Load(g_profs[z - Z_CHIP]); return; }
    if (z >= Z_HZ && z < Z_HZ + 4) { static const int hzs[4] = { 60, 90, 120, 144 }; g_gs.hz = hzs[z - Z_HZ]; pgame::setHz(g_gs.hz); return; }
    if (z >= Z_SLOT && z < Z_ESC) { g_slot = z - Z_SLOT; return; } if (z >= Z_ADD && z < Z_SLOT) { Add((Type)(z == Z_ADD ? BUTTON : z == Z_ADD + 1 ? STICK : z == Z_ADD + 2 ? DPAD : LOOK)); return; }
    switch (z) {
    case Z_HANDLE: g_menu = !g_menu; if (g_menu) { RefreshGameState(true); Scan(); auto i = std::find(g_profs.begin(), g_profs.end(), g_prof); g_page = i == g_profs.end() ? 0 : (int)(i - g_profs.begin()) / 8; ReleaseAll(); } else SaveIni(); break;
    case Z_TAB_GAME: g_mtab = 0; RefreshGameState(true); break; case Z_TAB_PAD: g_mtab = 1; break;
    case Z_PERF: g_gs.perf = !g_gs.perf; regSet(L"GameMode", g_gs.perf); break;
    case Z_MON: g_gs.mon = !g_gs.mon; regSet(L"TempOverlay", g_gs.mon); break;
    case Z_TEMP: { static const int tv[] = { 0, 75, 80, 85, 90 }; int i = 0; for (int k = 0; k < 5; k++) if (tv[k] == g_gs.temp) i = k; g_gs.temp = tv[(i + 1) % 5]; pgame::setCpuTemp(g_gs.temp); break; }
    case Z_FIT: g_gs.fit = (g_gs.fit + 1) % 7; regSet(L"HubFit", g_gs.fit + 1); break;
    case Z_ROT: g_gs.rot = (g_gs.rot + 1) % 3; regSet(L"RotLock", g_gs.rot); break;
    case Z_KB: g_menu = false; pgame::toggleKeyboard(); break;
    case Z_ESC: g_menu = false; SendKey(VK_ESCAPE, true); Sleep(30); SendKey(VK_ESCAPE, false); break;
    case Z_ALTENT: g_menu = false; pgame::sendAltEnter(); break;
    case Z_SHOT: g_menu = false; g_menuS.set(0); MarkAll(); Paint(); Sleep(60); if (pgame::screenshot()) g_shotAt = now(); break;
    case Z_KILLGAME: if (now() < g_killSure) { g_killSure = 0; g_menu = false; pgame::closeGame(); } else g_killSure = now() + 3; break;
    case Z_NEW: g_barOnly = false; g_hidden = false; NewProfile(); g_page = (int)g_profs.size() / 8; break;
    case Z_DROP: if (now() < g_sure) { DeleteFileW(ProfPath(g_prof).c_str()); g_sure = 0; Scan(); if (!g_profs.empty()) Load(g_profs[0]); } else g_sure = now() + 3; break; case Z_PREV: g_page--; break; case Z_NEXT: g_page++; break;
    case Z_EDIT: g_barOnly = false; g_menu = false; g_hidden = false; g_edit = true; g_sel = -1; g_tx = g_ty = 0; ReleaseAll(); SaveIni(); break; case Z_HIDE: g_hidden = !g_hidden; if (!g_hidden) g_barOnly = false; g_menu = false; ReleaseAll(); SaveIni(); break;
    case Z_HUB: { g_menu = false; HWND h = FindWindowW(L"CerroHubLauncher", nullptr); if (h) { DWORD p = 0; GetWindowThreadProcessId(h, &p); AllowSetForegroundWindow(p); PostMessageW(h, WM_APP + 3, 0, 0); } else ShellExecuteW(nullptr, L"open", L"C:\\Program Files\\Cerro\\CerroHub\\CerroHub.exe", nullptr, nullptr, SW_SHOWNORMAL); break; }
    case Z_OFF: if (g_wnd) DestroyWindow(g_wnd); break; case Z_DONE: Save(); Scan(); g_edit = false; g_sel = -1; break; case Z_HOLD: if (g_sel >= 0) g_c[g_sel].toggle = false; break; case Z_LATCH: if (g_sel >= 0) g_c[g_sel].toggle = true; break;
    case Z_DEL: if (g_sel >= 0) { g_c.erase(g_c.begin() + g_sel); g_sel = -1; } break; case Z_CLOSE: g_slot = -1; break; }
}
static void Aim(Control& c, float x, float y) { float r = Rad(c), dx = (x - c.nx * W) / r, dy = (y - c.ny * H) / r, m = std::sqrt(dx * dx + dy * dy); if (m > 1) { dx /= m; dy /= m; } c.ax = dx; c.ay = dy; c.kx.set(dx); c.ky.set(dy); Dirs(c, dx, dy); Mark(Box(c)); }
static void Down(UINT32 id, float x, float y) {
    int z = HitZone(x, y); if (z) { if (g_uiPtr) return; g_uiPtr = id; g_ui = z; g_hot = z; g_hotS.x = .4f; g_hotS.to = 1; g_ux = x; g_uy = y; g_ox = g_tx; g_oy = g_ty; g_moved = false; if (z == Z_OPAC || z == Z_SIZE || z == Z_SENS || z == Z_BRIGHT || z == Z_VOL) SlideTo(x); MarkAll(); return; }
    if (g_menu) { g_menu = false; SaveIni(); MarkAll(); return; } int i = HitControl(x, y); if (g_edit) { if (g_dragPtr) return; g_sel = i; if (i >= 0) { g_dragPtr = id; g_moved = false; g_ux = x; g_uy = y; g_ox = x - g_c[i].nx * W; g_oy = y - g_c[i].ny * H; } MarkAll(); return; }
    if (i < 0) return; Control& c = g_c[i]; if (c.active) return; c.active = true; c.ptr = id; c.lx = x; c.ly = y; if (c.type == BUTTON) { if (c.toggle) { c.latched = !c.latched; SendKey(c.vk, c.latched); } else SendKey(c.vk, true); } else if (c.type != LOOK) Aim(c, x, y); Mark(Box(c));
}
static void Move(UINT32 id, float x, float y) {
    if (id == g_uiPtr) {
        if (g_ui == Z_OPAC || g_ui == Z_SIZE || g_ui == Z_SENS || g_ui == Z_BRIGHT || g_ui == Z_VOL) { SlideTo(x); return; } if (!g_moved && std::hypot(x - g_ux, y - g_uy) > 10) g_moved = true;
        if (g_ui == Z_HANDLE) { if (g_moved && !g_menu) { g_hy = std::clamp(y / H, .12f, .88f); g_right = x > W / 2; MarkAll(); } } else if (g_ui == Z_GRIP) { if (g_moved) { g_tx = g_ox + x - g_ux; g_ty = g_oy + y - g_uy; MarkAll(); } } else { int h = HitZone(x, y) == g_ui ? g_ui : 0; if (h != g_hot) { g_hot = h; MarkAll(); } } return;
    }
    if (g_edit) {
        if (id != g_dragPtr || g_sel < 0) return; if (!g_moved && std::hypot(x - g_ux, y - g_uy) < 6) return; g_moved = true; Control& c = g_c[g_sel]; float px = x - g_ox, py = y - g_oy, bx = 7, by = 7; g_gx = g_gy = -1; auto snap = [&](float sx, float sy) { if (std::fabs(px - sx) < bx) { bx = std::fabs(px - sx); g_gx = sx; } if (std::fabs(py - sy) < by) { by = std::fabs(py - sy); g_gy = sy; } };
        snap(W / 2, H / 2); for (int i = 0; i < (int)g_c.size(); i++) if (i != g_sel) snap(g_c[i].nx * W, g_c[i].ny * H); if (g_gx >= 0) px = g_gx; if (g_gy >= 0) py = g_gy; c.nx = std::clamp(px / W, .04f, .96f); c.ny = std::clamp(py / H, .08f, .92f); MarkAll(); return;
    }
    for (auto& c : g_c) if (c.active && c.ptr == id) { if (c.type == LOOK) { float dx = (x - c.lx) * g_sc * c.sens + c.ax, dy = (y - c.ly) * g_sc * c.sens + c.ay; int ix = (int)std::lround(dx), iy = (int)std::lround(dy); c.ax = dx - ix; c.ay = dy - iy; /* дробная часть не теряется */ SendMove(ix, iy); c.lx = x; c.ly = y; } else if (c.type != BUTTON) Aim(c, x, y); return; }
}
static void Up(UINT32 id, float x, float y, bool ok) {
    if (id == g_uiPtr) { int z = g_ui; g_uiPtr = 0; g_ui = 0; bool hit = ok && g_hot == z && z != Z_BLOCK && z != Z_GRIP && z != Z_OPAC && z != Z_SIZE && z != Z_SENS && z != Z_BRIGHT && z != Z_VOL && !(z == Z_HANDLE && g_moved && !g_menu); (void)x; (void)y; g_hot = 0; g_hotS.to = 0; if (hit) Act(z); else if (z == Z_HANDLE || z == Z_OPAC) SaveIni(); MarkAll(); return; }
    if (id == g_dragPtr) { g_dragPtr = 0; g_gx = g_gy = -1; MarkAll(); return; }
    for (auto& c : g_c) if (c.active && c.ptr == id) { c.active = false; c.ptr = 0; c.ax = c.ay = 0; if (c.type == BUTTON) { if (!c.toggle) SendKey(c.vk, false); } else if (c.type != LOOK) { Dirs(c, 0, 0); c.kx.to = c.ky.to = 0; } Mark(Box(c)); return; }
}
static bool Step(float dt) {
    g_menuS.to = g_menu; g_editS.to = g_edit; g_pickS.to = g_slot >= 0; g_inspS.to = g_edit && g_sel >= 0; g_fadeS.to = g_dragPtr && g_moved; bool m = false; m |= g_menuS.step(dt, 21); m |= g_editS.step(dt, 20); m |= g_pickS.step(dt, 22); m |= g_inspS.step(dt, 20); m |= g_fadeS.step(dt, 18); m |= g_hotS.step(dt, 36); if (g_sure > 0) { m = true; if (now() > g_sure) g_sure = 0; } if (g_killSure > 0) { m = true; if (now() > g_killSure) g_killSure = 0; } if (m) MarkAll();
    for (auto& c : g_c) { c.press.to = c.active || c.latched; bool a = c.press.step(dt, 46); if (!c.active) { a |= c.kx.step(dt, 30); a |= c.ky.step(dt, 30); } if (a) { Mark(Box(c)); m = true; } } return m;
}
