/*
 * CerroPad - сенсорный геймпад поверх игры. Стиль общий с CerroHub (cerroui/cui.h).
 *
 * - Слоистое окно не забирает фокус; там, где ничего не нарисовано, касания уходят в игру.
 * - Перерисовывается только изменившийся участок, а нажатие отправляется в игру до рисования.
 * - Ввод скан-кодами (DirectInput, DX9-12), настоящий мультитач через WM_POINTER.
 * - Редактор: перетаскивание с привязкой, карточка настроек у самой кнопки, выбор клавиши на экранной клавиатуре.
 * - Раскладки: %APPDATA%\CerroHub\profiles\*.cfg, формат прежний.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstring>
#include "cerroui/cui.h"
#include "pad_names.h"
#include "pad_game.h"
using namespace ui;

static const wchar_t* kClass = L"CerroPadOverlay";
enum Type { BUTTON, STICK, LOOK, DPAD };

// ---- клавиши: код (отрицательный - мышь), подпись, имя в файле раскладки ----
struct Key { int vk; const wchar_t* label; const char* cfg; };
static const Key kKeys[] = {
    { -1, L"LMB", "LMB" }, { -2, L"RMB", "RMB" }, { -3, L"MMB", "MMB" }, { -4, L"WHL+", "WHEELUP" }, { -5, L"WHL-", "WHEELDOWN" }, { VK_SPACE, L"SPACE", "SPACE" }, { VK_LSHIFT, L"SHIFT", "SHIFT" }, { VK_LCONTROL, L"CTRL", "CTRL" }, { VK_LMENU, L"ALT", "ALT" },
    { VK_TAB, L"TAB", "TAB" }, { VK_ESCAPE, L"ESC", "ESC" }, { VK_RETURN, L"ENTER", "ENTER" }, { VK_UP, L"UP", "UP" }, { VK_DOWN, L"DOWN", "DOWN" }, { VK_LEFT, L"LEFT", "LEFT" }, { VK_RIGHT, L"RIGHT", "RIGHT" }, { VK_BACK, L"BKSP", "BACKSPACE" }, { VK_CAPITAL, L"CAPS", "CAPS" },
    { VK_F1, L"F1", "F1" }, { VK_F2, L"F2", "F2" }, { VK_F3, L"F3", "F3" }, { VK_F4, L"F4", "F4" }, { VK_F5, L"F5", "F5" }, { VK_F6, L"F6", "F6" }, { VK_F7, L"F7", "F7" }, { VK_F8, L"F8", "F8" }, { VK_F9, L"F9", "F9" }, { VK_F10, L"F10", "F10" }, { VK_F11, L"F11", "F11" }, { VK_F12, L"F12", "F12" },
    { VK_INSERT, L"INS", "INSERT" }, { VK_DELETE, L"DEL", "DELETE" }, { VK_HOME, L"HOME", "HOME" }, { VK_END, L"END", "END" }, { VK_PRIOR, L"PGUP", "PGUP" }, { VK_NEXT, L"PGDN", "PGDN" }, { VK_RSHIFT, L"RSHIFT", "RSHIFT" }, { VK_RCONTROL, L"RCTRL", "RCTRL" },
    { VK_OEM_3, L"~", "TILDE" }, { VK_OEM_MINUS, L"-", "MINUS" }, { VK_OEM_PLUS, L"=", "PLUS" }, { VK_OEM_4, L"[", "LBRACKET" }, { VK_OEM_6, L"]", "RBRACKET" }, { VK_OEM_5, L"\\", "BACKSLASH" }, { VK_OEM_1, L";", "SEMICOLON" }, { VK_OEM_7, L"'", "QUOTE" }, { VK_OEM_COMMA, L"\x201A" /* запятая разделяет поля файла, поэтому похожий знак */, "COMMA" }, { VK_OEM_PERIOD, L".", "PERIOD" }, { VK_OEM_2, L"/", "SLASH" } };
