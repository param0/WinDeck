// hub_view.h - внешний вид и касания CerroHub. Все размеры в логических точках.
#pragma once

// ---- раскладка ----
static Entry* ById(int); static void SetCat(int); static int SteamState(); static std::wstring SteamText(); static bool SteamGate(); static void DrawSteamGate(float); static void SteamPass(); static void SteamMain(); static void DrawPage(); static void DrawKb(); static void SteamArt(); static ID2D1Bitmap* IconFor(Entry&, float); static void Pic(ID2D1Bitmap*, const R&, float); static void Button(int, const R&, const std::wstring&, wchar_t, bool, float);
static struct { bool port, camRight; float ml, top, F, B, gap, tileY, titleSz; R tab[4], back, bell, lang, search, perf, play, opts, desk, meta, title; } L;
enum { H_TAB = 1, H_PLAY = 10, H_OPTS, H_DESK, H_SPW, H_BACK, H_BELL, H_LANG, H_SEARCH, H_PERF, H_TILE = 100, H_ROW = 1000, H_ROWPREV = 2000 };
static Spring g_playW, g_hero; static int g_hit = 0, g_hitDraw = 0; static bool g_drag = false; static float g_dx, g_dy, g_lx, g_base, g_vel; static double g_lt, g_downAt = 0, g_backAt = 0; static float g_bx = 0, g_by = 0; static int g_sheetMode = 0;   // 1 - выбор папки, 2 - уведомления, 3 - язык, 4 - загрузки Steam
struct NotifItem { std::wstring tm, kind, app, title, body, who; };
static std::vector<NotifItem> g_nlist;
static int NotifUnread() { DWORD v = 0, s = 4; return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Cerro", L"NotifUnread", RRF_RT_REG_DWORD, nullptr, &v, &s) ? 0 : (int)v; }
static void ClearUnread() { DWORD v = 0; RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Cerro", L"NotifUnread", REG_DWORD, &v, 4); }
static void LoadNotifs() {
    g_nlist.clear();
    if (FILE* f = _wfopen(g_notifs.c_str(), L"rb")) {
        char b[4096];
        while (fgets(b, sizeof(b), f) && g_nlist.size() < 9) {
            b[strcspn(b, "\r\n")] = 0; if (!b[0]) continue;
            std::vector<std::string> p(1); for (char* c = b; *c; c++) if (*c == '\t') p.emplace_back(); else p.back().push_back(*c);
            if (p.size() >= 6) g_nlist.push_back({ W16(p[1]), W16(p[2]), W16(p[3]), W16(p[4]), W16(p[5]), p.size() > 6 ? W16(p[6]) : L"" });
        }
        fclose(f);
    }
}
static void OpenNotifs() { LoadNotifs(); ClearUnread(); g_sheetMode = 2; g_sheet = true; g_dirty = true; }
static void OpenLang() { g_sheetMode = 3; g_sheet = true; g_dirty = true; }
// Поднятая плитка: ins - место, куда она встанет, into - плитка, с которой она сложится в папку
static struct { int id = 0; bool on = false; float x = 0, y = 0, gx = 0, gy = 0; int ins = 0, into = 0, tab = -1; bool out = false; Spring s, hot; } g_lift;

// Состояния переключателей опрашиваются не чаще четырёх раз в секунду
static bool On(int a, bool force = false) { static std::unordered_map<int, std::pair<double, bool>> c; auto& v = c[a]; double t = now(); if (force || t - v.first > .25) v = { t, SysOn(a) }; return v.second; }
static std::wstring StatusKey() {
    SYSTEMTIME t; GetLocalTime(&t); SYSTEM_POWER_STATUS p = {}; GetSystemPowerStatus(&p); wchar_t b[96]; swprintf(b, 96, L"%d:%d %d%d ", t.wHour, t.wMinute, p.BatteryLifePercent, p.ACLineStatus); std::wstring s = b;
    for (int a : { A_GAMEMODE, A_PAD, A_AUTOSTART, A_OVERLAY }) s += On(a) ? L'1' : L'0'; for (auto& r : g_runs) s += r->seen ? L'+' : L'-'; s += L'#' + std::to_wstring(NotifUnread()); return s;
}
static bool HasSteam() { static double at = 0; static bool has = false; if (now() - at > 2) { at = now(); has = !steam::dir().empty(); } return has; }
static std::wstring PlayText(const Entry* e) {
    if (g_tab == STEAM && (!e || SteamGate())) { switch (SteamState()) { case steam::QR: return TR(L"New code", L"Новый код"); case steam::PASS: return TR(L"Cancel", L"Отмена"); case steam::CODE: return TR(L"Enter the code", L"Ввести код"); case steam::OUT_: return TR(L"Show QR code", L"Показать QR-код"); } return TR(L"Refresh", L"Обновить"); }
    if (e && e->app && !RunOf(e)) {
        if (steam::g_setup) return TR(L"Please wait…", L"Подождите…");
        if (!e->have) {
            if (steam::dlApp() == e->app) return TR(L"Cancel", L"Отмена");
            return e->pct >= 0 ? TR(L"Resume download", L"Докачать") : TR(L"Install", L"Установить");
        }
        return TR(L"Play", L"Играть");
    }
    if (!e) return TR(L"Add", L"Добавить"); if (e->fold) return TR(L"Open", L"Открыть"); if (auto* r = RunOf(e)) return r->seen ? TR(L"Resume", L"Продолжить") : TR(L"Starting…", L"Запускается…"); if (e->tab == GAMES) return TR(L"Play", L"Играть"); if (e->tab == APPS) return TR(L"Open", L"Открыть");
    bool on = On(e->act), sure = now() < g_confirmTill;
    switch (e->act) { case A_GAMEMODE: case A_AUTOSTART: case A_OVERLAY: return on ? TR(L"Turn off", L"Выключить") : TR(L"Turn on", L"Включить"); case A_PAD: return on ? TR(L"Hide", L"Скрыть") : TR(L"Show", L"Показать"); case A_DESKTOP: return TR(L"Go", L"Перейти");
    case A_RESTART: return sure ? TR(L"Tap again", L"Нажмите ещё раз") : TR(L"Restart", L"Перезагрузить"); case A_POWEROFF: return sure ? TR(L"Tap again", L"Нажмите ещё раз") : TR(L"Power off", L"Выключить"); }
    return TR(L"Open", L"Открыть");
}
static std::wstring MetaText(const Entry* e) {
    if (g_tab == STEAM && (!e || SteamGate())) return SteamText(); if (!e) return L"";
    if (e->app && !RunOf(e)) {
        if (steam::g_setup) return steam::g_setup == 1 ? TR(L"Downloading Steam…", L"Скачиваю Steam…") : TR(L"Installing Steam…", L"Устанавливаю Steam…");
        auto dl = steam::dlSnap();
        if (dl.active && dl.app == e->app) {
            std::wstring m = dl.stage.empty() ? TR(L"Downloading", L"Скачивается") : dl.stage;
            if (dl.totalB > 0) m += L"  " + steam::fmtBytes(dl.downB) + L" / " + steam::fmtBytes(dl.totalB) + L" · " + std::to_wstring(std::max(0, dl.pct)) + L" %";
            else if (dl.pct > 0) m += L" · " + std::to_wstring(dl.pct) + L" %";
            return m;
        }
        if (!dl.err.empty() && dl.app == e->app) return dl.err;
        std::wstring m;
        if (e->have) {
            m = TR(L"Installed", L"Установлена");
            if (e->sSize > 0) m += L" · " + steam::fmtBytes(e->sSize);
        } else if (e->pct >= 0) {
            m = TR(L"Downloading", L"Скачивается");
            if (e->sTotal > 0) m += L"  " + steam::fmtBytes(e->sDown) + L" / " + steam::fmtBytes(e->sTotal) + L" · " + std::to_wstring(e->pct) + L" %";
            else m += L" · " + std::to_wstring(e->pct) + L" %";
        } else {
            m = TR(L"Not installed", L"Не установлена");
            if (e->sSize > 0) m += std::wstring(L" · ~") + steam::fmtBytes(e->sSize);
        }
        if (e->mins >= 60) m += std::wstring(TR(L"   Played: ", L"   Сыграно: ")) + std::to_wstring(e->mins / 60) + TR(L" h", L" ч");
        return m;
    }
    if (e->fold) { std::wstring m; int n = 0; for (auto& x : g_all) if (x.dir == e->fold && ++n <= 4) m += (m.empty() ? L"" : L",  ") + x.title; if (n > 4) m += std::wstring(TR(L"  and ", L"  и ещё ")) + std::to_wstring(n - 4) + TR(L" more", L""); return m; }
    if (auto* r = RunOf(e)) return r->seen ? TR(L"Running", L"Запущено") : L""; if (e->tab == GAMES) return e->pad.empty() ? TR(L"No touch gamepad", L"Без сенсорного геймпада") : e->pad == L"bar" ? TR(L"Side panel with quick settings, no gamepad", L"Полоска с быстрыми настройками, без геймпада") : std::wstring(TR(L"Gamepad layout: ", L"Раскладка геймпада: ")) + PadName(e->pad);
    bool on = On(e->act);
    switch (e->act) {
    case A_DEFAULTS: return TR(L"Clocks, temperature and refresh rate for all games", L"Частоты, температура и частота экрана для всех игр"); case A_DESKTOP: return TR(L"Brings back Explorer and the taskbar", L"Вернёт проводник и панель задач"); case A_FILES: return TR(L"A single window, no desktop", L"Отдельное окно, без рабочего стола"); case A_GAMEMODE: return on ? TR(L"On. CPU and GPU at full clocks", L"Включён. CPU и GPU на полных частотах") : TR(L"Off. Clocks follow the load", L"Выключен. Частоты зависят от нагрузки");
    case A_PAD: return on ? TR(L"On screen", L"На экране") : TR(L"Hidden", L"Скрыт"); case A_AUTOSTART: return on ? TR(L"On. CerroHub opens when Windows starts", L"Включён. CerroHub открывается вместе с Windows") : TR(L"Off", L"Выключен");
    case A_OVERLAY: return on ? TR(L"On. Double-tap it to choose what it shows", L"Включён. Двойное нажатие по нему открывает выбор показателей") : TR(L"FPS, clocks and temperatures on top of games", L"FPS, частоты и температуры поверх игр"); case A_PANEL: return TR(L"Flashlight, mobile data, refresh rate", L"Фонарик, мобильные данные, частота экрана"); }
    return L"";
}
static float Round(const R& r) { return r.w * lerp(.225f, .1f, sat((r.h / r.w - 1) * 2)); }   // скругление: у вертикальных обложек меньше
static float TileW(int i) { return lerp(L.B, L.F, smooth(1 - std::fabs((float)i - g_scroll.x)) * (1 - sat(g_lift.s.x))); }
static R TileR(int i) {   // верхний край общий, выбранная плитка растёт вправо и вниз
    float s = g_scroll.x, x = L.ml; int k = (int)std::floor(s); float fr = s - k; for (int j = 0; j < k; j++) x -= TileW(j) + L.gap; x -= fr * (TileW(k) + L.gap); if (k < 0) x = L.ml - s * (L.F + L.gap);
    for (int j = 0; j < i; j++) x += TileW(j) + L.gap; x += g_all[g_list[i]].sh.x; float w = TileW(i); return { x, L.tileY, w, w * (g_tab == STEAM ? 1.5f : 1) };
}
static PCWSTR TabName(int i) { switch (kTabs[i]) { case GAMES: return TR(L"Games", L"Игры"); case STEAM: return L"Steam"; case APPS: return TR(L"Apps", L"Приложения"); default: return TR(L"System", L"Система"); } }
static void Layout() {
    L.port = H > W; L.ml = L.port ? 30 : 72; L.top = L.port ? 80 : 28; L.F = L.port ? std::min(W * .4f, 230.f) : std::clamp(H * .315f, 130.f, 230.f); L.B = L.F * .7f; L.gap = 16; L.tileY = L.top + (L.port ? 92 : 72); L.titleSz = L.port ? 34 : 46;
    DEVMODEW d = {}; d.dmSize = sizeof(d); static double at = 0; static bool right = false; if (now() - at > 2) { at = now(); right = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) && d.dmDisplayOrientation == DMDO_90; } L.camRight = right;
    float x = L.ml; for (int i = 0; i < 4; i++) { float w = K.width(TabName(i), Text, 19, 600); L.tab[i] = { x, L.top, w, 36 }; x += w + 30; }
    { Entry* f = FolderOf(g_open); L.back = { L.ml - 12, L.top - 6, f ? K.width(f->title, Text, 19, 600) + 60 : 0, 48 }; }
    Entry* e = Sel(); float bh = 54, y = H - (L.port ? 56 : 42) - bh; L.play = { L.ml, y, g_playW.x, bh }; L.opts = { L.play.r() + 12, y, bh, bh }; float dw = L.port ? bh : K.width(TR(L"Desktop", L"Рабочий стол"), Text, 15, 600) + 72; L.desk = { W - L.ml - dw, y, dw, bh };
    bool m = !MetaText(e).empty(); L.meta = { L.ml, y - 46, W - 2 * L.ml, 22 }; L.title = { L.ml - 1, y - (m ? 50 : 26) - L.titleSz * 1.3f, W - 2 * L.ml, L.titleSz * 1.3f };
    if (g_tab == STEAM) { L.F = std::min(L.port ? W * .42f : 230.f, (L.title.y - L.tileY - 18) / 1.5f); L.B = L.F * .72f; }
}

// ---- панель настроек ----
enum { RW_PAD = 1, RW_GAMEMODE, RW_TRIM, RW_AUTO, RW_OVERLAY, RW_FILES, RW_ADD, RW_MOVE, RW_REMOVE, RW_CLOSE, RW_DESKTOP, RW_OVCFG, RW_SETUP, RW_SLIB, RW_SOPEN, RW_SOUT, RW_SDOWN, RW_SDLCANCEL, RW_SFILT, RW_SSEARCH, RW_SVER, RW_SUNINST, RW_FOLDER, RW_RENAME, RW_DISBAND, RW_NEWDIR, RW_NODIR, RW_NCLEAR, RW_NOPT, RW_LANG = 50, RW_NITEM = 60, RW_DIR = 100 }; enum { K_STEP, K_TOGGLE, K_ACTION, K_DANGER };
struct Row { int id, kind; wchar_t glyph; std::wstring label, value; bool on; int group; R r; }; static std::vector<Row> g_rows; static R g_card;
static bool RowOn(int id) { switch (id) { case RW_GAMEMODE: return On(A_GAMEMODE); case RW_TRIM: return regGet(L"HubTrim", 1); case RW_AUTO: return On(A_AUTOSTART); case RW_OVERLAY: return On(A_OVERLAY); } return false; }
static void Rows() {
    g_rows.clear(); Entry* e = Sel(); auto add = [&](int id, int kind, wchar_t g, PCWSTR t, int grp, std::wstring v = L"") { g_rows.push_back({ id, kind, g, t, v, RowOn(id), grp, {} }); }; bool item = e && e->tab != SYSTEM && !SteamGate(), game = item && e->tab != APPS && !e->fold;
    if (g_sheetMode == 4) {
        auto dl = steam::dlSnap();
        if (dl.active) {
            std::wstring pr = dl.totalB > 0 ? (steam::fmtBytes(dl.downB) + L" / " + steam::fmtBytes(dl.totalB)) : (std::to_wstring(std::max(0, dl.pct)) + L" %");
            add(0, K_ACTION, 0xE896, dl.title.c_str(), 0, pr);
            add(0, K_ACTION, 0xE946, dl.stage.empty() ? TR(L"Downloading", L"Скачивается") : dl.stage.c_str(), 0, std::to_wstring(std::max(0, dl.pct)) + L" %");
            add(RW_SDLCANCEL, K_DANGER, 0xE711, TR(L"Cancel download", L"Отменить загрузку"), 1);
        } else {
            add(0, K_ACTION, 0xE896, TR(L"No active downloads", L"Активных загрузок нет"), 0);
            if (!dl.err.empty()) add(0, K_ACTION, 0xE7BA, dl.err.c_str(), 0);
        }
    } else if (g_sheetMode == 3) {
        int lm = ui::langMode();
        auto lrow = [&](int m, PCWSTR lbl) { add(RW_LANG + m, K_ACTION, lm == m ? 0xE73E : 0xE774, lbl, 0, lm == m ? L"●" : L""); };
        lrow(0, TR(L"System (Auto)", L"Авто (система)"));
        lrow(2, L"Русский");
        lrow(1, L"English");
        lrow(3, L"中文");
    } else if (g_sheetMode == 2) {
        if (g_nlist.empty()) add(0, K_ACTION, 0xEA8F, TR(L"No notifications yet", L"Уведомлений пока нет"), 0);
        else for (size_t i = 0; i < g_nlist.size() && i < 8; i++) {
            auto& n = g_nlist[i]; wchar_t ic = n.kind == L"sms" ? 0xE8BD : n.kind == L"missed" ? 0xE778 : 0xEA8F;
            std::wstring lbl = (n.title.empty() ? n.app : n.title) + (n.body.empty() ? L"" : L" · " + n.body);
            add(RW_NITEM + (int)i, K_ACTION, ic, lbl.c_str(), 0, n.tm);
        }
        add(RW_NOPT, K_ACTION, 0xE713, TR(L"Notification settings", L"Настройки уведомлений"), 1);
        if (!g_nlist.empty()) add(RW_NCLEAR, K_DANGER, 0xE74D, TR(L"Clear all", L"Очистить всё"), 1);
    } else if (g_sheetMode == 1 && item) { for (auto& f : g_all) if (f.fold && f.tab == e->tab && f.fold != e->dir && g_rows.size() < 9) add(RW_DIR + f.fold, K_ACTION, 0xE8B7, f.title.c_str(), 0); add(RW_NEWDIR, K_ACTION, 0xE8F4, TR(L"New folder", L"Новая папка"), 1); if (e->dir) add(RW_NODIR, K_ACTION, 0xE7A7, TR(L"Take out of the folder", L"Вынуть из папки"), 1); } else {
    if (item && RunOf(e)) add(RW_CLOSE, K_DANGER, 0xE711, RunOf(e)->asked ? TR(L"Force quit", L"Завершить принудительно") : TR(L"Close program", L"Закрыть программу"), 0);
    if (game) add(RW_SETUP, K_ACTION, 0xE713, TR(L"Game settings", L"Параметры игры"), 0); if (game) add(RW_PAD, K_STEP, 0xE7FC, TR(L"Gamepad", L"Геймпад"), 0, PadName(e->pad));
    if (g_tab == STEAM && SteamState() == steam::IN_) {
        add(RW_SSEARCH, K_ACTION, 0xE721, g_steamQuery.empty() ? TR(L"Search games", L"Поиск игр") : TR(L"Clear search", L"Сбросить поиск"), 0, g_steamQuery);
        add(RW_SFILT, K_ACTION, 0xE71C, g_steamInstOnly ? TR(L"Show all games", L"Показать все игры") : TR(L"Installed only", L"Только установленные"), 0);
        add(RW_SDOWN, K_ACTION, 0xE896, TR(L"Downloads", L"Загрузки Steam"), 0);
        if (e && e->app && e->have) { add(RW_SVER, K_ACTION, 0xE73E, TR(L"Verify files", L"Проверить файлы"), 1); add(RW_SUNINST, K_DANGER, 0xE74D, TR(L"Uninstall game", L"Удалить игру"), 1); }
        add(RW_SLIB, K_ACTION, 0xE72C, TR(L"Refresh the library", L"Обновить библиотеку"), 1); add(RW_SOPEN, K_ACTION, 0xE8A7, TR(L"Open Steam", L"Открыть Steam"), 1); add(RW_SOUT, K_DANGER, 0xF3B1, TR(L"Sign out", L"Выйти из учётной записи"), 2);
    } else {
    if (item && e->fold) { add(RW_RENAME, K_ACTION, 0xE8AC, TR(L"Rename", L"Переименовать"), 0); add(RW_DISBAND, K_ACTION, 0xE7A7, TR(L"Take everything out", L"Вынуть всё из папки"), 0); } else if (item && !e->app) add(RW_FOLDER, K_ACTION, 0xE8F4, TR(L"Put into a folder", L"Положить в папку"), 0);
    if (item && !e->app) { add(RW_MOVE, K_ACTION, 0xE8AB, e->tab == GAMES ? TR(L"Move to Apps", L"Перенести в «Приложения»") : TR(L"Move to Games", L"Перенести в «Игры»"), 0); if (!e->fold) add(RW_REMOVE, K_DANGER, 0xE74D, TR(L"Remove from the list", L"Убрать из списка"), 0); }
    add(RW_GAMEMODE, K_TOGGLE, 0xE945, TR(L"Performance mode", L"Игровой режим"), 1); add(RW_TRIM, K_TOGGLE, 0xE9F5, TR(L"Stop services in games", L"Гасить службы в игре"), 1); add(RW_OVERLAY, K_TOGGLE, 0xE9D9, TR(L"Monitor on screen", L"Монитор на экране"), 1); add(RW_OVCFG, K_ACTION, 0xE9D2, TR(L"Choose readings", L"Что показывать"), 1); add(RW_AUTO, K_TOGGLE, 0xE768, TR(L"Start with Windows", L"Запуск вместе с Windows"), 1);
    add(RW_ADD, K_ACTION, 0xE710, TR(L"Add a program", L"Добавить программу"), 2); add(RW_FILES, K_ACTION, 0xE8B7, TR(L"Files", L"Проводник"), 2); if (!item || L.port) add(RW_DESKTOP, K_ACTION, 0xE7F4, TR(L"Windows desktop", L"Рабочий стол Windows"), 2); } }
    float w = std::min(L.port ? 560.f : 396.f, W - 40), mr = L.camRight && !L.port ? 66 : 20, head = item ? 84 : 66, gap = 10, pad = 14; int n = (int)g_rows.size(), groups = 1; for (int i = 1; i < n; i++) if (g_rows[i].group != g_rows[i - 1].group) groups++;
    float rh = std::clamp((H - 40 - head - pad - gap * (groups - 1)) / n, 36.f, 52.f), h = head + n * rh + gap * (groups - 1) + pad; float t = g_sheetS.x; g_card = { W - mr - w + (1 - t) * (w + mr + 30), L.port ? H - 20 - h : (H - h) / 2, w, h };
    float y = g_card.y + head; for (int i = 0; i < n; i++) { if (i && g_rows[i].group != g_rows[i - 1].group) y += gap; g_rows[i].r = { g_card.x + pad, y, w - 2 * pad, rh }; y += rh; }
}
static void OpenSheet() { g_sheetMode = 0; ScanPads(); for (auto& t : g_tog) t.second.x = -1; g_sheet = true; g_dirty = true; }
static int NewFolder(int before) {   // пустая папка встаёт на место плитки before
    int f = 1; for (auto& x : g_all) f = std::max(f, x.fold + 1); Entry n; n.id = g_nextId++; n.tab = g_tab; n.fold = f; n.title = TR(L"Folder", L"Папка"); n.path = L"folder:" + std::to_wstring(f); n.in.set(1); size_t at = 0; while (at < g_all.size() && g_all[at].id != before) at++; g_all.insert(g_all.begin() + at, n); return f;
}
static void AfterMove(int id) { TidyFolders(); Save(); float x = g_scroll.x; Filter(false); for (int i = 0; i < (int)g_list.size(); i++) if (g_all[g_list[i]].id == id) g_sel = i; g_scroll.x = std::clamp(x, 0.f, (float)std::max(0, (int)g_list.size() - 1)); g_scroll.to = (float)g_sel; g_dirty = true; }
static void PutInto(int fold) { Entry* e = Sel(); if (!e) return; int id = e->id, prev = e->dir; if (fold < 0) { fold = NewFolder(prev ? FolderOf(prev)->id : id); e = ById(id); } e->dir = fold; g_sheet = false; if (prev) { g_open = fold ? prev : 0; } AfterMove(fold && !prev ? FolderOf(fold)->id : id); }
static void Ask(const std::wstring&, const std::wstring&, const std::wstring&, bool, std::function<void(std::wstring)>);
static void RowAct(int id, bool prev) {
    if (id >= RW_DIR) { PutInto(id - RW_DIR); return; }
    if (id >= RW_NITEM && id < RW_DIR) {
        size_t i = (size_t)(id - RW_NITEM); g_sheet = false;
        if (i < g_nlist.size() && (g_nlist[i].kind == L"sms" || g_nlist[i].kind == L"missed")) {
            HWND ph = FindWindowW(nullptr, TR(L"Phone", L"Телефон"));
            if (ph && !g_nlist[i].who.empty()) {
                std::string u = U8(L"cmd=open\nwho=" + g_nlist[i].who);
                COPYDATASTRUCT cd = { 0xCE12, (DWORD)u.size(), (void*)u.data() };
                DWORD_PTR res = 0; SendMessageTimeoutW(ph, WM_COPYDATA, (WPARAM)g_wnd, (LPARAM)&cd, SMTO_ABORTIFHUNG, 400, &res);
            } else ShellExecuteW(nullptr, L"open", L"C:\\cerro\\phone\\CerroPhone.exe", nullptr, L"C:\\cerro\\phone", SW_SHOWNORMAL);
        }
        g_dirty = true; return;
    }
    if (id >= RW_LANG && id < RW_LANG + 4) { ui::setLangMode(id - RW_LANG); RefreshSysTitles(); g_sheet = false; g_dirty = true; return; }
    if (id == RW_NCLEAR) { DeleteFileW(g_notifs.c_str()); g_nlist.clear(); ClearUnread(); g_dirty = true; return; }
    if (id == RW_NOPT) { g_sheet = false; OpenPage(0); SetCat(3); g_dirty = true; return; }
    Entry* e = Sel(); auto flip = [](PCWSTR n, int d) { regSet(n, !regGet(n, d)); };
    switch (id) { case RW_PAD: StepPad(prev ? -1 : 1); break; case RW_GAMEMODE: flip(L"GameMode", 0); g_gmBefore = -1; On(A_GAMEMODE, true); break; case RW_TRIM: flip(L"HubTrim", 1); break; case RW_AUTO: SetAutostart(!Autostart()); On(A_AUTOSTART, true); break; case RW_OVERLAY: flip(L"TempOverlay", 0); On(A_OVERLAY, true); break;
    case RW_OVCFG: g_sheet = false; if (!On(A_OVERLAY)) { regSet(L"TempOverlay", 1); On(A_OVERLAY, true); } if (HWND h = FindWindowW(L"CerroTemps", nullptr)) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(h, WM_APP + 2, 0, 0); } break; case RW_ADD: AddDialog(); break; case RW_FOLDER: g_sheetMode = 1; break; case RW_NEWDIR: PutInto(-1); break; case RW_NODIR: PutInto(0); break;
    case RW_RENAME: if (e) { int n = e->id; g_sheet = false; Ask(TR(L"Folder name", L"Название папки"), L"", e->title, false, [n](std::wstring s) { if (Entry* z = ById(n)) if (!s.empty()) { z->title = s; Save(); } }); } break; case RW_DISBAND: if (e) { int f = e->fold, first = 0; for (auto& x : g_all) if (x.dir == f) { x.dir = 0; if (!first) first = x.id; } g_sheet = false; AfterMove(first); } break; case RW_MOVE: MoveTab(); break; case RW_REMOVE: Remove(); break; case RW_DESKTOP: Desktop(); break;
    case RW_FILES: g_sheet = false; for (auto& x : g_all) if (x.act == A_FILES) { if (auto* r = RunOf(&x)) { if (!r->windows().empty()) Resume(r); } else Start(x.id, false, x.title, L"C:\\Windows\\explorer.exe", L"C:\\", L""); break; } break;
    case RW_SETUP: if (e) OpenPage(e->id); break; case RW_SLIB: g_sheet = false; sys::bg([] { steam::library(); }); break; case RW_SOUT: g_sheet = false; g_steamInstOnly = false; g_steamQuery.clear(); steam::signOut(); PostMessageW(g_wnd, WM_STEAM, 0, 0); break;
    case RW_SFILT: g_steamInstOnly = !g_steamInstOnly; g_sheet = false; Filter(false); break;
    case RW_SSEARCH: g_sheet = false; if (!g_steamQuery.empty()) { g_steamQuery.clear(); Filter(false); } else Ask(TR(L"Search games", L"Поиск игр"), L"Steam", g_steamQuery, false, [](std::wstring s) { g_steamQuery = s; Filter(false); }); break;
    case RW_SDOWN: g_sheetMode = 4; break;
    case RW_SDLCANCEL: steam::cancelDownload(); g_sheet = false; break;
    case RW_SVER: g_sheet = false; if (e && e->app) steam::startDownload(e->app, e->title, true); break;
    case RW_SUNINST: g_sheet = false; if (e && e->app && e->have) steam::uninstallHeadless(e->app, e->sdir); break;
    case RW_SOPEN: {
        std::wstring d = steam::dir(); g_sheet = false; if (d.empty()) { sys::bg([] { steam::install(); }); break; }
        Job j; j.id = -7; j.title = L"Steam"; j.path = d + L"\\steam.exe"; j.args = L"-cef-disable-gpu steam://open/main"; j.root = d; j.dialog = true;
        if (g_runs.empty()) Start(j); else ShellExecuteW(nullptr, L"open", j.path.c_str(), j.args.c_str(), d.c_str(), SW_SHOWNORMAL); break;
    }
    case RW_CLOSE: if (auto* r = RunOf(e)) { if (r->asked) { if (r->job) TerminateJobObject(r->job, 1); g_sheet = false; } else for (HWND w : r->windows()) PostMessageW(w, WM_CLOSE, 0, 0); r->asked = true; } break; }
    g_dirty = true;
}

