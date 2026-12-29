// hub_opts.h - параметры запуска игр: слои Proton (DXVK, VKD3D), трансляция x86/x64 в Windows на ARM, процессор, экран.
// Значение игры важнее общего, общее важнее обычного. Хранятся в library.ini, слои трансляции - там же, где их держит сама Windows.
#pragma once
#include <bcrypt.h>
#include <map>

using Opts = std::map<std::wstring, int>;
struct Val { int v; PCWSTR en, ru; };
enum { OC_GFX, OC_ARM, OC_CPU, OC_SCREEN, OC_RUN, OC_PHONE };
struct OptDef { PCWSTR key; int cat; PCWSTR en, ru, hen, hru; std::vector<Val> vals; int def; };

static const std::vector<OptDef>& OptDefs() {
    static const std::vector<OptDef> d = {
        { L"fps", OC_GFX, L"Frame limit", L"Предел кадров", L"Even frame pacing and less heat", L"Ровнее кадры и меньше нагрев", { { 0, L"Off", L"Нет" }, { 30, L"30 FPS", L"30 к/с" }, { 40, L"40 FPS", L"40 к/с" }, { 45, L"45 FPS", L"45 к/с" }, { 60, L"60 FPS", L"60 к/с" }, { 72, L"72 FPS", L"72 к/с" }, { 90, L"90 FPS", L"90 к/с" }, { 120, L"120 FPS", L"120 к/с" } }, 0 },
        { L"vsync", OC_GFX, L"V-Sync", L"Вертикальная синхронизация", L"Overrides the setting inside the game", L"Важнее настройки в самой игре", { { -1, L"Set by game", L"Как в игре" }, { 0, L"Off", L"Выключена" }, { 1, L"On", L"Включена" } }, -1 },
        { L"queue", OC_GFX, L"Frames in queue", L"Кадров в очереди", L"Fewer frames, faster response to touch", L"Меньше кадров - быстрее отклик на касание", { { 0, L"Set by game", L"Как в игре" }, { 1, L"1", L"1" }, { 2, L"2", L"2" }, { 3, L"3", L"3" } }, 0 },
        { L"gpu", OC_GFX, L"Report GPU as", L"Представляться картой", L"For games that refuse an unknown card", L"Для игр, которые не узнают Adreno", { { 0, L"Adreno 750", L"Adreno 750" }, { 1, L"GeForce GTX 1060", L"GeForce GTX 1060" }, { 2, L"Radeon RX 580", L"Radeon RX 580" }, { 3, L"Intel Iris Xe", L"Intel Iris Xe" } }, 0 },
        { L"vram", OC_GFX, L"Video memory", L"Видеопамять", L"How much the game is told it has", L"Сколько памяти увидит игра", { { 0, L"Automatic", L"Автоматически" }, { 1024, L"1 GB", L"1 ГБ" }, { 2048, L"2 GB", L"2 ГБ" }, { 3072, L"3 GB", L"3 ГБ" }, { 4096, L"4 GB", L"4 ГБ" }, { 6144, L"6 GB", L"6 ГБ" } }, 0 },
        { L"aniso", OC_GFX, L"Anisotropic filtering", L"Анизотропная фильтрация", L"Sharper surfaces at an angle", L"Чёткость поверхностей под углом", { { -1, L"Set by game", L"Как в игре" }, { 0, L"Off", L"Выключена" }, { 2, L"2x", L"2x" }, { 4, L"4x", L"4x" }, { 8, L"8x", L"8x" }, { 16, L"16x", L"16x" } }, -1 },
        { L"lod", OC_GFX, L"Texture detail", L"Детали текстур", L"Lower detail loads the GPU less", L"Меньше деталей - меньше нагрузка на GPU", { { 0, L"Set by game", L"Как в игре" }, { -1, L"Sharper", L"Чётче" }, { 1, L"Lower", L"Ниже" } }, 0 },
        { L"tess", OC_GFX, L"Tessellation", L"Тесселяция", L"Heavy for a mobile GPU", L"Тяжела для мобильного GPU", { { 0, L"Set by game", L"Как в игре" }, { 8, L"Up to 8", L"До 8" }, { 16, L"Up to 16", L"До 16" }, { 32, L"Up to 32", L"До 32" } }, 0 },
        { L"msaa", OC_GFX, L"Turn off MSAA", L"Отключить MSAA", L"DirectX 10 and 11", L"DirectX 10 и 11", { { 0, L"", L"" }, { 1, L"", L"" } }, 0 },
        { L"tile", OC_GFX, L"Rendering", L"Способ рисования", L"Try another one if the picture is broken", L"Попробуйте другой, если картинка портится", { { 0, L"Automatic", L"Автоматически" }, { 1, L"By tiles", L"По плиткам" }, { 2, L"Direct", L"Напрямую" } }, 0 },
        { L"perf", OC_CPU, L"Clocks", L"Частоты", L"Maximum keeps both CPU and GPU at full speed", L"Максимум держит CPU и GPU на полной скорости", { { 1, L"Maximum", L"Максимум" }, { 0, L"By load", L"По нагрузке" } }, 1 },
        { L"temp", OC_CPU, L"CPU temperature limit", L"Предел температуры CPU", L"With maximum clocks", L"При максимальных частотах", { { 0, L"Off", L"Нет" }, { 75, L"75°", L"75°" }, { 80, L"80°", L"80°" }, { 85, L"85°", L"85°" }, { 90, L"90°", L"90°" } }, 0 },
        { L"cores", OC_CPU, L"Cores for the game", L"Ядра для игры", L"Old games may fail with many cores", L"Старые игры могут падать на многих ядрах", { { 8, L"All 8", L"Все 8" }, { 6, L"6 fast", L"6 быстрых" }, { 4, L"4 fast", L"4 быстрых" }, { 2, L"2 fast", L"2 быстрых" }, { 1, L"1 fast", L"1 быстрое" } }, 8 },
        { L"prio", OC_CPU, L"Priority", L"Приоритет", L"Over everything running in the background", L"Перед всем, что работает в фоне", { { 0, L"Normal", L"Обычный" }, { 1, L"Above normal", L"Выше обычного" }, { 2, L"High", L"Высокий" } }, 0 },
        { L"ori", OC_SCREEN, L"Orientation", L"Положение экрана", L"The screen turns by itself before the game starts", L"Экран повернётся сам, ещё до запуска игры", { { 2, L"Portrait", L"Вертикально" }, { 1, L"Landscape", L"Горизонтально" }, { 0, L"As the phone is held", L"Как держат телефон" } }, 1 },
        { L"win", OC_SCREEN, L"Game window", L"Окно игры", L"Automatic makes a window that does not fit usable", L"Автоматически: окно, которое не помещается, встанет целиком", { { 1, L"Don't touch", L"Не трогать" }, { 0, L"Automatic", L"Автоматически" }, { 2, L"Full screen", L"На весь экран" }, { 3, L"16:9, side bars", L"16:9 с полосами" }, { 4, L"4:3, side bars", L"4:3 с полосами" }, { 5, L"Enlarge", L"Увеличить" }, { 6, L"Stretch", L"Растянуть" } }, 0 },
        { L"res", OC_SCREEN, L"Resolution", L"Разрешение", L"Windows stretches the picture. Fewer pixels, more FPS", L"Windows растянет картинку. Меньше точек - больше кадров", { { 175, L"1417 x 638", L"1417 x 638" }, { 150, L"1653 x 744", L"1653 x 744" }, { 125, L"1984 x 893", L"1984 x 893" }, { 0, L"Set by game", L"Как в игре" }, { 100, L"2480 x 1116", L"2480 x 1116" } }, 0 },
        { L"ui", OC_SCREEN, L"Size of windows and text", L"Размер окон и текста", L"For launchers and tools with tiny or huge controls", L"Для программ со слишком мелкими или крупными кнопками", { { 100, L"100 %", L"100 %" }, { 125, L"125 %", L"125 %" }, { 150, L"150 %", L"150 %" }, { 0, L"As in Windows", L"Как в Windows" }, { 175, L"175 %", L"175 %" } }, 0 },
        { L"hole", OC_SCREEN, L"Keep clear of the camera", L"Не заходить на камеру", L"The picture ends before the camera hole", L"Картинка не доходит до выреза камеры", { { 0, L"", L"" }, { 1, L"", L"" } }, 0 },
        { L"hz", OC_SCREEN, L"Refresh rate", L"Частота экрана", L"Returns to normal after the game. Colours shift at 144 Hz", L"После игры вернётся прежняя. На 144 Гц цвета смещаются", { { 0, L"Don't change", L"Не менять" }, { 60, L"60 Hz", L"60 Гц" }, { 90, L"90 Hz", L"90 Гц" }, { 120, L"120 Hz", L"120 Гц" }, { 144, L"144 Hz", L"144 Гц" } }, 0 },
    };
    return d;
}
static const OptDef* DefOf(const std::wstring& k) { for (auto& d : OptDefs()) if (k == d.key) return &d; return nullptr; }
static Opts g_defs;   // общие значения для всех игр
static int OptV(const Opts& o, PCWSTR k) { auto i = o.find(k); if (i != o.end()) return i->second; i = g_defs.find(k); if (i != g_defs.end()) return i->second; auto* d = DefOf(k); return d ? d->def : 0; }
static std::wstring OptText(const OptDef& d, int v) { for (auto& x : d.vals) if (x.v == v) return TR(x.en, x.ru); return std::to_wstring(v); }
static std::wstring PackOpts(const Opts& o) { std::wstring s; for (auto& x : o) s += (s.empty() ? L"" : L",") + x.first + L"=" + std::to_wstring(x.second); return s; }
static Opts ParseOpts(const std::wstring& s) { Opts o; size_t i = 0; while (i < s.size()) { size_t e = s.find(L',', i), q = s.find(L'=', i); if (e == std::wstring::npos) e = s.size(); if (q != std::wstring::npos && q < e) { std::wstring k = s.substr(i, q - i); if (DefOf(k)) o[k] = _wtoi(s.c_str() + q + 1); } i = e + 1; } return o; }

