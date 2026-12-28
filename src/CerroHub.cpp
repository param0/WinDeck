/*
 * CerroHub - игровая оболочка для Windows на телефоне: карусель в духе PlayStation, цвета меню UEFI.
 *
 * - Рисование: Direct2D поверх D3D11 (swap chain), кадры идут только пока что-то движется.
 * - Значки берутся в 256 точек; размытый фон, подложка и свечение считаются из самого значка один раз при загрузке.
 * - Пока хаб открыт, проводника нет: рабочий стол не мелькает и не занимает память. Возврат - кнопкой «Рабочий стол».
 * - На время игры останавливаются лишние службы Windows, после выхода они запускаются снова (hub_sys.h).
 * - Программы открываются поверх хаба и возвращают в него сами, когда закрыты все их окна.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <memory>
#include "cerroui/cui.h"
#include "hub_sys.h"
#include "pad_names.h"
#include <functional>
using namespace ui;
#include "hub_opts.h"
#include "hub_steam.h"
#include "hub_fit.h"

static const wchar_t* kHubClass = L"CerroHubLauncher";
enum { WM_TRAY = WM_APP + 1, WM_GAME_EXITED = WM_APP + 2, WM_RETURN_HUB = WM_APP + 3 /* его шлёт CerroPad */, WM_ART = WM_APP + 4, WM_GAME_SHOWN = WM_APP + 5, WM_DESKTOP_READY = WM_APP + 6, WM_PAGE = WM_APP + 7, WM_STEAM = WM_APP + 8 };
enum Tab { GAMES, APPS, SYSTEM, STEAM }; static const Tab kTabs[4] = { GAMES, STEAM, APPS, SYSTEM };   // числа хранятся в library.ini, порядок на экране - kTabs
enum SysAct { A_DESKTOP = 1, A_GAMEMODE = 2, A_PAD = 3, A_PANEL = 4, A_RESTART = 8, A_POWEROFF = 9, A_AUTOSTART = 10, A_FILES = 11, A_OVERLAY = 12, A_DEFAULTS = 13 };

// ---- библиотека ----
struct Art { int id = 0; bool full = false, small = false; Pix icon, half, back, glow, amb; };
struct Entry {
    int id = 0; Tab tab = GAMES; int act = 0; wchar_t glyph = 0; int fold = 0, dir = 0; /* fold - это папка с таким номером, dir - в какой папке лежит */ std::wstring title, path, args, pad, env, exe, sdir; Opts opts; uint32_t app = 0; int mins = 0, pct = -1; int64_t last = 0; uint64_t sDown = 0, sTotal = 0, sSize = 0; bool have = false, asked = false;   // app - номер в Steam, sdir - папка его игры
    std::shared_ptr<Art> art; ID2D1Bitmap *bIcon = nullptr, *bHalf = nullptr, *bBack = nullptr, *bGlow = nullptr, *bAmb = nullptr; Spring in, on, sh;
    void drop() { for (auto b : { &bIcon, &bHalf, &bBack, &bGlow, &bAmb }) if (*b) { (*b)->Release(); *b = nullptr; } }
};
static std::vector<Entry> g_all; static std::vector<int> g_list; static std::vector<std::wstring> g_hidden, g_pads; static int g_nextId = 1;
static std::wstring g_dir, g_exe, g_cfg, g_covers, g_notifs;
static std::vector<std::shared_ptr<sys::Run>> g_runs; static int g_curRun = 0, g_gmBefore = -1; static int g_open = 0; /* открытая папка */ static bool g_page = false; /* открыт экран параметров */ static bool g_steamInstOnly = false; static std::wstring g_steamQuery;

// ---- состояние экрана ----
static HWND g_wnd; static UINT g_tbMsg; static NOTIFYICONDATAW g_nid; static int g_pw = 2480, g_ph = 1116; static float W = 1417, H = 638, g_sc = 1.75f;
static Tab g_tab = GAMES; static int g_sel = 0, g_dir_ = 1; static bool g_console = true, g_inGame = false, g_sheet = false, g_dirty = true, g_closing = false; static int g_shellTries = 0; static volatile bool g_guard = false;
static Spring g_scroll, g_sheetS, g_tabIn, g_splash, g_press; static std::unordered_map<int, Spring> g_tog;
static double g_confirmTill = 0; static int g_freed = 0, g_stopped = -1; static std::wstring g_status;
static Kit K;

// ---- графика ----
static ID3D11Device* g_d3d; static ID3D11DeviceContext* g_ctx; static IDXGISwapChain1* g_swap; static ID2D1Factory1* g_d2d; static ID2D1Device* g_dev; static ID2D1DeviceContext* g_dc; static ID2D1Bitmap1* g_target;
static ID2D1Bitmap* g_snap;
template <class T> static void Rel(T*& p) { if (p) { p->Release(); p = nullptr; } }

static std::string U8(const std::wstring& s) { if (s.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string o(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n, nullptr, nullptr); return o; }
static std::wstring W16(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring o(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n); return o; }
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void Wake() { g_dirty = true; if (g_wnd) PostMessageW(g_wnd, WM_NULL, 0, 0); }

// ---- настройки Windows ----
static const wchar_t* kRun = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool Autostart() {
    if (RegGetValueW(HKEY_CURRENT_USER, kRun, L"CerroHub", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS) return true;
    return regGet(L"HubAutostart", 0) != 0;
}
static void SetAutostart(bool on) {
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, L"CerroHub");
    regSet(L"HubAutostart", on ? 1 : 0);
    std::wstring exe = g_exe;
    sys::bg([on, exe] {
        STARTUPINFOW si = { sizeof(si) }; PROCESS_INFORMATION pi = {};
        std::wstring cmd = on
            ? (L"schtasks.exe /create /f /tn CerroHubStart /sc ONLOGON /rl HIGHEST /tr \"\\\"" + exe + L"\\\"\"")
            : L"schtasks.exe /delete /f /tn CerroHubStart";
        if (CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 8000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
    });
}

// ---- сенсорный геймпад ----
static HWND PadWnd() { return FindWindowW(L"CerroPadOverlay", nullptr); }
static void ClosePad() { if (HWND p = PadWnd()) PostMessageW(p, WM_CLOSE, 0, 0); }
static void LaunchPad(const std::wstring& prof) { std::wstring x = g_dir + L"\\CerroPad.exe"; if (Exists(x)) ShellExecuteW(nullptr, L"open", x.c_str(), prof.empty() ? nullptr : prof.c_str(), g_dir.c_str(), SW_SHOWNORMAL); }
static void EnsureBar() { if (FindWindowW(L"CerroBarOverlay", nullptr)) return; std::wstring x = g_dir + L"\\CerroBar.exe"; if (Exists(x)) ShellExecuteW(nullptr, L"open", x.c_str(), nullptr, g_dir.c_str(), SW_SHOWNOACTIVATE); }
static void ScanPads() {
    g_pads = { L"", L"bar" }; wchar_t a[MAX_PATH] = {}; WIN32_FIND_DATAW fd;
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, a))) { HANDLE h = FindFirstFileW((std::wstring(a) + L"\\CerroHub\\profiles\\*.cfg").c_str(), &fd); if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = fd.cFileName; if (n.size() > 4) g_pads.push_back(n.substr(0, n.size() - 4)); } while (FindNextFileW(h, &fd)); FindClose(h); } }
    if (g_pads.size() == 2) for (auto p : { L"fps_shooter", L"action_rpg", L"racing", L"platformer_2d" }) g_pads.push_back(p);
}

