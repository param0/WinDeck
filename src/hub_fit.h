// hub_fit.h - окно игры под экран телефона: поворот и масштаб Windows на время игры, снятие рамки, полосы 16:9 и 4:3, увеличение окна на весь экран.
// Увеличение делает сам Windows (DWM), кадр не копируется. Касания переводятся в координаты игры, размеры - физические точки.
#pragma once
#include <dwmapi.h>
#include <map>

namespace fit {
enum Mode { AUTO, ASIS, FULL, R169, R43, ZOOM, FILL };

// ---- масштаб Windows: ступени 100, 125, 150, 175 % ----
static const int kSteps[] = { 100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500 };
struct ScaleGet { DISPLAYCONFIG_DEVICE_INFO_HEADER h; int lo, cur, hi; }; struct ScaleSet { DISPLAYCONFIG_DEVICE_INFO_HEADER h; int rel; };
inline bool path(DISPLAYCONFIG_DEVICE_INFO_HEADER& h) {   // встроенный экран: он же основной
    UINT32 n = 0, k = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &n, &k)) return false; std::vector<DISPLAYCONFIG_PATH_INFO> p(n); std::vector<DISPLAYCONFIG_MODE_INFO> m(k); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &n, p.data(), &k, m.data(), nullptr) || !n) return false;
    UINT32 b = 0; for (UINT32 i = 0; i < n; i++) { UINT32 q = p[i].sourceInfo.modeInfoIdx; if (q < k && m[q].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE && !m[q].sourceMode.position.x && !m[q].sourceMode.position.y) b = i; } h.adapterId = p[b].sourceInfo.adapterId; h.id = p[b].sourceInfo.id; return true;
}
inline int scale() { ScaleGet g = {}; g.h.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)-3; g.h.size = sizeof(g); if (!path(g.h) || DisplayConfigGetDeviceInfo(&g.h)) return 0; int i = g.cur - g.lo; return i >= 0 && i < 12 ? kSteps[i] : 0; }
inline bool setScale(int pct) {
    ScaleGet g = {}; g.h.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)-3; g.h.size = sizeof(g); if (!pct || !path(g.h) || DisplayConfigGetDeviceInfo(&g.h)) return false; int i = 0; while (i < 12 && kSteps[i] != pct) i++; if (i > g.hi - g.lo || i == g.cur - g.lo) return false;
    ScaleSet s = {}; s.h = g.h; s.h.type = (DISPLAYCONFIG_DEVICE_INFO_TYPE)-4; s.h.size = sizeof(s); s.rel = i + g.lo; return !DisplayConfigSetDeviceInfo(&s.h);
}

// ---- рамка и место окна ----
inline RECT screen(HWND h = nullptr) { MONITORINFO m = { sizeof(m) }; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &m); return m.rcMonitor; }
static volatile bool g_hole = false;   // не заходить на вырез камеры
inline RECT area(HWND h = nullptr) { RECT r = screen(h); if (!g_hole) return r; DEVMODEW d = {}; d.dmSize = sizeof(d); if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d)) return r; const int k = 112; if (d.dmDisplayOrientation == DMDO_90) r.right -= k; else if (d.dmDisplayOrientation == DMDO_270) r.left += k; else if (d.dmDisplayOrientation == DMDO_DEFAULT) r.top += k; else r.bottom -= k; return r; }
inline SIZE client(HWND h) { RECT c = {}; GetClientRect(h, &c); return { c.right, c.bottom }; }
inline bool strip(HWND h) {
    LONG s = GetWindowLongW(h, GWL_STYLE), ex = GetWindowLongW(h, GWL_EXSTYLE);
    bool ch = (s & (WS_CAPTION | WS_THICKFRAME)) != 0 || (ex & (WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE)) != 0;
    if (s & (WS_CAPTION | WS_THICKFRAME)) SetWindowLongW(h, GWL_STYLE, s & ~(WS_CAPTION | WS_THICKFRAME));
    if (ex & (WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE)) SetWindowLongW(h, GWL_EXSTYLE, ex & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE));
    return ch;
}
inline void place(HWND h, int x, int y, int w, int t) { SetWindowPos(h, nullptr, x, y, w, t, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_ASYNCWINDOWPOS); }