namespace opt {
// ---- файлы игры ----
enum Arch { A_NONE, A_X86, A_X64, A_ARM64 };
inline Arch archOf(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return A_NONE;
    BYTE b[4096]; DWORD n = 0; ReadFile(h, b, sizeof(b), &n, nullptr); CloseHandle(h); if (n < 64 || b[0] != 'M' || b[1] != 'Z') return A_NONE; DWORD o; memcpy(&o, b + 60, 4); if (o > n - 6) return A_NONE; WORD m; memcpy(&m, b + o + 4, 2);
    return m == 0x8664 ? A_X64 : m == 0x14C ? A_X86 : m == 0xAA64 ? A_ARM64 : A_NONE;
}
inline PCWSTR archName(Arch a) { return a == A_X64 ? L"x64" : a == A_X86 ? L"x86" : a == A_ARM64 ? L"ARM64" : L"?"; }
inline std::wstring dirOf(const std::wstring& p) { size_t s = p.find_last_of(L'\\'); return s == std::wstring::npos ? L"" : p.substr(0, s); }
inline bool has(const std::wstring& p) { return !p.empty() && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline std::wstring lower(std::wstring s) { for (auto& c : s) c = towlower(c); return s; }

struct Cand { std::wstring path; uint64_t size; int depth; };
inline void scan(const std::wstring& d, int depth, std::vector<Cand>& o) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (f.cFileName[0] == L'.' || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue; std::wstring n = lower(f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 4 && n.find(L"redist") == std::wstring::npos && n != L"engine") scan(d + L"\\" + f.cFileName, depth + 1, o); continue; }
        if (n.size() < 5 || n.compare(n.size() - 4, 4, L".exe")) continue; bool bad = false; for (PCWSTR x : { L"unins", L"setup", L"crash", L"redist", L"install", L"helper", L"updat", L"report", L"dxweb" }) if (n.find(x) != std::wstring::npos) bad = true;
        if (!bad) o.push_back({ d + L"\\" + f.cFileName, (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow, depth });
    } while (FindNextFileW(h, &f)); FindClose(h);
}
// Главный .exe в папке игры. У игр на Unreal снаружи лежит маленький запускающий файл, сама игра - ...-Shipping.exe
inline std::wstring mainExe(const std::wstring& dir) {
    std::vector<Cand> c; scan(dir, 0, c); const Cand* best = nullptr; double bs = -1;
    for (auto& x : c) { double s = std::log2((double)x.size + 1) - x.depth * 1.2; if (lower(x.path).find(L"-shipping.exe") != std::wstring::npos) s += 40; if (lower(x.path).find(L"launcher") != std::wstring::npos) s -= 6; if (s > bs) { bs = s; best = &x; } }
    return best ? best->path : L"";
}
inline std::wstring realExe(const std::wstring& p) {
    if (lower(p).find(L"-shipping.exe") != std::wstring::npos) return p; std::wstring d = dirOf(p), n = p.substr(d.size() + 1); if (n.size() < 5) return p; n.resize(n.size() - 4);
    for (PCWSTR t : { L"-Win64-Shipping.exe", L"-WinArm64-Shipping.exe", L"-Win32-Shipping.exe" }) for (PCWSTR b : { L"\\Binaries\\Win64\\", L"\\Binaries\\WinArm64\\", L"\\Binaries\\Win32\\" }) { std::wstring q = d + L"\\" + n + b + n + t; if (has(q)) return q; } return p;
}

// ---- слои Proton: DXVK и VKD3D-Proton кладёт рядом с игрой gamedx.ps1, список своих файлов - dx-vulkan.txt ----
inline bool protonHere(const std::wstring& exe) { return !exe.empty() && has(dirOf(exe) + L"\\dx-vulkan.txt"); }
inline bool protonToggle(const std::wstring& exe) {
    std::wstring c = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + layersDir() + L"\\gamedx.ps1\" \"" + exe + L"\" -Quiet"; STARTUPINFOW s = { sizeof(s) }; PROCESS_INFORMATION p; bool was = protonHere(exe);
    if (!CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) return false; WaitForSingleObject(p.hProcess, 30000); CloseHandle(p.hThread); CloseHandle(p.hProcess); return protonHere(exe) != was;
}
inline std::string slurp(const std::wstring& p) { std::string s; if (FILE* f = _wfopen(p.c_str(), L"rb")) { char b[8192]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) s.append(b, n); fclose(f); } return s; }
inline bool spit(const std::wstring& p, const std::string& s) { FILE* f = _wfopen(p.c_str(), L"wb"); if (!f) return false; bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); return !fclose(f) && ok; }
inline std::string sha256(const std::string& s) { BYTE h[32]; char o[65] = {}; BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), h, 32); for (int i = 0; i < 32; i++) sprintf(o + i * 2, "%02X", h[i]); return o; }