#include "hub_page.h"

// ---- перетаскивание: долгое нажатие поднимает плитку, на другой плитке она станет папкой, между плитками - сменит место ----
static float Slot() { return L.B + L.gap; }
static void LiftAt(float x, float y) {
    auto& l = g_lift; Entry* e = ById(l.id); if (!e) return; l.x = x; l.y = y; int n = (int)g_list.size(), into = 0; l.tab = -1; l.out = g_open && y < L.tileY - 24; if (!g_open && y < L.tileY - 24) for (int i = 0; i < 4; i++) if ((kTabs[i] == GAMES || kTabs[i] == APPS) && kTabs[i] != g_tab && L.tab[i].in(-20).has(x, y)) l.tab = kTabs[i];
    if (!l.out && l.tab < 0) {
        float s = (x - L.ml) / Slot() + g_scroll.x; int k = (int)std::floor(s); float fr = std::min(1.f, (s - k) * Slot() / L.B); bool fold = !g_open && !e->fold; if (k < 0) l.ins = 0; else if (k > n) l.ins = n;
        else if (k != l.ins) { int p = k < l.ins ? k : k - 1; float a = fold ? .2f : .5f; if (fold && fr > a && fr < 1 - a) into = g_all[g_list[p]].id; else if (k > l.ins) l.ins = fr >= 1 - a ? k : k - 1; else l.ins = fr <= a ? k : k + 1; }
    }
    if (into != l.into) { l.into = into; l.hot.set(0); l.hot.to = 1; if (into) sys::bg([] { opt::buzz(12, 50); }); } for (int i = 0; i < n; i++) g_all[g_list[i]].sh.to = i >= l.ins ? Slot() : 0; g_dirty = true;
}
static void Lift(int i) {
    Entry& e = g_all[g_list[i]]; R r = TileR(i); auto& l = g_lift; float w = TileW(i) + L.gap; l.id = e.id; l.on = true; l.gx = g_dx - r.cx(); l.gy = g_dy - r.cy(); l.ins = i; l.into = 0; l.s.set(0); l.s.to = 1; g_hit = g_hitDraw = 0; g_press.set(0);
    g_list.erase(g_list.begin() + i); if (g_sel > i) { g_sel--; g_scroll.set(std::max(0.f, g_scroll.x - 1)); } g_sel = std::clamp(g_sel, 0, std::max(0, (int)g_list.size() - 1)); g_scroll.to = g_scroll.x; for (int k = 0; k < (int)g_list.size(); k++) g_all[g_list[k]].sh.set(k >= i ? w : 0); sys::bg([] { opt::buzz(22, 70); }); LiftAt(g_dx, g_dy);
}
static void Relocate(int id, int before) {   // переставляет запись перед другой, before = 0 - в конец
    size_t a = 0; while (a < g_all.size() && g_all[a].id != id) a++; if (a >= g_all.size() || id == before) return; Entry c = g_all[a]; g_all.erase(g_all.begin() + a); size_t b = 0; while (b < g_all.size() && g_all[b].id != before) b++; g_all.insert(g_all.begin() + b, c);
}
static void Drop(bool ok) {
    auto& l = g_lift; Entry* e = ById(l.id); l.on = false; l.s.to = 0; int id = l.id, show = id; if (!e || !ok) { AfterMove(id); for (auto& x : g_all) x.sh.set(0); return; }
    if (l.tab >= 0) { int n = e->fold; Tab t = (Tab)l.tab; for (auto& x : g_all) if (x.id == id || (n && x.dir == n)) { x.tab = t; if (t == GAMES && x.pad.empty() && !x.fold) x.pad = PadFor(x.title, x.path); } l.id = 0; show = 0; }
    else if (l.out) { e->dir = 0; int f = 0; bool next = false; for (auto& x : g_all) { if (next && x.tab == g_tab && !x.dir) { f = x.id; break; } if (x.fold == g_open) next = true; } if (f) Relocate(id, f); l.id = 0; show = 0; }
    else if (l.into) { Entry* t = ById(l.into); int f = t->fold; if (!f) { f = NewFolder(l.into); ById(l.into)->dir = f; } ById(id)->dir = f; show = FolderOf(f)->id; l.id = 0; }
    else { for (auto& x : g_all) x.sh.set(0); Relocate(id, l.ins < (int)g_list.size() ? g_all[g_list[l.ins]].id : 0); }
    for (auto& x : g_all) x.sh.to = 0; l.into = 0; AfterMove(show); if (!l.id) sys::bg([] { opt::buzz(16, 60); });
}

