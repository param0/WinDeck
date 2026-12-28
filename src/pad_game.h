// pad_game.h - быстрые игровые настройки и действия для боковой полоски CerroPad:
// яркость, громкость, частота экрана, игровой режим, предел CPU, монитор, подгонка окна, поворот, клавиатура, Esc, Alt+Enter, снимок, закрытие игры.
#pragma once
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wincodec.h>
#include <shlobj.h>
#include <ctime>

namespace pgame {

// ---- яркость (\\.\LCD) ----
inline int getBright() {
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return -1;
    BYTE b[4] = {}; DWORD n = 0;
    BOOL ok = DeviceIoControl(h, 0x230498 /* IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS */, nullptr, 0, b, 3, &n, nullptr);
    CloseHandle(h);
    return ok && n >= 3 ? (int)std::max(b[1], b[2]) : -1;
}
inline void setBright(int pct) {
    pct = std::clamp(pct, 5, 100);
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    BYTE b[3] = { 3, (BYTE)pct, (BYTE)pct }; DWORD n = 0;
    DeviceIoControl(h, 0x23049C /* IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS */, b, 3, nullptr, 0, &n, nullptr);
    CloseHandle(h);
}

// ---- громкость (Core Audio) ----
static IAudioEndpointVolume* volEp() {
    IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr; IAudioEndpointVolume* ep = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en))) {
        if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) {
            dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**)&ep);
            dev->Release();
        }
        en->Release();
    }
    return ep;
}
inline int getVol() {
    IAudioEndpointVolume* ep = volEp(); if (!ep) return -1;
    float v = 0; BOOL mut = FALSE; ep->GetMasterVolumeLevelScalar(&v); ep->GetMute(&mut); ep->Release();
    return mut ? 0 : (int)std::lround(v * 100.f);
}
inline void setVol(int pct) {
    pct = std::clamp(pct, 0, 100);
    IAudioEndpointVolume* ep = volEp(); if (!ep) return;
    ep->SetMute(pct == 0, nullptr);
    if (pct > 0) ep->SetMasterVolumeLevelScalar(pct / 100.f, nullptr);
    ep->Release();
}

// ---- частота экрана ----
inline int getHz() { DEVMODEW d = {}; d.dmSize = sizeof(d); return EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) ? (int)d.dmDisplayFrequency : 120; }
inline void setHz(int hz) {
    DEVMODEW d = {}; d.dmSize = sizeof(d);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) || (int)d.dmDisplayFrequency == hz) return;
    if (ui::regGet(L"HubGame", 0) && !ui::regGet(L"HubHzBefore", 0)) ui::regSet(L"HubHzBefore", d.dmDisplayFrequency);
    d.dmDisplayFrequency = hz; d.dmFields = DM_DISPLAYFREQUENCY | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYORIENTATION;
    ChangeDisplaySettingsExW(nullptr, &d, nullptr, 0, nullptr);
}

// ---- предел температуры CPU (nxcpu\Parameters\GameSoftTemp) ----
static const wchar_t* kCpu = L"SYSTEM\\CurrentControlSet\\Services\\nxcpu\\Parameters";
inline int getCpuTemp() { DWORD v = 0, s = 4; return RegGetValueW(HKEY_LOCAL_MACHINE, kCpu, L"GameSoftTemp", RRF_RT_REG_DWORD, nullptr, &v, &s) ? 0 : (int)v; }
inline void setCpuTemp(int t) {
    if (ui::regGet(L"HubGame", 0) && !ui::regGet(L"HubTempBefore", 0)) ui::regSet(L"HubTempBefore", (DWORD)getCpuTemp() + 1);
    DWORD x = (DWORD)t; RegSetKeyValueW(HKEY_LOCAL_MACHINE, kCpu, L"GameSoftTemp", REG_DWORD, &x, 4);
}