// ---- значки: 256 точек из оболочки, обложка из covers\, всё размытие - здесь, в рабочем потоке ----
static std::shared_ptr<Art> MakeArt(const Img& src, bool cover, bool poster = false) {   // poster - вертикальная обложка 2:3 для вкладки Steam
    auto a = std::make_shared<Art>(); Img icon, back, glow(96, 96); int x0 = src.w, y0 = src.h, x1 = -1, y1 = -1; double cov = 0;
    for (int y = 0; y < src.h; y++) for (int x = 0; x < src.w; x++) { float v = src.at(x, y)[3]; if (v > .06f) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); cov += v; } }
    if (x1 < 0) return nullptr;
    if (!cover && x1 - x0 > 100) {   // мелкий значок Windows отдаёт в большой пустой рамке: берём то, что внутри неё
        int a0 = src.w, b0 = src.h, a1 = -1, b1 = -1; for (int y = y0 + 6; y <= y1 - 6; y++) for (int x = x0 + 6; x <= x1 - 6; x++) if (src.at(x, y)[3] > .06f) { a0 = std::min(a0, x); a1 = std::max(a1, x); b0 = std::min(b0, y); b1 = std::max(b1, y); }
        if (a1 >= 0 && std::max(a1 - a0, b1 - b0) < (x1 - x0) * .55f && a0 - x0 > 20 && b0 - y0 > 20) { x0 = a0; x1 = a1; y0 = b0; y1 = b1; cov = 0; for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) cov += src.at(x, y)[3]; }
    }
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1, side = std::max(bw, bh); cov /= (double)bw * bh;
    if (cover) { side = std::min(bw, bh); icon = src.crop(x0 + (bw - side) / 2, y0 + (bh - side) / 2, side, side); if (side > 512) icon = icon.scale(512, 512); a->full = true; }
    else { icon = src.crop(x0 - (side - bw) / 2, y0 - (side - bh) / 2, side, side); a->full = cov > .86 && std::min(bw, bh) > side * .92f && side >= 90; a->small = side < 72; }
    C m = icon.mean(); float col = std::max({ m.r, m.g, m.b }) - std::min({ m.r, m.g, m.b }); C dark = { m.r * .5f, m.g * .5f, m.b * .5f, 1 };
    Img s = icon.scale(40, 40); s.over(dark);
    back = s.crop(6, 6, 28, 28).scale(64, 64); back.blur(9); back.tone(1.3f, .62f, .46f);
    { Img t = s.scale(64, 64); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) std::copy(t.at(x, y), t.at(x, y) + 4, glow.at(x + 16, y + 16)); } glow.blur(6); glow.tone(1.35f, 1.1f, .95f);
    // Фон экрана: цвет значка, затемнение сверху, снизу и слева и зерно - всё заранее, на экран ложится одним проходом
    { Img b = s.crop(0, 11, 40, 18).scale(200, 90); b.blur(22); b.tone(1.45f, lerp(.42f, .85f, sat(col * 4)), .5f); b = b.scale(620, 279);
      auto ramp = [](float t, std::initializer_list<std::pair<float, float>> v) { auto a = v.begin(); for (auto b = a + 1; b != v.end(); a = b++) if (t <= b->first) return lerp(a->second, b->second, (t - a->first) / (b->first - a->first)); return a->second; };
      b.shade(Bg, [&](float x, float y) { float v = ramp(y, { { 0, .42f }, { .3f, .22f }, { .62f, .6f }, { 1, .97f } }), h = ramp(x, { { 0, .5f }, { .55f, 0 }, { 1, 0 } }); return 1 - (1 - v) * (1 - h); }); a->amb = Pix(b, true); }
    if (poster && bh > bw * 1.2f) { int w = std::min(bw, bh * 2 / 3), h = w * 3 / 2; icon = src.crop(x0 + (bw - w) / 2, y0 + (bh - h) / 2, w, h).scale(400, 600); }
    else if (poster) { icon = back.scale(400, 600); int h = 400 * bh / bw; Img t = src.crop(x0, y0, bw, bh).scale(400, h); for (int y = 0; y < h; y++) std::copy(t.at(0, y), t.at(0, y) + 1600, icon.at(0, (600 - h) / 2 + y)); }   // только широкая картинка: кладём её на размытый фон
    a->icon = Pix(icon, false); a->half = Pix(icon.scale(std::max(1, icon.w / 2), std::max(1, icon.h / 2)), false); a->back = Pix(back, true); a->glow = Pix(glow.scale(192, 192), true); return a;
}
static Img FromHBitmap(HBITMAP h) {
    BITMAP b = {}; if (!GetObjectW(h, sizeof(b), &b) || b.bmWidth <= 0) return {}; int w = b.bmWidth, n = std::abs(b.bmHeight); std::vector<uint32_t> px((size_t)w * n);
    BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -n, 1, 32, BI_RGB }; HDC d = GetDC(nullptr); GetDIBits(d, h, 0, n, px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, d);
    bool alpha = false; for (auto v : px) if (v >> 24) { alpha = true; break; } if (!alpha) for (auto& v : px) v |= 0xFF000000u; return Img::from(px.data(), w, n, w);
}
static Img FromFile(const std::wstring& p) {
    Img o; IWICImagingFactory* f = nullptr; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* c = nullptr; UINT w = 0, h = 0;
    if (Exists(p) && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(f->CreateFormatConverter(&c)) &&
        SUCCEEDED(c->Initialize(fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) && SUCCEEDED(c->GetSize(&w, &h)) && w && h && w <= 8192 && h <= 8192) { std::vector<uint32_t> px((size_t)w * h); if (SUCCEEDED(c->CopyPixels(nullptr, w * 4, (UINT)px.size() * 4, (BYTE*)px.data()))) o = Img::from(px.data(), w, h, w); }
    Rel(c); Rel(fr); Rel(d); Rel(f); return o;
}
static std::shared_ptr<Art> LoadArt(int id, const std::wstring& path, const std::wstring& title) {
    if (!path.compare(0, 6, L"steam:")) {   // обложка из магазина, один раз скачанная остаётся в covers
        std::wstring n = path.substr(6), f = g_covers + L"\\steam-" + n + L".jpg"; auto take = [&](PCWSTR host, const std::wstring& p) { auto r = steam::http(host, p); return r.code == 200 && r.body.size() > 500 && opt::spit(f, r.body); };
        if (!Exists(f) && !take(L"cdn.cloudflare.steamstatic.com", L"/steam/apps/" + n + L"/library_600x900.jpg")) {   // у части игр картинка лежит по адресу, который знает только магазин
            std::string q = "{\"ids\":[{\"appid\":" + U8(n) + "}],\"context\":{\"language\":\"english\",\"country_code\":\"US\"},\"data_request\":{\"include_assets\":true}}", b = steam::http(L"api.steampowered.com", L"/IStoreBrowseService/GetItems/v1/?input_json=" + W16(steam::esc(q))).body; auto val = [&](const char* k) { size_t i = b.find(k); if (i == std::string::npos) return std::string(); i = b.find('"', i + strlen(k)); return i == std::string::npos ? std::string() : steam::jstr(b, i); };
            std::string u = val("\"asset_url_format\":"), c = val("\"library_capsule\":"); size_t m = u.find("${FILENAME}"); if (c.empty()) c = val("\"header\":"); if (m == std::string::npos || c.empty() || !take(L"shared.fastly.steamstatic.com", L"/store_item_assets/" + W16(u.replace(m, 11, c)))) take(L"cdn.cloudflare.steamstatic.com", L"/steam/apps/" + n + L"/header.jpg");
        }
        Img i = FromFile(f); auto a = i.w ? MakeArt(i, true, true) : nullptr; if (a) a->id = id; return a;
    }
    Img c = FromFile(g_covers + L"\\" + title + L".png"); if (!c.w) c = FromFile(g_covers + L"\\" + title + L".jpg"); std::shared_ptr<Art> a;
    if (c.w) a = MakeArt(c, true);
    if (!a) { size_t s = path.find_last_of(L'\\'), d = path.find_last_of(L'.'); std::wstring o = L"C:\\Program Files\\Cerro\\icons\\" + (s != std::wstring::npos && d > s ? path.substr(s + 1, d - s - 1) : L"") + L".ico"; if (!wcsncmp(path.c_str(), L"C:\\cerro\\", 9) && Exists(o)) { HICON h = nullptr; if (PrivateExtractIconsW(o.c_str(), 0, 256, 256, &h, nullptr, 1, 0) == 1 && h) { ICONINFO ii = {}; if (GetIconInfo(h, &ii)) { Img i = FromHBitmap(ii.hbmColor); for (size_t q = 0; q < i.p.size(); q += 4) for (int c = 0; c < 3; c++) i.p[q + c] *= i.p[q + 3]; if (i.w) a = MakeArt(i, false); DeleteObject(ii.hbmColor); DeleteObject(ii.hbmMask); } DestroyIcon(h); } } }
    if (!a) { IShellItemImageFactory* f = nullptr; HBITMAP h = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&f)))) { if (SUCCEEDED(f->GetImage({ 256, 256 }, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &h))) { Img i = FromHBitmap(h); if (i.w) a = MakeArt(i, false); DeleteObject(h); } f->Release(); } }
    if (a) a->id = id; return a;
}
static void QueueArt(std::vector<Entry*> v) {
    struct J { int id; std::wstring p, t; }; std::vector<J> q; for (auto e : v) if (!e->path.empty()) q.push_back({ e->id, e->path, e->title }); if (q.empty()) return;
#ifdef CUI_SHOT
    for (auto& j : q) for (auto& e : g_all) if (e.id == j.id) { e.art = LoadArt(j.id, j.p, j.t); e.in.set(1); }
#else
    sys::bg([q] { for (auto& j : q) if (auto a = LoadArt(j.id, j.p, j.t)) { auto* p = new std::shared_ptr<Art>(a); if (!PostMessageW(g_wnd, WM_ART, 0, (LPARAM)p)) delete p; } });
#endif
}
static void Upload(Entry& e) { if (!e.art || e.bIcon || !g_dc) return; e.bIcon = e.art->icon.bitmap(g_dc); e.bHalf = e.art->half.bitmap(g_dc); e.bBack = e.art->back.bitmap(g_dc); e.bGlow = e.art->glow.bitmap(g_dc); e.bAmb = e.art->amb.bitmap(g_dc); }