static std::wstring KeyLabel(int vk) { for (auto& k : kKeys) if (k.vk == vk) return k.label; if (!vk) return L"—"; if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::wstring(1, (wchar_t)vk); return L"#" + std::to_wstring(vk); }
static int ParseVk(const std::string& s) { for (auto& k : kKeys) if (!_stricmp(s.c_str(), k.cfg)) return k.vk; if (s == "NONE" || s == "0") return 0; if (s.size() == 1) return toupper((unsigned char)s[0]); return atoi(s.c_str()); }
static std::string VkCfg(int vk) { for (auto& k : kKeys) if (k.vk == vk) return k.cfg; if (!vk) return "NONE"; if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk); return std::to_string(vk); }

struct Control {
    Type type = BUTTON; std::wstring label; float nx = .5f, ny = .5f, nr = .062f; int vk = VK_SPACE, dir[5] = { 'W', 'S', 'A', 'D', VK_LSHIFT } /* вверх, вниз, влево, вправо, бег */; float sens = 1.6f; bool toggle = false;
    bool latched = false, active = false; UINT32 ptr = 0; bool down[5] = {}; float lx = 0, ly = 0, ax = 0, ay = 0; Spring press, kx, ky;
};

// ---- состояние ----
static HWND g_wnd; static int g_pw = 2480, g_ph = 1116; static float g_sc = 1.75f, W = 1417, H = 638; static Kit K; static ID2D1Factory* g_d2d; static ID2D1DCRenderTarget* g_rt; static ID2D1PathGeometry* g_cross; static HDC g_mem; static HBITMAP g_bmp; static uint32_t* g_bits; static HGDIOBJ g_oldBmp;
static std::vector<Control> g_c; static std::wstring g_prof = L"fps_shooter", g_profDir, g_ini; static std::vector<std::wstring> g_profs; static float g_op = .72f, g_hy = .28f; static bool g_right = false, g_hidden = false, g_barOnly = false, g_menu = false, g_edit = false; static int g_sel = -1, g_slot = -1 /* какую клавишу выбирают; -1 - выбор закрыт */, g_page = 0;
#ifdef PAD_TEST
static int g_mtab = 1;
#else
static int g_mtab = 0; // 0 - Игра (быстрые настройки), 1 - Кнопки (раскладки)
#endif
static Spring g_menuS, g_editS, g_pickS; static bool g_anim = true; static R g_dirty; static float g_gx = -1, g_gy = -1;

static void Mark(const R& r) { if (g_dirty.w <= 0) { g_dirty = r; return; } float x = std::min(g_dirty.x, r.x), y = std::min(g_dirty.y, r.y), b = std::max(g_dirty.b(), r.b()), e = std::max(g_dirty.r(), r.r()); g_dirty = { x, y, e - x, b - y }; }
static void MarkAll() { g_dirty = { 0, 0, W, H }; }
static float Rad(const Control& c) { return std::max(20.f, c.nr * std::min(W, H)); }
static R Box(const Control& c) { float r = Rad(c) + 8; return { c.nx * W - r, c.ny * H - r, 2 * r, 2 * r }; }

// ---- ввод в игру ----
static void SendKey(int vk, bool down) {
    if (!vk) return; INPUT in = {};
    if (vk < 0) { in.type = INPUT_MOUSE; switch (vk) { case -1: in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; break; case -2: in.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP; break; case -3: in.mi.dwFlags = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP; break; default: if (!down) return; in.mi.dwFlags = MOUSEEVENTF_WHEEL; in.mi.mouseData = (DWORD)(vk == -4 ? WHEEL_DELTA : -WHEEL_DELTA); } SendInput(1, &in, sizeof(in)); return; }
    UINT sc = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC); in.type = INPUT_KEYBOARD; in.ki.wScan = (WORD)sc; in.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
    switch (vk) { case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: case VK_RCONTROL: case VK_RMENU: in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY; }
    if (!sc) { in.ki.wVk = (WORD)vk; in.ki.dwFlags &= ~KEYEVENTF_SCANCODE; } SendInput(1, &in, sizeof(in));
}
static void SendMove(int dx, int dy) { if (!dx && !dy) return; INPUT in = {}; in.type = INPUT_MOUSE; in.mi.dx = dx; in.mi.dy = dy; in.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &in, sizeof(in)); }
static void Dirs(Control& c, float dx, float dy) { const float z = .28f; bool n[5] = { dy < -z, dy > z, dx < -z, dx > z, c.type == STICK && c.dir[4] && dx * dx + dy * dy > .77f }; for (int i = 0; i < 5; i++) if (n[i] != c.down[i]) { SendKey(c.dir[i], n[i]); c.down[i] = n[i]; } }
static void ReleaseAll() { for (auto& c : g_c) { if (c.type == BUTTON && (c.active || c.latched)) SendKey(c.vk, false); if (c.type == STICK || c.type == DPAD) Dirs(c, 0, 0); c.active = c.latched = false; c.ptr = 0; c.press.set(0); c.kx.set(0); c.ky.set(0); } }

