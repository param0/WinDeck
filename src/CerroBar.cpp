/*
 * CerroBar - верхняя плашка звонков, SMS и системных уведомлений поверх CerroHub и игр.
 *
 * - Слоистое окно не забирает фокус (WS_EX_NOACTIVATE | WS_EX_TOPMOST) и существует ровно в размер плашки:
 *   вне её касания уходят напрямую в игру без задержки.
 * - Когда ничего нет, окно скрыто и не тратит ресурсы.
 * - Принимает состояние вызова и SMS от CerroPhone через WM_COPYDATA (0xCE11/0xCE13/0xCE14),
 *   команды обратно - 0xCE12.
 * - Отслеживает системные уведомления Windows (wpndatabase.db через встроенный winsqlite3.dll),
 *   когда проводник закрыт или запущена игра, и сохраняет историю в %APPDATA%\CerroHub\notifications.tsv.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <mutex>
#include "cerroui/cui.h"
using namespace ui;

static const wchar_t* kBarClass = L"CerroBarOverlay";
enum : ULONG_PTR { CD_CALL = 0xCE11, CD_CMD = 0xCE12, CD_SMS = 0xCE13, CD_NOTE = 0xCE14 };
enum CallState { CS_NONE, CS_RINGING, CS_DIALING, CS_TALK };

struct CallInfo {
    CallState st = CS_NONE;
    std::wstring name, who;
    int sec = 0; double secAt = 0;
    bool spk = false, mut = false, noaudio = false, demo = false;
    int vol = 9;
    std::vector<std::wstring> quick;
};
struct Toast {
    std::wstring kind; // sms, missed, app
    std::wstring app, title, body, who;
    bool canReply = false, demo = false;
    std::vector<std::wstring> quick;
    double born = 0, duration = 6.5;
};

static HWND g_wnd = nullptr, g_phone = nullptr;
static float g_sc = 1.75f, g_sw = 1417, g_sh = 638; // экран в логических точках
static int g_wx = 0, g_wy = 0;   // окно в физических точках
static float W = 460, H = 120;                      // логический размер текущего холста
static Kit K; static ID2D1Factory* g_d2d = nullptr; static ID2D1DCRenderTarget* g_rt = nullptr;
static HDC g_mem = nullptr; static HBITMAP g_bmp = nullptr; static HGDIOBJ g_oldBmp = nullptr; static uint32_t* g_bits = nullptr; static int g_bw = 0, g_bh = 0;

static CallInfo g_call;
static std::deque<Toast> g_queue;
static bool g_hasToast = false;
static Toast g_toast;
static bool g_expanded = false, g_replyOpen = false, g_dtmfOpen = false;
static Spring g_showS, g_hotS;
static int g_hot = 0, g_ui = 0; static UINT32 g_uiPtr = 0; static float g_uy = 0, g_dragY = 0; static bool g_dragging = false;
static R g_volR;
static std::wstring g_dataDir, g_histFile;
static bool g_dirty = true;
static double g_pulse = 0;

enum {
    Z_NONE = 0, Z_CARD, Z_ANSWER, Z_DECLINE, Z_END, Z_MUTE, Z_SPK, Z_DTMF, Z_OPEN, Z_TOGGLE,
    Z_REPLY_TOGGLE, Z_DISMISS, Z_VOL, Z_QR = 50, Z_KEY = 100
};
struct Zone { int id; R r; }; static std::vector<Zone> g_zones;

// ---- утилиты ----
static std::wstring W16(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring o(n, 0); if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n); return o;
}
static std::string U8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string o(n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n, nullptr, nullptr); return o;
}
static void CleanLine(std::wstring& s) { for (auto& c : s) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' '; }
static void Unesc(std::wstring& s) { for (auto& c : s) if (c == 0x1F) c = L' '; }
static std::wstring FmtTime(int sec) {
    if (sec < 0) sec = 0;
    wchar_t b[32];
    if (sec >= 3600) swprintf(b, 32, L"%d:%02d:%02d", sec / 3600, (sec / 60) % 60, sec % 60);
    else swprintf(b, 32, L"%d:%02d", sec / 60, sec % 60);
    return b;
}
static void Buzz(int ms, BYTE lvl) {
    if (!regGet(L"NotifVib", 1)) return;
    HANDLE h = CreateFileW(L"\\\\.\\NxHaptic", GENERIC_READ | GENERIC_WRITE, 3, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    BYTE b[4] = { (BYTE)ms, (BYTE)(ms >> 8), lvl, 0 }; DWORD n;
    DeviceIoControl(h, 0x86502440, b, 4, nullptr, 0, &n, nullptr); CloseHandle(h);
}
static void Ding(bool sms) {
    if (!regGet(L"NotifSound", 1)) return;
    PCWSTR wav = sms ? L"C:\\Windows\\Media\\Windows Notify Messaging.wav" : L"C:\\Windows\\Media\\Windows Notify System Generic.wav";
    PlaySoundW(wav, nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}
static bool ShouldShowVisual(const std::wstring& kind, bool demo) {
    if (demo) return true;
    int mode = (int)regGet(L"NotifInGame", 0); // 0=все, 1=звонки и SMS, 2=только звонки, 3=не беспокоить
    bool inGame = regGet(L"HubGame", 0) != 0;
    bool hasTray = FindWindowW(L"Shell_TrayWnd", nullptr) != nullptr;
    if (kind == L"call") return !(inGame && mode == 3);
    if (inGame) {
        if (mode >= 2) return false;
        if (mode == 1 && kind != L"sms" && kind != L"missed") return false;
    }
    if (kind == L"app" && hasTray && !inGame) return false; // на рабочем столе Windows сама показывает системные уведомления
    return true;
}

// ---- история уведомлений (%APPDATA%\CerroHub\notifications.tsv) ----
static void SetUnreadReg(int n) {
    DWORD v = (DWORD)std::max(0, n);
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Cerro", L"NotifUnread", REG_DWORD, &v, 4);
}
static int GetUnreadReg() {
    DWORD v = 0, s = 4;
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Cerro", L"NotifUnread", RRF_RT_REG_DWORD, nullptr, &v, &s) ? 0 : (int)v;
}
static void AppendHistory(const std::wstring& kind, const std::wstring& app, const std::wstring& title, const std::wstring& body, const std::wstring& who) {
    if (g_histFile.empty()) return;
    std::vector<std::string> lines;
    if (FILE* f = _wfopen(g_histFile.c_str(), L"rb")) {
        char b[4096];
        while (fgets(b, sizeof(b), f)) { b[strcspn(b, "\r\n")] = 0; if (b[0]) lines.emplace_back(b); }
        fclose(f);
    }
    std::wstring a = app, t = title, bd = body, w = who;
    CleanLine(a); CleanLine(t); CleanLine(bd); CleanLine(w);
    if (bd.size() > 240) bd.resize(240);
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t tm[16]; swprintf(tm, 16, L"%02d:%02d", st.wHour, st.wMinute);
    std::wstring row = std::to_wstring((long long)time(nullptr)) + L"\t" + tm + L"\t" + kind + L"\t" + a + L"\t" + t + L"\t" + bd + L"\t" + w;
    lines.insert(lines.begin(), U8(row));
    if (lines.size() > 60) lines.resize(60);
    std::wstring tmp = g_histFile + L".new";
    if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
        for (auto& l : lines) fprintf(f, "%s\n", l.c_str());
        fclose(f);
        MoveFileExW(tmp.c_str(), g_histFile.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    SetUnreadReg(GetUnreadReg() + 1);
    if (HWND h = FindWindowW(L"CerroHubLauncher", nullptr)) PostMessageW(h, WM_NULL, 0, 0);
}

// ---- отправка команд в CerroPhone ----
static void SendPhone(const std::wstring& payload) {
    HWND dst = g_phone && IsWindow(g_phone) ? g_phone : FindWindowW(nullptr, TR(L"Phone", L"Телефон"));
    if (!dst) return;
    std::string u = U8(payload);
    COPYDATASTRUCT cd = { CD_CMD, (DWORD)u.size(), (void*)u.data() };
    DWORD_PTR res = 0;
    SendMessageTimeoutW(dst, WM_COPYDATA, (WPARAM)g_wnd, (LPARAM)&cd, SMTO_ABORTIFHUNG, 500, &res);
}

// ---- разбор key=value ----
static std::unordered_map<std::wstring, std::wstring> ParseKV(const char* data, size_t len) {
    std::unordered_map<std::wstring, std::wstring> m;
    std::wstring s = W16(std::string(data, len));
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find(L'\n', i); if (e == std::wstring::npos) e = s.size();
        size_t q = s.find(L'=', i);
        if (q != std::wstring::npos && q < e) m[s.substr(i, q - i)] = s.substr(q + 1, e - q - 1);
        i = e + 1;
    }
    return m;
}

static void HandleCopyData(HWND sender, const COPYDATASTRUCT* cd) {
    if (!cd || !cd->lpData || !cd->cbData) return;
    if (sender && IsWindow(sender)) g_phone = sender;
    auto kv = ParseKV((const char*)cd->lpData, cd->cbData);
    auto get = [&](PCWSTR k) -> std::wstring { auto i = kv.find(k); return i == kv.end() ? L"" : i->second; };
    if (cd->dwData == CD_CALL) {
        std::wstring st = get(L"state");
        CallState prev = g_call.st;
        if (st == L"ringing") g_call.st = CS_RINGING;
        else if (st == L"dialing") g_call.st = CS_DIALING;
        else if (st == L"talk") g_call.st = CS_TALK;
        else g_call.st = CS_NONE;
        g_call.name = get(L"name"); g_call.who = get(L"who");
        g_call.sec = _wtoi(get(L"sec").c_str()); g_call.secAt = now();
        g_call.spk = get(L"spk") == L"1"; g_call.mut = get(L"mut") == L"1";
        g_call.noaudio = get(L"noaudio") == L"1"; g_call.demo = get(L"demo") == L"1";
        int v = _wtoi(get(L"vol").c_str()); if (v >= 1 && v <= 10) g_call.vol = v;
        g_call.quick.clear();
        for (int i = 0; i < 4; i++) { std::wstring q = get((L"q" + std::to_wstring(i)).c_str()); if (!q.empty()) g_call.quick.push_back(q); }
        if (g_call.st == CS_RINGING && prev != CS_RINGING) { g_expanded = true; g_replyOpen = false; g_dtmfOpen = false; g_dragY = 0; }
        else if (g_call.st == CS_TALK && prev == CS_RINGING) { g_expanded = false; g_replyOpen = false; g_dtmfOpen = false; g_dragY = 0; }
        else if (g_call.st == CS_NONE) { g_expanded = false; g_replyOpen = false; g_dtmfOpen = false; g_dragY = 0; }
        g_dirty = true;
    } else if (cd->dwData == CD_SMS) {
        Toast t; t.kind = L"sms"; t.app = TR(L"Messages", L"Сообщения");
        t.title = get(L"name"); t.who = get(L"who"); t.body = get(L"text"); Unesc(t.body);
        t.canReply = get(L"canreply") == L"1"; t.demo = get(L"demo") == L"1"; t.duration = 7.5;
        for (int i = 0; i < 4; i++) { std::wstring q = get((L"q" + std::to_wstring(i)).c_str()); if (!q.empty()) t.quick.push_back(q); }
        if (!t.demo) AppendHistory(L"sms", t.app, t.title, t.body, t.who);
        if (ShouldShowVisual(L"sms", t.demo)) {
            if (!t.demo) { Ding(true); Buzz(140, 60); }
            g_queue.push_back(t); g_dirty = true;
        }
    } else if (cd->dwData == CD_NOTE) {
        Toast t; t.kind = get(L"kind"); if (t.kind.empty()) t.kind = L"app";
        t.app = get(L"app"); t.title = get(L"title"); t.body = get(L"body"); Unesc(t.body);
        t.who = get(L"who"); t.demo = get(L"demo") == L"1"; t.duration = 6.0;
        if (!t.demo) AppendHistory(t.kind, t.app, t.title, t.body, t.who);
        if (ShouldShowVisual(t.kind, t.demo)) {
            if (!t.demo) { Ding(false); Buzz(70, 45); }
            g_queue.push_back(t); g_dirty = true;
        }
    }
}

// ---- чтение системных уведомлений Windows (wpndatabase.db через winsqlite3.dll) ----
namespace wpn {
typedef int (*fn_open)(const char*, void**, int, const char*);
typedef int (*fn_close)(void*);
typedef int (*fn_prep)(void*, const char*, int, void**, const char**);
typedef int (*fn_step)(void*);
typedef int (*fn_fin)(void*);
typedef int (*fn_int)(void*, int);
typedef long long (*fn_i64)(void*, int);
typedef const unsigned char* (*fn_txt)(void*, int);
typedef const void* (*fn_blob)(void*, int);
typedef int (*fn_bytes)(void*, int);
static HMODULE g_mod; static fn_open s_open; static fn_close s_close; static fn_prep s_prep; static fn_step s_step; static fn_fin s_fin; static fn_i64 s_i64; static fn_txt s_txt; static fn_blob s_blob; static fn_bytes s_bytes;
static bool init() {
    if (s_open) return true;
    g_mod = LoadLibraryW(L"winsqlite3.dll"); if (!g_mod) return false;
    s_open = (fn_open)(void*)GetProcAddress(g_mod, "sqlite3_open_v2");
    s_close = (fn_close)(void*)GetProcAddress(g_mod, "sqlite3_close");
    s_prep = (fn_prep)(void*)GetProcAddress(g_mod, "sqlite3_prepare_v2");
    s_step = (fn_step)(void*)GetProcAddress(g_mod, "sqlite3_step");
    s_fin = (fn_fin)(void*)GetProcAddress(g_mod, "sqlite3_finalize");
    s_i64 = (fn_i64)(void*)GetProcAddress(g_mod, "sqlite3_column_int64");
    s_txt = (fn_txt)(void*)GetProcAddress(g_mod, "sqlite3_column_text");
    s_blob = (fn_blob)(void*)GetProcAddress(g_mod, "sqlite3_column_blob");
    s_bytes = (fn_bytes)(void*)GetProcAddress(g_mod, "sqlite3_column_bytes");
    return s_open && s_close && s_prep && s_step && s_fin && s_i64 && s_txt && s_blob && s_bytes;
}
static std::string xmlUnesc(std::string s) {
    auto rep = [&](const char* a, const char* b) { size_t p = 0; while ((p = s.find(a, p)) != std::string::npos) { s.replace(p, strlen(a), b); p += strlen(b); } };
    rep("&amp;", "&"); rep("&lt;", "<"); rep("&gt;", ">"); rep("&quot;", "\""); rep("&apos;", "'");
    return s;
}
static void parseToastXml(const std::string& xml, std::wstring& title, std::wstring& body) {
    std::vector<std::string> texts;
    size_t p = 0;
    while ((p = xml.find("<text", p)) != std::string::npos) {
        size_t gt = xml.find('>', p); if (gt == std::string::npos) break;
        if (gt > p && xml[gt - 1] == '/') { p = gt + 1; continue; }
        size_t end = xml.find("</text>", gt + 1); if (end == std::string::npos) break;
        std::string t = xmlUnesc(xml.substr(gt + 1, end - gt - 1));
        while (!t.empty() && (t.front() == ' ' || t.front() == '\r' || t.front() == '\n')) t.erase(t.begin());
        while (!t.empty() && (t.back() == ' ' || t.back() == '\r' || t.back() == '\n')) t.pop_back();
        if (!t.empty()) texts.push_back(t);
        p = end + 7;
    }
    if (!texts.empty()) title = W16(texts[0]);
    for (size_t i = 1; i < texts.size(); i++) { if (!body.empty()) body += L" · "; body += W16(texts[i]); }
}
static std::wstring friendlyApp(const std::string& id) {
    std::string lo = id; for (char& c : lo) c = (char)tolower((unsigned char)c);
    if (lo.find("telegram") != std::string::npos) return L"Telegram";
    if (lo.find("discord") != std::string::npos) return L"Discord";
    if (lo.find("steam") != std::string::npos) return L"Steam";
    if (lo.find("whatsapp") != std::string::npos) return L"WhatsApp";
    if (lo.find("msedge") != std::string::npos || lo.find("edge") != std::string::npos) return L"Edge";
    if (lo.find("chrome") != std::string::npos) return L"Chrome";
    if (lo.find("defender") != std::string::npos || lo.find("security") != std::string::npos) return TR(L"Security", L"Безопасность");
    if (lo.find("usb") != std::string::npos) return L"USB";
    if (lo.find("lowdisk") != std::string::npos) return TR(L"Storage", L"Память");
    if (lo.find("cerrophone") != std::string::npos) return L"__CERROPHONE__";
    // Обрезаем путь или AUMID до читаемого имени
    size_t s = id.find_last_of("\\!/");
    std::string nm = s == std::string::npos ? id : id.substr(s + 1);
    size_t dot = nm.find('.'); if (dot != std::string::npos && nm.size() > 18) nm = nm.substr(0, dot);
    return nm.empty() ? L"Windows" : W16(nm);
}
struct Poll {
    long long lastId = -1;
    ULONGLONG lastSig = 0;
    std::wstring dbPath, tmpPath;
    void setup() {
        wchar_t la[MAX_PATH] = {}, tp[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, la)))
            dbPath = std::wstring(la) + L"\\Microsoft\\Windows\\Notifications\\wpndatabase.db";
        GetTempPathW(MAX_PATH, tp);
        tmpPath = std::wstring(tp) + L"cerrobar_wpn.db";
    }
    ULONGLONG sig() const {
        ULONGLONG r = 0;
        for (PCWSTR suf : { L"", L"-wal" }) {
            WIN32_FILE_ATTRIBUTE_DATA a = {};
            if (GetFileAttributesExW((dbPath + suf).c_str(), GetFileExInfoStandard, &a))
                r ^= ((ULONGLONG)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime) ^ ((ULONGLONG)a.nFileSizeLow << 17);
        }
        return r;
    }
    void tick(HWND target) {
        if (dbPath.empty() || !init()) return;
        ULONGLONG sg = sig();
        if (lastId >= 0 && sg == lastSig) return;
        lastSig = sg;
        if (!CopyFileW(dbPath.c_str(), tmpPath.c_str(), FALSE)) return;
        CopyFileW((dbPath + L"-wal").c_str(), (tmpPath + L"-wal").c_str(), FALSE);
        CopyFileW((dbPath + L"-shm").c_str(), (tmpPath + L"-shm").c_str(), FALSE);
        void* db = nullptr;
        if (s_open(U8(tmpPath).c_str(), &db, 1 /* SQLITE_OPEN_READONLY */, nullptr) == 0 && db) {
            void* st = nullptr;
            if (lastId < 0) {
                if (s_prep(db, "SELECT COALESCE(MAX(Id),0) FROM Notification WHERE Type='toast'", -1, &st, nullptr) == 0 && st) {
                    if (s_step(st) == 100) lastId = s_i64(st, 0);
                    s_fin(st);
                }
                if (lastId < 0) lastId = 0;
            } else {
                std::string sql = "SELECT n.Id, COALESCE(h.PrimaryId,''), n.Payload FROM Notification n LEFT JOIN NotificationHandler h ON n.HandlerId=h.RecordId WHERE n.Type='toast' AND n.Id>" + std::to_string(lastId) + " ORDER BY n.Id ASC LIMIT 8";
                if (s_prep(db, sql.c_str(), -1, &st, nullptr) == 0 && st) {
                    while (s_step(st) == 100) {
                        long long id = s_i64(st, 0); if (id > lastId) lastId = id;
                        const char* pid = (const char*)s_txt(st, 1); std::string handler = pid ? pid : "";
                        const void* bl = s_blob(st, 2); int nb = s_bytes(st, 2);
                        if (!bl || nb <= 0) continue;
                        std::string xml((const char*)bl, nb);
                        if (xml.find("CerroPhone") != std::string::npos) continue; // уже пришло напрямую
                        std::wstring app = friendlyApp(handler);
                        if (app == L"__CERROPHONE__") continue;
                        std::wstring title, body; parseToastXml(xml, title, body);
                        if (title.empty() && body.empty()) continue;
                        if (title.empty()) { title = app; }
                        std::wstring payload = L"kind=app\napp=" + app + L"\ntitle=" + title + L"\nbody=" + body;
                        std::string u = U8(payload);
                        COPYDATASTRUCT cd = { CD_NOTE, (DWORD)u.size(), (void*)u.data() };
                        SendMessageW(target, WM_COPYDATA, 0, (LPARAM)&cd);
                    }
                    s_fin(st);
                }
            }
            s_close(db);
        }
        DeleteFileW(tmpPath.c_str()); DeleteFileW((tmpPath + L"-wal").c_str()); DeleteFileW((tmpPath + L"-shm").c_str());
    }
};
}  // namespace wpn

