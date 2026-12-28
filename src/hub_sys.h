// hub_sys.h - всё, что CerroHub делает с Windows: проводник, фоновые службы, слежение за запущенной программой.
// Функции с ожиданием вызываются только из рабочих потоков, чтобы интерфейс не замирал.
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <cstdio>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace sys {

struct Proc { DWORD pid, parent; std::wstring name; };
inline std::vector<Proc> procs() {
    std::vector<Proc> o; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return o;
    PROCESSENTRY32W e = { sizeof(e) }; if (Process32FirstW(s, &e)) do o.push_back({ e.th32ProcessID, e.th32ParentProcessID, e.szExeFile }); while (Process32NextW(s, &e));
    CloseHandle(s); return o;
}
inline bool is(const std::wstring& a, PCWSTR b) { return _wcsicmp(a.c_str(), b) == 0; }
inline bool running(PCWSTR name) { for (auto& p : procs()) if (is(p.name, name)) return true; return false; }
inline std::wstring exeOf(DWORD pid) { wchar_t b[MAX_PATH * 2] = {}; DWORD n = MAX_PATH * 2; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (h) { if (!QueryFullProcessImageNameW(h, 0, b, &n)) b[0] = 0; CloseHandle(h); } return b; }
inline void kill(DWORD pid) { HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid); if (h) { TerminateProcess(h, 1); CloseHandle(h); } }   // код 1: Winlogon не поднимает оболочку заново
inline int freeMb() { MEMORYSTATUSEX m = { sizeof(m) }; return GlobalMemoryStatusEx(&m) ? (int)(m.ullAvailPhys >> 20) : 0; }

// ---- проводник ----
static std::mutex g_shellMx;
inline HWND tray() { return FindWindowW(L"Shell_TrayWnd", nullptr); }

// Спутники проводника: без панели задач они только занимают память, Windows запускает их снова сама.
// TextInputHost не трогаем: это экранная клавиатура.
inline void killSatellites() {
    static PCWSTR names[] = { L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"ShellExperienceHost.exe", L"Widgets.exe", L"WidgetBoard.exe", L"WidgetService.exe", L"MicrosoftStartFeedProvider.exe",
                              L"PhoneExperienceHost.exe", L"CrossDeviceResume.exe", L"CrossDeviceService.exe", L"Copilot.exe" };
    auto all = procs(); std::set<DWORD> dead;
    for (auto& p : all) for (auto n : names) if (is(p.name, n)) dead.insert(p.pid);
    for (auto& p : all) if (is(p.name, L"msedgewebview2.exe") && dead.count(p.parent)) dead.insert(p.pid);
    for (DWORD id : dead) kill(id);
}

inline void stopShell() {
    std::lock_guard<std::mutex> l(g_shellMx); HWND t = tray();
    if (t) {
        PostMessageW(t, WM_USER + 436, 0, 0);   // штатный выход: панель задач убирается сразу, процесс может жить дальше
        for (int i = 0; i < 20 && tray(); i++) Sleep(100);
    }
    for (auto& p : procs()) if (is(p.name, L"explorer.exe")) kill(p.pid);
    killSatellites();
}

// Служба, застрявшая на остановке, держит запуск проводника. Снимаем её процесс, если в нём нет других служб: дальше она поднимется сама
inline int unstick() {
    SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE); if (!m) return 0; DWORD need = 0, n = 0, res = 0; EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, nullptr, 0, &need, &n, &res, nullptr);
    std::vector<BYTE> buf(need + 65536); int cnt = 0; res = 0; if (EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buf.data(), (DWORD)buf.size(), &need, &n, &res, nullptr)) {
        auto* e = (ENUM_SERVICE_STATUS_PROCESSW*)buf.data(); for (DWORD i = 0; i < n; i++) if (e[i].ServiceStatusProcess.dwCurrentState == SERVICE_STOP_PENDING && e[i].ServiceStatusProcess.dwProcessId) { int same = 0; for (DWORD j = 0; j < n; j++) same += e[j].ServiceStatusProcess.dwProcessId == e[i].ServiceStatusProcess.dwProcessId; if (same == 1) { kill(e[i].ServiceStatusProcess.dwProcessId); cnt++; } }
    } CloseServiceHandle(m); return cnt;
}
inline bool startShell() {
    std::lock_guard<std::mutex> l(g_shellMx);
    for (int t = 0; t < 3 && !tray(); t++) {
        if (t) unstick();   // за 8 секунд панель задач не появилась: что-то держит проводник
        // Пока живо окно папки, explorer.exe откроет ещё одну папку, а не рабочий стол
        bool had = false; for (auto& p : procs()) if (is(p.name, L"explorer.exe")) { kill(p.pid); had = true; }
        if (had) Sleep(400);
        ShellExecuteW(nullptr, L"open", L"C:\\Windows\\explorer.exe", nullptr, nullptr, SW_SHOWNORMAL);
        for (int i = 0; i < 80 && !tray(); i++) Sleep(100);
    }
    return tray() != nullptr;
}