// Настройки DXVK: одинаковые строки идут и в файл рядом с игрой, и в переменную DXVK_CONFIG
inline std::vector<std::string> dxvkLines(const Opts& o) {
    std::vector<std::string> l; auto add = [&](const char* k, const std::string& v) { l.push_back(std::string(k) + " = " + v); }; auto n = [](int v) { return std::to_string(v); }; int v;
    if ((v = OptV(o, L"fps"))) add("dxvk.maxFrameRate", n(v)); if ((v = OptV(o, L"vsync")) >= 0) { add("dxgi.syncInterval", n(v)); add("d3d9.presentInterval", n(v)); } if ((v = OptV(o, L"queue"))) { add("dxgi.maxFrameLatency", n(v)); add("d3d9.maxFrameLatency", n(v)); }
    if ((v = OptV(o, L"vram"))) { add("dxgi.maxDeviceMemory", n(v)); add("d3d9.maxAvailableMemory", n(std::min(v, 4096))); } if ((v = OptV(o, L"aniso")) >= 0) { add("d3d11.samplerAnisotropy", n(v)); add("d3d9.samplerAnisotropy", n(v)); }
    if ((v = OptV(o, L"lod"))) { PCSTR s = v < 0 ? "-0.5" : "1.0"; add("d3d11.samplerLodBias", s); add("d3d9.samplerLodBias", s); } if ((v = OptV(o, L"tess"))) add("d3d11.maxTessFactor", n(v)); if (OptV(o, L"msaa")) add("d3d11.disableMsaa", "True");
    if ((v = OptV(o, L"gpu")) > 0 && v < 4) { static const char* id[][3] = { { "10de", "1c03", "NVIDIA GeForce GTX 1060 6GB" }, { "1002", "67df", "Radeon RX 580 Series" }, { "8086", "9a49", "Intel(R) Iris(R) Xe Graphics" } }; for (const char* a : { "dxgi", "d3d9" }) { std::string p = a; add((p + ".customVendorId").c_str(), id[v - 1][0]); add((p + ".customDeviceId").c_str(), id[v - 1][1]); add((p + ".customDeviceDesc").c_str(), std::string("\"") + id[v - 1][2] + "\""); } }
    return l;
}
// Файл dxvk.conf меняем, только если он наш (записан в dx-vulkan.txt с той же суммой): чужие настройки игры не трогаем
inline void writeConf(const std::wstring& exe, const Opts& o) {
    std::wstring d = dirOf(exe), mk = d + L"\\dx-vulkan.txt", cf = d + L"\\dxvk.conf"; std::string m = slurp(mk); if (m.empty()) return; std::string old = slurp(cf), s = slurp(layersDir() + L"\\dxvk.conf"); size_t i = m.find("dxvk.conf|");
    if (has(cf) && (i == std::string::npos || _strnicmp(m.c_str() + i + 10, sha256(old).c_str(), 64))) return; if (!s.empty() && s.back() != '\n') s += "\r\n"; auto l = dxvkLines(o); if (!l.empty()) s += "# WinDeck\r\n"; for (auto& x : l) s += x + "\r\n";
    if (s == old || !spit(cf, s)) return; std::string row = "dxvk.conf|" + sha256(s); if (i == std::string::npos) { if (m.back() != '\n') m += "\r\n"; m += row + "\r\n"; } else m.replace(i, 74, row); spit(mk, m);
}
inline std::vector<std::pair<std::wstring, std::wstring>> envFor(const Opts& o, const std::wstring& extra) {
    std::vector<std::pair<std::wstring, std::wstring>> e; std::string s; for (auto& l : dxvkLines(o)) s += (s.empty() ? "" : "; ") + l; if (!s.empty()) e.push_back({ L"DXVK_CONFIG", std::wstring(s.begin(), s.end()) }); int v;
    if ((v = OptV(o, L"fps"))) e.push_back({ L"VKD3D_FRAME_RATE", std::to_wstring(v) }); if ((v = OptV(o, L"queue"))) e.push_back({ L"VKD3D_SWAPCHAIN_LATENCY_FRAMES", std::to_wstring(v) }); if ((v = OptV(o, L"tess"))) e.push_back({ L"VKD3D_LIMIT_TESS_FACTORS", std::to_wstring(v) }); if ((v = OptV(o, L"tile"))) e.push_back({ L"TU_DEBUG", v == 1 ? L"gmem" : L"sysmem" });
    size_t i = 0; while (i < extra.size()) { while (i < extra.size() && extra[i] == L' ') i++; size_t q = extra.find(L'=', i); if (q == std::wstring::npos) break; bool qt = q + 1 < extra.size() && extra[q + 1] == L'"'; size_t b = q + (qt ? 2 : 1), t = extra.find(qt ? L'"' : L' ', b); if (t == std::wstring::npos) t = extra.size(); if (q > i) e.push_back({ extra.substr(i, q - i), extra.substr(b, t - b) }); i = t + 1; }
    return e;
}
struct EnvScope {   // переменные видит только запускаемая игра
    std::vector<std::pair<std::wstring, std::pair<bool, std::wstring>>> old;
    EnvScope(const std::vector<std::pair<std::wstring, std::wstring>>& e) { for (auto& x : e) { wchar_t b[2048]; DWORD n = GetEnvironmentVariableW(x.first.c_str(), b, 2048); old.push_back({ x.first, { n > 0 && n < 2048, n && n < 2048 ? b : L"" } }); SetEnvironmentVariableW(x.first.c_str(), x.second.c_str()); } }
    ~EnvScope() { for (auto i = old.rbegin(); i != old.rend(); ++i) SetEnvironmentVariableW(i->first.c_str(), i->second.first ? i->second.second.c_str() : nullptr); }
};