// ---- рисование ----
static bool Hot(int id) { return g_hot == id; }
static void Reg(int id, const R& r) { g_zones.push_back({ id, r }); }
static int Hit(float x, float y) { for (int i = (int)g_zones.size() - 1; i >= 0; i--) if (g_zones[i].r.has(x, y)) return g_zones[i].id; return 0; }
static std::wstring Initials(const std::wstring& s) {
    std::wstring o; bool sp = true;
    for (wchar_t c : s) {
        if (iswspace(c)) { sp = true; continue; }
        if (sp && iswalpha(c)) { o += towupper(c); sp = false; if (o.size() >= 2) break; }
    }
    return o;
}
static void CircleBtn(int id, float cx, float cy, float rad, wchar_t glyph, C bg, C fg, float a, float gsz = 18) {
    R r = { cx - rad, cy - rad, rad * 2, rad * 2 }; Reg(id, r.in(-4));
    if (Hot(id)) rad *= 1 - .07f * g_hotS.x;
    K.disc(cx, cy, rad, fade(bg, a));
    K.glyph(glyph, cx, cy, gsz, fade(fg, a));
}
static void ChipBtn(int id, const R& q, const std::wstring& s, float a, bool prim = false) {
    Reg(id, q); R r = Hot(id) ? q.scaled(1 - .03f * g_hotS.x) : q;
    K.box(r, r.h / 2, prim ? fade(T1, a) : fade(White, (.09f + (Hot(id) ? .08f * g_hotS.x : 0)) * a));
    K.text(s, r.in(12, 0), Text, 13.5f, 600, fade(prim ? OnT : T1, a), Center);
}