// При входе в Windows автозапуск выполняет сам проводник: ждём, пока он запустит наши программы
inline void waitLogon() {
    if (GetTickCount64() > 240000) return;
    for (int i = 0; i < 100; i++) { bool a = GetFileAttributesW(L"C:\\cerro\\panel\\cerropanel.exe") == INVALID_FILE_ATTRIBUTES || running(L"cerropanel.exe"), b = GetFileAttributesW(L"C:\\cerro\\phone\\CerroPhone.exe") == INVALID_FILE_ATTRIBUTES || running(L"CerroPhone.exe"); if (a && b && tray()) break; Sleep(100); }
    Sleep(1200);
}

// ---- фоновые службы на время игры ----
// Останавливаются только работающие, их имена пишутся в файл: после игры (или после сбоя хаба) всё возвращается.
static std::mutex g_svcMx; static std::wstring g_svcFile;
inline bool extraService(const std::wstring& n) {
    // ShellHWDetection трогать нельзя: она застревает на остановке, и новый проводник ждёт её без панели задач
    static PCWSTR full[] = { L"wuauserv", L"UsoSvc", L"DoSvc", L"BITS", L"InstallService", L"WSearch", L"SysMain", L"DiagTrack", L"DPS", L"WdiSystemHost", L"WdiServiceHost", L"PcaSvc", L"InventorySvc", L"whesvc", L"WSAIFabricSvc", L"WerSvc",
                             L"Spooler", L"PrintNotify", L"MapsBroker", L"lfsvc", L"SSDPSRV", L"fdPHost", L"FDResPub", L"TrkWks", L"DusmSvc", L"CDPSvc", L"PhoneSvc", L"LanmanServer", L"edgeupdate", L"edgeupdatem", L"MicrosoftEdgeElevationService" };
    static PCWSTR user[] = { L"CDPUserSvc_", L"OneSyncSvc_", L"DevicesFlowUserSvc_", L"PimIndexMaintenanceSvc_", L"UnistoreSvc_", L"UserDataSvc_", L"MessagingService_", L"PrintWorkflowUserSvc_", L"BcastDVRUserService_", L"NPSMSvc_" };
    for (auto f : full) if (is(n, f)) return true;
    for (auto u : user) if (!_wcsnicmp(n.c_str(), u, wcslen(u))) return true;
    return false;
}
inline std::vector<std::wstring> svcList() { std::vector<std::wstring> o; FILE* f = _wfopen(g_svcFile.c_str(), L"rb"); if (f) { char b[256]; while (fgets(b, sizeof(b), f)) { b[strcspn(b, "\r\n")] = 0; if (b[0]) o.push_back(std::wstring(b, b + strlen(b))); } fclose(f); } return o; }