// ---- раскладки ----
static std::wstring W16(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring o(n, 0); if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n); return o; }
static std::string U8(const std::wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string o(n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n, nullptr, nullptr); return o; }
static std::wstring ProfPath(const std::wstring& n) { return g_profDir + L"\\" + n + L".cfg"; }
static void Defaults() {
    wchar_t a[MAX_PATH] = {}; std::wstring b = SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, a)) ? std::wstring(a) + L"\\CerroHub" : L"."; CreateDirectoryW(b.c_str(), nullptr); g_profDir = b + L"\\profiles"; g_ini = b + L"\\pad.ini"; CreateDirectoryW(g_profDir.c_str(), nullptr);
    auto put = [](PCWSTR n, const char* t) { if (GetFileAttributesW(ProfPath(n).c_str()) != INVALID_FILE_ATTRIBUTES) return; if (FILE* f = _wfopen(ProfPath(n).c_str(), L"wb")) { fputs(t, f); fclose(f); } };
    put(L"fps_shooter", "# CerroPad Profile: FPS / Shooter\nLSTICK,MOVE,0.14,0.72,0.135,W:S:A:D:SHIFT\nRPAD,LOOK,0.72,0.52,0.20,1.7\nBUTTON,FIRE,0.88,0.68,0.085,LMB\nBUTTON,FIRE2,0.10,0.34,0.068,LMB\nBUTTON,AIM,0.88,0.44,0.068,RMB\nBUTTON,JUMP,0.77,0.83,0.066,SPACE\nBUTTON,CROUCH,0.66,0.85,0.056,CTRL\nBUTTON,RELOAD,0.77,0.60,0.056,R\nBUTTON,USE,0.66,0.62,0.054,E\nDPAD,1-4,0.28,0.82,0.085,1:3:2:4\nBUTTON,TAB,0.40,0.12,0.044,TAB\nBUTTON,ESC,0.60,0.12,0.044,ESC\n");
    put(L"action_rpg", "# CerroPad Profile: Action / RPG\nLSTICK,MOVE,0.14,0.72,0.135,W:S:A:D:SHIFT\nRPAD,CAM,0.70,0.46,0.19,1.5\nBUTTON,A,0.83,0.84,0.064,SPACE\nBUTTON,B,0.91,0.71,0.064,CTRL\nBUTTON,X,0.75,0.71,0.064,LMB\nBUTTON,Y,0.83,0.58,0.064,E\nBUTTON,L1,0.10,0.26,0.058,Q\nBUTTON,R1,0.90,0.26,0.058,RMB\nBUTTON,TAB,0.40,0.12,0.044,TAB\nBUTTON,ESC,0.60,0.12,0.044,ESC\n");
    put(L"racing", "# CerroPad Profile: Racing\nBUTTON,LEFT,0.10,0.75,0.095,A\nBUTTON,RIGHT,0.25,0.75,0.095,D\nBUTTON,GAS,0.89,0.72,0.100,W\nBUTTON,BRAKE,0.74,0.78,0.082,S\nBUTTON,NITRO,0.89,0.45,0.068,SPACE\nBUTTON,DRIFT,0.75,0.52,0.062,SHIFT\nBUTTON,CAM,0.14,0.34,0.054,C\nBUTTON,ESC,0.60,0.12,0.044,ESC\n");
    put(L"platformer_2d", "# CerroPad Profile: 2D / Platformer\nDPAD,MOVE,0.15,0.72,0.135,UP:DOWN:LEFT:RIGHT\nBUTTON,JUMP,0.86,0.78,0.075,SPACE\nBUTTON,ATK,0.74,0.70,0.070,Z\nBUTTON,DASH,0.86,0.55,0.066,X\nBUTTON,SPEC,0.74,0.48,0.062,C\nBUTTON,ESC,0.60,0.12,0.044,ESC\n");
}
static void Scan() { g_profs.clear(); WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((g_profDir + L"\\*.cfg").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = d.cFileName; if (n.size() > 4) g_profs.push_back(n.substr(0, n.size() - 4)); } while (FindNextFileW(h, &d)); FindClose(h); } auto rank = [](const std::wstring& s) { const wchar_t* o[] = { L"fps_shooter", L"action_rpg", L"racing", L"platformer_2d" }; for (int i = 0; i < 4; i++) if (s == o[i]) return i; return 4; }; std::sort(g_profs.begin(), g_profs.end(), [&](auto& a, auto& b) { int x = rank(a), y = rank(b); return x != y ? x < y : a.size() != b.size() ? a.size() < b.size() : a < b; }); }
static bool Load(const std::wstring& n) {
    FILE* f = _wfopen(ProfPath(n).c_str(), L"rb"); if (!f) return false; ReleaseAll(); g_sel = -1; g_c.clear(); g_prof = n; char b[512];
    while (fgets(b, sizeof(b), f)) {
        b[strcspn(b, "\r\n")] = 0; char* p = b; while (*p == ' ' || *p == '\t') p++; if (*p == '#' || !*p) continue; std::vector<std::string> t(1); for (; *p; p++) if (*p == ',') t.emplace_back(); else t.back().push_back(*p); if (t.size() < 6) continue;
        Control c; c.type = t[0] == "LSTICK" ? STICK : t[0] == "RPAD" ? LOOK : t[0] == "DPAD" ? DPAD : BUTTON; c.label = W16(t[1]); c.nx = (float)atof(t[2].c_str()); c.ny = (float)atof(t[3].c_str()); c.nr = (float)atof(t[4].c_str());
        if (c.type == BUTTON) { c.vk = ParseVk(t[5]); c.toggle = t.size() > 6 && t[6] == "TOGGLE"; } else if (c.type == LOOK) c.sens = std::max(.3f, (float)atof(t[5].c_str()));
        else { std::vector<std::string> k(1); for (char x : t[5]) if (x == ':') k.emplace_back(); else k.back().push_back(x); if (k.size() >= 4) for (int i = 0; i < 5; i++) c.dir[i] = i < (int)k.size() ? ParseVk(k[i]) : 0; } g_c.push_back(c);
    }
    fclose(f); return true;
}
static void Save() {
    FILE* f = _wfopen(ProfPath(g_prof).c_str(), L"wb"); if (!f) return; fprintf(f, "# CerroPad Profile: %s\n", U8(g_prof).c_str());
    for (auto& c : g_c) { std::string l = U8(c.label); static const char* tn[] = { "BUTTON", "LSTICK", "RPAD", "DPAD" }; fprintf(f, "%s,%s,%.3f,%.3f,%.3f,", tn[c.type], l.c_str(), c.nx, c.ny, c.nr); if (c.type == BUTTON) fprintf(f, "%s%s\n", VkCfg(c.vk).c_str(), c.toggle ? ",TOGGLE" : ""); else if (c.type == LOOK) fprintf(f, "%.2f\n", c.sens); else fprintf(f, "%s:%s:%s:%s:%s\n", VkCfg(c.dir[0]).c_str(), VkCfg(c.dir[1]).c_str(), VkCfg(c.dir[2]).c_str(), VkCfg(c.dir[3]).c_str(), VkCfg(c.dir[4]).c_str()); } fclose(f);
}
static void NewProfile() { Scan(); for (int n = 1; n < 100; n++) { std::wstring s = L"custom_" + std::to_wstring(n); if (std::find(g_profs.begin(), g_profs.end(), s) == g_profs.end()) { g_prof = s; Save(); Scan(); return; } } }
static void SaveIni() { if (FILE* f = _wfopen(g_ini.c_str(), L"wb")) { fprintf(f, "%.3f %.3f %d\n", g_op, g_hy, g_right); fclose(f); } }
static void LoadIni() { if (FILE* f = _wfopen(g_ini.c_str(), L"rb")) { float a, b; int r; if (fscanf(f, "%f %f %d", &a, &b, &r) == 3) { g_op = std::clamp(a, .25f, .95f); g_hy = std::clamp(b, .12f, .88f); g_right = r != 0; } fclose(f); } }
static void Paint();