// ---- список программ ----
static void Save() {
#ifdef CUI_SHOT
    return;   // проверочная сборка не трогает настоящую библиотеку
#endif

    FILE* f = _wfopen(g_cfg.c_str(), L"wb"); if (!f) return; fprintf(f, "# CerroHub Library\n#v|2\n");
    for (auto& h : g_hidden) fprintf(f, "#-|%s\n", U8(h).c_str());
    if (!g_defs.empty()) fprintf(f, "#=|%s\n", U8(PackOpts(g_defs)).c_str());
    for (auto& e : g_all) if (e.tab != SYSTEM) { std::wstring t = e.title; for (auto& c : t) if (c == L'|') c = L'/'; fprintf(f, "%d|%s|%s|%s|%s|%s|%s|%s|%d|%lld|%d\n", (int)e.tab, U8(t).c_str(), U8(e.path).c_str(), U8(e.args).c_str(), U8(e.pad).c_str(), U8(PackOpts(e.opts)).c_str(), U8(e.env).c_str(), U8(e.exe).c_str(), e.mins, (long long)e.last, e.dir); }
    fclose(f);
}
static Entry* Add(Tab t, const std::wstring& title, const std::wstring& path, const std::wstring& args = L"", const std::wstring& pad = L"", bool force = false) {
    if (!Exists(path)) return nullptr; for (auto& e : g_all) if (!_wcsicmp(e.path.c_str(), path.c_str())) return nullptr;
    auto h = std::find_if(g_hidden.begin(), g_hidden.end(), [&](auto& x) { return !_wcsicmp(x.c_str(), path.c_str()); }); if (h != g_hidden.end()) { if (!force) return nullptr; g_hidden.erase(h); }
    Entry e; e.id = g_nextId++; e.tab = t; e.title = title; e.path = path; e.args = args; e.pad = pad; g_all.push_back(e); return &g_all.back();
}
static void AddSys(int act, PCWSTR title, wchar_t g) { Entry e; e.id = g_nextId++; e.tab = SYSTEM; e.act = act; e.title = title; e.glyph = g; g_all.push_back(e); }
static void RefreshSysTitles() {
    for (auto& e : g_all) if (e.tab == SYSTEM) switch (e.act) {
    case A_DESKTOP: e.title = TR(L"Windows Desktop", L"Рабочий стол"); break;
    case A_FILES: e.title = TR(L"Files", L"Проводник"); break;
    case A_DEFAULTS: e.title = TR(L"CPU, GPU and Screen", L"Процессор, GPU и экран"); break;
    case A_GAMEMODE: e.title = TR(L"Performance Mode", L"Игровой режим"); break;
    case A_PAD: e.title = TR(L"Touch Gamepad", L"Сенсорный геймпад"); break;
    case A_OVERLAY: e.title = TR(L"Monitor", L"Монитор"); break;
    case A_AUTOSTART: e.title = TR(L"Autostart", L"Автозапуск"); break;
    case A_PANEL: e.title = TR(L"Phone Controls", L"Панель телефона"); break;
    case A_RESTART: e.title = TR(L"Restart", L"Перезагрузка"); break;
    case A_POWEROFF: e.title = TR(L"Power Off", L"Выключение"); break;
    }
}
// Тестам, браузерам и лаунчерам геймпад на экране только мешает: им достаётся одна полоска с быстрыми настройками
static PCWSTR PadFor(const std::wstring& t, const std::wstring& p) { std::wstring s = opt::lower(t + L"|" + p.substr(p.find_last_of(L'\\') + 1)); for (PCWSTR w : { L"furmark", L"cpu-z", L"cpuz", L"gpu-z", L"gpuz", L"geekbench", L"3dmark", L"benchmark", L"cinebench", L"edge", L"chrome", L"firefox", L"browser", L"steam", L"launcher", L"dolphin", L"retroarch" }) if (s.find(w) != std::wstring::npos) return L"bar"; return L"fps_shooter"; }
static Entry* FolderOf(int n) { if (n) for (auto& e : g_all) if (e.fold == n) return &e; return nullptr; }
static int Inside(int n) { int c = 0; for (auto& e : g_all) c += e.dir == n; return c; }
static void TidyFolders() { for (auto& e : g_all) if (e.dir) { Entry* f = FolderOf(e.dir); if (!f || f->tab != e.tab) e.dir = 0; } for (size_t i = g_all.size(); i-- > 0;) if (g_all[i].fold && !Inside(g_all[i].fold)) { if (g_open == g_all[i].fold) g_open = 0; g_all.erase(g_all.begin() + i); } }   // пустая папка не нужна
static void Shortcuts(int csidl) {
    wchar_t d[MAX_PATH] = {}; WIN32_FIND_DATAW fd; if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0, d))) return; HANDLE h = FindFirstFileW((std::wstring(d) + L"\\*.lnk").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do { std::wstring n = fd.cFileName; if (n.size() <= 4) continue; std::wstring t = n.substr(0, n.size() - 4); if (t == L"CerroHub" || t == L"CerroPad" || t.find(L"Uninstall") != std::wstring::npos) continue; std::wstring q = std::wstring(d) + L"\\" + n; Add(GAMES, t, q, L"", PadFor(t, q)); } while (FindNextFileW(h, &fd)); FindClose(h);
}
static void LoadLibrary_() {
    for (auto& e : g_all) e.drop(); g_all.clear(); g_hidden.clear(); int ver = 1; std::vector<std::vector<std::string>> rows;
    if (FILE* f = _wfopen(g_cfg.c_str(), L"rb")) {
        char b[2048]; while (fgets(b, sizeof(b), f)) { b[strcspn(b, "\r\n")] = 0; if (!strncmp(b, "#-|", 3)) { g_hidden.push_back(W16(b + 3)); continue; } if (!strncmp(b, "#=|", 3)) { g_defs = ParseOpts(W16(b + 3)); continue; } if (!strncmp(b, "#v|", 3)) { ver = atoi(b + 3); continue; } if (b[0] == '#' || !b[0]) continue; std::vector<std::string> p(1); for (char* c = b; *c; c++) if (*c == '|') p.emplace_back(); else p.back().push_back(*c); if (p.size() >= 3) { p.resize(std::max<size_t>(p.size(), 11)); rows.push_back(p); } } fclose(f);
    }
    for (auto& p : rows) {
        Entry* e; if (!p[2].compare(0, 6, "steam:")) { Entry n; n.id = g_nextId++; n.tab = STEAM; n.title = W16(p[1]); n.path = W16(p[2]); n.app = (uint32_t)atoll(p[2].c_str() + 6); n.args = W16(p[3]); n.pad = W16(p[4]); g_all.push_back(n); e = &g_all.back(); } else if (!p[2].compare(0, 7, "folder:")) { Entry n; n.id = g_nextId++; n.tab = atoi(p[0].c_str()) == 1 ? APPS : GAMES; n.title = W16(p[1]); n.path = W16(p[2]); n.fold = std::max(1, atoi(p[2].c_str() + 7)); g_all.push_back(n); e = nullptr; } else e = Add(atoi(p[0].c_str()) == 1 ? APPS : GAMES, W16(p[1]), W16(p[2]), W16(p[3]), W16(p[4]), true);
        if (e) { e->opts = ParseOpts(W16(p[5])); e->env = W16(p[6]); e->exe = W16(p[7]); e->mins = atoi(p[8].c_str()); e->last = atoll(p[9].c_str()); e->dir = atoi(p[10].c_str()); if (ver < 2 && e->tab == GAMES && e->pad == L"fps_shooter") e->pad = PadFor(e->title, e->path); }
    }
    Add(APPS, L"UEFI Helper", L"C:\\Program Files\\Cerro\\UEFIHelper\\UEFIHelper.exe");
    Add(APPS, TR(L"Phone Controls", L"Управление телефоном"), L"C:\\cerro\\panel\\cerropanel.exe", L"open"); Add(APPS, TR(L"Phone", L"Телефон"), L"C:\\cerro\\phone\\CerroPhone.exe"); Add(APPS, TR(L"Remote", L"Пульт ДУ"), L"C:\\cerro\\remote\\remote.exe");
    Add(APPS, L"Microsoft Edge", L"C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe"); Shortcuts(CSIDL_DESKTOPDIRECTORY); Shortcuts(CSIDL_COMMON_DESKTOPDIRECTORY);
    WIN32_FIND_DATAW a, b; HANDLE h = FindFirstFileW(L"C:\\Games\\*", &a);
    if (h != INVALID_HANDLE_VALUE) { do if ((a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && a.cFileName[0] != L'.') { std::wstring d = std::wstring(L"C:\\Games\\") + a.cFileName; HANDLE g = FindFirstFileW((d + L"\\*.exe").c_str(), &b); if (g != INVALID_HANDLE_VALUE) { Add(GAMES, a.cFileName, d + L"\\" + b.cFileName, L"", PadFor(a.cFileName, b.cFileName)); FindClose(g); } } while (FindNextFileW(h, &a)); FindClose(h); }
    AddSys(A_DESKTOP, TR(L"Windows Desktop", L"Рабочий стол"), 0xE7F4); AddSys(A_FILES, TR(L"Files", L"Проводник"), 0xE8B7); AddSys(A_DEFAULTS, TR(L"CPU, GPU and Screen", L"Процессор, GPU и экран"), 0xE950); AddSys(A_GAMEMODE, TR(L"Performance Mode", L"Игровой режим"), 0xE945); AddSys(A_PAD, TR(L"Touch Gamepad", L"Сенсорный геймпад"), 0xE7FC);
    AddSys(A_OVERLAY, TR(L"Monitor", L"Монитор"), 0xE9D9); AddSys(A_AUTOSTART, TR(L"Autostart", L"Автозапуск"), 0xE768); AddSys(A_PANEL, TR(L"Phone Controls", L"Панель телефона"), 0xE8EA); AddSys(A_RESTART, TR(L"Restart", L"Перезагрузка"), 0xE777); AddSys(A_POWEROFF, TR(L"Power Off", L"Выключение"), 0xE7E8);
    TidyFolders();
#ifndef CUI_SHOT
    Save();
#endif
    std::vector<Entry*> v; for (auto& e : g_all) if (!e.app && !e.fold) v.push_back(&e); QueueArt(v);
}
static Entry* Sel() { return g_sel >= 0 && g_sel < (int)g_list.size() ? &g_all[g_list[g_sel]] : nullptr; }
static bool Shown(const Entry& e) {
    if (e.tab != g_tab) return false;
    if (g_tab == STEAM && g_steamInstOnly && !e.have) return false;
    if (!g_steamQuery.empty() && g_tab != SYSTEM) {
        if (e.fold) return false;
        if (opt::lower(e.title).find(opt::lower(g_steamQuery)) == std::wstring::npos) return false;
        return true;
    }
    return g_tab == SYSTEM || g_tab == STEAM || e.dir == g_open;
}
static void Filter(bool anim = true) {
    g_list.clear(); for (int i = 0; i < (int)g_all.size(); i++) if (Shown(g_all[i])) g_list.push_back(i); g_sel = std::clamp(g_sel, 0, std::max(0, (int)g_list.size() - 1)); g_scroll.set((float)g_sel); if (anim) { g_tabIn.set(0); g_tabIn.to = 1; } g_dirty = true;
}
static sys::Run* RunOf(const Entry* e) { if (e) for (auto& r : g_runs) if (r->entry == e->id) return r.get(); return nullptr; }

// ---- переключение режимов ----
static void Desktop() { g_console = g_inGame = g_sheet = false; ClosePad(); g_status = TR(L"Starting the desktop…", L"Запускаю рабочий стол…"); g_dirty = true; sys::bg([] { sys::startShell(); PostMessageW(g_wnd, WM_DESKTOP_READY, 0, 0); }); }
static void Console() {
    g_console = true; g_inGame = false; g_status.clear(); g_splash.to = 0; g_shellTries = 0; ShowWindow(g_wnd, SW_SHOW);
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_SHOWWINDOW); SetWindowPos(g_wnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); sys::front(g_wnd);
    if (g_runs.empty() || sys::tray()) sys::bg([] { sys::stopShell(); }); Wake();
}
static void Under(HWND h) { SetWindowPos(g_wnd, h ? h : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }   // хаб сразу под окном программы: чужие окна и рабочий стол не видны
static std::wstring LinkTarget(const std::wstring& p) {
    if (p.size() < 4 || _wcsicmp(p.c_str() + p.size() - 4, L".lnk")) return p; std::wstring o; IShellLinkW* l = nullptr; IPersistFile* f = nullptr; wchar_t b[MAX_PATH] = {};
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f))) && SUCCEEDED(f->Load(p.c_str(), STGM_READ)) && SUCCEEDED(l->GetPath(b, MAX_PATH, nullptr, 0))) o = b; Rel(f); Rel(l); return o;
}
// Всё, что меняется только на время игры, записано в реестре: вернуть прежнее сможет и сторож, если хаб упал
static std::mutex g_setMx;
static void Unsettle() {
    std::lock_guard<std::mutex> l(g_setMx); DWORD t = regGet(L"HubTempBefore", 0); if (t) { opt::cpuSet(L"GameSoftTemp", (int)t - 1); regSet(L"HubTempBefore", 0); }
    if ((t = regGet(L"HubScaleBefore", 0))) { fit::setScale((int)t); regSet(L"HubScaleBefore", 0); } if ((t = regGet(L"HubHzBefore", 0))) { opt::setHz((int)t); regSet(L"HubHzBefore", 0); } if (regGet(L"RotLock", 0)) regSet(L"RotLock", 0); regSet(L"HubFit", 0); regSet(L"HubGame", 0);
}
struct Job { int id = 0; bool game = false; std::wstring title, path, args, pad, env, exe, root; uint32_t app = 0; Opts opts; bool dialog = false; };   // dialog - окно самого Steam, а не игра
static void Settle(const Job& j, const std::wstring& exe) {   // порядок важен: сначала поворот, потом масштаб и частота
    std::lock_guard<std::mutex> l(g_setMx); opt::turn(OptV(j.opts, L"ori")); int res = OptV(j.opts, L"res"), sc = res ? res : OptV(j.opts, L"ui"), was = fit::scale(); if (j.app || !j.dialog) opt::setRes(exe, res);
    if (sc && was && sc != was) { if (!regGet(L"HubScaleBefore", 0)) regSet(L"HubScaleBefore", was); fit::setScale(sc); } int hz = OptV(j.opts, L"hz"), h0 = opt::hzNow(); if (hz && h0 && hz != h0) { if (!regGet(L"HubHzBefore", 0)) regSet(L"HubHzBefore", h0); opt::setHz(hz); }
    fit::g_hole = OptV(j.opts, L"hole") != 0; regSet(L"HubFit", OptV(j.opts, L"win") + 1); regSet(L"HubGame", 1);
}
static void Start(const Job& j) {
    auto r = std::make_shared<sys::Run>(); r->entry = j.id; r->game = j.game; r->title = j.title; r->pad = j.pad; r->root = j.root; r->winOnly = j.dialog; g_runs.push_back(r); g_curRun = j.id; g_inGame = true; g_sheet = g_page = false; g_splash.to = 1; g_stopped = -1; g_dirty = true;
    bool trim = j.game && regGet(L"HubTrim", 1); if (j.game) { if (g_gmBefore < 0) g_gmBefore = (int)regGet(L"GameMode", 0); regSet(L"GameMode", OptV(j.opts, L"perf")); int t = OptV(j.opts, L"temp"); if (t && !regGet(L"HubTempBefore", 0)) regSet(L"HubTempBefore", (DWORD)opt::cpuGet(L"GameSoftTemp", 0) + 1); if (t) opt::cpuSet(L"GameSoftTemp", t); if (!j.pad.empty()) LaunchPad(j.pad); }
    sys::bg([r, j, trim] {
        if (j.app || j.id == -7) steam::seed();   // передаём токен до запуска steam.exe, без гонки потоков
        if (trim) { g_stopped = sys::stopServices(); g_freed = sys::freeMb(); Wake(); } int cores = 8, prio = 0; std::vector<std::pair<std::wstring, std::wstring>> env;
        if (j.game) { cores = OptV(j.opts, L"cores"); prio = OptV(j.opts, L"prio"); std::wstring x = opt::has(j.exe) ? j.exe : j.app ? opt::mainExe(j.root) : opt::realExe(LinkTarget(j.path)); Settle(j, x); if (opt::protonHere(x)) opt::writeConf(x, j.opts); env = opt::envFor(j.opts, j.env); }
        r->exe = LinkTarget(j.path); for (auto& p : sys::procs()) r->before.insert(p.pid); r->job = CreateJobObjectW(nullptr, nullptr); std::wstring dir = opt::dirOf(j.path);
        SHELLEXECUTEINFOW x = { sizeof(x) }; x.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC; x.lpVerb = L"open"; x.lpFile = j.path.c_str(); x.lpParameters = j.args.empty() ? nullptr : j.args.c_str(); x.lpDirectory = dir.empty() ? nullptr : dir.c_str(); x.nShow = SW_SHOWNORMAL;
        bool ok, had = false; { opt::EnvScope es(env); ok = ShellExecuteExW(&x); } if (ok && x.hProcess) { if (r->root.empty()) { had = AssignProcessToJobObject(r->job, x.hProcess); if (cores < 8 || prio) opt::tune(GetProcessId(x.hProcess), cores, prio); } CloseHandle(x.hProcess); }
        double t0 = now(), limit = !r->root.empty() ? 180 : had ? 5 : 12; int idle = 0; std::set<DWORD> tuned; fit::Keeper keep;
        while (ok && !r->stop) {
            Sleep(300); auto w = r->windows(); if (!w.empty() && !r->seen) { r->seen = true; PostMessageW(g_wnd, WM_GAME_SHOWN, r->entry, (LPARAM)w[0]); }
            if (j.game && (cores < 8 || prio)) for (HWND h : w) { DWORD id = 0; GetWindowThreadProcessId(h, &id); if (id && tuned.insert(id).second) opt::tune(id, cores, prio); }
            if (g_curRun == r->entry && !j.dialog) { int f = j.game ? (int)regGet(L"HubFit", 0) - 1 : 0; if (f >= 0) keep.tend(w, f, !j.game); }
            idle = r->alive() || !w.empty() ? 0 : idle + 1; if (idle >= 3 && (r->seen || now() - t0 > limit)) break;
        }
        PostMessageW(g_wnd, WM_GAME_EXITED, r->entry, 0);
    });
}
static void Start(int id, bool game, const std::wstring& title, const std::wstring& path, const std::wstring& args, const std::wstring& pad) { Job j; j.id = id; j.game = game; j.title = title; j.path = path; j.args = args; j.pad = pad; Start(j); }
static void StartSteam(Entry* e) {   // скачивание через фоновый steamcmd без UI Steam; игры без Steam-DRM запускаем напрямую, остальные тихо без CEF-окна
    if (!e->have) {
        if (steam::dlApp() == e->app) { steam::cancelDownload(); return; }
        steam::startDownload(e->app, e->title);
        return;
    }
    Job j; j.id = e->id; j.title = e->title; j.app = e->app; j.opts = e->opts; j.game = true; j.pad = e->pad; j.exe = e->exe; j.root = e->sdir;
    std::wstring ex = opt::has(e->exe) ? e->exe : opt::mainExe(e->sdir);
    std::wstring d = steam::dir();
    if (!ex.empty() && (d.empty() || !steam::needsSteamApi(e->sdir))) {
        j.path = ex; j.args = e->args;
    } else if (!d.empty()) {
        j.path = d + L"\\steam.exe";
        j.args = L"-silent -nofriendsui -nochatui -noreactlogin -cef-disable-gpu -applaunch " + std::to_wstring(e->app) + (e->args.empty() ? L"" : L" " + e->args);
    } else {
        sys::bg([] { steam::install(); }); return;
    }
    Start(j);
}
static void Resume(sys::Run* r) { auto w = r->windows(); if (w.empty()) return; g_curRun = r->entry; g_inGame = true; g_sheet = false; g_splash.to = 1; if (!r->pad.empty() && !PadWnd()) LaunchPad(r->pad); sys::front(w[0]); Under(w[0]); g_dirty = true; }
static bool SysOn(int a) { switch (a) { case A_GAMEMODE: return regGet(L"GameMode", 0); case A_PAD: return PadWnd(); case A_AUTOSTART: return Autostart(); case A_OVERLAY: return regGet(L"TempOverlay", 0); } return false; }
static bool IsToggle(int a) { return a == A_GAMEMODE || a == A_PAD || a == A_AUTOSTART || a == A_OVERLAY; }
static void Power(PCWSTR a) { ShellExecuteW(nullptr, L"open", L"shutdown.exe", a, nullptr, SW_HIDE); }
static void OpenPage(int id);
static void OpenFolder(int n) { int was = g_open; g_open = n; g_dir_ = n ? 1 : -1; g_sel = 0; Filter(false); if (!n) for (int i = 0; i < (int)g_list.size(); i++) if (g_all[g_list[i]].fold == was) g_sel = i; g_scroll.set((float)g_sel); g_tabIn.set(0); g_tabIn.to = 1; g_dirty = true; }
static void Execute() {
    Entry* e = Sel(); if (!e) return; g_sheet = false; g_dirty = true; if (e->fold) { OpenFolder(e->fold); return; }
    if (e->tab != SYSTEM) {
        if (auto* r = RunOf(e)) { if (!r->windows().empty()) Resume(r); return; } if (e->app) { StartSteam(e); return; }
        Job j; j.id = e->id; j.game = e->tab == GAMES; j.title = e->title; j.path = e->path; j.args = e->args; if (j.game) { j.pad = e->pad; j.env = e->env; j.exe = e->exe; j.opts = e->opts; } Start(j); return;
    }
    switch (e->act) {
    case A_DEFAULTS: OpenPage(0); break; case A_DESKTOP: Desktop(); break; case A_GAMEMODE: regSet(L"GameMode", !SysOn(A_GAMEMODE)); g_gmBefore = -1; break; case A_OVERLAY: regSet(L"TempOverlay", !SysOn(A_OVERLAY)); break; case A_AUTOSTART: SetAutostart(!Autostart()); break;
    case A_PAD: if (PadWnd()) ClosePad(); else LaunchPad(L"fps_shooter"); break; case A_PANEL: ShellExecuteW(nullptr, L"open", L"C:\\cerro\\panel\\cerropanel.exe", L"open", nullptr, SW_SHOWNORMAL); break;
    case A_FILES: if (auto* r = RunOf(e)) { if (!r->windows().empty()) Resume(r); } else Start(e->id, false, e->title, L"C:\\Windows\\explorer.exe", L"C:\\", L""); break;
    case A_RESTART: case A_POWEROFF: if (now() < g_confirmTill) Power(e->act == A_RESTART ? L"/r /t 0" : L"/s /t 0"); else g_confirmTill = now() + 4; break;
    }
}
static void AddDialog() {
    g_sheet = false; wchar_t b[MAX_PATH] = {}; OPENFILENAMEW o = { sizeof(o) }; o.hwndOwner = g_wnd; o.lpstrFilter = L"*.exe; *.lnk; *.bat\0*.exe;*.lnk;*.bat\0*.*\0*.*\0"; o.lpstrFile = b; o.nMaxFile = MAX_PATH; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_NODEREFERENCELINKS;
    if (!GetOpenFileNameW(&o)) return; std::wstring p = b; size_t s = p.find_last_of(L"\\/"); std::wstring n = s == std::wstring::npos ? p : p.substr(s + 1); s = n.find_last_of(L'.'); if (s != std::wstring::npos) n.resize(s); Tab t = g_tab == APPS ? APPS : GAMES;
    Entry* e = Add(t, n, p, L"", t == GAMES ? PadFor(n, p) : L"", true); if (e) { e->dir = g_tab == t ? g_open : 0; QueueArt({ e }); } Save(); g_tab = t; g_sel = 1 << 20; Filter();
    for (int i = 0; i < (int)g_list.size(); i++) if (!_wcsicmp(g_all[g_list[i]].path.c_str(), p.c_str())) { g_sel = i; g_scroll.set((float)i); }
}
static void Remove() { Entry* e = Sel(); if (!e || e->tab == SYSTEM || e->app) return; if (e->fold) return; g_hidden.push_back(e->path); e->drop(); g_all.erase(g_all.begin() + g_list[g_sel]); TidyFolders(); Save(); g_sheet = false; Filter(false); }
static void MoveTab() { Entry* e = Sel(); if (!e || e->tab == SYSTEM || e->app) return; Tab t = e->tab == GAMES ? APPS : GAMES; int n = e->fold; e->dir = 0; for (auto& x : g_all) if (&x == e || (n && x.dir == n)) { x.tab = t; if (t == GAMES && x.pad.empty() && !x.fold) x.pad = PadFor(x.title, x.path); } TidyFolders(); Save(); g_sheet = false; Filter(false); }
static void StepPad(int d) { Entry* e = Sel(); if (!e) return; ScanPads(); int n = (int)g_pads.size(), i = (int)(std::find(g_pads.begin(), g_pads.end(), e->pad) - g_pads.begin()); if (i >= n) i = 0; e->pad = g_pads[(i + d + n) % n]; Save(); }
static void SetSel(int i) { i = std::clamp(i, 0, std::max(0, (int)g_list.size() - 1)); if (i != g_sel) g_confirmTill = 0; g_sel = i; g_scroll.to = (float)i; g_dirty = true; }
static int TabPos(int t) { for (int i = 0; i < 4; i++) if (kTabs[i] == t) return i; return 0; }
static void SetTab(int t) { if (t == g_tab) return; g_dir_ = TabPos(t) > TabPos(g_tab) ? 1 : -1; g_tab = (Tab)t; g_open = 0; g_sel = 0; g_confirmTill = 0; Filter(); if (t != STEAM && steam::g_st == steam::QR) steam::cancel(); if (t == STEAM && steam::g_st == steam::OUT_ && steam::g_err.empty()) sys::bg([] { steam::qr(); }); }