// ---- увеличитель ----
struct Zoom {
    HWND src = nullptr, view = nullptr, touch = nullptr, cur = nullptr; bool fill = false; volatile bool stop = false; HANDLE th = nullptr; HTHUMBNAIL main = nullptr; std::map<HWND, HTHUMBNAIL> pop;
    RECT scr = {}, dst = {}; SIZE sz = {}; POINT org = {}; double k = 1, ky = 1; UINT32 ptr = 0, ptr2 = 0; POINT hole = { -99, -99 }, down = {}; double t0 = 0; bool moved = false, two = false; int wheel = 0; HCURSOR shown = nullptr; POINT curAt = { -999, -999 }, hot = {};
    ~Zoom() { stop = true; if (th) { WaitForSingleObject(th, 3000); CloseHandle(th); } }
    POINT toGame(POINT p) const { return { (LONG)std::lround((p.x - dst.left) / k), (LONG)std::lround((p.y - dst.top) / ky) }; }   // экран -> клиентская область игры
    void geometry() {
        scr = screen(); sz = client(src); if (sz.cx < 1 || sz.cy < 1) return; RECT A = area(src); int W = A.right - A.left, H = A.bottom - A.top; k = (double)W / sz.cx; ky = (double)H / sz.cy; if (!fill) k = ky = std::min(k, ky);
        int w = (int)std::lround(sz.cx * k), h = (int)std::lround(sz.cy * ky); dst = { A.left + (W - w) / 2, A.top + (H - h) / 2, 0, 0 }; dst.right = dst.left + w; dst.bottom = dst.top + h;
        DWM_THUMBNAIL_PROPERTIES p = {}; p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY | DWM_TNP_OPACITY; p.rcDestination = { dst.left - scr.left, dst.top - scr.top, dst.right - scr.left, dst.bottom - scr.top }; p.fVisible = TRUE; p.fSourceClientAreaOnly = TRUE; p.opacity = 255; DwmUpdateThumbnailProperties(main, &p);
    }
    void popups() {   // меню и окошки той же программы лежат рядом с окном игры: показываем их в том же увеличении
        struct Q { Zoom* z; DWORD pid; std::vector<HWND> v; } q = { this, 0, {} }; GetWindowThreadProcessId(src, &q.pid);
        EnumWindows([](HWND h, LPARAM l) -> BOOL { Q& q = *(Q*)l; DWORD p = 0; if (h == q.z->src) return FALSE; GetWindowThreadProcessId(h, &p); if (p == q.pid && IsWindowVisible(h) && h != q.z->src) { int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof(c)); RECT r; GetWindowRect(h, &r); if (!c && r.right - r.left > 8 && r.bottom - r.top > 8) q.v.push_back(h); } return q.v.size() < 6; }, (LPARAM)&q);
        for (auto i = pop.begin(); i != pop.end();) if (std::find(q.v.begin(), q.v.end(), i->first) == q.v.end()) { DwmUnregisterThumbnail(i->second); i = pop.erase(i); } else ++i;
        for (HWND h : q.v) { auto& t = pop[h]; if (!t && FAILED(DwmRegisterThumbnail(view, h, &t))) { pop.erase(h); continue; } RECT r; GetWindowRect(h, &r); auto X = [&](LONG x) { return (LONG)std::lround((x - org.x) * k) + dst.left - scr.left; }; auto Y = [&](LONG y) { return (LONG)std::lround((y - org.y) * ky) + dst.top - scr.top; }; DWM_THUMBNAIL_PROPERTIES p = {}; p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE; p.fVisible = TRUE; p.rcDestination = { X(r.left), Y(r.top), X(r.right), Y(r.bottom) }; DwmUpdateThumbnailProperties(t, &p); }
    }
    // Мышь должна попадать в игру сквозь окно, которое ловит касания: под курсором в нём всегда отверстие
    void pierce(POINT p) { if (p.x == hole.x && p.y == hole.y) return; hole = p; HRGN a = CreateRectRgn(0, 0, scr.right - scr.left, scr.bottom - scr.top), b = CreateRectRgn(p.x - scr.left - 1, p.y - scr.top - 1, p.x - scr.left + 2, p.y - scr.top + 2); CombineRgn(a, a, b, RGN_DIFF); DeleteObject(b); SetWindowRgn(touch, a, FALSE); }
    static void mouse(DWORD f, int d = 0) { INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dwFlags = f; i.mi.mouseData = (DWORD)d; SendInput(1, &i, sizeof(i)); }
    void aim(POINT g) {   // если окно игры больше экрана, подвигаем его так, чтобы нужная точка оказалась на экране
        POINT o = { 0, 0 }; ClientToScreen(src, &o); POINT p = { o.x + g.x, o.y + g.y }; int dx = p.x < scr.left + 2 ? scr.left + 40 - p.x : p.x > scr.right - 3 ? scr.right - 40 - p.x : 0, dy = p.y < scr.top + 2 ? scr.top + 40 - p.y : p.y > scr.bottom - 3 ? scr.bottom - 40 - p.y : 0;
        if (dx || dy) { RECT r; GetWindowRect(src, &r); SetWindowPos(src, nullptr, r.left + dx, r.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); o.x += dx; o.y += dy; p.x += dx; p.y += dy; } org = o; pierce(p); SetCursorPos(p.x, p.y);
    }
    void pointer(UINT m, WPARAM w, LPARAM l) {
        UINT32 id = GET_POINTERID_WPARAM(w); POINT s = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (m == WM_POINTERDOWN) { if (!ptr) { ptr = id; down = s; t0 = now(); moved = two = false; SetForegroundWindow(src); aim(toGame(s)); mouse(MOUSEEVENTF_LEFTDOWN); } else if (!ptr2 && !moved) { ptr2 = id; two = true; wheel = s.y; mouse(MOUSEEVENTF_LEFTUP); } return; }   // второй палец: колесо, а короткое касание двумя - правая кнопка
        if (m == WM_POINTERUPDATE) { if (!IS_POINTER_INCONTACT_WPARAM(w)) return; if (two) { if (id == ptr2 && std::abs(s.y - wheel) >= 40) { mouse(MOUSEEVENTF_WHEEL, s.y > wheel ? WHEEL_DELTA : -WHEEL_DELTA); wheel = s.y; moved = true; } return; } if (id == ptr) { if (std::abs(s.x - down.x) + std::abs(s.y - down.y) > 12) moved = true; if (moved) aim(toGame(s)); } return; }
        if (id == ptr2) { if (!moved && now() - t0 < .5) { mouse(MOUSEEVENTF_RIGHTDOWN); mouse(MOUSEEVENTF_RIGHTUP); } ptr2 = 0; return; } if (id == ptr) { if (!two) mouse(MOUSEEVENTF_LEFTUP); ptr = 0; two = false; }
    }
    void cursor() {   // системный курсор остаётся у маленького окна, поэтому рисуем свой - там, где его видит игрок
        CURSORINFO c = { sizeof(c) }; bool on = GetCursorInfo(&c) && (c.flags & CURSOR_SHOWING) && c.hCursor && !ptr; if (!ptr) pierce(c.ptScreenPos); if (!on) { if (IsWindowVisible(cur)) ShowWindow(cur, SW_HIDE); return; }
        const int n = 64; POINT at = { (LONG)std::lround((c.ptScreenPos.x - org.x) * k) + dst.left, (LONG)std::lround((c.ptScreenPos.y - org.y) * ky) + dst.top }; if (c.hCursor == shown && at.x == curAt.x && at.y == curAt.y && IsWindowVisible(cur)) return; curAt = at;
        if (c.hCursor != shown) { shown = c.hCursor; ICONINFO i = {}; if (GetIconInfo(c.hCursor, &i)) { BITMAP b = {}; GetObjectW(i.hbmMask, sizeof(b), &b); int s = std::max(1L, b.bmWidth); hot = { (LONG)(i.xHotspot * 48 / s), (LONG)(i.yHotspot * 48 / s) }; if (i.hbmMask) DeleteObject(i.hbmMask); if (i.hbmColor) DeleteObject(i.hbmColor); } }
        HDC d = CreateCompatibleDC(nullptr); BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB }; uint32_t* px = nullptr; HBITMAP bm = CreateDIBSection(d, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0); HGDIOBJ old = SelectObject(d, bm); DrawIconEx(d, 0, 0, c.hCursor, 48, 48, 0, nullptr, DI_NORMAL); GdiFlush();
        bool any = false; for (int i = 0; i < n * n; i++) any |= (px[i] >> 24) != 0; if (!any) for (int i = 0; i < n * n; i++) if (px[i]) px[i] |= 0xFF000000u; POINT z = { 0, 0 }, p = { at.x - hot.x, at.y - hot.y }; SIZE s = { n, n }; BLENDFUNCTION f = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(cur, nullptr, &p, &s, d, &z, 0, &f, ULW_ALPHA); SelectObject(d, old); DeleteObject(bm); DeleteDC(d); if (!IsWindowVisible(cur)) ShowWindow(cur, SW_SHOWNOACTIVATE);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        Zoom* z = (Zoom*)GetWindowLongPtrW(h, GWLP_USERDATA);
        switch (m) { case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_POINTERDOWN: case WM_POINTERUPDATE: case WM_POINTERUP: if (z) z->pointer(m, w, l); return 0; case WM_POINTERCAPTURECHANGED: if (z && z->ptr) { mouse(MOUSEEVENTF_LEFTUP); z->ptr = z->ptr2 = 0; z->two = false; } return 0; } return DefWindowProcW(h, m, w, l);
    }
    void loop() {
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); HINSTANCE i = GetModuleHandleW(nullptr); static bool reg = false; if (!reg) { WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = L"WinDeckFit"; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); RegisterClassW(&c); reg = true; }
        scr = screen(); int W = scr.right - scr.left, H = scr.bottom - scr.top; const DWORD ex = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW; view = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"WinDeckFit", L"", WS_POPUP, scr.left, scr.top, W, H, nullptr, nullptr, i, nullptr); touch = CreateWindowExW(ex, L"WinDeckFit", L"", WS_POPUP, scr.left, scr.top, W, H, nullptr, nullptr, i, nullptr); cur = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"WinDeckFit", L"", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, i, nullptr);
        SetWindowLongPtrW(touch, GWLP_USERDATA, (LONG_PTR)this); SetLayeredWindowAttributes(view, 0, 255, LWA_ALPHA); SetLayeredWindowAttributes(touch, 0, 1, LWA_ALPHA); BOOL off = FALSE; for (auto f : { FEEDBACK_TOUCH_CONTACTVISUALIZATION, FEEDBACK_TOUCH_TAP, FEEDBACK_TOUCH_DOUBLETAP, FEEDBACK_TOUCH_PRESSANDHOLD, FEEDBACK_TOUCH_RIGHTTAP }) SetWindowFeedbackSetting(touch, f, 0, sizeof(off), &off);
        HMODULE mg = LoadLibraryW(L"magnification.dll"); auto mi = (BOOL(WINAPI*)())(void*)GetProcAddress(mg, "MagInitialize"), mu = (BOOL(WINAPI*)())(void*)GetProcAddress(mg, "MagUninitialize"); auto ms = (BOOL(WINAPI*)(BOOL))(void*)GetProcAddress(mg, "MagShowSystemCursor"); bool mag = mi && ms && mi(); if (mag) ms(FALSE);
        if (SUCCEEDED(DwmRegisterThumbnail(view, src, &main))) {
            geometry(); POINT o = { 0, 0 }; ClientToScreen(src, &o); org = o; ShowWindow(view, SW_SHOWNOACTIVATE); ShowWindow(touch, SW_SHOWNOACTIVATE); double slow = 0; MSG q;
            while (!stop && IsWindow(src)) {
                while (PeekMessageW(&q, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessageW(&q); }
                if (now() - slow > .1) { slow = now(); bool vis = IsWindowVisible(src) && !IsIconic(src) && GetForegroundWindow() != nullptr; HWND fg = GetForegroundWindow(); wchar_t c[64] = {}; if (fg) GetClassNameW(fg, c, 64); if (!wcscmp(c, L"WinDeckLauncher")) vis = false; if ((bool)IsWindowVisible(view) != vis) { ShowWindow(view, vis ? SW_SHOWNOACTIVATE : SW_HIDE); ShowWindow(touch, vis ? SW_SHOWNOACTIVATE : SW_HIDE); if (mag) ms(!vis); if (!vis) ShowWindow(cur, SW_HIDE); }
                    SIZE s = client(src); RECT now_ = screen(); if (s.cx != sz.cx || s.cy != sz.cy || !EqualRect(&now_, &scr)) { scr = now_; SetWindowPos(view, nullptr, scr.left, scr.top, scr.right - scr.left, scr.bottom - scr.top, SWP_NOZORDER | SWP_NOACTIVATE); SetWindowPos(touch, nullptr, scr.left, scr.top, scr.right - scr.left, scr.bottom - scr.top, SWP_NOZORDER | SWP_NOACTIVATE); hole = { -99, -99 }; geometry(); } o = { 0, 0 }; ClientToScreen(src, &o); org = o; popups(); }
                if (IsWindowVisible(view)) cursor(); MsgWaitForMultipleObjectsEx(0, nullptr, 8, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            }
            if (ptr) mouse(MOUSEEVENTF_LEFTUP); for (auto& p : pop) DwmUnregisterThumbnail(p.second); DwmUnregisterThumbnail(main);
        }
        if (mag) { ms(TRUE); mu(); } for (HWND h : { cur, touch, view }) DestroyWindow(h);
    }
    static std::shared_ptr<Zoom> start(HWND h, bool fill) { auto z = std::make_shared<Zoom>(); z->src = h; z->fill = fill; z->th = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD { ((Zoom*)p)->loop(); return 0; }, z.get(), 0, nullptr); return z; }
};