#include "pad_view.h"

// ---- окно ----
static void Surface() {
    RECT c = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) }; g_pw = c.right; g_ph = c.bottom; g_sc = g_wnd ? GetDpiForWindow(g_wnd) / 96.f : g_sc; W = g_pw / g_sc; H = g_ph / g_sc; if (!g_mem) g_mem = CreateCompatibleDC(nullptr); if (g_bmp) { SelectObject(g_mem, g_oldBmp); DeleteObject(g_bmp); }
    BITMAPINFO b = {}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), g_pw, -g_ph, 1, 32, BI_RGB }; g_bmp = CreateDIBSection(g_mem, &b, DIB_RGB_COLORS, (void**)&g_bits, nullptr, 0); g_oldBmp = SelectObject(g_mem, g_bmp); if (g_rt) g_rt->SetDpi(96 * g_sc, 96 * g_sc); MarkAll();
}
static bool InitD2D() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d)) || !K.init()) return false; auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96); if (FAILED(g_d2d->CreateDCRenderTarget(&p, &g_rt))) return false; K.attach(g_rt); g_cross = Cross(); return true;
}
static void Paint() {   // только изменившийся участок
    if (g_dirty.w <= 0 || !g_bits) return; Layout(); RECT d = { std::max(0, (int)std::floor(g_dirty.x * g_sc) - 1), std::max(0, (int)std::floor(g_dirty.y * g_sc) - 1), std::min(g_pw, (int)std::ceil(g_dirty.r() * g_sc) + 1), std::min(g_ph, (int)std::ceil(g_dirty.b() * g_sc) + 1) }; g_dirty = {}; if (d.right <= d.left || d.bottom <= d.top) return;
    if (SUCCEEDED(g_rt->BindDC(g_mem, &d))) { g_rt->BeginDraw(); g_rt->SetTransform(D2D1::Matrix3x2F::Translation(-d.left / g_sc, -d.top / g_sc)); g_rt->Clear(D2D1::ColorF(0, 0, 0, 0)); Draw({ d.left / g_sc, d.top / g_sc, (d.right - d.left) / g_sc, (d.bottom - d.top) / g_sc }); if (g_rt->EndDraw() == D2DERR_RECREATE_TARGET) { K.detach(); g_rt->Release(); g_rt = nullptr; g_d2d->Release(); InitD2D(); Surface(); return; } }
    if (!g_wnd) return; POINT z = { 0, 0 }; SIZE s = { g_pw, g_ph }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UPDATELAYEREDWINDOWINFO u = { sizeof(u) }; u.pptDst = &z; u.psize = &s; u.hdcSrc = g_mem; u.pptSrc = &z; u.pblend = &bf; u.dwFlags = ULW_ALPHA; u.prcDirty = &d; if (!UpdateLayeredWindowIndirect(g_wnd, &u)) { u.prcDirty = nullptr; UpdateLayeredWindowIndirect(g_wnd, &u); }
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float x = GET_X_LPARAM(l) / g_sc, y = GET_Y_LPARAM(l) / g_sc;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return Solid(x, y) ? HTCLIENT : HTTRANSPARENT;
    case WM_POINTERDOWN: Down(GET_POINTERID_WPARAM(w), x, y); return 0;
    case WM_POINTERUPDATE: if (IS_POINTER_INCONTACT_WPARAM(w)) Move(GET_POINTERID_WPARAM(w), x, y); return 0;
    case WM_POINTERUP: case WM_POINTERCAPTURECHANGED: Up(GET_POINTERID_WPARAM(w), x, y, m == WM_POINTERUP); return 0;
#ifdef PAD_TEST   // tests/padtest.cpp спрашивает, где сейчас элемент
    case WM_APP + 20: for (auto& z : g_zones) if (z.id == (int)w) return MAKELONG((int)(z.r.cx() * g_sc), (int)(z.r.cy() * g_sc)); return 0;
    case WM_APP + 21: { if ((int)w >= (int)g_c.size()) return 0; auto& c = g_c[w]; return MAKELONG((int)(c.nx * W * g_sc), (int)(c.ny * H * g_sc)); }
    case WM_APP + 22: return (LRESULT)g_c.size() | (g_menu ? 256 : 0) | (g_edit ? 512 : 0) | (g_hidden ? 1024 : 0) | (g_slot >= 0 ? 2048 : 0) | (g_sel + 1) << 16;
#endif
    case WM_TIMER: SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED: Surface(); SetWindowPos(h, HWND_TOPMOST, 0, 0, g_pw, g_ph, SWP_NOACTIVATE); return 0;
    case WM_DESTROY: if (g_edit) Save(); ReleaseAll(); SaveIni(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
#ifdef CUI_SHOT
#include "pad_shot.h"
#endif

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
#ifdef CUI_SHOT
    (void)inst; return Shots(cmd);
#else
    if (HWND o = FindWindowW(kClass, nullptr)) { bool off = !cmd || !cmd[0] || !wcscmp(cmd, L"--toggle"); PostMessageW(o, WM_CLOSE, 0, 0); if (off) return 0; for (int i = 0; i < 20 && FindWindowW(kClass, nullptr); i++) Sleep(25); }
    if (!InitD2D()) return 2; Defaults(); LoadIni(); Scan();
    bool barMode = cmd && (!wcscmp(cmd, L"--bar") || !wcscmp(cmd, L"bar"));
    std::wstring want = !barMode && cmd && cmd[0] && cmd[0] != L'-' ? cmd : L"fps_shooter";
    if (!Load(want) && !g_profs.empty()) Load(g_profs[0]);
    if (barMode) { g_barOnly = true; g_hidden = true; g_mtab = 0; }
    WNDCLASSW wc = {}; wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = kClass; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&wc);
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kClass, L"CerroPad", WS_POPUP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, inst, nullptr); if (!g_wnd) return 1;
    if (auto fb = (BOOL(WINAPI*)(HWND, FEEDBACK_TYPE, DWORD, UINT32, const void*))(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowFeedbackSetting")) { BOOL off = FALSE; for (auto f : { FEEDBACK_TOUCH_CONTACTVISUALIZATION, FEEDBACK_TOUCH_TAP, FEEDBACK_TOUCH_DOUBLETAP, FEEDBACK_TOUCH_PRESSANDHOLD, FEEDBACK_TOUCH_RIGHTTAP }) fb(g_wnd, f, 0, sizeof(off), &off); }
    Surface(); Paint(); ShowWindow(g_wnd, SW_SHOWNOACTIVATE); SetTimer(g_wnd, 1, 1000, nullptr); MSG q; double last = now();
    for (;;) {
        while (PeekMessageW(&q, nullptr, 0, 0, PM_REMOVE)) { if (q.message == WM_QUIT) return 0; TranslateMessage(&q); DispatchMessageW(&q); }
        double t = now(); float dt = (float)std::clamp(t - last, .001, .034); last = t; g_anim = Step(dt); Paint(); if (g_anim) { if (FAILED(DwmFlush())) Sleep(7); } else { WaitMessage(); last = now() - .008; }
    }
#endif
}