#include "hub_view.h"

// ---- графика: создание и пересоздание ----
static void Discard() { K.detach(); for (auto& e : g_all) e.drop(); Rel(g_snap); Rel(g_target); Rel(g_dc); Rel(g_dev); Rel(g_swap); Rel(g_ctx); Rel(g_d3d); }
static bool Target() {
    IDXGISurface* s = nullptr; if (FAILED(g_swap->GetBuffer(0, IID_PPV_ARGS(&s)))) return false; auto bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96 * g_sc, 96 * g_sc);
    HRESULT h = g_dc->CreateBitmapFromDxgiSurface(s, &bp, &g_target); s->Release(); if (FAILED(h)) return false; g_dc->SetTarget(g_target); g_dc->SetDpi(96 * g_sc, 96 * g_sc); W = g_pw / g_sc; H = g_ph / g_sc; g_dirty = true; return true;
}
static bool Device(bool warp) {
    D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    if ((warp || FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, fl, 4, D3D11_SDK_VERSION, &g_d3d, nullptr, &g_ctx))) && FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, fl, 4, D3D11_SDK_VERSION, &g_d3d, nullptr, &g_ctx))) return false;
    IDXGIDevice* x = nullptr; if (FAILED(g_d3d->QueryInterface(IID_PPV_ARGS(&x)))) return false; bool ok = SUCCEEDED(g_d2d->CreateDevice(x, &g_dev)) && SUCCEEDED(g_dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &g_dc)); x->Release(); if (ok) K.attach(g_dc); return ok;
}
static bool Graphics() {
    if (g_target) return true; Discard(); RECT c; GetClientRect(g_wnd, &c); g_pw = std::max(1, (int)c.right); g_ph = std::max(1, (int)c.bottom); g_sc = GetDpiForWindow(g_wnd) / 96.f; if (!Device(false)) { Discard(); return false; }
    IDXGIDevice* x = nullptr; IDXGIAdapter* a = nullptr; IDXGIFactory2* f = nullptr; g_d3d->QueryInterface(IID_PPV_ARGS(&x)); x->GetAdapter(&a); a->GetParent(IID_PPV_ARGS(&f)); DXGI_SWAP_CHAIN_DESC1 d = {}; d.Width = g_pw; d.Height = g_ph; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    HRESULT h = f->CreateSwapChainForHwnd(g_d3d, g_wnd, &d, nullptr, nullptr, &g_swap); if (SUCCEEDED(h)) f->MakeWindowAssociation(g_wnd, DXGI_MWA_NO_ALT_ENTER); f->Release(); a->Release(); x->Release(); if (FAILED(h) || !Target()) { Discard(); return false; } return true;
}
static double g_last;
static bool Frame() {   // true - движение продолжается
    if (!IsWindowVisible(g_wnd) || !Graphics()) return false; for (auto& e : g_all) Upload(e); Snapshot(); double t = now(); float dt = (float)std::clamp(t - g_last, .001, .034); g_last = t; bool more = Step(dt); g_dirty = false;
    g_dc->BeginDraw(); Draw(); HRESULT h = g_dc->EndDraw(); if (SUCCEEDED(h)) h = g_swap->Present(1, 0); if (h == D2DERR_RECREATE_TARGET || h == DXGI_ERROR_DEVICE_REMOVED || h == DXGI_ERROR_DEVICE_RESET) { Discard(); g_dirty = true; Sleep(200); } return more;
}