static bool HasActive() { return g_call.st != CS_NONE || g_hasToast; }
static int CallSec() { return g_call.st == CS_TALK ? g_call.sec + std::max(0, (int)(now() - g_call.secAt)) : 0; }

// Расчёт желаемого размера карточки (в логических точках)
static void DesiredSize(float& cw, float& ch) {
    bool port = g_sh > g_sw;
    float maxW = std::min(port ? g_sw - 24 : 520.f, g_sw - 24);
    if (g_call.st == CS_RINGING) {
        cw = std::min(maxW, 470.f);
        ch = 96.f;
        if (g_replyOpen && !g_call.quick.empty()) ch += 14.f + std::min<int>((int)g_call.quick.size(), 4) * 44.f;
    } else if (g_call.st == CS_TALK || g_call.st == CS_DIALING) {
        if (!g_expanded) {
            cw = std::min(maxW, 420.f);
            ch = 58.f;
        } else {
            cw = std::min(maxW, 440.f);
            ch = 210.f + (g_dtmfOpen ? 196.f : 0.f);
        }
    } else if (g_hasToast) {
        cw = std::min(maxW, 460.f);
        ch = 84.f;
        if (g_toast.kind == L"sms" && g_toast.canReply) {
            if (g_replyOpen && !g_toast.quick.empty()) ch += 12.f + std::min<int>((int)g_toast.quick.size(), 4) * 42.f;
            else ch += 40.f; // быстрая строка «Ответить / Открыть»
        }
    } else {
        cw = 360.f; ch = 58.f;
    }
}