// ---- движение ----
static bool Step(float dt) {
    bool wait = g_press.to > 0 && !g_drag && !g_sheet && !g_page && !g_lift.on && g_hit >= H_TILE && g_hit < H_ROW && (g_tab == GAMES || g_tab == APPS) && g_hit - H_TILE < (int)g_list.size(); if (wait && now() - g_downAt > .42) Lift(g_hit - H_TILE);
    if (g_lift.on) { float v = g_lift.y > L.tileY - 24 && g_lift.x < L.ml + 12 ? -4.f : g_lift.y > L.tileY - 24 && g_lift.x > W - 100 ? 4.f : 0; if (v) { g_scroll.x = g_scroll.to = std::clamp(g_scroll.x + v * dt, 0.f, (float)g_list.size()); g_scroll.v = 0; LiftAt(g_lift.x, g_lift.y); } }
    static int last = 0; Entry* e = Sel(); int id = e ? e->id : -1; if (id != last) { last = id; g_hero.x = std::min(g_hero.x, .2f); g_hero.to = 1; }
    float w = std::max(148.f, K.width(PlayText(e), Text, 17, 600) + 60); if (g_playW.x == 0) g_playW.set(w); g_playW.to = w; if (!g_console) g_splash.to = 0; g_sheetS.to = g_sheet; bool m = false; SteamArt(); g_pageS.to = g_page; g_kb.s.to = g_kb.open; m |= g_pageS.step(dt, 20); m |= g_kb.s.step(dt, 24); m |= g_catS.step(dt, 24); if (!g_pgDrag) { g_pgY.to = std::clamp(g_pgY.to, 0.f, std::max(0.f, g_pgMax)); m |= g_pgY.step(dt, 11); }
    if (g_kb.open) { m = true; if (g_press.to > 0 && g_kb.hot >= 0 && g_kb.hot < (int)g_kb.keys.size() && g_kb.keys[g_kb.hot].code == KC_BACK && now() > g_kb.at) { g_kb.at = now() + .05; KbHit(g_kb.hot); } }
    if (!g_drag) m |= g_scroll.step(dt, 15); m |= g_sheetS.step(dt, 20); m |= g_tabIn.step(dt, 14); m |= g_splash.step(dt, 11); m |= g_press.step(dt, 34); m |= g_playW.step(dt, 20); m |= g_hero.step(dt, 14);
    m |= wait || g_lift.on; m |= g_lift.s.step(dt, 22); m |= g_lift.hot.step(dt, 20); if (g_lift.id && !g_lift.on && g_lift.s.x < .01f) g_lift.id = 0;
    for (auto& x : g_all) { m |= x.in.step(dt, 10); m |= x.sh.step(dt, 20); if (x.act && IsToggle(x.act)) { x.on.to = On(x.act); m |= x.on.step(dt, 18); } }
    for (auto& t : g_tog) if (t.second.x >= 0) m |= t.second.step(dt, 22); if (now() < g_confirmTill || now() - g_backAt < 2.6) m = true; if (g_inGame) for (auto& r : g_runs) if (r->entry == g_curRun && !r->seen) m = true; if (!g_sheet && g_sheetS.x == 0) Rel(g_snap); return m || g_drag;
}