// ---- окно ----
static void Quit() { if (g_closing) return; g_closing = true; ClosePad(); sys::restoreServices(); Unsettle(); if (g_gmBefore >= 0) regSet(L"GameMode", g_gmBefore); sys::startShell(); Shell_NotifyIconW(NIM_DELETE, &g_nid); PostQuitMessage(0); }
static LONG WINAPI Crash(EXCEPTION_POINTERS*) { STARTUPINFOW s = { sizeof(s) }; PROCESS_INFORMATION p; if (!sys::tray()) CreateProcessW(L"C:\\Windows\\explorer.exe", nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p); return EXCEPTION_CONTINUE_SEARCH; }   // без оболочки пользователь остался бы с чёрным экраном
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_tbMsg && g_tbMsg) { Shell_NotifyIconW(NIM_ADD, &g_nid); return 0; }
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(h, nullptr); g_dirty = true; return 0;
    case WM_SIZE: if (g_swap && g_dc && LOWORD(l) && HIWORD(l)) { g_pw = LOWORD(l); g_ph = HIWORD(l); g_dc->SetTarget(nullptr); Rel(g_target); Rel(g_snap); g_swap->ResizeBuffers(0, g_pw, g_ph, DXGI_FORMAT_UNKNOWN, 0); if (!Target()) Discard(); } return 0;
    case WM_DPICHANGED: g_sc = LOWORD(w) / 96.f; if (g_dc) { g_dc->SetTarget(nullptr); Rel(g_target); if (!Target()) Discard(); } return 0;
    case WM_DISPLAYCHANGE: if (IsWindowVisible(h)) SetWindowPos(h, nullptr, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_NOACTIVATE | SWP_NOZORDER); return 0;
    case WM_ART: { std::unique_ptr<std::shared_ptr<Art>> p((std::shared_ptr<Art>*)l); for (auto& e : g_all) if (e.id == (*p)->id) { e.art = *p; e.in.set(0); e.in.to = 1; } g_dirty = true; return 0; }
    case WM_PAGE: { std::unique_ptr<PageInfo> p((PageInfo*)l); if (p->id == g_pi.id) { g_pi.exe = p->exe; g_pi.arch = p->arch; g_pi.proton = p->proton; g_pi.ready = true; g_pi.busy = false; } g_dirty = true; return 0; }
    case WM_STEAM: SteamMerge(); g_dirty = true; return 0;
    case WM_CHAR: if (g_kb.open) { if (w == 8) { if (!g_kb.text.empty()) g_kb.text.pop_back(); } else if (w == 22) KbPaste(); else if (w == 13) KbClose(true); else if (w >= 32) KbType((wchar_t)w); g_dirty = true; } return 0;
    case WM_GAME_SHOWN: if (Entry* e = ById((int)w)) if (e->app) { DWORD id = 0; GetWindowThreadProcessId((HWND)l, &id); std::wstring x = sys::exeOf(id); if (e->have && !e->sdir.empty() && !_wcsnicmp(x.c_str(), e->sdir.c_str(), e->sdir.size()) && x != e->exe) { e->exe = x; Save(); } } if (g_inGame && g_curRun == (int)w) Under((HWND)l); return 0;
    case WM_GAME_EXITED: {
        bool pad = false; for (size_t i = 0; i < g_runs.size(); i++) if (g_runs[i]->entry == (int)w) { pad = !g_runs[i]->pad.empty(); g_runs.erase(g_runs.begin() + i); break; }
        if (std::none_of(g_runs.begin(), g_runs.end(), [](auto& r) { return r->game; })) { sys::bg([] { sys::restoreServices(); }); if (g_gmBefore >= 0) regSet(L"GameMode", g_gmBefore); g_gmBefore = -1; sys::bg([] { Unsettle(); }); }
        if (pad) ClosePad(); if (g_console && g_inGame && g_curRun == (int)w) Console(); g_dirty = true; return 0; }
    case WM_RETURN_HUB: ClosePad(); Console(); return 0;
    case WM_DESKTOP_READY: g_status.clear(); if (!g_console) ShowWindow(h, SW_HIDE); return 0;
    case WM_POINTERDOWN: if (IS_POINTER_PRIMARY_WPARAM(w)) { POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &p); Down(p.x / g_sc, p.y / g_sc); } return 0;
    case WM_POINTERUPDATE: if (IS_POINTER_PRIMARY_WPARAM(w) && IS_POINTER_INCONTACT_WPARAM(w)) { POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &p); Move(p.x / g_sc, p.y / g_sc); } return 0;
    case WM_POINTERUP: if (IS_POINTER_PRIMARY_WPARAM(w)) { POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &p); Up(p.x / g_sc, p.y / g_sc); } return 0;
    case WM_POINTERCAPTURECHANGED: Cancel(); return 0;
    case WM_POINTERWHEEL: if (!g_inGame && !g_sheet) SetSel(g_sel + (GET_WHEEL_DELTA_WPARAM(w) < 0 ? 1 : -1)); return 0;
    case WM_KEYDOWN:
        if (g_inGame) { if (w == VK_RETURN || w == VK_ESCAPE) Console(); return 0; }
        if (g_kb.open) { if (w == VK_ESCAPE) KbClose(false); return 0; } if (g_page) { if (w == VK_ESCAPE) ClosePage(); else if (w == VK_LEFT || w == VK_UP) SetCat(g_cat - 1); else if (w == VK_RIGHT || w == VK_DOWN) SetCat(g_cat + 1); return 0; }
        if (w == VK_ESCAPE) { if (g_sheet) { g_sheet = false; g_dirty = true; } else if (g_open) OpenFolder(0); else Desktop(); } else if (g_sheet) { if (w == VK_APPS || w == VK_DOWN) { g_sheet = false; g_dirty = true; } }
        else if (w == VK_LEFT) SetSel(g_sel - 1); else if (w == VK_RIGHT) SetSel(g_sel + 1); else if (w == VK_RETURN) Execute(); else if (w == VK_TAB) SetTab(kTabs[(TabPos(g_tab) + (GetKeyState(VK_SHIFT) < 0 ? 3 : 1)) % 4]); else if (w == VK_APPS || w == VK_UP) OpenSheet(); return 0;
    case WM_TRAY:
        if (LOWORD(l) == WM_LBUTTONUP || LOWORD(l) == NIN_SELECT) Console();
        else if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_CONTEXTMENU) {
            HMENU q = CreatePopupMenu(); AppendMenuW(q, MF_STRING, 1, TR(L"Open CerroHub", L"Открыть CerroHub")); AppendMenuW(q, MF_STRING, 2, TR(L"Touch gamepad", L"Сенсорный геймпад")); AppendMenuW(q, MF_SEPARATOR, 0, nullptr); AppendMenuW(q, MF_STRING, 3, TR(L"Exit", L"Выход")); POINT p; GetCursorPos(&p); SetForegroundWindow(h);
            int c = TrackPopupMenu(q, TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, h, nullptr); DestroyMenu(q); if (c == 1) Console(); else if (c == 2) { if (PadWnd()) ClosePad(); else LaunchPad(L"fps_shooter"); } else if (c == 3) Quit();
        } return 0;
    case WM_ENDSESSION: if (w) { ClosePad(); sys::restoreServices(); Unsettle(); } return 0;
    case WM_CLOSE: case WM_DESTROY: Quit(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
// Раз в секунду: часы, батарея, переключатели, а ещё не вернулся ли проводник
static void Tick() {
    static std::wstring was; std::wstring s = StatusKey(); if (s != was) { was = s; g_dirty = true; } SteamTick();
    if (g_console && g_guard && !g_closing && g_shellTries < 5 && sys::tray()) { g_shellTries++; sys::bg([] { sys::stopShell(); }); }
}
#ifdef CUI_SHOT
#include "hub_shot.h"
#endif

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); (void)cmd;
    wchar_t b[MAX_PATH] = {}; GetModuleFileNameW(nullptr, b, MAX_PATH); g_exe = b; g_dir = g_exe.substr(0, g_exe.find_last_of(L'\\'));
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, b))) { std::wstring d = std::wstring(b) + L"\\CerroHub"; CreateDirectoryW(d.c_str(), nullptr); g_covers = d + L"\\covers"; CreateDirectoryW(g_covers.c_str(), nullptr); g_cfg = d + L"\\library.ini"; g_notifs = d + L"\\notifications.tsv"; sys::g_svcFile = d + L"\\stopped-services.txt"; steam::g_file = d + L"\\steam.dat"; steam::g_cmdDir = d + L"\\steamcmd"; steam::g_depotDir = d + L"\\depot"; steam::g_gamesDir = d + L"\\games"; steam::g_sizeFile = d + L"\\steam-sizes.txt"; steam::loadSizes(); } else { g_covers = g_dir + L"\\covers"; g_cfg = g_dir + L"\\library.ini"; g_notifs = g_dir + L"\\notifications.tsv"; sys::g_svcFile = g_dir + L"\\stopped-services.txt"; steam::g_cmdDir = g_dir + L"\\steamcmd"; steam::g_depotDir = g_dir + L"\\depot"; steam::g_gamesDir = g_dir + L"\\games"; steam::g_sizeFile = g_dir + L"\\steam-sizes.txt"; steam::loadSizes(); }
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, reinterpret_cast<void**>(&g_d2d)); K.init();
#ifdef CUI_SHOT
    return Shots(cmd);