// ---- трансляция x86/x64: те же метки, что ставит вкладка «Совместимость» в свойствах файла ----
static const wchar_t* kLayers = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
inline std::vector<std::wstring> layers(const std::wstring& exe) { std::vector<std::wstring> o; wchar_t b[1024] = {}; DWORD n = sizeof(b); if (exe.empty() || RegGetValueW(HKEY_CURRENT_USER, kLayers, exe.c_str(), RRF_RT_REG_SZ, nullptr, b, &n)) return o; std::wstring t; for (wchar_t* c = b;; c++) { if (*c && *c != L' ') t += *c; else { if (!t.empty() && t != L"~") o.push_back(t); t.clear(); if (!*c) break; } } return o; }
inline bool layer(const std::wstring& exe, PCWSTR n) { for (auto& l : layers(exe)) if (!_wcsicmp(l.c_str(), n)) return true; return false; }
inline void setLayers(const std::wstring& exe, std::initializer_list<PCWSTR> off, PCWSTR on) {
    if (exe.empty()) return; auto l = layers(exe); for (PCWSTR x : off) l.erase(std::remove_if(l.begin(), l.end(), [&](auto& a) { return !_wcsicmp(a.c_str(), x); }), l.end()); if (on) l.push_back(on);
    if (l.empty()) { RegDeleteKeyValueW(HKEY_CURRENT_USER, kLayers, exe.c_str()); return; } std::wstring s = L"~"; for (auto& x : l) s += L" " + x; RegSetKeyValueW(HKEY_CURRENT_USER, kLayers, exe.c_str(), REG_SZ, s.c_str(), (DWORD)(s.size() + 1) * 2);
}
struct ArmTog { PCWSTR layer, en, ru, hen, hru; int only; };   // only: 0 - любые, иначе одна разрядность
static const ArmTog kArm[] = {
    { L"ARM64FASTSELFMODDISABLED", L"Strict self-modifying code", L"Строгий самоизменяемый код", L"For games with copy protection", L"Для игр с защитой от копирования", 0 },
    { L"ARM64ENABLESTRONGFLOAT", L"Exact floating point", L"Точные вычисления x87", L"Fixes physics in old games, much slower", L"Чинит физику в старых играх, намного медленнее", 0 },
    { L"ARM64MISCLIGHTWEIGHTFIXES", L"Light protections", L"Лёгкие меры защиты", L"Try it first when a game crashes", L"Попробуйте первым, если игра падает", 0 },
    { L"ARM64INTERNALSELFMODRESTRICTED", L"No RWX page speed-up", L"Без ускорения страниц RWX", L"For games that generate code as they run", L"Для игр, которые создают код на ходу", 0 },
    { L"ARM64JITCACHEDISABLED", L"No translation cache", L"Без кэша трансляции", L"Everything is translated again at every start", L"Код переводится заново при каждом запуске", 0 },
    { L"ARM64CHPEDISABLED", L"No hybrid system libraries", L"Без гибридных библиотек", L"x86 programs only, slower", L"Только для x86, медленнее", A_X86 },
    { L"ARM64FORCEX86ONLY", L"Hide x64 support", L"Скрыть поддержку x64", L"x86 programs only", L"Только для x86", A_X86 },
};
// Разрешение игры: программе, которой запрещено знать о масштабе, Windows сообщает уменьшенный экран и сама растягивает картинку.
// Метка остаётся на файле, поэтому помним, что поставили её мы, и чужие настройки совместимости не снимаем
inline void setRes(const std::wstring& exe, int res) {
    if (exe.empty()) return; static const wchar_t* k = L"Software\\WinDeck\\Dpi"; bool ours = RegGetValueW(HKEY_CURRENT_USER, k, exe.c_str(), RRF_RT_REG_DWORD, nullptr, nullptr, nullptr) == ERROR_SUCCESS; if (!res && !ours) return;
    setLayers(exe, { L"DPIUNAWARE", L"HIGHDPIAWARE", L"GDIDPISCALING" }, !res ? nullptr : res == 100 ? L"HIGHDPIAWARE" : L"DPIUNAWARE"); DWORD one = 1; if (res) RegSetKeyValueW(HKEY_CURRENT_USER, k, exe.c_str(), REG_DWORD, &one, 4); else RegDeleteKeyValueW(HKEY_CURRENT_USER, k, exe.c_str());
}
inline int armPreset(const std::wstring& e) { return layer(e, L"ARM64SAFEEMULATION") ? 1 : layer(e, L"ARM64STRICTEXECUTION") ? 2 : layer(e, L"ARM64VERYSTRICTEXECUTION") ? 3 : 0; }
inline void setPreset(const std::wstring& e, int v) { static PCWSTR n[] = { nullptr, L"ARM64SAFEEMULATION", L"ARM64STRICTEXECUTION", L"ARM64VERYSTRICTEXECUTION" }; setLayers(e, { n[1], n[2], n[3] }, n[v & 3]); }
inline int armCores(const std::wstring& e) { return layer(e, L"ARM64BARRIERSSTRINGSTORES") ? 1 : layer(e, L"ARM64BARRIERSX87_SIMD_ATOMIC") ? 2 : layer(e, L"ARM64SINGLECORESPECIFIC") ? 3 : 0; }
inline void setArmCores(const std::wstring& e, int v) { static PCWSTR n[] = { nullptr, L"ARM64BARRIERSSTRINGSTORES", L"ARM64BARRIERSX87_SIMD_ATOMIC", L"ARM64SINGLECORESPECIFIC" }; setLayers(e, { n[1], n[2], n[3] }, n[v & 3]); }
// Новые инструкции (AVX, AVX2): программам x64 они видны и так, программам x86 - только по просьбе
inline bool avx(const std::wstring& e, Arch a) { return a == A_X86 ? layer(e, L"ARM64SHOWAVX") : !layer(e, L"ARM64HIDEAVX"); }
inline void setAvx(const std::wstring& e, Arch a, bool on) { setLayers(e, { L"ARM64SHOWAVX", L"ARM64HIDEAVX" }, a == A_X86 ? (on ? L"ARM64SHOWAVX" : nullptr) : (on ? nullptr : L"ARM64HIDEAVX")); }