static void DrawCard(float cw, float ch, float a, float yOff) {
    g_zones.clear();
    R p = { (W - cw) / 2, 10 + yOff, cw, ch };
    float rad = (g_call.st == CS_TALK || g_call.st == CS_DIALING) && !g_expanded ? 29.f : 22.f;
    Reg(Z_CARD, p);
    // Мягкая тень + тёмная панель в стиле UEFI/CerroHub
    K.box(p.in(-2).mv(0, 3), rad + 2, fade(Black, .38f * a));
    K.box(p, rad, fade(hex(0x131316), .96f * a));
    K.ring(p.in(.5f), rad, fade(White, .12f * a));

    if (g_call.st == CS_RINGING) {
        float ax = p.x + 36, ay = p.y + 48;
        float pulse = .5f + .5f * (float)std::sin(g_pulse * 5.0);
        K.circle(ax, ay, 24 + 4 * pulse, fade(Green, (.25f + .35f * pulse) * a), 2.f);
        K.disc(ax, ay, 22, fade(S2, a));
        std::wstring ini = Initials(g_call.name);
        if (!ini.empty()) K.text(ini, { ax - 22, ay - 14, 44, 28 }, Display, 15, 600, fade(T1, a), Center);
        else K.glyph(0xE77B, ax, ay, 18, fade(T1, a));

        float bx = p.r() - 28;
        CircleBtn(Z_ANSWER, bx - 10, ay, 23, 0xE717, Green, White, a, 18);
        CircleBtn(Z_REPLY_TOGGLE, bx - 64, ay, 21, 0xE8BD, g_replyOpen ? T1 : fade(White, .11f), g_replyOpen ? OnT : T1, a, 16);
        CircleBtn(Z_DECLINE, bx - 118, ay, 23, 0xE778, Red, White, a, 18);

        float tx = p.x + 68, tw = (bx - 148) - tx;
        K.text(g_call.name.empty() ? TR(L"Incoming call", L"Входящий вызов") : g_call.name, { tx, p.y + 20, tw, 26 }, Display, 17, 600, fade(T1, a));
        std::wstring sub = std::wstring(TR(L"Incoming call", L"Входящий вызов")) + (!g_call.who.empty() && g_call.who != g_call.name ? L" · " + g_call.who : L"");
        K.text(sub, { tx, p.y + 48, tw, 20 }, Text, 12.5f, 400, fade(Green, .92f * a));

        if (g_replyOpen && !g_call.quick.empty()) {
            K.line(p.x + 16, p.y + 92, p.r() - 16, p.y + 92, fade(White, .08f * a));
            float ry = p.y + 102;
            int cnt = std::min<int>((int)g_call.quick.size(), 4);
            for (int i = 0; i < cnt; i++) {
                R qr = { p.x + 14, ry, p.w - 28, 38 };
                Reg(Z_QR + i, qr);
                K.box(qr, 12, fade(White, (.07f + (Hot(Z_QR + i) ? .09f * g_hotS.x : 0)) * a));
                K.text(g_call.quick[i], qr.in(12, 0), Text, 13.5f, 500, fade(T1, a));
                ry += 44;
            }
        }
    } else if (g_call.st == CS_TALK || g_call.st == CS_DIALING) {
        std::wstring tm = g_call.st == CS_TALK ? FmtTime(CallSec()) : TR(L"Calling…", L"Вызов…");
        if (!g_expanded) {
            float cy = p.y + 29;
            Reg(Z_TOGGLE, { p.x, p.y, p.w - 146, p.h });
            K.disc(p.x + 22, cy, 5, fade(Green, a));
            K.text(tm, { p.x + 34, cy - 12, 62, 24 }, Num, 15, 600, fade(Green, a));
            K.text(g_call.name, { p.x + 96, cy - 13, p.w - 246, 26 }, Text, 14.5f, 600, fade(T1, a));
            CircleBtn(Z_MUTE, p.r() - 120, cy, 18, g_call.mut ? 0xF781 : 0xE720, g_call.mut ? T1 : fade(White, .1f), g_call.mut ? OnT : T1, a, 15);
            CircleBtn(Z_SPK, p.r() - 76, cy, 18, 0xE767, g_call.spk ? T1 : fade(White, .1f), g_call.spk ? OnT : T1, a, 15);
            CircleBtn(Z_END, p.r() - 30, cy, 19, 0xE778, Red, White, a, 16);
        } else {
            // Заголовок
            float hy = p.y + 34;
            Reg(Z_TOGGLE, { p.x, p.y, p.w - 54, 62 });
            K.disc(p.x + 24, hy, 5.5f, fade(Green, a));
            K.text(g_call.name, { p.x + 40, p.y + 12, p.w - 110, 26 }, Display, 17, 600, fade(T1, a));
            std::wstring sub = tm + (g_call.noaudio ? std::wstring(L" · ") + TR(L"No call audio", L"Нет звука") : L"");
            K.text(sub, { p.x + 40, p.y + 38, p.w - 110, 20 }, Text, 13, 500, fade(g_call.noaudio ? Amber : Green, a));
            CircleBtn(Z_TOGGLE, p.r() - 28, hy, 17, 0xE70E, fade(White, .08f), T2, a, 13); // свернуть

            // 4 кнопки действий
            float by = p.y + 94, sp = (p.w - 40) / 4.f;
            auto actBtn = [&](int i, int id, wchar_t g, PCWSTR cap, bool on, bool danger = false) {
                float cx = p.x + 20 + sp * (i + .5f);
                C bg = danger ? Red : on ? T1 : fade(White, .1f);
                C fg = danger ? White : on ? OnT : T1;
                CircleBtn(id, cx, by, 23, g, bg, fg, a, 18);
                K.text(cap, { cx - sp / 2, by + 27, sp, 18 }, Text, 11.5f, 500, fade(T2, a), Center);
            };
            actBtn(0, Z_MUTE, g_call.mut ? 0xF781 : 0xE720, TR(L"Mute", L"Микрофон"), g_call.mut);
            actBtn(1, Z_SPK, 0xE767, TR(L"Speaker", L"Громкая"), g_call.spk);
            actBtn(2, Z_DTMF, 0xE75F, TR(L"Keypad", L"Набор"), g_dtmfOpen);
            actBtn(3, Z_OPEN, 0xE8A7, TR(L"Phone", L"Телефон"), false);

            // Громкость + красная кнопка завершения
            float vy = p.y + 166;
            K.glyph(0xE993, p.x + 26, vy, 15, fade(T2, a));
            g_volR = { p.x + 44, vy - 16, p.w - 128, 32 };
            Reg(Z_VOL, g_volR.in(-4));
            if (a > .5f) K.slider(g_volR, (g_call.vol - 1) / 9.f);
            CircleBtn(Z_END, p.r() - 36, vy, 23, 0xE778, Red, White, a, 18);

            if (g_dtmfOpen) {
                K.line(p.x + 18, p.y + 204, p.r() - 18, p.y + 204, fade(White, .08f * a));
                static const wchar_t* dtmf = L"123456789*0#";
                float kw = (p.w - 44 - 16) / 3.f, kh = 40;
                for (int i = 0; i < 12; i++) {
                    R kr = { p.x + 22 + (i % 3) * (kw + 8), p.y + 214 + (i / 3) * (kh + 6), kw, kh };
                    Reg(Z_KEY + i, kr);
                    K.box(kr, 12, fade(White, (.08f + (Hot(Z_KEY + i) ? .12f * g_hotS.x : 0)) * a));
                    K.text(std::wstring(1, dtmf[i]), kr, Display, 18, 600, fade(T1, a), Center);
                }
            }
        }
    } else if (g_hasToast) {
        wchar_t ic = g_toast.kind == L"sms" ? 0xE8BD : g_toast.kind == L"missed" ? 0xE778 : 0xEA8F;
        C icBg = g_toast.kind == L"missed" ? fade(Red, .2f) : fade(White, .1f);
        C icFg = g_toast.kind == L"missed" ? Red : T1;
        K.disc(p.x + 34, p.y + 40, 19, fade(icBg, a));
        K.glyph(ic, p.x + 34, p.y + 40, 16, fade(icFg, a));

        CircleBtn(Z_DISMISS, p.r() - 26, p.y + 28, 15, 0xE711, fade(White, .07f), T2, a, 11);

        float tx = p.x + 62, tw = p.w - 112;
        std::wstring hdr = g_toast.title.empty() ? g_toast.app : g_toast.title;
        K.text(hdr, { tx, p.y + 14, tw - 76, 22 }, Text, 14.5f, 600, fade(T1, a));
        if (!g_toast.app.empty() && g_toast.app != hdr)
            K.text(g_toast.app, { tx + tw - 78, p.y + 15, 78, 20 }, Text, 11.5f, 500, fade(T3, a), Right);
        K.text(g_toast.body, { tx, p.y + 39, tw, 24 }, Text, 13.5f, 400, fade(T2, a));

        if (g_toast.kind == L"sms" && g_toast.canReply) {
            if (!g_replyOpen) {
                float by = p.y + 76, bw = (p.w - 38) / 2.f;
                ChipBtn(Z_REPLY_TOGGLE, { p.x + 14, by, bw, 34 }, TR(L"Quick reply", L"Быстрый ответ"), a);
                ChipBtn(Z_OPEN, { p.x + 24 + bw, by, bw, 34 }, TR(L"Open", L"Открыть"), a, true);
            } else {
                K.line(p.x + 16, p.y + 76, p.r() - 16, p.y + 76, fade(White, .08f * a));
                float ry = p.y + 84;
                int cnt = std::min<int>((int)g_toast.quick.size(), 4);
                for (int i = 0; i < cnt; i++) {
                    R qr = { p.x + 14, ry, p.w - 28, 36 };
                    Reg(Z_QR + i, qr);
                    K.box(qr, 11, fade(White, (.07f + (Hot(Z_QR + i) ? .1f * g_hotS.x : 0)) * a));
                    K.text(g_toast.quick[i], qr.in(12, 0), Text, 13, 500, fade(T1, a));
                    ry += 42;
                }
            }
        }
    }
}