// ---- рисование ----
// Значок берётся готовым в подходящем размере. HIGH_QUALITY_CUBIC здесь нельзя: его шейдер с циклом вешает Adreno 750 (28.12, разбор в HANDOFF.md)
static ID2D1Bitmap* IconFor(Entry& e, float w) { return e.bHalf && w * g_sc <= e.bHalf->GetPixelSize().width ? e.bHalf : e.bIcon; }
static void Pic(ID2D1Bitmap* b, const R& r, float a) { if (b) g_dc->DrawBitmap(b, r, a, D2D1_INTERPOLATION_MODE_MULTI_SAMPLE_LINEAR); }
static void DrawTile(Entry& e, const R& q, float f, float k) {
    bool hot = g_hitDraw >= H_TILE && g_hitDraw < H_ROW && &g_all[g_list[std::min(g_hitDraw - H_TILE, (int)g_list.size() - 1)]] == &e; R r = hot ? q.scaled(1 - .045f * g_press.x) : q; float rad = Round(r);
    if (e.fold) {   // папка: значки первых четырёх программ
        K.box(r, rad, fade(mix(S1, S2, .5f + .5f * f), k)); int n = 0; float z = r.w * .35f, g = r.w * .07f, o = (r.w - 2 * z - g) / 2; for (auto& x : g_all) if (x.dir == e.fold) { R q = { r.x + o + (n % 2) * (z + g), r.y + o + (n / 2) * (z + g), z, z }; float a = k * x.in.x; if (x.bBack) { K.image(x.bBack, q, Round(q), a); if (x.art->full) K.image(IconFor(x, z), q, Round(q), a, 1.035f); else Pic(IconFor(x, z * .62f), q.scaled(.62f), a); } else K.box(q, Round(q), fade(White, .07f * k)); if (++n == 4) break; }
    }
    else if (e.act) { float t = e.on.x; K.box(r, rad, fade(mix(mix(S1, S2, f), T1, t), k)); K.glyph(e.glyph, r.cx(), r.cy(), r.w * .32f, fade(mix(mix(T2, T1, f), OnT, t), k)); }
    else {
        float a = k * e.in.x; if (e.bGlow && f > .01f) g_dc->DrawBitmap(e.bGlow, r.scaled(1.5f).mv(0, r.h * .09f), .8f * f * a, D2D1_INTERPOLATION_MODE_LINEAR); K.box(r, rad, fade(S1, k));
        if (e.bBack) { K.image(e.bBack, r, rad, a); if (e.art->full) K.image(IconFor(e, r.w), r, rad, a, 1.035f); else { float z = r.w * (e.art->small ? .42f : .56f); Pic(IconFor(e, z), { r.cx() - z / 2, r.cy() - z / 2, z, z }, a); } }
    }
    if (e.app && !e.have && e.art) K.box(r, rad, fade(Bg, .38f * k));
    if (e.app && !e.have && e.pct >= 0) {
        R bar = { r.x + 12, r.b() - 18, r.w - 24, 6 };
        K.box(bar, 3, fade(Black, .65f * k));
        K.box({ bar.x, bar.y, std::max(6.f, bar.w * std::clamp(e.pct, 0, 100) / 100.f), bar.h }, 3, fade(Green, k));
        std::wstring pt = std::to_wstring(std::clamp(e.pct, 0, 100)) + L"%";
        float pw = K.width(pt, Num, 11.5f, 600) + 14;
        R pb = { r.r() - pw - 10, r.y + 10, pw, 22 };
        K.box(pb, 11, fade(Black, .72f * k)); K.text(pt, pb, Num, 11.5f, 600, fade(Green, k), Center);
    } else if (e.app && !e.have && e.sSize > 0 && r.w >= 120) {
        std::wstring st = steam::fmtBytes(e.sSize);
        float sw = K.width(st, Num, 11, 600) + 14;
        R sb = { r.r() - sw - 10, r.y + 10, sw, 22 };
        K.box(sb, 11, fade(Black, .65f * k)); K.text(st, sb, Num, 11, 600, fade(T1, .9f * k), Center);
    }
    if (e.app && !e.art) { K.glyph(0xE7FC, r.cx(), r.cy() - 12, r.w * .22f, fade(T3, k)); K.text(e.title, { r.x + 10, r.b() - r.h * .3f, r.w - 20, 22 }, Text, 13, 600, fade(T2, k), Center); }
    K.ring(r.in(.5f), rad, fade(White, .09f * k)); if (f > .02f) K.ring(r.in(-5.5f * f), rad + 5.5f * f, fade(T1, f * k), 2.6f);
}
static ID2D1Bitmap* Amb(Entry& e) { if (!e.fold) return e.bAmb; for (auto& x : g_all) if (x.dir == e.fold && x.bAmb) return x.bAmb; return nullptr; }
static void Backdrop(float k) {
    int n = (int)g_list.size(); if (n && k > 0) { float s = std::clamp(g_scroll.x, 0.f, (float)n - 1); int i = (int)s; for (int j = i; j <= std::min(i + 1, n - 1); j++) { Entry& e = g_all[g_list[j]]; ID2D1Bitmap* b = Amb(e); float a = (j == i ? 1 : s - i) * e.in.x * k; if (b && a > .004f) g_dc->DrawBitmap(b, R{ 0, 0, W, H }, a, D2D1_INTERPOLATION_MODE_LINEAR); else if (!b && j != i && a > .004f) K.fill({ 0, 0, W, H }, fade(Bg, a)); } }
}
static void Status(float k) {
    SYSTEMTIME t; GetLocalTime(&t); SYSTEM_POWER_STATUS p = {}; GetSystemPowerStatus(&p); wchar_t b[32]; float x = W - L.ml, cy = L.top + 18; swprintf(b, 32, L"%02d:%02d", t.wHour, t.wMinute); float w = K.width(b, Text, 19, 600); K.text(b, { x - w - 2, cy - 14, w + 4, 28 }, Text, 19, 600, fade(T1, k)); x -= w + 20;
    if (p.BatteryLifePercent <= 100) { K.battery(x - 28, cy, p.BatteryLifePercent, p.ACLineStatus == 1, fade(T1, k)); swprintf(b, 32, L"%d %%", p.BatteryLifePercent); K.text(b, { x - 98, cy - 12, 60, 24 }, Text, 15, 500, fade(T2, k), Right); x -= 108; }
    L.bell = { x - 38, cy - 19, 38, 38 }; int u = NotifUnread(); bool hot = g_hitDraw == H_BELL && g_press.x > .01f;
    if (hot || u > 0) K.box(L.bell, 19, fade(White, (hot ? .16f * g_press.x : .08f) * k));
    K.glyph(0xEA8F, L.bell.cx(), L.bell.cy(), 17, fade(u > 0 ? T1 : T2, k));
    if (u > 0) K.disc(L.bell.r() - 9, L.bell.y + 9, 4, fade(Green, k));
    x -= 48;
    PCWSTR lc = ui::langCode(); float lw = K.width(lc, Text, 13, 600) + 38;
    L.lang = { x - lw, cy - 17, lw, 34 }; bool lhot = g_hitDraw == H_LANG && g_press.x > .01f;
    K.box(L.lang, 17, fade(White, (lhot ? .18f * g_press.x : .075f) * k));
    K.glyph(0xE774, L.lang.x + 16, cy, 14, fade(T2, k));
    K.text(lc, { L.lang.x + 28, L.lang.y, L.lang.w - 34, L.lang.h }, Text, 13, 600, fade(T1, k), Center);
    x -= lw + 10;
    // Быстрый поиск по играм / Steam / приложениям
    if (g_tab != SYSTEM) {
        bool hasQ = !g_steamQuery.empty();
        float sw = hasQ ? std::min(150.f, K.width(g_steamQuery, Text, 13, 600) + 46) : 34.f;
        L.search = { x - sw, cy - 17, sw, 34 }; bool shot = g_hitDraw == H_SEARCH && g_press.x > .01f;
        K.box(L.search, 17, fade(hasQ ? T1 : White, (hasQ ? .95f : (shot ? .18f * g_press.x : .075f)) * k));
        if (hasQ) {
            K.glyph(0xE711, L.search.x + 16, cy, 12, fade(OnT, k));
            K.text(g_steamQuery, { L.search.x + 28, L.search.y, L.search.w - 36, L.search.h }, Text, 13, 600, fade(OnT, k));
        } else {
            K.glyph(0xE721, L.search.cx(), cy, 14, fade(T2, k));
        }
        x -= sw + 10;
    } else L.search = {};
    // Быстрый переключатель производительности + текущая частота экрана (в ландшафте)
    if (!L.port && x > L.tab[3].r() + 130) {
        bool pm = On(A_GAMEMODE);
        static double hzAt = -9; static int hzVal = 120; if (now() - hzAt > 2) { hzAt = now(); int h = opt::hzNow(); if (h > 0) hzVal = h; }
        std::wstring pt = std::to_wstring(hzVal) + L" Hz";
        float pw = K.width(pt, Num, 13, 600) + 38;
        L.perf = { x - pw, cy - 17, pw, 34 }; bool phot = g_hitDraw == H_PERF && g_press.x > .01f;
        K.box(L.perf, 17, fade(pm ? Green : White, (pm ? .2f : (phot ? .18f * g_press.x : .075f)) * k));
        if (pm) K.ring(L.perf.in(.5f), 17, fade(Green, .45f * k));
        K.glyph(0xE945, L.perf.x + 16, cy, 14, fade(pm ? Green : T2, k));
        K.text(pt, { L.perf.x + 28, L.perf.y, L.perf.w - 34, L.perf.h }, Num, 13, 600, fade(pm ? Green : T1, k), Center);
    } else L.perf = {};
}
static void Button(int id, const R& q, const std::wstring& s, wchar_t g, bool prim, float k) {
    R r = g_hitDraw == id ? q.scaled(1 - .04f * g_press.x) : q; K.box(r, r.h / 2, fade(prim ? T1 : White, (prim ? 1 : .1f) * k)); C c = fade(prim ? OnT : T1, k);
    if (s.empty()) K.glyph(g, r.cx(), r.cy(), 20, c); else if (g) { K.glyph(g, r.x + 32, r.cy(), 18, c); K.text(s, { r.x + 50, r.y, r.w - 60, r.h }, Text, 15, 600, c); } else K.text(s, r, Text, 17, 600, c, Center);
}
static void Scene(float k) {
    Layout(); Backdrop(k * (.35f + .65f * sat(g_tabIn.x))); float up = sat(g_lift.s.x), rest = k * (1 - .75f * up); Entry* lf = g_lift.id ? ById(g_lift.id) : nullptr;
    if (Entry* f = FolderOf(g_open)) { bool o = g_lift.on && g_lift.out; if (o || (g_hitDraw == H_BACK && g_press.x > .01f)) K.box(L.back, 24, fade(White, o ? .16f * k : .09f * g_press.x * k)); K.chevron(L.back.x + 20, L.back.cy(), 6.5f, -1, fade(T1, k), 2.2f); K.text(g_lift.on ? TR(L"Take out", L"Вынуть") : f->title.c_str(), { L.back.x + 38, L.back.y, L.back.w, L.back.h }, Text, 19, 600, fade(T1, k)); }
    else for (int i = 0; i < 4; i++) { bool to = g_lift.on && g_lift.tab == kTabs[i], may = g_lift.on && (kTabs[i] == GAMES || kTabs[i] == APPS); if (to) K.box(L.tab[i].in(-14, -5), 20, fade(White, .16f * k)); K.text(TabName(i), { L.tab[i].x, L.tab[i].y, L.tab[i].w + 8, L.tab[i].h }, Text, 19, 600, fade(kTabs[i] == g_tab || to ? T1 : may ? T2 : T3, k)); } Status(k);
    float t = sat(g_tabIn.x), a = k * t, off = (1 - t) * 70 * g_dir_; Entry* sel = Sel(); int cnt = (int)g_list.size(); bool gate = SteamGate(); if (gate) { cnt = 0; sel = nullptr; DrawSteamGate(a); }
    // Сначала соседи, выбранная плитка - последней: её свечение ложится поверх соседей
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < cnt; i++) { float f = smooth(1 - std::fabs((float)i - g_scroll.x)); if ((f > .5f) != (pass == 1)) continue; R r = TileR(i).mv(off, 0); if (r.r() < -60 || r.x > W + 60) continue; if (g_splash.x > .001f && i == g_sel) continue; Entry& e = g_all[g_list[i]]; if (&e == lf) continue; if (g_lift.on && g_lift.into == e.id) { float q = g_lift.hot.x; K.box(r.in(-9 * q), Round(r) + 9 * q, fade(White, .2f * q * a)); r = r.scaled(1 - .06f * q); } DrawTile(e, r, f * (1 - up), a); }
    if (lf) { float z = L.B * 1.08f; R r = { g_lift.x - g_lift.gx * .7f - z / 2, g_lift.y - g_lift.gy * .7f - z / 2, z, z }; if (!g_lift.on) for (int i = 0; i < cnt; i++) if (&g_all[g_list[i]] == lf) { R q = TileR(i); r = { lerp(q.x, r.x, up), lerp(q.y, r.y, up), lerp(q.w, r.w, up), lerp(q.h, r.h, up) }; } if (g_lift.into || g_lift.out || g_lift.tab >= 0) r = r.scaled(1 - .22f * sat(g_lift.hot.x)); for (int i = 3; i > 0; i--) K.box(r.in(-4.f * i).mv(0, 8), Round(r) + 4 * i, fade(Black, .13f * a * up)); DrawTile(*lf, r, 0, a); }
    float h = a * g_hero.x, dy = (1 - g_hero.x) * 10; if (!sel) { bool st = g_tab == STEAM; std::wstring m = MetaText(nullptr); K.text(m, L.meta, Text, 15, 400, fade(T2, a)); K.text(gate ? TR(L"Sign in to Steam", L"Вход в Steam") : st ? (steam::g_busy ? TR(L"Loading your games…", L"Загружаю ваши игры…") : TR(L"No games in this library", L"В этой библиотеке нет игр")) : TR(L"Nothing here yet", L"Здесь пока пусто"), L.title, Display, L.titleSz, 600, fade(T1, a)); }
    else if (lf && g_lift.on) { Entry* t = g_lift.into ? ById(g_lift.into) : nullptr; std::wstring m = t ? (t->fold ? std::wstring(TR(L"Release to put it into ", L"Отпустите, чтобы положить в папку «")) + t->title + TR(L"", L"»") : std::wstring(TR(L"Release to make a folder with ", L"Отпустите, чтобы сложить в одну папку с «")) + t->title + TR(L"", L"»")) : g_lift.out ? TR(L"Release to take it out of the folder", L"Отпустите, чтобы вынуть из папки") : g_lift.tab >= 0 ? TR(L"Release to move it there", L"Отпустите, чтобы перенести туда") : g_open ? TR(L"Move it to another place or up, out of the folder", L"Переставьте или вынесите вверх, из папки") : TR(L"Move it between tiles or onto another one to make a folder", L"Переставьте или наведите на другую плитку, чтобы сделать папку"); K.text(lf->title, L.title, Display, L.titleSz, 600, fade(T1, a)); K.text(m, L.meta, Text, 15, 400, fade(T2, a)); }
    else { K.text(sel->title, L.title.mv(0, dy), Display, L.titleSz, 600, fade(T1, h)); std::wstring m = MetaText(sel); R q = L.meta.mv(0, dy); if (RunOf(sel) && !m.empty()) { K.disc(q.x + 5, q.cy() + 1, 4, fade(Green, h)); q.x += 18; } q.w -= 90; K.text(m, q, Text, 15, 400, fade(T2, h)); if (cnt > 1) K.text(std::to_wstring(g_sel + 1) + L" / " + std::to_wstring(cnt), { W - L.ml - 90, L.meta.y, 90, 22 }, Text, 14, 500, fade(T3, a), Right); }
    Button(H_PLAY, L.play, PlayText(sel), 0, true, rest); Button(H_OPTS, L.opts, L"", 0xE712, false, rest); Button(H_DESK, L.desk, L.port ? L"" : TR(L"Desktop", L"Рабочий стол"), 0xE7F4, false, rest);
}
static void DrawSheet() {
    float t = g_sheetS.x; if (t < .003f) return; Rows(); K.fill({ 0, 0, W, H }, fade(Black, .5f * t)); const float rad = 26;
    if (g_snap) { D2D1_SIZE_F z = g_snap->GetSize(); ID2D1BitmapBrush* b = nullptr; if (SUCCEEDED(K.rt->CreateBitmapBrush(g_snap, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), D2D1::BrushProperties(1, D2D1::Matrix3x2F::Scale(W / z.width, H / z.height)), &b))) { g_dc->FillRoundedRectangle(D2D1::RoundedRect(g_card, rad, rad), b); b->Release(); } }
    K.box(g_card, rad, fade(hex(0x121214), g_snap ? .8f : 1)); K.ring(g_card.in(.5f), rad, fade(White, .1f)); Entry* e = Sel(); float x = g_card.x + 24;
    if (g_sheetMode == 4) K.text(TR(L"Downloads", L"Загрузки"), { x, g_card.y + 18, g_card.w - 48, 32 }, Display, 22, 600, T1);
    else if (g_sheetMode == 3) K.text(TR(L"Language", L"Язык"), { x, g_card.y + 18, g_card.w - 48, 32 }, Display, 22, 600, T1);
    else if (g_sheetMode == 2) K.text(TR(L"Notifications", L"Уведомления"), { x, g_card.y + 18, g_card.w - 48, 32 }, Display, 22, 600, T1);
    else if (e && e->tab != SYSTEM) { R q = { x, g_card.y + 20, 46, 46 }; if (e->fold) DrawTile(*e, q, 0, 1); else if (e->bBack) { K.image(e->bBack, q, 11); if (e->art->full) K.image(IconFor(*e, q.w), q, 11); else Pic(IconFor(*e, q.w * .62f), q.scaled(.62f), 1); } else K.box(q, 11, S2); K.text(e->title, { x + 60, q.y, g_card.w - 108, 26 }, Display, 18, 600, T1); K.text(g_sheetMode == 1 ? TR(L"Which folder?", L"В какую папку?") : e->fold ? (std::wstring(TR(L"Inside: ", L"Внутри: ")) + std::to_wstring(Inside(e->fold))).c_str() : RunOf(e) ? TR(L"Running", L"Запущено") : e->app ? L"Steam" : e->tab == GAMES ? TR(L"Game", L"Игра") : TR(L"App", L"Приложение"), { x + 60, q.y + 24, g_card.w - 108, 20 }, Text, 13, 400, T2); }
    else K.text(TR(L"Settings", L"Настройки"), { x, g_card.y + 18, g_card.w - 48, 32 }, Display, 22, 600, T1);
    for (size_t i = 0; i < g_rows.size();) { size_t j = i; while (j < g_rows.size() && g_rows[j].group == g_rows[i].group) j++; K.box({ g_rows[i].r.x, g_rows[i].r.y, g_rows[i].r.w, g_rows[j - 1].r.b() - g_rows[i].r.y }, 15, fade(White, .06f)); i = j; }
    for (size_t i = 0; i < g_rows.size(); i++) {
        Row& r = g_rows[i]; float cy = r.r.cy(), rt = r.r.r() - 16; bool hot = (g_hitDraw % 1000) == (int)i && g_hitDraw >= H_ROW; if (hot) K.box(r.r, 15, fade(White, .07f * g_press.x)); if (i && g_rows[i - 1].group == r.group) K.line(r.r.x + 50, r.r.y, rt, r.r.y, fade(White, .07f)); C c = r.kind == K_DANGER ? Red : T1;
        K.glyph(r.glyph, r.r.x + 27, cy, 17, r.kind == K_DANGER ? Red : T2); K.text(r.label, { r.r.x + 50, r.r.y, r.r.w - (r.kind == K_STEP ? 220 : r.kind == K_TOGGLE ? 120 : !r.value.empty() ? 118 : 66), r.r.h }, Text, 15, 500, c);
        if (r.kind == K_TOGGLE) { bool fresh = !g_tog.count(r.id); Spring& s = g_tog[r.id]; if (fresh || s.x < 0) s.set(r.on); s.to = r.on; if (s.x != s.to) g_dirty = true; K.toggle(rt, cy, s.x); }
        if (r.kind == K_STEP) { K.chevron(rt - 142, cy, 5.5f, -1, T2); K.chevron(rt - 4, cy, 5.5f, 1, T2); K.text(r.value, { rt - 130, r.r.y, 114, r.r.h }, Text, 15, 500, T1, Center); }
        else if (r.kind == K_ACTION && !r.value.empty()) K.text(r.value, { rt - 52, r.r.y, 52, r.r.h }, Text, 12.5f, 500, T3, Right);
    }
}
static void DrawSplash() {
    float t = sat(g_splash.x); if (t < .001f) return; Entry* e = nullptr; for (auto& x : g_all) if (x.id == g_curRun) e = &x; if (!e) return; R a = TileR(g_sel); float z = 172; R b = { W / 2 - z / 2, H * .4f - z / 2, z, z }; float s = smooth(t); R r = { lerp(a.x, b.x, s), lerp(a.y, b.y, s), lerp(a.w, z, s), lerp(a.h, z, s) };
    sys::Run* run = RunOf(e); bool seen = run && run->seen; if (seen && run->game) {   // вокруг игры - просто чёрное поле: случайное касание полосы не выбрасывает в хаб
        K.fill({ 0, 0, W, H }, fade(Black, t)); float q = (float)sat(2.5 - (now() - g_backAt)); if (g_backAt > 0 && q > 0) { float x = std::clamp(g_bx, 62.f, W - 62), y = std::clamp(g_by, 40.f, H - 70); K.disc(x, y, 30, fade(White, .16f * q)); K.glyph(0xE80F, x, y, 20, fade(T1, q)); K.text(TR(L"Tap again", L"Ещё раз"), { x - 60, y + 36, 120, 22 }, Text, 14, 600, fade(T1, q), Center); } return; }
    if (e->bAmb) g_dc->DrawBitmap(e->bAmb, R{ 0, 0, W, H }, .55f * t, D2D1_INTERPOLATION_MODE_LINEAR); DrawTile(*e, r, 1 - t, 1); if (!seen) { float p = .35f + .35f * (float)std::sin(now() * 4.5); K.ring(r.in(-7), Round(r) + 7, fade(T1, p * t), 2.4f); }
    K.text(e->title, { 40, b.b() + 26, W - 80, 40 }, Display, 28, 600, fade(T1, t), Center); K.text(seen ? TR(L"Running. Tap to return to CerroHub", L"Запущено. Нажмите, чтобы вернуться в CerroHub") : TR(L"Starting…", L"Запускается…"), { 40, b.b() + 68, W - 80, 24 }, Text, 15, 400, fade(T2, t), Center);
    if (run && run->game && g_stopped >= 0) { wchar_t q[128]; swprintf(q, 128, TR(L"Services stopped: %d   Memory free: %d.%d GB", L"Остановлено служб: %d   Свободно памяти: %d,%d ГБ"), g_stopped, g_freed / 1024, g_freed % 1024 * 10 / 1024); K.text(q, { 40, H - 62, W - 80, 22 }, Text, 13, 400, fade(T3, t), Center); }
}
static void Draw() {
    g_dc->SetTransform(D2D1::Matrix3x2F::Identity()); g_dc->Clear(D2D1::ColorF(Bg.r, Bg.g, Bg.b, 1)); float k = 1 - sat(g_splash.x); float pg = std::max(g_pageS.x, g_kb.s.x); if (k > .004f && pg < .999f) Scene(k * k); else Layout(); DrawSheet(); DrawPage(); DrawKb(); DrawSplash();
    if (!g_status.empty()) { K.fill({ 0, 0, W, H }, fade(Bg, .8f)); K.text(g_status, { 0, H / 2 - 20, W, 40 }, Display, 22, 600, T1, Center); }
}
// Размытый снимок экрана под панелью настроек: один раз при открытии, в восьмую часть размера
static void Snapshot() {
    if (!g_sheet || g_snap || !g_dc) return; UINT w = std::max(8, g_pw / 8), h = std::max(8, g_ph / 8); ID2D1Bitmap1 *t = nullptr, *c = nullptr; ID2D1Image* old = nullptr; auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED); float dx, dy; g_dc->GetDpi(&dx, &dy); g_dc->GetTarget(&old);
    if (SUCCEEDED(g_dc->CreateBitmap(D2D1::SizeU(w, h), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf), &t)) && SUCCEEDED(g_dc->CreateBitmap(D2D1::SizeU(w, h), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf), &c))) {
        g_dc->SetTarget(t); g_dc->SetDpi(dx / 8, dy / 8); g_dc->BeginDraw(); g_dc->Clear(D2D1::ColorF(Bg.r, Bg.g, Bg.b, 1)); Scene(1); g_dc->EndDraw(); D2D1_MAPPED_RECT m;
        if (SUCCEEDED(c->CopyFromBitmap(nullptr, t, nullptr)) && SUCCEEDED(c->Map(D2D1_MAP_OPTIONS_READ, &m))) { Img i = Img::from((const uint32_t*)m.bits, w, h, m.pitch / 4); c->Unmap(); i.blur(7); g_snap = i.bitmap(g_dc, true); }
        g_dc->SetTarget(old); g_dc->SetDpi(dx, dy);
    }
    Rel(c); Rel(t); Rel(old);
}