// ---- процессор и экран ----
static const wchar_t* kCpu = L"SYSTEM\\CurrentControlSet\\Services\\nxcpu\\Parameters";
inline int cpuGet(PCWSTR n, int d) { DWORD v = 0, s = 4; return RegGetValueW(HKEY_LOCAL_MACHINE, kCpu, n, RRF_RT_REG_DWORD, nullptr, &v, &s) ? d : (int)v; }
inline void cpuSet(PCWSTR n, int v) { DWORD x = v; RegSetKeyValueW(HKEY_LOCAL_MACHINE, kCpu, n, REG_DWORD, &x, 4); }
inline DWORD_PTR coreMask(int n) { DWORD_PTR me, all = 0; GetProcessAffinityMask(GetCurrentProcess(), &me, &all); if (n <= 0 || n >= 8) return all; DWORD_PTR m = 0; for (int i = 63; i >= 0 && n; i--) if (all >> i & 1) { m |= (DWORD_PTR)1 << i; n--; } return m ? m : all; }   // быстрые ядра идут последними
inline void tune(DWORD pid, int cores, int prio) { HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return; if (cores < 8) SetProcessAffinityMask(h, coreMask(cores)); if (prio) SetPriorityClass(h, prio == 1 ? ABOVE_NORMAL_PRIORITY_CLASS : HIGH_PRIORITY_CLASS); CloseHandle(h); }
inline int hzNow() { DEVMODEW d = {}; d.dmSize = sizeof(d); return EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) ? (int)d.dmDisplayFrequency : 0; }
inline bool setHz(int hz) { DEVMODEW d = {}; d.dmSize = sizeof(d); if (!hz || !EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) || (int)d.dmDisplayFrequency == hz) return false; d.dmDisplayFrequency = hz; d.dmFields = DM_DISPLAYFREQUENCY | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYORIENTATION; return ChangeDisplaySettingsExW(nullptr, &d, nullptr, 0, nullptr) == DISP_CHANGE_SUCCESSFUL; }
inline int oriNow() { DEVMODEW d = {}; d.dmSize = sizeof(d); return EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &d) ? (int)d.dmDisplayOrientation : -1; }
// Экран поворачивает cerropanel (ключ RotLock): с анимацией и с проверкой датчика. Ждём, пока повернётся
inline void turn(int lock) { regSet(L"RotLock", lock); if (!lock) return; for (int i = 0; i < 25; i++) { int o = oriNow(); if (o < 0 || (o & 1) == (lock == 1)) return; Sleep(100); } }
inline void buzz(int ms, BYTE lvl) { HANDLE h = CreateFileW(L"\\\\.\\NxHaptic", GENERIC_READ | GENERIC_WRITE, 3, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return; BYTE b[4] = { (BYTE)ms, (BYTE)(ms >> 8), lvl, 0 }; DWORD n; DeviceIoControl(h, 0x86502440, b, 4, nullptr, 0, &n, nullptr); CloseHandle(h); }
}  // namespace opt