inline int stopServices() {
    std::lock_guard<std::mutex> l(g_svcMx); SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE); if (!m) return 0;
    std::vector<std::wstring> done = svcList(); DWORD need = 0, n = 0, res = 0; EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, nullptr, 0, &need, &n, &res, nullptr);
    std::vector<BYTE> buf(need + 65536); int cnt = 0; res = 0;
    if (EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buf.data(), (DWORD)buf.size(), &need, &n, &res, nullptr)) {
        auto* e = (ENUM_SERVICE_STATUS_PROCESSW*)buf.data();
        for (DWORD i = 0; i < n; i++) if (extraService(e[i].lpServiceName) && (e[i].ServiceStatusProcess.dwControlsAccepted & SERVICE_ACCEPT_STOP)) {
            SC_HANDLE s = OpenServiceW(m, e[i].lpServiceName, SERVICE_STOP); SERVICE_STATUS st; if (!s) continue;
            if (ControlService(s, SERVICE_CONTROL_STOP, &st)) { cnt++; if (std::find(done.begin(), done.end(), e[i].lpServiceName) == done.end()) done.push_back(e[i].lpServiceName); }
            CloseServiceHandle(s);
        }
    }
    CloseServiceHandle(m);
    if (FILE* f = _wfopen(g_svcFile.c_str(), L"wb")) { for (auto& d : done) fprintf(f, "%ls\n", d.c_str()); fclose(f); }
    return cnt;
}
inline void restoreServices() {
    std::lock_guard<std::mutex> l(g_svcMx); auto list = svcList(); if (list.empty()) return; SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT); if (!m) return;
    for (auto& n : list) { SC_HANDLE s = OpenServiceW(m, n.c_str(), SERVICE_START); if (s) { StartServiceW(s, 0, nullptr); CloseServiceHandle(s); } }
    CloseServiceHandle(m); DeleteFileW(g_svcFile.c_str());
}

// ---- окна программ ----
struct Win { HWND h; DWORD pid; };
inline bool appWindow(HWND h) {
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return false;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof(c)); if (c) return false;
    wchar_t k[96] = {}; GetClassNameW(h, k, 96);
    for (PCWSTR n : { L"CerroHubLauncher", L"CerroPadOverlay", L"CerroBarOverlay", L"CerroFit", L"CerroTemps", L"CerroPanel", L"Shell_TrayWnd", L"Progman", L"WorkerW", L"XamlExplorerHostIslandWindow_WASDK" }) if (!wcscmp(k, n)) return false;
    RECT r; GetWindowRect(h, &r); return IsIconic(h) || (r.right - r.left > 40 && r.bottom - r.top > 40);
}
inline std::vector<Win> appWindows() {
    std::vector<Win> o; EnumWindows([](HWND h, LPARAM p) -> BOOL { if (appWindow(h)) { DWORD id = 0; GetWindowThreadProcessId(h, &id); ((std::vector<Win>*)p)->push_back({ h, id }); } return TRUE; }, (LPARAM)&o); return o;
}

// ---- запущенная программа: задание (job) собирает и дочерние процессы, поэтому лаунчеры и .bat не сбивают слежение ----
struct Run {
    int entry = 0; bool game = false; std::wstring title, exe, pad, root /* папка игры, если её запускает Steam */; bool winOnly = false; HANDLE job = nullptr; std::set<DWORD> before; volatile bool stop = false, seen = false; bool asked = false;
    bool mine(DWORD pid) const { std::wstring x = exeOf(pid); return !x.empty() && !_wcsnicmp(x.c_str(), root.c_str(), root.size()) && x.size() > root.size() && x[root.size()] == L'\\'; }
    int alive() const { if (!root.empty()) { if (!winOnly) for (auto& p : procs()) if (!before.count(p.pid) && mine(p.pid)) return 1; return 0; } JOBOBJECT_BASIC_ACCOUNTING_INFORMATION a = {}; return job && QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &a, sizeof(a), nullptr) ? (int)a.ActiveProcesses : 0; }
    // окна этой программы: процесс появился после запуска или это тот же exe
    std::vector<HWND> windows() const { std::vector<HWND> o; for (auto& w : appWindows()) if (!root.empty()) { if (mine(w.pid)) o.push_back(w.h); } else if (!before.count(w.pid) || (!exe.empty() && is(exeOf(w.pid), exe.c_str()))) o.push_back(w.h); return o; }
    ~Run() { if (job) CloseHandle(job); }
};
inline void front(HWND h) { if (IsIconic(h)) ShowWindow(h, SW_RESTORE); DWORD me = GetCurrentThreadId(), o = GetWindowThreadProcessId(GetForegroundWindow(), nullptr); if (o && o != me) AttachThreadInput(me, o, TRUE); SetForegroundWindow(h); BringWindowToTop(h); if (o && o != me) AttachThreadInput(me, o, FALSE); }

template <class F> void bg(F f) { auto* p = new F(std::move(f)); HANDLE t = CreateThread(nullptr, 0, [](LPVOID q) -> DWORD { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); F* g = (F*)q; (*g)(); delete g; CoUninitialize(); return 0; }, p, 0, nullptr); if (t) CloseHandle(t); else delete p; }
}  // namespace sys