// ---- положение окна на экране (ниже счётчика CerroTemps, если он наверху посередине) ----
static R HudRect() {
    HWND h = FindWindowW(L"CerroTemps", nullptr); RECT r;
    return h && IsWindowVisible(h) && GetWindowRect(h, &r) ? R{ r.left / g_sc, r.top / g_sc, (r.right - r.left) / g_sc, (r.bottom - r.top) / g_sc } : R{};
}
static bool EnsureSurface(int pw, int ph) {
    if (pw == g_bw && ph == g_bh && g_bits) return true;
    g_bw = pw; g_bh = ph;
    if (!g_mem) g_mem = CreateCompatibleDC(nullptr);
    if (g_bmp) { SelectObject(g_mem, g_oldBmp); DeleteObject(g_bmp); g_bmp = nullptr; }
    BITMAPINFO b = {}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), pw, -ph, 1, 32, BI_RGB };
    g_bmp = CreateDIBSection(g_mem, &b, DIB_RGB_COLORS, (void**)&g_bits, nullptr, 0);
    if (!g_bmp) return false;
    g_oldBmp = SelectObject(g_mem, g_bmp);
    if (g_rt) g_rt->SetDpi(96 * g_sc, 96 * g_sc);
    return true;
}
static bool InitD2D() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d)) || !K.init()) return false;
    auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (FAILED(g_d2d->CreateDCRenderTarget(&p, &g_rt))) return false;
    K.attach(g_rt); return true;
}
static void Paint() {
    if (!g_wnd) return;
    float t = g_showS.x;
    if (t < .004f && !HasActive()) {
        if (IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_HIDE);
        g_dirty = false; return;
    }
    g_sc = GetDpiForWindow(g_wnd) / 96.f;
    g_sw = GetSystemMetrics(SM_CXSCREEN) / g_sc; g_sh = GetSystemMetrics(SM_CYSCREEN) / g_sc;
    float cw = 0, ch = 0; DesiredSize(cw, ch);
    W = cw + 24; H = ch + 28;
    int pw = std::max(16, (int)std::ceil(W * g_sc)), ph = std::max(16, (int)std::ceil(H * g_sc));
    if (!EnsureSurface(pw, ph)) return;

    float topY = g_sh > g_sw ? 44.f : 8.f; // в портрете - ниже выреза камеры
    R hud = HudRect();
    float cx0 = (g_sw - W) / 2, cx1 = cx0 + W;
    if (hud.w > 0 && hud.x < cx1 && hud.r() > cx0 && hud.y < topY + 60) topY = std::max(topY, hud.b() + 6);
    g_wx = (int)std::lround(cx0 * g_sc); g_wy = (int)std::lround(topY * g_sc);

    RECT rc = { 0, 0, pw, ph };
    if (SUCCEEDED(g_rt->BindDC(g_mem, &rc))) {
        g_rt->BeginDraw();
        g_rt->SetTransform(D2D1::Matrix3x2F::Identity());
        g_rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        float yOff = (1 - smooth(t)) * -(ch + 20) + std::min(0.f, g_dragY);
        DrawCard(cw, ch, smooth(t), yOff);
        if (g_rt->EndDraw() == D2DERR_RECREATE_TARGET) { K.detach(); g_rt->Release(); g_rt = nullptr; g_d2d->Release(); InitD2D(); g_bw = 0; return; }
    }
    POINT dst = { g_wx, g_wy }, src = { 0, 0 }; SIZE sz = { pw, ph };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_wnd, nullptr, &dst, &sz, g_mem, &src, 0, &bf, ULW_ALPHA);
    if (!IsWindowVisible(g_wnd)) ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    SetWindowPos(g_wnd, HWND_TOPMOST, g_wx, g_wy, pw, ph, SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOMOVE);
    g_dirty = false;
}