#else
    // Сторож: если хаб сняли через Диспетчер задач или он упал, возвращает проводник и службы - иначе на телефоне остался бы чёрный экран
    if (!wcsncmp(cmd, L"--guard ", 8)) { if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)_wtoi(cmd + 8))) { WaitForSingleObject(p, INFINITE); CloseHandle(p); } Sleep(700); if (!FindWindowW(kHubClass, nullptr)) { sys::restoreServices(); Unsettle(); if (!sys::tray()) sys::startShell(); } return 0; }
    if (HWND o = FindWindowW(kHubClass, nullptr)) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(o, WM_RETURN_HUB, 0, 0); return 0; }
    // При загрузке Windows с задержкой сети даём библиотеке Steam несколько попыток, не выкидывая вход
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, L"Steam");
    { DWORD z = 0; RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViewsV3", REG_DWORD, &z, 4); RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViews", REG_DWORD, &z, 4); }
    { std::wstring c = L"\"" + g_exe + L"\" --guard " + std::to_wstring(GetCurrentProcessId()); STARTUPINFOW s = { sizeof(s) }; PROCESS_INFORMATION p; if (CreateProcessW(g_exe.c_str(), &c[0], nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); } }
    SetUnhandledExceptionFilter(Crash); EnableMouseInPointer(TRUE); g_tbMsg = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc = {}; wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = kHubClass; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); RegisterClassW(&wc);
    g_wnd = CreateWindowExW(0, kHubClass, L"CerroHub", WS_POPUP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, inst, nullptr); if (!g_wnd) return 1;
    BOOL off = FALSE; for (auto f : { FEEDBACK_TOUCH_CONTACTVISUALIZATION, FEEDBACK_TOUCH_TAP, FEEDBACK_TOUCH_PRESSANDHOLD, FEEDBACK_TOUCH_RIGHTTAP }) SetWindowFeedbackSetting(g_wnd, f, 0, sizeof(off), &off);
    steam::g_to = g_wnd; steam::g_msg = WM_STEAM; Unsettle(); EnsureBar();
    if (steam::restore()) sys::bg([] {
        steam::library();
        if (GetTickCount64() < 90000) {
            bool retry = false; { std::lock_guard<std::mutex> l(steam::g_mx); retry = !steam::g_err.empty() && steam::g_st == steam::IN_; }
            if (retry) { Sleep(5000); steam::library(); }
        }
    });
    ScanPads(); LoadLibrary_(); Filter(); ShowWindow(g_wnd, SW_SHOW); sys::front(g_wnd);
    g_nid.cbSize = sizeof(g_nid); g_nid.hWnd = g_wnd; g_nid.uID = 1; g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; g_nid.uCallbackMessage = WM_TRAY; g_nid.hIcon = wc.hIcon; lstrcpynW(g_nid.szTip, L"CerroHub", 128); Shell_NotifyIconW(NIM_ADD, &g_nid);
    sys::bg([] { sys::restoreServices(); sys::waitLogon(); if (g_console) sys::stopShell(); g_guard = true; });   // если прошлый раз прервался, службы ещё стоят
    MSG q; double tick = 0; bool more = true;
    for (;;) {
        while (PeekMessageW(&q, nullptr, 0, 0, PM_REMOVE)) { if (q.message == WM_QUIT) { Discard(); CoUninitialize(); return 0; } TranslateMessage(&q); DispatchMessageW(&q); }
        if (now() - tick > 1) { tick = now(); Tick(); }
        if ((more || g_dirty) && IsWindowVisible(g_wnd)) more = Frame(); else MsgWaitForMultipleObjectsEx(0, nullptr, IsWindowVisible(g_wnd) ? 1000 : 3000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
#endif
}