// ---- наблюдение за окнами игры: вызывается каждые 0,3 с из потока, который следит за запуском ----
struct Keeper {
    struct St { int step = 0; double at = 0; SIZE was = {}; }; std::map<HWND, St> st; std::shared_ptr<Zoom> zoom; HWND zoomOf = nullptr; int mode = -1;
    void to(HWND h, bool fill) { if (zoomOf == h && zoom && zoom->fill == fill) return; zoom.reset(); zoom = Zoom::start(h, fill); zoomOf = h; }
    void tend(const std::vector<HWND>& all, int m, bool soft = false) {   // soft - обычная программа: окно только сдвигаем внутрь экрана
        if (m != mode) { mode = m; st.clear(); zoom.reset(); zoomOf = nullptr; } if (zoomOf && std::find(all.begin(), all.end(), zoomOf) == all.end()) { zoom.reset(); zoomOf = nullptr; } if (m == ASIS) return;
        HWND big = nullptr; int most = 0; for (HWND h : all) if (!IsIconic(h)) { SIZE c = client(h); if (c.cx * c.cy > most) { most = c.cx * c.cy; big = h; } } if (!big) return; RECT M = area(big); int W = M.right - M.left, H = M.bottom - M.top;
        for (HWND h : all) {
            if (IsIconic(h) || (m != AUTO && h != big)) continue; St& s = st[h]; SIZE c = client(h); if (c.cx < 200 || c.cy < 120) continue; if (s.step && (std::abs(c.cx - s.was.cx) > 40 || std::abs(c.cy - s.was.cy) > 40) && now() - s.at > 3) s.step = 0; if (now() - s.at < .5) continue; RECT w; GetWindowRect(h, &w); int ww = w.right - w.left, wh = w.bottom - w.top;
            if (m == AUTO && soft) { if (IsZoomed(h) || s.step >= 2) continue; int nw = std::min(ww, W), nh = std::min(wh, H), x = std::clamp((int)w.left, (int)M.left, (int)M.right - nw), y = std::clamp((int)w.top, (int)M.top, (int)M.bottom - nh); if (nw != ww || nh != wh || x != w.left || y != w.top) { place(h, x, y, nw, nh); s.step++; s.at = now(); } s.was = c; continue; }
            if (m == AUTO) {
                if (IsZoomed(h) || s.step >= 3) continue; bool over = ww > W + 2 || wh > H + 2; if (!over) { int x = std::clamp((int)w.left, (int)M.left, (int)M.right - ww), y = std::clamp((int)w.top, (int)M.top, (int)M.bottom - wh); if ((x != w.left || y != w.top) && s.step < 2) { place(h, x, y, ww, wh); s.step++; s.at = now(); } s.was = c; continue; }   // не помещалось - подвинули внутрь
                if (c.cx <= W && c.cy <= H && s.step < 2 && !(c.cx == W && c.cy == H && w.left == M.left)) { strip(h); place(h, M.left + (W - c.cx) / 2, M.top + (H - c.cy) / 2, c.cx, c.cy); s.step++; } else if (c.cx > W + 8 || c.cy > H + 8 || (s.step >= 2 && over)) { to(h, false); s.step = 3; } else s.step = 3; s.at = now(); s.was = c; continue;
            }
            if (m == ZOOM || m == FILL) { if (!s.step) { strip(h); place(h, M.left, M.top, c.cx, c.cy); s.step = 1; s.at = now(); s.was = c; } else if (s.step == 1) { SIZE z = client(h); if (z.cx != W || z.cy != H) to(h, m == FILL); s.step = 3; s.at = now(); s.was = z; } continue; }
            int tw = W, th = H; if (m == R169 || m == R43) { double a = m == R169 ? 16. / 9 : 4. / 3; if (W > H * a) tw = (int)std::lround(H * a); else th = (int)std::lround(W / a); } if (c.cx == tw && c.cy == th && (s.step || !(GetWindowLongW(h, GWL_STYLE) & WS_CAPTION))) { s.step = 3; s.was = c; continue; }
            if (s.step < 2) { ShowWindowAsync(h, IsZoomed(h) ? SW_RESTORE : SW_SHOWNA); strip(h); place(h, M.left + (W - tw) / 2, M.top + (H - th) / 2, tw, th); s.step++; s.at = now(); s.was = c; } else if (s.step == 2) { to(h, false); s.step = 3; s.at = now(); s.was = c; }   // размер не принимает: увеличиваем то, что есть
        }
    }
};
}  // namespace fit