// ---- касания ----
static int Hit(float x, float y) {
    if (g_sheet) { for (size_t i = 0; i < g_rows.size(); i++) if (g_rows[i].r.has(x, y)) return (g_rows[i].kind == K_STEP && x < g_rows[i].r.r() - 88 && x > g_rows[i].r.r() - 190 ? H_ROWPREV : H_ROW) + (int)i; return g_card.has(x, y) ? 0 : -1; }
    if (g_open) { if (L.back.in(-8).has(x, y)) return H_BACK; } else for (int i = 0; i < 4; i++) if (L.tab[i].in(-15, -14).has(x, y)) return H_TAB + i; if (L.bell.in(-8).has(x, y)) return H_BELL; if (L.lang.in(-6).has(x, y)) return H_LANG; if (L.search.w > 0 && L.search.in(-6).has(x, y)) return H_SEARCH; if (L.perf.w > 0 && L.perf.in(-6).has(x, y)) return H_PERF; bool gate = SteamGate(); if (gate && g_pwBtn.has(x, y)) return H_SPW; if (L.play.has(x, y)) return H_PLAY; if (L.opts.in(-5).has(x, y)) return H_OPTS; if (L.desk.has(x, y)) return H_DESK; if (!gate) for (int i = 0; i < (int)g_list.size(); i++) if (TileR(i).has(x, y)) return H_TILE + i; return 0;
}
static void Act(int h) {
    if (h == -1) g_sheet = false; else if (h >= H_ROW) { int i = h % 1000; if (i < (int)g_rows.size()) RowAct(g_rows[i].id, h >= H_ROWPREV); } else if (h >= H_TILE) { int i = h - H_TILE; if (i == g_sel) { Entry* e = Sel(); if (e && (e->act == A_RESTART || e->act == A_POWEROFF) && now() < g_confirmTill) return; Execute(); } else SetSel(i); }
    else if (h >= H_TAB && h < H_TAB + 4) SetTab(kTabs[h - H_TAB]); else if (h == H_BACK) OpenFolder(0); else if (h == H_BELL) OpenNotifs(); else if (h == H_LANG) OpenLang();
    else if (h == H_SEARCH) { if (!g_steamQuery.empty()) { g_steamQuery.clear(); Filter(false); } else Ask(TR(L"Search library", L"Поиск в библиотеке"), L"", g_steamQuery, false, [](std::wstring s) { g_steamQuery = s; Filter(false); }); }
    else if (h == H_PERF) { regSet(L"GameMode", !regGet(L"GameMode", 0)); g_gmBefore = -1; On(A_GAMEMODE, true); }
    else if (h == H_SPW) SteamPass(); else if (h == H_PLAY) { if (SteamGate()) SteamMain(); else if (g_tab == STEAM && g_list.empty()) sys::bg([] { steam::library(); }); else if (g_list.empty()) AddDialog(); else Execute(); } else if (h == H_OPTS) OpenSheet(); else if (h == H_DESK) Desktop(); g_dirty = true;
}
static void Down(float x, float y) { g_dirty = true; g_dx = g_lx = x; g_dy = y; g_lt = now(); g_vel = 0; g_drag = false; g_downAt = now(); if (g_lift.on) return; if (g_inGame || !g_status.empty()) return; if (g_kb.open) { g_press.to = 1; KbDown(x, y); return; } if (g_page) { g_press.to = 1; PageDown(x, y); return; } g_hit = g_hitDraw = Hit(x, y); g_press.to = 1; g_base = g_scroll.x; if (!g_sheet && y > L.tileY - 20 && y < L.play.y - 10 && !g_scroll.still()) { g_scroll.v = 0; g_scroll.to = g_scroll.x; } }
static void Move(float x, float y) {
    if (g_inGame || !g_status.empty() || g_kb.open) return; if (g_lift.on) { LiftAt(x, y); return; } if (g_page) { PageMove(x, y); return; } float d = x - g_dx;
    if (g_sheet) { if (d > 80 && std::fabs(y - g_dy) < 80) { g_sheet = false; g_hit = 0; g_press.to = 0; g_dirty = true; } return; }
    if (!g_drag && std::fabs(d) > 9 && std::fabs(d) > std::fabs(y - g_dy) && g_dy > L.tileY - 20 && g_dy < L.play.y - 10 && !g_list.empty() && !SteamGate()) { g_drag = true; g_hit = 0; g_press.to = 0; g_dx = x; d = 0; g_base = g_scroll.x; g_lx = x; g_lt = now(); }
    if (!g_drag) return; float s = g_base - d / (L.B + L.gap), mx = (float)g_list.size() - 1; if (s < 0) s = -.5f * (1 - std::exp(s * .9f)); if (s > mx) s = mx + .5f * (1 - std::exp((mx - s) * .9f));
    double t = now(); float dt = (float)(t - g_lt); if (dt > .001f) { g_vel = lerp(g_vel, -(x - g_lx) / (L.B + L.gap) / dt, .5f); g_lx = x; g_lt = t; } g_scroll.x = g_scroll.to = s; g_scroll.v = 0; int i = std::clamp((int)std::lround(s), 0, (int)mx); if (i != g_sel) { g_sel = i; g_confirmTill = 0; } g_dirty = true;
}
static void Up(float x, float y) {
    g_dirty = true; if (!g_status.empty()) return; if (g_inGame) { if (std::fabs(x - g_dx) < 20) { Entry* e = ById(g_curRun); auto* r = RunOf(e); if (!r || !r->seen || !r->game || now() - g_backAt < 2.5) { g_backAt = 0; Console(); } else { g_backAt = now(); g_bx = x; g_by = y; } } return; } g_press.to = 0; if (g_lift.on) { Drop(true); return; } if (g_kb.open) return; if (g_page) { PageUp(x, y); return; }
    if (g_drag) { g_drag = false; if (now() - g_lt > .08) g_vel = 0; int i = (int)std::lround(g_scroll.x + std::clamp(g_vel, -25.f, 25.f) * .16f); g_scroll.v = std::clamp(g_vel, -25.f, 25.f); SetSel(i); return; }
    int h = Hit(x, y); if (h == g_hit && h) Act(h); else SetSel((int)std::lround(g_scroll.x)); g_hit = 0;
}
static void Cancel() { if (g_lift.on) Drop(false); g_pgDrag = false; g_pgHit = -1; if (g_drag) { g_drag = false; SetSel((int)std::lround(g_scroll.x)); } g_press.to = 0; g_hit = 0; g_dirty = true; }
