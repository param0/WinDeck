// hub_page.h - экран параметров игры и общих параметров, экранная клавиатура хаба, вход в Steam.
#pragma once
#include <functional>

// ---- клавиатура: своя, потому что без проводника системная появляется не всегда ----
struct Key { R r; std::wstring cap; int code; float w; };
static struct { bool open = false, secret = false, pw = false, shift = false, sym = false; Spring s; std::wstring title, hint, text; std::function<void(std::wstring)> done; std::vector<Key> keys; R field; int hot = -1; double at = 0; } g_kb;
enum { KC_SHIFT = 1, KC_BACK, KC_SYM, KC_PASTE, KC_OK, KC_CLOSE, KC_EYE };
static void Ask(const std::wstring& title, const std::wstring& hint, const std::wstring& text, bool secret, std::function<void(std::wstring)> f) { g_kb.title = title; g_kb.hint = hint; g_kb.text = text; g_kb.secret = g_kb.pw = secret; g_kb.shift = g_kb.sym = false; g_kb.done = std::move(f); g_kb.open = true; g_kb.hot = -1; g_dirty = true; }
static void KbClose(bool ok) { auto f = std::move(g_kb.done); auto t = g_kb.text; g_kb.done = nullptr; g_kb.open = false; g_dirty = true; if (ok && f) f(t); if (!t.empty()) SecureZeroMemory(&t[0], t.size() * 2); if (g_kb.pw && !g_kb.open && !g_kb.text.empty()) SecureZeroMemory(&g_kb.text[0], g_kb.text.size() * 2); }
static void KbLayout() {
    g_kb.keys.clear(); float bw = std::min(W - 2 * L.ml, L.port ? 640.f : 1120.f), x0 = (W - bw) / 2, gap = L.port ? 6 : 8, rh = L.port ? 58 : 60, y = H - (L.port ? 50 : 26) - 5 * rh - 4 * gap; auto lines = g_kb.sym ? std::vector<PCWSTR>{ L"1234567890", L"!@#$%^&*()", L"-_=+[]{};", L"'\"<>?/\\" } : std::vector<PCWSTR>{ L"1234567890", L"qwertyuiop", L"asdfghjkl", L"zxcvbnm" };
    auto row = [&](std::vector<Key> v, float units) { float u = (bw - gap * (v.size() - 1)) / units, sum = 0; for (auto& k : v) sum += k.w; float x = x0 + (units - sum) * u / 2; for (auto& k : v) { k.r = { x, y, k.w * u, rh }; x += k.w * u + gap; g_kb.keys.push_back(k); } y += rh + gap; };
    for (int i = 0; i < 4; i++) { std::vector<Key> v; if (i == 3) v.push_back({ {}, L"", KC_SHIFT, 1.5f }); for (PCWSTR c = lines[i]; *c; c++) v.push_back({ {}, std::wstring(1, g_kb.shift ? (wchar_t)towupper(*c) : *c), 0, 1 }); if (i == 3) v.push_back({ {}, L"", KC_BACK, 1.5f }); row(v, 10); }
    row({ { {}, g_kb.sym ? L"abc" : L"#+=", KC_SYM, 1.3f }, { {}, L"-", 0, .8f }, { {}, L"_", 0, .8f }, { {}, L" ", 0, 3.2f }, { {}, L".", 0, .8f }, { {}, L"@", 0, .8f }, { {}, L"", KC_PASTE, .9f }, { {}, TR(L"Done", L"Готово"), KC_OK, 1.4f } }, 10);
    float top = L.port ? 90 : 26; g_kb.field = { x0, top + 66, bw, 58 }; g_kb.keys.push_back({ { x0 + bw - 44, top, 44, 44 }, L"", KC_CLOSE, 0 }); if (g_kb.pw) g_kb.keys.push_back({ { x0 + bw - 54, top + 73, 44, 44 }, L"", KC_EYE, 0 });
}
static void KbType(wchar_t c) { if (c >= 32 && c != 127 && c != L'|' && g_kb.text.size() < 480) g_kb.text += c; g_dirty = true; }
static void KbPaste() { if (!OpenClipboard(g_wnd)) return; if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto* p = (PCWSTR)GlobalLock(h)) { for (; *p; p++) KbType(*p); GlobalUnlock(h); } CloseClipboard(); }
static void KbHit(int i) {
    Key k = g_kb.keys[i]; switch (k.code) { case 0: KbType(k.cap[0]); if (g_kb.shift && !g_kb.sym) g_kb.shift = false; break; case KC_SHIFT: g_kb.shift = !g_kb.shift; break; case KC_SYM: g_kb.sym = !g_kb.sym; g_kb.shift = false; break; case KC_BACK: if (!g_kb.text.empty()) g_kb.text.pop_back(); break; case KC_PASTE: KbPaste(); break; case KC_OK: KbClose(true); break; case KC_CLOSE: KbClose(false); break; case KC_EYE: g_kb.secret = !g_kb.secret; break; } g_dirty = true;
}
static void KbDown(float x, float y) { KbLayout(); g_kb.hot = -1; for (int i = 0; i < (int)g_kb.keys.size(); i++) if (g_kb.keys[i].r.in(-4).has(x, y)) { g_kb.hot = i; g_kb.at = now() + .42; KbHit(i); break; } }
static void DrawKb() {
    float t = g_kb.s.x; if (t < .003f) return; KbLayout(); float off = (1 - t) * 60; K.fill({ 0, 0, W, H }, fade(Bg, t)); R f = g_kb.field.mv(0, off * -.3f);
    K.text(g_kb.title, { f.x, f.y - 66, f.w - 60, 34 }, Display, 24, 600, fade(T1, t)); K.text(g_kb.hint, { f.x, f.y - 34, f.w - 60, 22 }, Text, 14, 400, fade(T2, t)); K.box(f, 16, fade(White, .08f * t)); K.ring(f.in(.5f), 16, fade(White, .16f * t));
    std::wstring s = g_kb.secret ? std::wstring(g_kb.text.size(), L'\x2022') : g_kb.text; float w = K.width(s, Text, 20, 500), av = f.w - 90, x = f.x + 20 - std::max(0.f, w - av); g_dc->PushAxisAlignedClip(R{ f.x + 14, f.y, f.w - 74, f.h }, D2D1_ANTIALIAS_MODE_ALIASED); K.text(s, { x, f.y, w + 40, f.h }, Text, 20, 500, fade(T1, t)); if (std::fmod(now(), 1.06) < .6) K.box({ x + w + 2, f.cy() - 13, 2, 26 }, 1, fade(T1, t)); g_dc->PopAxisAlignedClip();
    for (int i = 0; i < (int)g_kb.keys.size(); i++) { auto& k = g_kb.keys[i]; R r = k.r.mv(0, k.r.y > f.b() ? off : 0); bool hot = g_kb.hot == i && g_press.to > 0, ok = k.code == KC_OK, on = k.code == KC_SHIFT && g_kb.shift; if (hot) r = r.scaled(.95f); if (k.code != KC_EYE) K.box(r, k.code == KC_CLOSE ? 22 : 13, fade(ok || on ? T1 : White, (ok || on ? 1 : k.code ? .06f : .11f) * t + (hot && !ok ? .12f : 0))); C c = fade(ok || on ? OnT : T1, t);
        if (k.code == KC_SHIFT) K.glyph(0xE752, r.cx(), r.cy(), 18, c); else if (k.code == KC_BACK) K.glyph(0xE750, r.cx(), r.cy(), 19, c); else if (k.code == KC_PASTE) K.glyph(0xE77F, r.cx(), r.cy(), 18, c); else if (k.code == KC_CLOSE) K.glyph(0xE711, r.cx(), r.cy(), 15, c); else if (k.code == KC_EYE) K.glyph(0xE7B3, r.cx(), r.cy(), 18, fade(T2, t)); else if (k.cap == L" ") K.box({ r.cx() - 34, r.cy() + 8, 68, 2.5f }, 1.2f, fade(T3, t)); else K.text(k.cap, r, Text, k.code ? 16 : 21, k.code ? 600 : 500, c, Center); }
}