// ---- действия ----
static void DismissToast() { g_hasToast = false; g_replyOpen = false; g_dragY = 0; g_dirty = true; }
static void Act(int z) {
    if (z >= Z_KEY) {
        static const wchar_t* dtmf = L"123456789*0#";
        int i = z - Z_KEY; if (i >= 0 && i < 12) SendPhone(std::wstring(L"cmd=dtmf\nk=") + dtmf[i]);
        return;
    }
    if (z >= Z_QR) {
        int i = z - Z_QR;
        if (g_call.st == CS_RINGING && i < (int)g_call.quick.size()) {
            SendPhone(L"cmd=reply\ndecline=1\nwho=" + g_call.who + L"\ntext=" + g_call.quick[i]);
            g_replyOpen = false;
        } else if (g_hasToast && i < (int)g_toast.quick.size()) {
            SendPhone(L"cmd=reply\ndecline=0\nwho=" + g_toast.who + L"\ntext=" + g_toast.quick[i]);
            DismissToast();
        }
        return;
    }
    switch (z) {
    case Z_ANSWER: SendPhone(L"cmd=answer"); break;
    case Z_DECLINE: SendPhone(L"cmd=decline"); break;
    case Z_END: SendPhone(L"cmd=end"); break;
    case Z_MUTE: SendPhone(L"cmd=mute"); break;
    case Z_SPK: SendPhone(L"cmd=spk"); break;
    case Z_DTMF: g_dtmfOpen = !g_dtmfOpen; g_dirty = true; break;
    case Z_TOGGLE: g_expanded = !g_expanded; if (!g_expanded) g_dtmfOpen = false; g_dirty = true; break;
    case Z_REPLY_TOGGLE: g_replyOpen = !g_replyOpen; if (g_hasToast) g_toast.born = now(); g_dirty = true; break;
    case Z_OPEN:
        if (g_hasToast && g_toast.kind == L"sms") { SendPhone(L"cmd=open\nwho=" + g_toast.who); DismissToast(); }
        else { SendPhone(L"cmd=open"); g_expanded = false; g_dirty = true; }
        break;
    case Z_DISMISS:
        if (g_hasToast && g_toast.kind == L"sms" && !g_toast.who.empty()) SendPhone(L"cmd=read\nwho=" + g_toast.who);
        DismissToast();
        break;
    }
}
static void SlideVol(float x) {
    int v = std::clamp((int)std::lround(lerp(1.f, 10.f, sat((x - g_volR.x - 9) / std::max(1.f, g_volR.w - 18)))), 1, 10);
    if (v != g_call.vol) { g_call.vol = v; SendPhone(L"cmd=vol\nv=" + std::to_wstring(v)); g_dirty = true; }
}
static void Down(UINT32 id, float x, float y) {
    if (g_uiPtr) return;
    int z = Hit(x, y); if (!z) return;
    g_uiPtr = id; g_ui = z; g_hot = z; g_hotS.x = .4f; g_hotS.to = 1; g_uy = y; g_dragging = false;
    if (g_hasToast) g_toast.born = now();
    if (z == Z_VOL) SlideVol(x);
    g_dirty = true;
}
static void Move(UINT32 id, float x, float y) {
    if (id != g_uiPtr) return;
    if (g_ui == Z_VOL) { SlideVol(x); return; }
    if (!g_dragging && g_hasToast && g_call.st == CS_NONE && (y - g_uy) < -10) g_dragging = true;
    if (g_dragging) { g_dragY = std::min(0.f, y - g_uy); g_dirty = true; return; }
    int h = Hit(x, y) == g_ui ? g_ui : 0; if (h != g_hot) { g_hot = h; g_dirty = true; }
}
static void Up(UINT32 id, bool ok) {
    if (id != g_uiPtr) return;
    int z = g_ui; bool dr = g_dragging; g_uiPtr = 0; g_ui = 0; g_dragging = false;
    bool hit = ok && !dr && g_hot == z && z != Z_CARD && z != Z_VOL;
    g_hot = 0; g_hotS.to = 0;
    if (dr) { if (g_dragY < -28) DismissToast(); g_dragY = 0; g_dirty = true; return; }
    if (hit) Act(z);
    g_dirty = true;
}