// ---- вибрация подтверждения ----
inline void buzz(int ms, BYTE lvl) {
    HANDLE h = CreateFileW(L"\\\\.\\NxHaptic", GENERIC_READ | GENERIC_WRITE, 3, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    BYTE b[4] = { (BYTE)ms, (BYTE)(ms >> 8), lvl, 0 }; DWORD n = 0;
    DeviceIoControl(h, 0x86502440, b, 4, nullptr, 0, &n, nullptr); CloseHandle(h);
}

// ---- клавиатура Windows (TabTip / ITipInvocation) ----
struct ITipInvocation : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Toggle(HWND hwnd) = 0;
};
inline void toggleKeyboard() {
    static const CLSID clsid = { 0x4ce576fa, 0x83dc, 0x4f88, { 0x95, 0x1c, 0x9d, 0x07, 0x82, 0xb4, 0xe3, 0x76 } };
    static const IID iid = { 0x37c994e7, 0x432b, 0x4834, { 0xa2, 0xf7, 0xdc, 0xe1, 0xf1, 0x3b, 0x83, 0x4b } };
    ITipInvocation* tip = nullptr;
    if (SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_LOCAL_SERVER, iid, (void**)&tip)) && tip) {
        tip->Toggle(GetDesktopWindow()); tip->Release(); return;
    }
    ShellExecuteW(nullptr, L"open", L"C:\\Program Files\\Common Files\\microsoft shared\\ink\\TabTip.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

// ---- быстрые сочетания в игру ----
inline void sendAltEnter() {
    INPUT in[4] = {};
    in[0].type = in[1].type = in[2].type = in[3].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_LMENU; in[1].ki.wVk = VK_RETURN;
    in[2].ki.wVk = VK_RETURN; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].ki.wVk = VK_LMENU; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

// ---- снимок экрана в Картинки\Screenshots ----
inline bool screenshot() {
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (sw < 16 || sh < 16) return false;
    HDC scr = GetDC(nullptr), mem = CreateCompatibleDC(scr);
    BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), sw, -sh, 1, 32, BI_RGB };
    uint32_t* px = nullptr; HBITMAP bm = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0);
    if (!bm) { DeleteDC(mem); ReleaseDC(nullptr, scr); return false; }
    HGDIOBJ old = SelectObject(mem, bm);
    BitBlt(mem, 0, 0, sw, sh, scr, 0, 0, SRCCOPY);
    GdiFlush();
    std::vector<uint32_t> buf(px, px + (size_t)sw * sh);
    for (auto& v : buf) v |= 0xFF000000u;
    SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem); ReleaseDC(nullptr, scr);

    wchar_t pic[MAX_PATH] = {};
    std::wstring dir = SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_MYPICTURES, nullptr, 0, pic)) ? std::wstring(pic) + L"\\Screenshots" : L"C:\\Screenshots";
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t fn[MAX_PATH]; swprintf(fn, MAX_PATH, L"%ls\\Cerro-%04d%02d%02d-%02d%02d%02d.png", dir.c_str(), st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    IWICImagingFactory* f = nullptr; IWICStream* s = nullptr; IWICBitmapEncoder* e = nullptr; IWICBitmapFrameEncode* fr = nullptr; IPropertyBag2* pb = nullptr; bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) &&
        SUCCEEDED(f->CreateStream(&s)) && SUCCEEDED(s->InitializeFromFilename(fn, GENERIC_WRITE)) &&
        SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(e->CreateNewFrame(&fr, &pb)) && SUCCEEDED(fr->Initialize(pb))) {
        fr->SetSize(sw, sh); WICPixelFormatGUID g = GUID_WICPixelFormat32bppBGRA; fr->SetPixelFormat(&g);
        ok = SUCCEEDED(fr->WritePixels(sh, sw * 4, (UINT)(buf.size() * 4), (BYTE*)buf.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
    }
    if (pb) pb->Release(); if (fr) fr->Release(); if (e) e->Release(); if (s) s->Release(); if (f) f->Release();
    if (ok) buzz(25, 60);
    return ok;
}

// ---- закрыть текущую игру (верхнее окно, не принадлежащее Cerro) ----
inline bool closeGame() {
    HWND fg = GetForegroundWindow();
    auto isCerro = [](HWND h) {
        if (!h || !IsWindowVisible(h)) return true;
        wchar_t c[64] = {}; GetClassNameW(h, c, 64);
        for (PCWSTR n : { L"CerroHubLauncher", L"CerroPadOverlay", L"CerroBarOverlay", L"CerroFit", L"CerroTemps", L"CerroPanel", L"Shell_TrayWnd", L"Progman", L"WorkerW" })
            if (!wcscmp(c, n)) return true;
        return false;
    };
    if (!isCerro(fg)) { PostMessageW(fg, WM_CLOSE, 0, 0); return true; }
    HWND found = nullptr;
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
        LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return TRUE;
        wchar_t c[64] = {}; GetClassNameW(h, c, 64);
        for (PCWSTR n : { L"CerroHubLauncher", L"CerroPadOverlay", L"CerroBarOverlay", L"CerroFit", L"CerroTemps", L"CerroPanel", L"Shell_TrayWnd", L"Progman", L"WorkerW" })
            if (!wcscmp(c, n)) return TRUE;
        *(HWND*)p = h; return FALSE;
    }, (LPARAM)&found);
    if (found) { PostMessageW(found, WM_CLOSE, 0, 0); return true; }
    return false;
}

}  // namespace pgame