// ---- экран параметров ----
struct PRow { int kind; std::wstring label, hint, value; bool on = false, dim = false; std::function<void(int)> act; R r; };   // kind: K_STEP, K_TOGGLE, K_ACTION, K_DANGER, K_INFO
enum { K_INFO = 10 };
static int g_pageId = 0, g_cat = 0, g_pgHit = -1; static Spring g_pageS, g_pgY, g_catS; static std::vector<PRow> g_prows; static std::vector<int> g_cats; static R g_nav[6], g_back, g_view; static float g_pgMax = 0, g_pgBase = 0; static bool g_pgDrag = false;
static struct { int id = -1; std::wstring exe; opt::Arch arch = opt::A_NONE; bool ready = false, proton = false, busy = false; } g_pi;
struct PageInfo { int id; std::wstring exe; opt::Arch arch; bool proton; };
static Entry* ById(int id) { for (auto& e : g_all) if (e.id == id) return &e; return nullptr; }
static void PageScan(int id) {
    Entry* e = ById(id); if (!e) return; g_pi.id = id; g_pi.ready = false; std::wstring p = e->path, x = e->exe, d = e->sdir; uint32_t app = e->app;
    auto job = [id, p, x, d, app] { auto* i = new PageInfo{ id, L"", opt::A_NONE, false }; i->exe = opt::has(x) ? x : app ? (d.empty() ? L"" : opt::mainExe(d)) : opt::realExe(LinkTarget(p)); i->arch = i->exe.empty() ? opt::A_NONE : opt::archOf(i->exe); i->proton = opt::protonHere(i->exe); if (!PostMessageW(g_wnd, WM_PAGE, 0, (LPARAM)i)) delete i; };
#ifndef CUI_SHOT
    sys::bg(job);
#else
    (void)job;
#endif
}
static void OpenPage(int id) { g_page = true; g_sheet = false; g_pageId = id; g_cat = 0; g_catS.set(0); g_pgY.set(0); g_pi = {}; if (id) PageScan(id); g_dirty = true; }
static PCWSTR CatName(int c) { switch (c) { case OC_GFX: return TR(L"Graphics", L"Графика"); case OC_ARM: return TR(L"ARM translation", L"Трансляция ARM"); case OC_CPU: return TR(L"CPU and GPU", L"Процессор и GPU"); case OC_SCREEN: return TR(L"Screen", L"Экран"); case OC_RUN: return TR(L"Launch", L"Запуск"); } return TR(L"Outside games", L"Вне игр"); }
static wchar_t CatGlyph(int c) { switch (c) { case OC_GFX: return 0xE7F4; case OC_ARM: return 0xE8AB; case OC_CPU: return 0xE950; case OC_SCREEN: return 0xE8EA; case OC_RUN: return 0xE768; } return 0xE80F; }
static void OptRow(const OptDef& d, Entry* e, bool dim) {
    Opts& o = e ? e->opts : g_defs; auto i = o.find(d.key); bool own = i != o.end(); int v = own ? i->second : OptV(o, d.key); bool tog = d.vals.size() == 2 && !*d.vals[0].en; PRow r; r.kind = tog ? K_TOGGLE : K_STEP; r.label = TR(d.en, d.ru); r.hint = TR(d.hen, d.hru); r.dim = dim; r.on = v != 0;
    bool inh = e && !own && g_defs.count(d.key); r.value = OptText(d, v); if (inh) r.hint = std::wstring(TR(L"Same as for all games. ", L"Как для всех игр. ")) + r.hint; const OptDef* dp = &d; int id = e ? e->id : 0;
    r.act = [dp, id, v, tog](int dir) { Entry* q = id ? ById(id) : nullptr; if (id && !q) return; Opts& o = q ? q->opts : g_defs; int n = (int)dp->vals.size(), k = 0; for (int j = 0; j < n; j++) if (dp->vals[j].v == v) k = j; k = tog ? !k : std::clamp(k + dir, 0, n - 1); int nv = dp->vals[k].v, base = q && g_defs.count(dp->key) ? g_defs[dp->key] : dp->def; if (nv == base) o.erase(dp->key); else o[dp->key] = nv; Save(); }; g_prows.push_back(r);
}
static void PageRows() {
    g_prows.clear(); Entry* e = g_pageId ? ById(g_pageId) : nullptr; if (g_pageId && !e) { g_page = false; return; } if (e) g_cats = { OC_GFX, OC_ARM, OC_CPU, OC_SCREEN, OC_RUN }; else g_cats = { OC_GFX, OC_CPU, OC_SCREEN, OC_PHONE }; int c = g_cats[std::clamp(g_cat, 0, (int)g_cats.size() - 1)];
    auto row = [&](int kind, std::wstring l, std::wstring h, std::wstring v, bool on, std::function<void(int)> f) { PRow r; r.kind = kind; r.label = l; r.hint = h; r.value = v; r.on = on; r.act = f; g_prows.push_back(r); }; const std::wstring& x = g_pi.exe; std::wstring wait = !g_pi.ready ? TR(L"Looking for the game…", L"Ищу файлы игры…") : TR(L"Install the game first", L"Сначала установите игру");
    if (c == OC_GFX && e) {
        if (x.empty()) row(K_INFO, TR(L"DirectX through", L"DirectX через"), wait, L"", false, nullptr);
        else { bool px = g_pi.proton; row(K_STEP, TR(L"DirectX through", L"DirectX через"), px ? TR(L"DXVK 3.2.1 for DirectX 8-11, VKD3D-Proton 3.2 for DirectX 12", L"DXVK 3.2.1 для DirectX 8-11, VKD3D-Proton 3.2 для DirectX 12") : TR(L"Proton layers are often faster and more compatible", L"Со слоями Proton часто быстрее и совместимость лучше"), g_pi.busy ? L"…" : px ? TR(L"Proton layers", L"Слои Proton") : TR(L"Windows driver", L"Драйвер Windows"), px, [x](int d) { if (g_pi.busy || (d > 0) == g_pi.proton) return; g_pi.busy = true; int id = g_pi.id; opt::Arch a = g_pi.arch; sys::bg([x, id, a] { opt::protonToggle(x); auto* i = new PageInfo{ id, x, a, opt::protonHere(x) }; if (!PostMessageW(g_wnd, WM_PAGE, 0, (LPARAM)i)) delete i; }); }); }
    }
    if (c == OC_ARM && e) {
        if (x.empty()) row(K_INFO, TR(L"Program type", L"Тип программы"), wait, L"", false, nullptr);
        else if (g_pi.arch == opt::A_ARM64) row(K_INFO, TR(L"Native ARM64 program", L"Родная программа для ARM64"), TR(L"It runs without translation, there is nothing to set up", L"Работает без трансляции, настраивать нечего"), L"ARM64", false, nullptr);
        else {
            opt::Arch a = g_pi.arch; row(K_INFO, a == opt::A_X86 ? TR(L"32-bit x86 program", L"32-разрядная программа x86") : TR(L"64-bit x64 program", L"64-разрядная программа x64"), TR(L"Windows translates it for ARM on the fly (Prism). Changes work from the next start", L"Windows переводит её для ARM на ходу (Prism). Изменения действуют со следующего запуска"), opt::archName(a), false, nullptr);
            static PCWSTR pe[] = { L"Fastest", L"Safe", L"Strict", L"Very strict" }, pr[] = { L"Самая быстрая", L"Безопасная", L"Строгая", L"Очень строгая" }; int v = opt::armPreset(x); row(K_STEP, TR(L"Translation", L"Трансляция"), TR(L"If a game crashes or glitches, move one step to the right", L"Если игра падает или глючит, сдвиньте на шаг вправо"), TR(pe[v], pr[v]), false, [x, v](int d) { opt::setPreset(x, std::clamp(v + d, 0, 3)); });
            row(K_TOGGLE, TR(L"AVX and AVX2", L"AVX и AVX2"), a == opt::A_X86 ? TR(L"Show new instructions to the game", L"Показывать игре новые инструкции") : TR(L"Newer games need them. Off can help older ones", L"Нужны новым играм. Старым иногда помогает выключить"), L"", opt::avx(x, a), [x, a](int) { opt::setAvx(x, a, !opt::avx(x, a)); });
            static PCWSTR me[] = { L"Fast", L"Strict", L"Very strict", L"One core" }, mr[] = { L"Быстрая", L"Строгая", L"Очень строгая", L"Одно ядро" }; int m = opt::armCores(x); row(K_STEP, TR(L"Work on several cores", L"Работа на нескольких ядрах"), TR(L"Stricter order of memory writes, for hangs and random crashes", L"Строже порядок записи в память: от зависаний и случайных падений"), TR(me[m], mr[m]), false, [x, m](int d) { opt::setArmCores(x, std::clamp(m + d, 0, 3)); });
            for (auto& t : opt::kArm) if (!t.only || t.only == a) { PCWSTR n = t.layer; row(K_TOGGLE, TR(t.en, t.ru), TR(t.hen, t.hru), L"", opt::layer(x, n), [x, n](int) { opt::setLayers(x, { n }, opt::layer(x, n) ? nullptr : n); }); }
        }
    }
    bool px = !e || g_pi.proton; for (auto& d : OptDefs()) if (d.cat == c) { if (e && e->app && !wcscmp(d.key, L"tile")) continue; bool act = c != OC_GFX || px || !wcscmp(d.key, L"tile"); if (!wcscmp(d.key, L"ui") && OptV(e ? e->opts : g_defs, L"res")) act = false; OptRow(d, e, !act); }
    if (c == OC_SCREEN && e && !x.empty()) { PCWSTR n = L"DISABLEDXMAXIMIZEDWINDOWEDMODE"; row(K_TOGGLE, TR(L"Exclusive full screen", L"Монопольный полный экран"), TR(L"No Windows optimisations. The side panel may hide", L"Без оптимизаций Windows. Полоска может не показываться"), L"", opt::layer(x, n), [x, n](int) { opt::setLayers(x, { n }, opt::layer(x, n) ? nullptr : n); }); }
    if (c == OC_RUN && e) {
        int id = e->id; row(K_ACTION, TR(L"Launch options", L"Параметры запуска"), e->args.empty() ? TR(L"For example -windowed or -dx11", L"Например, -windowed или -dx11") : e->args, L"", false, [id](int) { if (Entry* q = ById(id)) Ask(TR(L"Launch options", L"Параметры запуска"), q->title, q->args, false, [id](std::wstring s) { if (Entry* z = ById(id)) { z->args = s; Save(); } }); });
        if (!e->app) row(K_ACTION, TR(L"Environment variables", L"Переменные среды"), e->env.empty() ? TR(L"For example DXVK_HUD=fps", L"Например, DXVK_HUD=fps") : e->env, L"", false, [id](int) { if (Entry* q = ById(id)) Ask(TR(L"Environment variables", L"Переменные среды"), TR(L"NAME=value, separated by spaces", L"ИМЯ=значение, через пробел"), q->env, false, [id](std::wstring s) { if (Entry* z = ById(id)) { z->env = s; Save(); } }); });
        row(K_INFO, TR(L"Program file", L"Файл программы"), x.empty() ? wait : x, L"", false, nullptr);
        row(K_DANGER, TR(L"Reset the settings of this game", L"Сбросить параметры этой игры"), TR(L"Everything on these pages except the DirectX layers", L"Всё на этих страницах, кроме слоёв DirectX"), L"", false, [id, x](int) { if (Entry* q = ById(id)) { q->opts.clear(); q->env.clear(); q->args.clear(); Save(); } opt::setPreset(x, 0); opt::setArmCores(x, 0); opt::setRes(x, 0); opt::setLayers(x, { L"ARM64SHOWAVX", L"ARM64HIDEAVX" }, nullptr); for (auto& t : opt::kArm) opt::setLayers(x, { t.layer }, nullptr); });
    }
    if (c == OC_PHONE) {
        row(K_TOGGLE, TR(L"Performance mode", L"Игровой режим"), TR(L"CPU and GPU at full clocks all the time", L"CPU и GPU всегда на полных частотах"), L"", On(A_GAMEMODE), [](int) { regSet(L"GameMode", !regGet(L"GameMode", 0)); g_gmBefore = -1; On(A_GAMEMODE, true); });
        static const int tv[] = { 70, 74, 78, 82, 86, 0 }; int t = opt::cpuGet(L"SoftTemp", 78), k = 5; for (int i = 0; i < 6; i++) if (tv[i] == t) k = i; row(K_STEP, TR(L"CPU temperature", L"Температура CPU"), TR(L"Clocks go down gently around this value", L"Около этого значения частоты плавно снижаются"), t ? std::to_wstring(t) + L"°" : TR(L"No limit", L"Без предела"), false, [k](int d) { opt::cpuSet(L"SoftTemp", tv[std::clamp(k + d, 0, 5)]); });
        row(K_TOGGLE, TR(L"Save battery", L"Беречь батарею"), TR(L"Lower clocks when the phone is not charging", L"Ниже частоты, когда телефон не на зарядке"), L"", opt::cpuGet(L"DcEco", 1) != 0, [](int) { opt::cpuSet(L"DcEco", !opt::cpuGet(L"DcEco", 1)); });
        row(K_TOGGLE, TR(L"Stop services in games", L"Гасить службы в игре"), TR(L"Search, updates and other background work, until you leave the game", L"Поиск, обновления и прочая фоновая работа - до выхода из игры"), L"", regGet(L"HubTrim", 1), [](int) { regSet(L"HubTrim", !regGet(L"HubTrim", 1)); });
        static PCWSTR ne[] = { L"All", L"Calls & SMS", L"Calls only", L"Do not disturb" }, nr[] = { L"Все", L"Звонки и SMS", L"Только звонки", L"Не беспокоить" };
        int nm = std::clamp((int)regGet(L"NotifInGame", 0), 0, 3);
        row(K_STEP, TR(L"Notifications in games", L"Уведомления в играх"), TR(L"Banner at the top of the screen without leaving the game", L"Плашка сверху экрана без выхода из игры"), TR(ne[nm], nr[nm]), false, [nm](int d) { regSet(L"NotifInGame", std::clamp(nm + d, 0, 3)); });
        row(K_TOGGLE, TR(L"Notification sound", L"Звук уведомлений"), TR(L"Play a chime for SMS and app alerts", L"Короткий звук при SMS и уведомлениях"), L"", regGet(L"NotifSound", 1), [](int) { regSet(L"NotifSound", !regGet(L"NotifSound", 1)); });
        row(K_TOGGLE, TR(L"Notification vibration", L"Вибрация уведомлений"), TR(L"Short vibration for incoming alerts", L"Короткая вибрация при новых уведомлениях"), L"", regGet(L"NotifVib", 1), [](int) { regSet(L"NotifVib", !regGet(L"NotifVib", 1)); });
        static PCWSTR lmNames[] = { L"", L"English", L"Русский", L"中文" };
        int lm = ui::langMode();
        row(K_STEP, TR(L"Interface language", L"Язык интерфейса"), TR(L"Applies to CerroHub, CerroPad, CerroBar and UEFI Helper", L"Меняет язык в CerroHub, CerroPad, CerroBar и UEFI Helper"), lm == 0 ? TR(L"System (Auto)", L"Авто (система)") : lmNames[lm], false, [lm](int d) { ui::setLangMode((lm + d + 4) % 4); RefreshSysTitles(); });
    }
}
static void PageLayout() {
    float ml = L.ml, top = L.port ? 74 : 24; g_back = { ml, top, 46, 46 }; float x = L.port ? ml : ml + 262, y = top + (L.port ? 124 : 76); g_view = { x, y - 8, W - ml - x, H - y + 8 }; float nx = ml, nw = 0; if (L.port) for (int c : g_cats) nw += K.width(CatName(c), Text, 14, 600); float pad = L.port ? std::clamp((W - 2 * ml - nw) / g_cats.size() - 4, 12.f, 34.f) : 0;
    for (size_t i = 0; i < g_cats.size(); i++) if (L.port) { float w = K.width(CatName(g_cats[i]), Text, 14, 600) + pad; g_nav[i] = { nx, top + 66, w, 40 }; nx += w + 4; } else g_nav[i] = { ml, y + i * 54.f, 236, 50 };
    float rh = 64, ry = y - g_pgY.x; for (auto& r : g_prows) { r.r = { x, ry, W - ml - x, rh }; ry += rh; } g_pgMax = std::max(0.f, (float)g_prows.size() * rh + 26 - (H - y));
}
static void DrawPage() {
    float t = g_pageS.x; if (t < .003f) return; Layout(); PageRows(); PageLayout(); Entry* e = g_pageId ? ById(g_pageId) : nullptr; float off = (1 - t) * 50; K.fill({ 0, 0, W, H }, fade(Bg, t)); if (e && e->bAmb) g_dc->DrawBitmap(e->bAmb, R{ 0, 0, W, H }, .5f * t, D2D1_INTERPOLATION_MODE_LINEAR);
    bool hb = g_pgHit == 900 && g_press.to > 0; K.box(hb ? g_back.scaled(.93f) : g_back, 23, fade(White, .1f * t)); K.chevron(g_back.cx(), g_back.cy(), 7, -1, fade(T1, t), 2.2f); float tx = g_back.r() + 18; if (e && (e->bIcon || e->bHalf)) { R q = { tx, g_back.y, 46, 46 }; K.image(e->bBack, q, 11, t); if (e->art->full) K.image(IconFor(*e, q.w), q, 11, t); else Pic(IconFor(*e, q.w * .62f), q.scaled(.62f), t); tx += 62; }
    K.text(e ? e->title : TR(L"All games", L"Все игры"), { tx, g_back.y - 3, W - L.ml - tx, 30 }, Display, 21, 600, fade(T1, t)); K.text(e ? TR(L"Game settings", L"Параметры игры") : TR(L"Used by every game that has no setting of its own", L"Действуют в играх, где не выбрано своё"), { tx, g_back.y + 25, W - L.ml - tx, 20 }, Text, 13, 400, fade(T2, t));
    for (size_t i = 0; i < g_cats.size(); i++) { R r = g_nav[i].mv(-off * .4f, 0); float a = sat(1 - std::fabs((float)i - g_catS.x)); bool hot = g_pgHit == 800 + (int)i && g_press.to > 0; if (a > .01f || hot) K.box(r, 14, fade(White, (.1f * a + (hot ? .05f : 0)) * t)); C c = fade(mix(T2, T1, a), t); if (L.port) K.text(CatName(g_cats[i]), r, Text, 14, 600, c, Center); else { K.glyph(CatGlyph(g_cats[i]), r.x + 26, r.cy(), 17, c); K.text(CatName(g_cats[i]), { r.x + 50, r.y, r.w - 56, r.h }, Text, 15, 600, c); } }
    if (g_prows.empty()) return; g_dc->PushAxisAlignedClip(g_view, D2D1_ANTIALIAS_MODE_ALIASED); R a = g_prows[0].r, z = g_prows.back().r; K.box(R{ a.x + off, a.y, a.w, z.b() - a.y }, 20, fade(White, .055f * t));
    for (size_t i = 0; i < g_prows.size(); i++) {
        PRow& p = g_prows[i]; R r = p.r.mv(off, 0); if (r.b() < g_view.y || r.y > H) continue; float k = t * (p.dim ? .38f : 1), cy = r.cy(), rt = r.r() - 22; bool hot = g_pgHit == (int)i && g_press.to > 0 && p.act; if (hot) K.box(r, 20, fade(White, .05f * t)); if (i) K.line(r.x + 22, r.y, rt, r.y, fade(White, .06f * t)); float cw = p.kind == K_STEP ? (L.port ? 210 : 250) : p.kind == K_TOGGLE ? 76 : p.kind == K_INFO ? 70 : 40;
        K.text(p.label, { r.x + 22, cy - 23, r.w - 44 - cw, 24 }, Text, 15.5f, 600, fade(p.kind == K_DANGER ? Red : T1, k)); K.text(p.hint, { r.x + 22, cy + 1, r.w - 44 - cw, 20 }, Text, 12.5f, 400, fade(T2, k * .9f));
        if (p.kind == K_STEP) { K.chevron(rt - cw + 14, cy, 6, -1, fade(T2, k), 2); K.chevron(rt - 6, cy, 6, 1, fade(T2, k), 2); K.text(p.value, { rt - cw + 24, r.y, cw - 40, r.h }, Text, 15, 600, fade(T1, k), Center); }
        else if (p.kind == K_TOGGLE) { int key = 5000 + g_cat * 100 + (int)i; bool fresh = !g_tog.count(key); Spring& s = g_tog[key]; if (fresh || s.x < 0) s.set(p.on); s.to = p.on; if (s.x != s.to) g_dirty = true; if (p.dim) K.box({ rt - 46, cy - 14, 46, 28 }, 14, fade(White, .08f * t)); else K.toggle(rt, cy, s.x); } else if (p.kind == K_ACTION) K.chevron(rt - 6, cy, 6, 1, fade(T3, k), 2); else if (!p.value.empty()) K.text(p.value, { rt - 90, r.y, 90, r.h }, Text, 15, 600, fade(T2, k), Right);
    }
    g_dc->PopAxisAlignedClip(); if (g_pgMax > 0) { float vh = g_view.h - 30, h = vh * vh / (vh + g_pgMax), y = g_view.y + 8 + (vh - h) * sat(g_pgY.x / g_pgMax); K.box({ g_view.r() + 10, y, 3, h }, 1.5f, fade(White, .2f * t)); }
}
static void ClosePage() { g_page = false; g_dirty = true; }
static void SetCat(int c) { if (g_cats.empty()) return; c = std::clamp(c, 0, (int)g_cats.size() - 1); if (c == g_cat) return; g_cat = c; g_catS.to = (float)c; g_pgY.set(0); for (auto& t : g_tog) if (t.first >= 5000) t.second.x = -1; g_dirty = true; }
static int PageHit(float x, float y) { if (g_back.in(-10).has(x, y)) return 900; for (size_t i = 0; i < g_cats.size(); i++) if (g_nav[i].has(x, y)) return 800 + (int)i; if (y >= g_view.y) for (size_t i = 0; i < g_prows.size(); i++) if (g_prows[i].r.has(x, y)) return (int)i; return -1; }
static void PageDown(float x, float y) { PageLayout(); g_pgHit = PageHit(x, y); g_pgDrag = false; g_pgBase = g_pgY.x; g_pgY.v = 0; g_pgY.to = g_pgY.x; }
static void PageMove(float x, float y) {
    float d = y - g_dy; if (!g_pgDrag && std::fabs(d) > 9 && std::fabs(d) > std::fabs(x - g_dx) && g_dx >= g_view.x && g_dy > g_view.y) { g_pgDrag = true; g_pgHit = -1; g_press.to = 0; g_dy = y; d = 0; g_pgBase = g_pgY.x; g_lx = y; g_lt = now(); g_vel = 0; } if (!g_pgDrag) return;
    float s = g_pgBase - d; if (s < 0) s *= .35f; if (s > g_pgMax) s = g_pgMax + (s - g_pgMax) * .35f; double t = now(); float dt = (float)(t - g_lt); if (dt > .001f) { g_vel = lerp(g_vel, -(y - g_lx) / dt, .5f); g_lx = y; g_lt = t; } g_pgY.x = g_pgY.to = s; g_pgY.v = 0; g_dirty = true;
}
static void PageUp(float x, float y) {
    if (g_pgDrag) { g_pgDrag = false; if (now() - g_lt > .08) g_vel = 0; g_pgY.v = std::clamp(g_vel, -4000.f, 4000.f); g_pgY.to = std::clamp(g_pgY.x + g_vel * .14f, 0.f, g_pgMax); return; } PageLayout(); int h = PageHit(x, y); if (h != g_pgHit || h < 0) { g_pgHit = -1; return; }
    if (h == 900) ClosePage(); else if (h >= 800) SetCat(h - 800); else if (h < (int)g_prows.size() && g_prows[h].act && !g_prows[h].dim) { auto f = g_prows[h].act; R r = g_prows[h].r; f(g_prows[h].kind == K_STEP && x < r.r() - 22 - (L.port ? 105 : 125) ? -1 : 1); }
}