static bool Step(float dt) {
    // Подача следующего уведомления из очереди, если звонка нет
    if (!g_hasToast && g_call.st == CS_NONE && !g_queue.empty()) {
        g_toast = g_queue.front(); g_queue.pop_front(); g_toast.born = now(); g_hasToast = true; g_replyOpen = false; g_dragY = 0; g_dirty = true;
    }
    if (g_hasToast && g_call.st == CS_NONE && !g_replyOpen && !g_uiPtr && now() - g_toast.born > g_toast.duration) {
        g_hasToast = false; g_dirty = true;
    }
    bool active = HasActive() && (g_call.st == CS_NONE || ShouldShowVisual(L"call", g_call.demo));
    g_showS.to = active ? 1.f : 0.f;
    bool m = false;
    m |= g_showS.step(dt, 22);
    m |= g_hotS.step(dt, 36);
    if (g_call.st == CS_RINGING) { g_pulse += dt; m = true; }
    static int lastSec = -1;
    if (g_call.st == CS_TALK) { int s = CallSec(); if (s != lastSec) { lastSec = s; g_dirty = true; } } else lastSec = -1;
    if (m) g_dirty = true;
    return m;
}

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COPYDATA) { HandleCopyData((HWND)w, (const COPYDATASTRUCT*)l); return 1; }
    POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    float x = (pt.x - g_wx) / g_sc, y = (pt.y - g_wy) / g_sc;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return Hit(x, y) ? HTCLIENT : HTTRANSPARENT;
    case WM_POINTERDOWN: Down(GET_POINTERID_WPARAM(w), x, y); return 0;
    case WM_POINTERUPDATE: if (IS_POINTER_INCONTACT_WPARAM(w)) Move(GET_POINTERID_WPARAM(w), x, y); return 0;
    case WM_POINTERUP: case WM_POINTERCAPTURECHANGED: Up(GET_POINTERID_WPARAM(w), m == WM_POINTERUP); return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED: g_dirty = true; return 0;
    case WM_TIMER:
        if (w == 1 && HasActive() && IsWindowVisible(h)) {
            SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            g_dirty = true;
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

#ifdef CUI_SHOT
#include "bar_shot.h"
#endif

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
#ifdef CUI_SHOT
    (void)inst; return Shots(cmd);
#else
    if (HWND o = FindWindowW(kBarClass, nullptr)) {
        if (cmd && !wcscmp(cmd, L"--quit")) PostMessageW(o, WM_CLOSE, 0, 0);
        return 0;
    }
    wchar_t ap[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, ap))) {
        g_dataDir = std::wstring(ap) + L"\\CerroHub"; CreateDirectoryW(g_dataDir.c_str(), nullptr);
        g_histFile = g_dataDir + L"\\notifications.tsv";
    }
    if (!InitD2D()) return 2;
    WNDCLASSW wc = {}; wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = kBarClass; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kBarClass, L"CerroBar", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, inst, nullptr);
    if (!g_wnd) return 1;
    if (auto fb = (BOOL(WINAPI*)(HWND, FEEDBACK_TYPE, DWORD, UINT32, const void*))(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowFeedbackSetting")) {
        BOOL off = FALSE; for (auto f : { FEEDBACK_TOUCH_CONTACTVISUALIZATION, FEEDBACK_TOUCH_TAP, FEEDBACK_TOUCH_DOUBLETAP, FEEDBACK_TOUCH_PRESSANDHOLD, FEEDBACK_TOUCH_RIGHTTAP }) fb(g_wnd, f, 0, sizeof(off), &off);
    }
    SetTimer(g_wnd, 1, 500, nullptr);
    // Фоновый поток опроса системных уведомлений Windows (раз в 1,2 с)
    HANDLE th = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
        HWND tgt = (HWND)p; wpn::Poll poll; poll.setup();
        for (;;) { poll.tick(tgt); Sleep(1200); }
        return 0;
    }, g_wnd, 0, nullptr);
    if (th) CloseHandle(th);

    MSG q; double last = now();
    for (;;) {
        while (PeekMessageW(&q, nullptr, 0, 0, PM_REMOVE)) { if (q.message == WM_QUIT) return 0; TranslateMessage(&q); DispatchMessageW(&q); }
        double t = now(); float dt = (float)std::clamp(t - last, .001, .034); last = t;
        bool anim = Step(dt);
        if (g_dirty) Paint();
        if (anim) { if (FAILED(DwmFlush())) Sleep(8); }
        else { WaitMessage(); last = now() - .008; }
    }
#endif
}