// ---- вкладка Steam ----
static R g_qrBox, g_pwBtn; static std::string g_qrText; static Qr g_qr;
static int SteamState() { std::lock_guard<std::mutex> l(steam::g_mx); return steam::g_st; }
static std::wstring SteamText() { std::lock_guard<std::mutex> l(steam::g_mx); return !steam::g_err.empty() ? steam::g_err : steam::g_note; }
static bool SteamGate() { return g_tab == STEAM && SteamState() != steam::IN_; }   // вместо карусели - вход
static void SteamPass() { Ask(TR(L"Steam account name", L"Логин Steam"), TR(L"The name you sign in with, not the profile name", L"Имя для входа, а не имя профиля"), L"", false, [](std::wstring u) { if (u.empty()) return; Ask(TR(L"Password", L"Пароль"), TR(L"It goes only to Valve, encrypted, and is not saved on the phone", L"Уходит только в Valve, в зашифрованном виде, и не сохраняется на телефоне"), L"", true, [u](std::wstring p) { if (!p.empty()) sys::bg([u, p] { steam::password(u, p); }); }); }); }
static void SteamCode() { Ask(TR(L"Steam Guard code", L"Код Steam Guard"), SteamText(), L"", false, [](std::wstring c) { if (!c.empty()) sys::bg([c] { steam::code(c); }); }); }
static void SteamMain() { int s = SteamState(); if (s == steam::CODE) SteamCode(); else if (s == steam::PASS) { steam::cancel(); g_dirty = true; } else sys::bg([] { steam::qr(); }); }
static void DrawSteamGate(float a) {
    int st = SteamState(); std::string url; { std::lock_guard<std::mutex> l(steam::g_mx); url = steam::g_url; } if (url != g_qrText) { g_qrText = url; g_qr = Qr(); if (!url.empty()) g_qr.make(url); }
    float s = std::min(L.title.y - L.tileY - 6, 268.f); g_qrBox = { L.ml, L.tileY, s, s }; K.box(g_qrBox, 22, fade(g_qr.n ? White : S1, a)); if (g_qr.n) { float m = std::floor((s - 34) * g_sc / g_qr.n) / g_sc, o = (s - m * g_qr.n) / 2; auto am = g_dc->GetAntialiasMode(); g_dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED); for (int y = 0; y < g_qr.n; y++) for (int x = 0; x < g_qr.n;) { if (!g_qr.at(x, y)) { x++; continue; } int e = x; while (e < g_qr.n && g_qr.at(e, y)) e++; K.fill({ g_qrBox.x + o + x * m, g_qrBox.y + o + y * m, (e - x) * m, m }, fade(Black, a)); x = e; } g_dc->SetAntialiasMode(am); }
    else K.glyph(st == steam::PASS || st == steam::CODE ? 0xE72E : 0xED14, g_qrBox.cx(), g_qrBox.cy(), 54, fade(T3, a));
    float x = L.port ? L.ml : g_qrBox.r() + 40, w = W - L.ml - x, y = L.port ? g_qrBox.b() + 34 : g_qrBox.y + 6; static const wchar_t* en[] = { L"Open the Steam app on another phone", L"Tap the shield (Steam Guard), then “Scan a QR code”", L"Point the camera at this code and confirm" }; static const wchar_t* ru[] = { L"Откройте приложение Steam на другом телефоне", L"Нажмите щит (Steam Guard), затем «Сканировать QR-код»", L"Наведите камеру на этот код и подтвердите вход" };
    for (int i = 0; i < 3; i++) { K.disc(x + 14, y + 16, 14, fade(White, .1f * a)); K.text(std::to_wstring(i + 1), { x, y + 2, 28, 28 }, Text, 14, 600, fade(T1, a), Center); K.text(TR(en[i], ru[i]), { x + 42, y + 2, w - 42, 28 }, Text, 16, 500, fade(T1, a)); y += 46; }
    PCWSTR b = TR(L"Sign in with a password", L"Войти по паролю"); g_pwBtn = { x, y + 12, K.width(b, Text, 15, 600) + 78, 50 }; Button(H_SPW, g_pwBtn, b, 0xE72E, false, a);
}
// Обновляет карусель по списку из Steam: свои параметры игр сохраняются
static void SteamMerge() {
    if (g_lift.on) return;
    std::vector<steam::Game> v; bool fresh; { std::lock_guard<std::mutex> l(steam::g_mx); fresh = steam::g_fresh; if (fresh) { v = steam::g_games; steam::g_fresh = false; } }
    uint32_t cur = 0; if (g_tab == STEAM) if (Entry* s = Sel()) cur = s->app; if (fresh) { std::set<uint32_t> ids; for (auto& g : v) ids.insert(g.id); for (size_t i = g_all.size(); i-- > 0;) if (g_all[i].app && !ids.count(g_all[i].app) && !RunOf(&g_all[i])) { g_all[i].drop(); g_all.erase(g_all.begin() + i); } for (auto& g : v) { Entry* e = nullptr; for (auto& x : g_all) if (x.app == g.id) e = &x; if (!e) { Entry n; n.id = g_nextId++; n.tab = STEAM; n.app = g.id; n.path = L"steam:" + std::to_wstring(g.id); n.pad = L"fps_shooter"; g_all.push_back(n); e = &g_all.back(); } e->title = g.name; e->mins = g.mins; e->last = g.last; } }
    auto in = steam::installed(); auto dl = steam::dlSnap();
    for (auto& e : g_all) if (e.app) {
        auto i = in.find(e.app);
        e.have = i != in.end() && i->second.ready;
        e.pct = i == in.end() ? -1 : i->second.pct;
        e.sdir = i == in.end() ? L"" : i->second.dir;
        e.sDown = i == in.end() ? 0 : i->second.downB;
        e.sTotal = i == in.end() ? 0 : i->second.totalB;
        e.sSize = i != in.end() && i->second.diskB ? i->second.diskB : (i != in.end() && i->second.totalB ? i->second.totalB : steam::sizeOf(e.app));
        if (dl.active && dl.app == e.app) {
            e.have = false; e.pct = std::max(0, dl.pct);
            if (dl.totalB > 0) { e.sDown = dl.downB; e.sTotal = dl.totalB; e.sSize = dl.totalB; }
        }
    }
    std::stable_sort(g_all.begin(), g_all.end(), [](const Entry& a, const Entry& b) { if (!a.app || !b.app) return !a.app && b.app; if (a.have != b.have) return a.have; if (a.last != b.last) return a.last > b.last; return a.title < b.title; }); if (fresh) Save();
    bool move = false; std::vector<int> l; for (int i = 0; i < (int)g_all.size(); i++) if (Shown(g_all[i])) l.push_back(i); std::wstring k; for (auto& e : g_all) if (e.app) k += std::to_wstring(e.app) + L":" + std::to_wstring(e.pct) + L":" + std::to_wstring(e.sDown >> 20) + L":" + std::to_wstring(e.sSize >> 20) + L" "; static std::wstring was; if (k == was && l == g_list) return; was = k;
    move = l != g_list; g_list = l; g_sel = std::clamp(g_sel, 0, std::max(0, (int)l.size() - 1)); if (cur) for (int i = 0; i < (int)l.size(); i++) if (g_all[l[i]].app == cur) g_sel = i; if (move || fresh) g_scroll.set((float)g_sel); g_dirty = true;
}
// Обложки Steam держим в памяти только рядом с выбранной игрой: библиотека бывает на сотни игр
static void SteamArt() { static int last = -1; static size_t n = 0; if (g_tab != STEAM) { last = -1; return; } if (g_sel == last && n == g_list.size()) return; last = g_sel; n = g_list.size(); std::vector<Entry*> v; for (int d = 0; d < 9; d++) for (int s : { g_sel + d, g_sel - d }) if (s >= 0 && s < (int)g_list.size()) { Entry& e = g_all[g_list[s]]; if (d <= 4 && e.app && !e.have && !e.sSize) steam::requestSize(e.app); if (!e.art && !e.asked) { e.asked = true; v.push_back(&e); } } for (int i = 0; i < (int)g_list.size(); i++) if (std::abs(i - g_sel) > 24) { Entry& e = g_all[g_list[i]]; if (e.art) { e.drop(); e.art.reset(); e.asked = false; e.in.set(0); } } if (!v.empty()) QueueArt(v); }
static void SteamTick() { static double at = 0; bool dl = steam::dlApp() != 0; if (g_tab != STEAM || g_drag || now() - at < (dl ? 1.5 : 4.0)) return; at = now(); if (SteamState() == steam::IN_) { SteamMerge(); if (now() - steam::g_gameAt > 1800) sys::bg([] { steam::library(); }); } }
