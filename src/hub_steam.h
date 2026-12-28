// hub_steam.h - Steam внутри WinDeck/CerroHub: вход по QR-коду или паролю через Steam3 CM WebSocket,
// список игр, размер до загрузки, нативная фоновая установка через ARM64 DepotDownloader (без UI Steam) и тихий запуск игр.
// Ключ сеанса лежит в steam.dat, зашифрован Windows (DPAPI): прочесть его может только эта учётная запись на этом устройстве.
#pragma once
#include <winhttp.h>
#include <dpapi.h>
#include <wintrust.h>
#include <softpub.h>
#include <unordered_map>
#include <set>
#include <deque>
#include "qr.h"
#include "inflate.h"

namespace steam {
// ---- сеть (HTTP + потоковая загрузка файлов) ----
struct Reply { int code = 0, er = 0; std::string body; };
inline bool useSysProxy() {
    DWORD px = 0, pn = 4;
    return !RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings", L"ProxyEnable", RRF_RT_REG_DWORD, nullptr, &px, &pn) && px != 0;
}
inline Reply httpOnce(PCWSTR host, const std::wstring& path, const std::string* post) {
    Reply r;
    HINTERNET s = WinHttpOpen(L"Mozilla/5.0", useSysProxy() ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    if (!s) return r;
    WinHttpSetTimeouts(s, 6000, 6000, 10000, 20000);
    HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (c) {
        HINTERNET q = WinHttpOpenRequest(c, post ? L"POST" : L"GET", path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
        if (q && WinHttpSendRequest(q, post ? L"Content-Type: application/x-www-form-urlencoded" : nullptr, post ? -1L : 0, post ? (void*)post->data() : nullptr, post ? (DWORD)post->size() : 0, post ? (DWORD)post->size() : 0, 0) && WinHttpReceiveResponse(q, nullptr)) {
            DWORD v = 0, n = sizeof(v); WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &v, &n, nullptr); r.code = v;
            wchar_t e[32] = {}; n = sizeof(e); if (WinHttpQueryHeaders(q, WINHTTP_QUERY_CUSTOM, L"x-eresult", e, &n, nullptr)) r.er = _wtoi(e);
            char b[16384]; DWORD g = 0; while (WinHttpReadData(q, b, sizeof(b), &g) && g && r.body.size() < (64u << 20)) r.body.append(b, g);
        }
        if (q) WinHttpCloseHandle(q);
        WinHttpCloseHandle(c);
    }
    WinHttpCloseHandle(s);
    return r;
}
inline Reply http(PCWSTR host, const std::wstring& path, const std::string* post = nullptr) {
    Reply r;
    for (int a = 0; a < 3; a++) {
        r = httpOnce(host, path, post);
        if (r.code > 0 && r.code < 500) return r;
        if (a < 2) Sleep(350 * (a + 1));
    }
    return r;
}
inline bool httpDownload(PCWSTR host, const std::wstring& path, const std::wstring& outFile, uint64_t minBytes = 100000) {
    for (int a = 0; a < 2; a++) {
        HINTERNET s = WinHttpOpen(L"Mozilla/5.0", useSysProxy() ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
        if (!s) return false;
        WinHttpSetTimeouts(s, 10000, 10000, 15000, 60000);
        DWORD rp = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(s, WINHTTP_OPTION_REDIRECT_POLICY, &rp, sizeof(rp));
        bool ok = false;
        HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (c) {
            HINTERNET q = WinHttpOpenRequest(c, L"GET", path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
            if (q && WinHttpSendRequest(q, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr)) {
                DWORD code = 0, n = sizeof(code);
                WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
                if (code == 200) {
                    std::wstring tmp = outFile + L".part";
                    HANDLE hf = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (hf != INVALID_HANDLE_VALUE) {
                        char b[32768]; DWORD g = 0, wr = 0; uint64_t tot = 0; bool wOk = true;
                        while (WinHttpReadData(q, b, sizeof(b), &g) && g) {
                            if (!WriteFile(hf, b, g, &wr, nullptr) || wr != g) { wOk = false; break; }
                            tot += g;
                        }
                        CloseHandle(hf);
                        if (wOk && tot >= minBytes) ok = MoveFileExW(tmp.c_str(), outFile.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
                        if (!ok) DeleteFileW(tmp.c_str());
                    }
                }
            }
            if (q) WinHttpCloseHandle(q);
            WinHttpCloseHandle(c);
        }
        WinHttpCloseHandle(s);
        if (ok) return true;
        Sleep(500);
    }
    return false;
}

inline std::string b64(const std::string& s) { static const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; for (size_t i = 0; i < s.size(); i += 3) { uint32_t v = (uint8_t)s[i] << 16 | (i + 1 < s.size() ? (uint8_t)s[i + 1] << 8 : 0) | (i + 2 < s.size() ? (uint8_t)s[i + 2] : 0); o += a[v >> 18]; o += a[v >> 12 & 63]; o += i + 1 < s.size() ? a[v >> 6 & 63] : '='; o += i + 2 < s.size() ? a[v & 63] : '='; } return o; }
inline std::string unb64(const std::string& s) { std::string o; uint32_t v = 0; int n = 0; for (char c : s) { int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1; if (d < 0) continue; v = v << 6 | d; n += 6; if (n >= 8) { n -= 8; o += (char)(v >> n & 255); } } return o; }
inline std::string esc(const std::string& s) { std::string o; char b[4]; for (uint8_t c : s) if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c; else { sprintf(b, "%%%02X", c); o += b; } return o; }
inline std::wstring fmtBytes(uint64_t b) {
    wchar_t s[48];
    if (b >= 100ull << 30) swprintf(s, 48, L"%llu %ls", (unsigned long long)((b + (1ull << 29)) >> 30), TR(L"GB", L"ГБ"));
    else if (b >= 1ull << 30) swprintf(s, 48, L"%.1f %ls", b / 1073741824.0, TR(L"GB", L"ГБ"));
    else if (b >= 1ull << 20) swprintf(s, 48, L"%llu %ls", (unsigned long long)((b + (1 << 19)) >> 20), TR(L"MB", L"МБ"));
    else swprintf(s, 48, L"%llu %ls", (unsigned long long)std::max<uint64_t>(1, b >> 10), TR(L"KB", L"КБ"));
    return s;
}

// ---- protobuf ----
struct Pb {
    std::string s;
    void vi(uint64_t v) { do { uint8_t b = v & 127; v >>= 7; s += (char)(b | (v ? 128 : 0)); } while (v); }
    Pb& i(int f, uint64_t v) { vi((uint64_t)f << 3); vi(v); return *this; }
    Pb& b(int f, const std::string& v) { vi((uint64_t)f << 3 | 2); vi(v.size()); s += v; return *this; }
    Pb& x(int f, uint64_t v) { vi((uint64_t)f << 3 | 1); s.append((char*)&v, 8); return *this; }
};
struct Fld { int f; uint64_t v; std::string s; };
inline std::vector<Fld> dec(const std::string& b) {
    std::vector<Fld> o; size_t i = 0; auto rd = [&] { uint64_t v = 0; int k = 0; while (i < b.size()) { uint8_t c = b[i++]; if (k < 64) v |= (uint64_t)(c & 127) << k; k += 7; if (c < 128) break; } return v; };
    while (i < b.size()) { uint64_t t = rd(); Fld q = { (int)(t >> 3), 0, "" }; int w = t & 7; if (w == 0) q.v = rd(); else if (w == 1 || w == 5) { size_t n = w == 1 ? 8 : 4; if (i + n > b.size()) break; q.s = b.substr(i, n); memcpy(&q.v, q.s.data(), n); i += n; } else if (w == 2) { uint64_t n = rd(); if (n > b.size() - i) break; q.s = b.substr(i, n); i += n; } else break; o.push_back(q); } return o;
}
inline const Fld* get(const std::vector<Fld>& v, int f) { for (auto& x : v) if (x.f == f) return &x; return nullptr; }
inline Reply callHttp(PCSTR m, const Pb& p, bool viaGet = false) { std::string q = "input_protobuf_encoded=" + esc(b64(p.s)), u = std::string("/IAuthenticationService/") + m + "/v1"; if (viaGet) u += "?" + q; return http(L"api.steampowered.com", std::wstring(u.begin(), u.end()), viaGet ? nullptr : &q); }

// ---- Steam3 CM WebSocket (родной клиентский протокол Valve — для входа SteamClient и продления токенов) ----
inline std::vector<std::pair<std::wstring, int>> fetchCmServers() {
    static std::mutex cmMx;
    static std::vector<std::pair<std::wstring, int>> cached;
    static uint64_t cachedAt = 0;
    {
        std::lock_guard<std::mutex> l(cmMx);
        if (!cached.empty() && GetTickCount64() - cachedAt < 300000) return cached;
    }
    auto r = http(L"api.steampowered.com", L"/ISteamDirectory/GetCMListForConnect/v1/?cmtype=websockets&realm=steamglobal&maxcount=10");
    std::vector<std::pair<std::wstring, int>> out;
    if (r.code == 200) {
        size_t p = 0;
        while ((p = r.body.find("\"endpoint\"", p)) != std::string::npos) {
            size_t q1 = r.body.find('"', p + 10); if (q1 == std::string::npos) break;
            size_t q2 = r.body.find('"', q1 + 1); if (q2 == std::string::npos) break;
            std::string ep = r.body.substr(q1 + 1, q2 - q1 - 1);
            size_t col = ep.rfind(':');
            if (col != std::string::npos) {
                std::string host = ep.substr(0, col);
                int port = atoi(ep.c_str() + col + 1);
                if (!host.empty() && port > 0 && port < 65536) out.push_back({ std::wstring(host.begin(), host.end()), port });
            }
            p = q2 + 1;
        }
    }
    if (!out.empty()) {
        std::lock_guard<std::mutex> l(cmMx);
        cached = out; cachedAt = GetTickCount64();
    }
    return out;
}

struct CmMsg { uint32_t emsg = 0; std::vector<Fld> hdr; std::string body; };
struct Cm {
    HINTERNET ses = nullptr, con = nullptr, ws = nullptr;
    uint64_t jobSeq = 100, steamId = 0, sessId = 0;
    std::deque<CmMsg> q;

    ~Cm() { close(); }
    void close() {
        if (ws) { WinHttpWebSocketClose(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0); WinHttpCloseHandle(ws); ws = nullptr; }
        if (con) { WinHttpCloseHandle(con); con = nullptr; }
        if (ses) { WinHttpCloseHandle(ses); ses = nullptr; }
        q.clear(); sessId = 0;
    }
    bool connected() const { return ws != nullptr; }

    bool connect() {
        close();
        auto list = fetchCmServers();
        if (list.empty()) return false;
        size_t tries = std::min<size_t>(list.size(), 4);
        for (size_t i = 0; i < tries; i++) {
            ses = WinHttpOpen(L"Valve/Steam HTTP Client 1.0", useSysProxy() ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
            if (!ses) continue;
            WinHttpSetTimeouts(ses, 6000, 6000, 10000, 12000);
            con = WinHttpConnect(ses, list[i].first.c_str(), (INTERNET_PORT)list[i].second, 0);
            if (!con) { close(); continue; }
            HINTERNET req = WinHttpOpenRequest(con, L"GET", L"/cmsocket/", nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
            bool up = false;
            if (req) {
                WinHttpSetOption(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0);
                if (WinHttpSendRequest(req, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
                    ws = WinHttpWebSocketCompleteUpgrade(req, 0);
                    up = (ws != nullptr);
                }
                WinHttpCloseHandle(req);
            }
            if (!up) { close(); continue; }
            // ClientHello (9805)
            Pb hi; hi.i(1, 65580);
            if (!send(9805, "", hi.s)) { close(); continue; }
            return true;
        }
        return false;
    }

    bool send(uint32_t emsg, const std::string& hdr, const std::string& body) {
        if (!ws) return false;
        std::string pkt;
        pkt.reserve(8 + hdr.size() + body.size());
        uint32_t m = emsg | 0x80000000u, hl = (uint32_t)hdr.size();
        pkt.append((char*)&m, 4);
        pkt.append((char*)&hl, 4);
        pkt += hdr;
        pkt += body;
        return WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, (void*)pkt.data(), (DWORD)pkt.size()) == NO_ERROR;
    }

    void pushPacket(const char* data, size_t len) {
        if (len < 8) return;
        uint32_t raw = 0, hlen = 0;
        memcpy(&raw, data, 4); memcpy(&hlen, data + 4, 4);
        if ((raw & 0x80000000u) == 0 || 8ull + hlen > len) return;
        uint32_t emsg = raw & 0x7FFFFFFFu;
        std::string hs(data + 8, hlen);
        std::string bs(data + 8 + hlen, len - 8 - hlen);
        if (emsg == 1) {  // EMsg.Multi
            auto mf = dec(bs);
            auto* fu = get(mf, 1);
            auto* fb = get(mf, 2);
            if (!fb) return;
            std::string rawMulti;
            if (fu && fu->v > 0) {
                if (!infl::gunzip(fb->s, rawMulti)) return;
            } else {
                rawMulti = fb->s;
            }
            size_t off = 0;
            while (off + 4 <= rawMulti.size()) {
                uint32_t n = 0; memcpy(&n, rawMulti.data() + off, 4); off += 4;
                if (off + n > rawMulti.size()) break;
                pushPacket(rawMulti.data() + off, n);
                off += n;
            }
            return;
        }
        CmMsg msg;
        msg.emsg = emsg;
        msg.hdr = dec(hs);
        msg.body = std::move(bs);
        if (auto* s = get(msg.hdr, 2)) if (s->v) sessId = s->v;
        if (auto* u = get(msg.hdr, 1)) if (u->v && (u->v & 0xFFFFFFFFull)) steamId = u->v;
        q.push_back(std::move(msg));
    }

    bool recv(CmMsg& out) {
        while (q.empty()) {
            if (!ws) return false;
            std::string pkt;
            char buf[32768];
            for (;;) {
                DWORD got = 0; WINHTTP_WEB_SOCKET_BUFFER_TYPE bt = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
                DWORD err = WinHttpWebSocketReceive(ws, buf, sizeof(buf), &got, &bt);
                if (err != NO_ERROR || bt == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) { close(); return false; }
                if (got && pkt.size() + got < (16u << 20)) pkt.append(buf, got);
                if (bt == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE || bt == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) break;
            }
            pushPacket(pkt.data(), pkt.size());
        }
        out = std::move(q.front());
        q.pop_front();
        return true;
    }

    int logon(const std::string& user, const std::string& refreshToken) {
        if (!ws && !connect()) return 0;
        Pb hdr; hdr.x(1, 0x0110000100000000ULL).i(2, 0);
        Pb body; body.i(1, 65580).i(7, 20).i(8, 1).b(50, user).b(108, refreshToken);
        if (!send(5514, hdr.s, body.s)) { close(); return 0; }
        CmMsg m;
        for (int i = 0; i < 20 && recv(m); i++) {
            if (m.emsg == 751) {  // ClientLogOnResponse
                auto f = dec(m.body);
                auto* er = get(f, 1);
                return er ? (int)er->v : 2;
            }
        }
        return 0;
    }

    Reply rpc(PCSTR method, const Pb& body, bool authed) {
        Reply r;
        if (!ws && !connect()) return r;
        uint64_t jid = ++jobSeq;
        Pb hdr;
        if (authed) hdr.x(1, steamId).i(2, sessId);
        hdr.x(10, jid).b(12, std::string("Authentication.") + method + "#1");
        if (!send(authed ? 151u : 9804u, hdr.s, body.s)) { close(); return r; }
        CmMsg m;
        for (int i = 0; i < 30 && recv(m); i++) {
            if (m.emsg == 147) {  // ServiceMethodResponse
                auto* jt = get(m.hdr, 11);
                if (jt && jt->v == jid) {
                    auto* er = get(m.hdr, 13);
                    r.code = 200;
                    r.er = er ? (int)er->v : 1;
                    r.body = std::move(m.body);
                    return r;
                }
            }
        }
        return r;
    }
};

// ---- состояние: пишет рабочий поток, читает интерфейс ----
enum State { OUT_, QR, PASS, CODE, IN_ };
struct Game { uint32_t id = 0; std::wstring name; int mins = 0; int64_t last = 0; };
struct DlInfo { uint32_t app = 0; std::wstring title, stage, err; int pct = -1; uint64_t downB = 0, totalB = 0; bool active = false; };
static std::mutex g_mx; static State g_st = OUT_; static std::string g_url; static std::wstring g_err, g_name, g_note; static std::string g_refresh, g_access; static uint64_t g_id = 0; static std::vector<Game> g_games; static volatile long g_gen = 0; static bool g_busy = false, g_fresh = false, g_mail = false; static double g_gameAt = -1e9;
static uint64_t g_client = 0, g_sid = 0; static std::string g_req; static std::wstring g_file, g_cmdDir, g_depotDir, g_gamesDir, g_sizeFile; static HWND g_to; static UINT g_msg;
static DlInfo g_dl; static HANDLE g_dlProc = nullptr;
static std::unordered_map<uint32_t, uint64_t> g_sizes; static std::set<uint32_t> g_sizeAsked;

inline void poke() { if (g_to) PostMessageW(g_to, g_msg, 0, 0); }
inline void fail(PCWSTR en, PCWSTR ru, State s) { { std::lock_guard<std::mutex> l(g_mx); g_err = TR(en, ru); g_st = s; g_busy = false; } poke(); }
inline std::string narrow(const std::wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string o(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n, nullptr, nullptr); return o; }
inline std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring o(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n); return o; }

inline void store() {
    std::string s;
    { std::lock_guard<std::mutex> l(g_mx); s = std::to_string(g_id) + "\n" + narrow(g_name) + "\n" + g_refresh + "\n" + g_access + "\n"; }
    DATA_BLOB i = { (DWORD)s.size(), (BYTE*)s.data() }, o = {};
    if (CryptProtectData(&i, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o)) {
        opt::spit(g_file, std::string((char*)o.pbData, o.cbData));
        LocalFree(o.pbData);
    }
    SecureZeroMemory(&s[0], s.size());
}
inline bool restore() {
    std::string s = opt::slurp(g_file); if (s.empty()) return false;
    DATA_BLOB i = { (DWORD)s.size(), (BYTE*)s.data() }, o = {};
    if (!CryptUnprotectData(&i, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o)) return false;
    std::string t((char*)o.pbData, o.cbData); LocalFree(o.pbData);
    size_t a = t.find('\n'), b = a == std::string::npos ? std::string::npos : t.find('\n', a + 1), c = b == std::string::npos ? std::string::npos : t.find('\n', b + 1);
    if (c == std::string::npos) return false;
    size_t d = t.find('\n', c + 1);
    std::lock_guard<std::mutex> l(g_mx);
    g_id = _strtoui64(t.c_str(), nullptr, 10);
    g_name = wide(t.substr(a + 1, b - a - 1));
    g_refresh = t.substr(b + 1, c - b - 1);
    g_access = (d != std::string::npos && d > c + 1) ? t.substr(c + 1, d - c - 1) : "";
    g_st = IN_;
    return true;
}

// ---- кэш размеров игр до скачивания (store.steampowered.com/api/appdetails) ----
inline void loadSizes() {
    if (g_sizeFile.empty()) return;
    std::string s = opt::slurp(g_sizeFile); size_t i = 0;
    std::lock_guard<std::mutex> l(g_mx);
    while (i < s.size()) {
        size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size();
        uint32_t id = 0; unsigned long long sz = 0;
        if (sscanf(s.c_str() + i, "%u %llu", &id, &sz) == 2 && id && sz) g_sizes[id] = (uint64_t)sz;
        i = e + 1;
    }
}
inline void saveSizes() {
    if (g_sizeFile.empty()) return;
    std::string out;
    { std::lock_guard<std::mutex> l(g_mx); for (auto& kv : g_sizes) out += std::to_string(kv.first) + " " + std::to_string(kv.second) + "\n"; }
    opt::spit(g_sizeFile, out);
}
inline uint64_t sizeOf(uint32_t app) {
    std::lock_guard<std::mutex> l(g_mx);
    auto it = g_sizes.find(app); return it == g_sizes.end() ? 0 : it->second;
}
inline uint64_t parseReqStorage(const std::string& body) {
    size_t req = body.find("\"pc_requirements\"");
    std::string sub = req != std::string::npos ? body.substr(req, std::min<size_t>(8192, body.size() - req)) : body;
    std::string lo = sub; for (auto& c : lo) c = (char)tolower((uint8_t)c);
    static const char* keys[] = { "storage:", "hard drive:", "hard disk space:", "disk space:", "hard disk:", "available space" };
    for (auto* k : keys) {
        size_t p = lo.find(k);
        while (p != std::string::npos) {
            size_t start = (!strcmp(k, "available space") && p > 24) ? p - 24 : p + strlen(k);
            size_t end = std::min(lo.size(), p + 140);
            bool inTag = false;
            for (size_t i = start; i < end; i++) {
                if (lo[i] == '<') { inTag = true; continue; }
                if (lo[i] == '>') { inTag = false; continue; }
                if (inTag) continue;
                if (isdigit((uint8_t)lo[i])) {
                    char* np = nullptr; double v = strtod(lo.c_str() + i, &np);
                    size_t j = (size_t)(np - lo.c_str());
                    while (j < end && (lo[j] == ' ' || lo[j] == '\t' || lo[j] == '~')) j++;
                    if (v > 0 && j + 1 < end) {
                        if (lo[j] == 't' && lo[j + 1] == 'b') return (uint64_t)(v * 1099511627776.0);
                        if ((lo[j] == 'g' && lo[j + 1] == 'b') || !strncmp(lo.c_str() + j, "gigabyte", 8)) return (uint64_t)(v * 1073741824.0);
                        if ((lo[j] == 'm' && lo[j + 1] == 'b') || !strncmp(lo.c_str() + j, "megabyte", 8)) return (uint64_t)(v * 1048576.0);
                    }
                    break;
                }
            }
            p = lo.find(k, p + 4);
        }
    }
    return 0;
}
inline void requestSize(uint32_t app) {
    if (!app) return;
    { std::lock_guard<std::mutex> l(g_mx); if (g_sizes.count(app) || !g_sizeAsked.insert(app).second) return; }
    sys::bg([app] {
        auto r = http(L"store.steampowered.com", L"/api/appdetails?appids=" + std::to_wstring(app) + L"&cc=us&l=english");
        uint64_t sz = r.code == 200 ? parseReqStorage(r.body) : 0;
        if (sz > 0) { { std::lock_guard<std::mutex> l(g_mx); g_sizes[app] = sz; } saveSizes(); poke(); }
    });
}

// ---- список игр ----
inline std::string jstr(const std::string& s, size_t& i) { std::string o; for (i++; i < s.size() && s[i] != '"'; i++) { if (s[i] != '\\') { o += s[i]; continue; } char c = s[++i]; if (c == 'u' && i + 4 < s.size()) { auto h4 = [&](size_t p) { return (unsigned)strtoul(s.substr(p, 4).c_str(), nullptr, 16); }; unsigned u = h4(i + 1); i += 4; std::wstring w(1, (wchar_t)u); if (u >= 0xD800 && u < 0xDC00 && i + 6 < s.size() && s[i + 1] == '\\') { w += (wchar_t)h4(i + 3); i += 6; } o += narrow(w); } else o += c == 'n' || c == 't' || c == 'r' ? ' ' : c; } return o; }
inline std::vector<Game> parseGames(const std::string& s) {
    std::vector<Game> o; size_t i = s.find("\"games\""); if (i == std::string::npos) return o; Game g; int depth = 0;
    for (i = s.find('[', i); i < s.size(); i++) { char c = s[i]; if (c == '{') { if (++depth == 1) g = Game(); } else if (c == '}') { if (--depth == 0 && g.id) o.push_back(g); } else if (c == ']' && !depth) break; else if (c == '"') { std::string k = jstr(s, i); size_t q = i + 1; while (q < s.size() && s[q] == ' ') q++; if (q >= s.size() || s[q] != ':') continue; q++; while (q < s.size() && s[q] == ' ') q++; if (s[q] == '"') { std::string v = jstr(s, q); i = q; if (depth == 1 && k == "name") g.name = wide(v); } else if (depth == 1) { long long v = atoll(s.c_str() + q); if (k == "appid") g.id = (uint32_t)v; else if (k == "playtime_forever") g.mins = (int)v; else if (k == "rtime_last_played") g.last = v; } } }
    return o;
}
inline bool renew() {
    std::string r, u; uint64_t id;
    { std::lock_guard<std::mutex> l(g_mx); r = g_refresh; u = narrow(g_name); id = g_id; }
    if (r.empty() || u.empty() || !id) return false;
    // С апреля 2025 Valve требует вызывать GenerateAccessTokenForApp для SteamClient-токена внутри авторизованного Steam3 CM WebSocket
    Cm cm;
    int er = cm.logon(u, r);
    if (er == 1) {
        Pb p; p.b(1, r).x(2, id);
        auto a = cm.rpc("GenerateAccessTokenForApp", p, true);
        if (a.er == 1) {
            if (auto* f = get(dec(a.body), 1)) if (!f->s.empty()) {
                { std::lock_guard<std::mutex> l(g_mx); g_access = f->s; }
                store();
                return true;
            }
        }
    } else if (er == 5 || er == 15 || er == 27 || er == 88) {
        // Сервер Steam3 явно отклонил refresh-токен (истёк, отозван или выдан старым HTTP-методом)
        DeleteFileW(g_file.c_str());
        std::lock_guard<std::mutex> l(g_mx);
        g_st = OUT_; g_refresh.clear(); g_access.clear();
        g_err = TR(L"Steam session expired. Sign in again", L"Сеанс Steam истёк. Войдите снова");
    }
    return false;
}
inline void library() {
    { std::lock_guard<std::mutex> l(g_mx); if (g_st != IN_ || g_busy) return; g_busy = true; } poke(); bool ok = false; std::vector<Game> v;
    for (int t = 0; t < 2 && !ok; t++) {
        std::string a; uint64_t id;
        { std::lock_guard<std::mutex> l(g_mx); a = g_access; id = g_id; }
        if (a.empty() || t) { if (!renew()) break; std::lock_guard<std::mutex> l(g_mx); a = g_access; }
        std::string u = "/IPlayerService/GetOwnedGames/v1/?format=json&include_appinfo=1&include_played_free_games=1&steamid=" + std::to_string(id) + "&access_token=" + esc(a);
        auto r = http(L"api.steampowered.com", std::wstring(u.begin(), u.end()));
        if (r.code == 200) { v = parseGames(r.body); ok = true; }
        else if (r.code != 401 && r.code != 403) break;
    }
    {
        std::lock_guard<std::mutex> l(g_mx);
        g_busy = false;
        if (ok) { g_games = v; g_fresh = true; g_gameAt = now(); g_err.clear(); }
        else if (g_st == IN_) g_err = TR(L"Couldn't reach Steam", L"Не удалось связаться со Steam");
    }
    poke();
}

// ---- вход через Steam3 CM WebSocket (даёт полноценный SteamClient refresh_token для CM и DepotDownloader) ----
inline Pb device() { Pb d; d.b(1, "WinDeck ARM64").i(2, 1).i(3, 20); return d; }
inline void accept(const std::vector<Fld>& f) {
    auto *r = get(f, 3), *a = get(f, 4), *n = get(f, 6);
    std::string pay = r->s; size_t d = pay.find('.');
    pay = d == std::string::npos ? "" : unb64(pay.substr(d + 1, pay.find('.', d + 1) - d - 1));
    size_t s = pay.find("\"sub\"");
    {
        std::lock_guard<std::mutex> l(g_mx);
        g_refresh = r->s;
        g_access = a ? a->s : "";
        if (n) g_name = wide(n->s);
        if (s != std::string::npos) g_id = _strtoui64(pay.c_str() + pay.find_first_of("0123456789", s + 5), nullptr, 10);
        g_st = IN_; g_busy = false; g_err.clear(); g_url.clear(); g_dl.err.clear();
    }
    store();
}
inline bool poll(Cm& cm, long gen, float step) {
    for (int miss = 0; g_gen == gen;) {
        for (int i = 0; i < (int)(step * 10) && g_gen == gen; i++) Sleep(100);
        if (g_gen != gen) return false;
        Pb p; { std::lock_guard<std::mutex> l(g_mx); p.i(1, g_client).b(2, g_req); }
        auto r = cm.rpc("PollAuthSessionStatus", p, false);
        if (!r.code && g_gen == gen) { cm.connect(); r = cm.rpc("PollAuthSessionStatus", p, false); }
        if (g_gen != gen) return false;
        if (!r.code) { if (++miss > 5) return false; continue; }
        if (r.er != 1) return false;
        miss = 0;
        auto f = dec(r.body);
        if (auto* t = get(f, 3)) if (!t->s.empty()) { accept(f); return true; }
        bool ch = false;
        {
            std::lock_guard<std::mutex> l(g_mx);
            if (auto* c = get(f, 1)) if (c->v) g_client = c->v;
            if (auto* u = get(f, 2)) if (!u->s.empty()) { g_url = u->s; ch = true; }
            if (auto* h = get(f, 5)) if (h->v && g_note.empty() && g_st == QR) { g_note = TR(L"Confirm the sign-in in the Steam app", L"Подтвердите вход в приложении Steam"); ch = true; }
        }
        if (ch) poke();
    }
    return false;
}
static void seed();
static bool seedDepot();
inline void done() { seed(); seedDepot(); poke(); library(); }
inline void qr() {
    long gen = InterlockedIncrement(&g_gen);
    { std::lock_guard<std::mutex> l(g_mx); g_st = QR; g_url.clear(); g_note.clear(); g_err.clear(); } poke();
    Cm cm;
    for (int i = 0; i < 20 && g_gen == gen; i++) {
        Pb p; p.b(1, "WinDeck ARM64").i(2, 1).b(3, device().s).b(4, "Client");
        auto r = cm.rpc("BeginAuthSessionViaQR", p, false);
        if (!r.code && g_gen == gen) { cm.connect(); r = cm.rpc("BeginAuthSessionViaQR", p, false); }
        auto f = dec(r.body); auto *c = get(f, 1), *u = get(f, 2), *q = get(f, 3), *t = get(f, 4);
        if (r.er != 1 || !c || !u || !q) {
            if (g_gen == gen) fail(L"Couldn't reach Steam. Check the internet", L"Не удалось связаться со Steam. Проверьте интернет", OUT_);
            return;
        }
        float step = 5; if (t && t->s.size() == 4) memcpy(&step, t->s.data(), 4);
        { std::lock_guard<std::mutex> l(g_mx); g_client = c->v; g_req = q->s; g_url = u->s; g_note.clear(); } poke();
        if (poll(cm, gen, std::clamp(step, 1.f, 10.f))) { done(); return; }
    }
    if (g_gen == gen) { { std::lock_guard<std::mutex> l(g_mx); g_st = OUT_; g_url.clear(); } poke(); }
}
inline std::string rsa(const std::string& mod, const std::string& ex, const std::string& t) {
    auto hex = [](std::string h) { if (h.size() & 1) h = "0" + h; std::string o; for (size_t i = 0; i < h.size(); i += 2) o += (char)strtoul(h.substr(i, 2).c_str(), nullptr, 16); return o; }; std::string m = hex(mod), e = hex(ex), o; BCRYPT_RSAKEY_BLOB h = { BCRYPT_RSAPUBLIC_MAGIC, (ULONG)m.size() * 8, (ULONG)e.size(), (ULONG)m.size(), 0, 0 }; std::string k((char*)&h, sizeof(h)); k += e + m; BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_KEY_HANDLE y = nullptr;
    if (!BCryptOpenAlgorithmProvider(&a, BCRYPT_RSA_ALGORITHM, nullptr, 0)) { if (!BCryptImportKeyPair(a, nullptr, BCRYPT_RSAPUBLIC_BLOB, &y, (PUCHAR)k.data(), (ULONG)k.size(), 0)) { ULONG n = 0; o.resize(m.size()); if (BCryptEncrypt(y, (PUCHAR)t.data(), (ULONG)t.size(), nullptr, nullptr, 0, (PUCHAR)&o[0], (ULONG)o.size(), &n, BCRYPT_PAD_PKCS1)) o.clear(); BCryptDestroyKey(y); } BCryptCloseAlgorithmProvider(a, 0); } return o;
}
inline void password(std::wstring user, std::wstring pass) {
    long gen = InterlockedIncrement(&g_gen);
    { std::lock_guard<std::mutex> l(g_mx); g_st = PASS; g_err.clear(); g_note = TR(L"Signing in…", L"Вход…"); g_busy = true; } poke();
    std::string u = narrow(user), w = narrow(pass); SecureZeroMemory(&pass[0], pass.size() * 2);
    Cm cm;
    Pb k; k.b(1, u); auto r = cm.rpc("GetPasswordRSAPublicKey", k, false);
    if (!r.code) r = callHttp("GetPasswordRSAPublicKey", k, true);
    auto f = dec(r.body); auto *m = get(f, 1), *e = get(f, 2), *t = get(f, 3);
    std::string c = r.er == 1 && m && e && t ? rsa(m->s, e->s, w) : "";
    if (!w.empty()) SecureZeroMemory(&w[0], w.size());
    if (c.empty()) { if (g_gen == gen) fail(L"Couldn't reach Steam. Check the internet", L"Не удалось связаться со Steam. Проверьте интернет", OUT_); return; }
    Pb p; p.b(1, "WinDeck ARM64").b(2, u).b(3, b64(c)).i(4, t->v).i(5, 1).i(6, 1).i(7, 1).b(8, "Client").b(9, device().s);
    r = cm.rpc("BeginAuthSessionViaCredentials", p, false);
    if (g_gen != gen) return;
    f = dec(r.body); auto *ci = get(f, 1), *q = get(f, 2), *iv = get(f, 3), *si = get(f, 5);
    if (r.er != 1 || !ci || !q) {
        if (r.er == 5) fail(L"Wrong account name or password", L"Неверный логин или пароль", OUT_);
        else if (r.er == 84 || r.er == 87) fail(L"Too many attempts. Try again later", L"Слишком много попыток. Попробуйте позже", OUT_);
        else fail(L"Steam refused the sign-in. Try the QR code", L"Steam отклонил вход. Попробуйте QR-код", OUT_);
        return;
    }
    bool code = false, mail = false, app = false;
    for (auto& x : f) if (x.f == 4) { auto a = dec(x.s); auto* y = get(a, 1); int v = y ? (int)y->v : 0; if (v == 2) code = mail = true; else if (v == 3) code = true; else if (v == 4) app = true; }
    float step = 5; if (iv && iv->s.size() == 4) memcpy(&step, iv->s.data(), 4);
    {
        std::lock_guard<std::mutex> l(g_mx);
        g_client = ci->v; g_req = q->s; g_sid = si ? si->v : 0; g_busy = false; g_mail = mail; g_st = code ? CODE : PASS;
        g_note = mail ? TR(L"Enter the code Steam sent to your email", L"Введите код, который Steam прислал на почту")
            : app && code ? TR(L"Confirm in the Steam app or enter the Steam Guard code", L"Подтвердите вход в приложении Steam или введите код Steam Guard")
            : code ? TR(L"Enter the Steam Guard code", L"Введите код Steam Guard")
            : app ? TR(L"Confirm the sign-in in the Steam app", L"Подтвердите вход в приложении Steam")
            : TR(L"Signing in…", L"Вход…");
    }
    poke();
    if (poll(cm, gen, code || app ? std::clamp(step, 1.f, 10.f) : .5f)) done();
    else if (g_gen == gen) fail(L"The sign-in has expired. Try again", L"Время входа вышло. Попробуйте ещё раз", OUT_);
}
inline void code(std::wstring c) {
    Pb p; { std::lock_guard<std::mutex> l(g_mx); p.i(1, g_client).x(2, g_sid).b(3, narrow(c)).i(4, g_mail ? 2 : 3); g_err.clear(); }
    Cm cm; auto r = cm.rpc("UpdateAuthSessionWithSteamGuardCode", p, false);
    if (!r.code) r = callHttp("UpdateAuthSessionWithSteamGuardCode", p, false);
    if (r.er != 1 && r.er != 29) { std::lock_guard<std::mutex> l(g_mx); g_err = TR(L"Wrong code. Try again", L"Неверный код. Попробуйте ещё раз"); }
    poke();
}
inline void cancel() { InterlockedIncrement(&g_gen); std::lock_guard<std::mutex> l(g_mx); if (g_st != IN_) g_st = OUT_; g_url.clear(); g_note.clear(); g_busy = false; }
inline void signOut() { InterlockedIncrement(&g_gen); DeleteFileW(g_file.c_str()); std::lock_guard<std::mutex> l(g_mx); g_st = OUT_; g_refresh.clear(); g_access.clear(); g_name.clear(); g_games.clear(); g_fresh = true; g_id = 0; g_err.clear(); g_dl.err.clear(); }

// ---- клиент Steam на устройстве (только если установлен; для загрузок и UI не требуется) ----
inline std::wstring dir() { wchar_t b[MAX_PATH] = {}; DWORD n = sizeof(b); if (!RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, b, &n) && b[0]) { for (wchar_t* c = b; *c; c++) if (*c == L'/') *c = L'\\'; if (opt::has(std::wstring(b) + L"\\steam.exe")) return b; } n = sizeof(b); if (!RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath", RRF_RT_REG_SZ, nullptr, b, &n) && opt::has(std::wstring(b) + L"\\steam.exe")) return b; return opt::has(L"C:\\Program Files (x86)\\Steam\\steam.exe") ? L"C:\\Program Files (x86)\\Steam" : L""; }
struct Vdf { std::string k, v; std::vector<Vdf> c; bool d = false; Vdf* sub(const std::string& n, bool make = true) { for (auto& x : c) if (!_stricmp(x.k.c_str(), n.c_str())) return &x; if (!make) return nullptr; Vdf q; q.k = n; q.d = true; c.push_back(q); return &c.back(); } void set(const std::string& n, const std::string& s) { Vdf* q = sub(n); q->d = false; q->v = s; } };
inline void vdfRead(const std::string& s, size_t& i, Vdf& to) { auto tok = [&](std::string& o) { for (;;) { while (i < s.size() && isspace((uint8_t)s[i])) i++; if (i + 1 < s.size() && s[i] == '/' && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') i++; continue; } break; } if (i >= s.size()) return 0; if (s[i] == '{' || s[i] == '}') return (int)s[i++]; o.clear(); if (s[i] == '"') { for (i++; i < s.size() && s[i] != '"'; i++) { if (s[i] == '\\' && i + 1 < s.size()) i++; o += s[i]; } i++; } else while (i < s.size() && !isspace((uint8_t)s[i])) o += s[i++]; return 1; }; for (;;) { Vdf n; int t = tok(n.k); if (t != 1) return; t = tok(n.v); if (t == '{') { n.d = true; vdfRead(s, i, n); } else if (t != 1) return; to.c.push_back(n); } }
inline void vdfWrite(const Vdf& n, int d, std::string& o) { auto q = [](const std::string& s) { std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') r += '\\'; r += c; } return r + "\""; }; for (auto& x : n.c) { o += std::string(d, '\t') + q(x.k); if (x.d) { o += "\n" + std::string(d, '\t') + "{\n"; vdfWrite(x, d + 1, o); o += std::string(d, '\t') + "}\n"; } else o += "\t\t" + q(x.v) + "\n"; } }
inline Vdf vdfLoad(const std::wstring& p) { Vdf r; std::string s = opt::slurp(p); size_t i = 0; vdfRead(s, i, r); return r; }
inline void vdfSave(const std::wstring& p, const Vdf& r) { std::string s; vdfWrite(r, 0, s); opt::spit(p, s); }

inline void seedAt(const std::wstring& targetDir, bool skipIfSteamRunning) {
    std::string u, t; uint64_t id; { std::lock_guard<std::mutex> l(g_mx); u = narrow(g_name); t = g_refresh; id = g_id; }
    if (targetDir.empty() || u.empty() || t.empty() || !id || (skipIfSteamRunning && sys::running(L"steam.exe"))) return;
    wchar_t a[MAX_PATH] = {}; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, a))) return;
    uint32_t c = ~0u; for (uint8_t b : u) { c ^= b; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); } c = ~c; char key[16]; sprintf(key, "%x1", c);
    std::string h;
    DATA_BLOB i = { (DWORD)t.size(), (BYTE*)t.data() }, e = { (DWORD)u.size(), (BYTE*)u.data() }, o = {};
    if (CryptProtectData(&i, L"BObfuscateBuffer", &e, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o)) {
        char b[4]; for (DWORD k = 0; k < o.cbData; k++) { sprintf(b, "%02x", o.pbData[k]); h += b; }
        LocalFree(o.pbData);
    }
    std::wstring ld = std::wstring(a) + L"\\Steam"; CreateDirectoryW(ld.c_str(), nullptr);
    if (!h.empty()) {
        Vdf r = vdfLoad(ld + L"\\local.vdf");
        r.sub("MachineUserConfigStore")->sub("Software")->sub("Valve")->sub("Steam")->sub("ConnectCache")->set(key, h);
        vdfSave(ld + L"\\local.vdf", r);
    }
    CreateDirectoryW((targetDir + L"\\config").c_str(), nullptr);
    Vdf lu = vdfLoad(targetDir + L"\\config\\loginusers.vdf"); Vdf* us = lu.sub("users");
    for (auto& x : us->c) x.set("MostRecent", "0");
    Vdf* me = us->sub(std::to_string(id)); me->set("AccountName", u); if (!me->sub("PersonaName", false)) me->set("PersonaName", u);
    for (PCSTR n : { "RememberPassword", "AllowAutoLogin", "AutoLogin", "MostRecent" }) me->set(n, "1");
    me->set("WantsOfflineMode", "0"); me->set("SkipOfflineModeWarning", "0"); me->set("Timestamp", std::to_string((long long)time(nullptr)));
    vdfSave(targetDir + L"\\config\\loginusers.vdf", lu);
    Vdf cf = vdfLoad(targetDir + L"\\config\\config.vdf");
    Vdf* sv = cf.sub("InstallConfigStore")->sub("Software")->sub("Valve")->sub("Steam");
    sv->sub("Accounts")->sub(u)->set("SteamID", std::to_string(id));
    if (!h.empty()) sv->sub("ConnectCache")->set(key, h);
    vdfSave(targetDir + L"\\config\\config.vdf", cf);
    std::wstring w = wide(u);
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"AutoLoginUser", REG_SZ, w.c_str(), (DWORD)(w.size() + 1) * 2);
    DWORD one = 1, zero = 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"RememberPassword", REG_DWORD, &one, 4);
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViewsV3", REG_DWORD, &zero, 4);
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"GPUAccelWebViews", REG_DWORD, &zero, 4);
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"H264HWAccel", REG_DWORD, &zero, 4);
    RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Steam");
}
static void seed() { seedAt(dir(), true); }

struct Local { std::wstring dir; int pct = 100; bool ready = false; uint64_t downB = 0, totalB = 0, diskB = 0; };
inline std::vector<std::wstring> libraries() {
    std::vector<std::wstring> libs;
    auto addLib = [&](const std::wstring& l) {
        if (l.empty()) return;
        for (auto& x : libs) if (!_wcsicmp(x.c_str(), l.c_str())) return;
        libs.push_back(l);
    };
    std::wstring d = dir();
    if (!d.empty()) {
        addLib(d);
        Vdf r = vdfLoad(d + L"\\steamapps\\libraryfolders.vdf");
        if (Vdf* q = r.sub("libraryfolders", false))
            for (auto& x : q->c) if (Vdf* p = x.sub("path", false)) addLib(wide(p->v));
    }
    if (!g_gamesDir.empty()) addLib(g_gamesDir);
    if (!g_cmdDir.empty()) addLib(g_cmdDir);
    return libs;
}
inline std::map<uint32_t, Local> installed() {
    std::map<uint32_t, Local> o;
    for (auto& l : libraries()) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((l + L"\\steamapps\\appmanifest_*.acf").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            Vdf m = vdfLoad(l + L"\\steamapps\\" + f.cFileName); Vdf* a = m.sub("AppState", false); if (!a) continue;
            auto s = [&](PCSTR n) { Vdf* x = a->sub(n, false); return x ? x->v : std::string(); };
            Local v; v.dir = l + L"\\steamapps\\common\\" + wide(s("installdir"));
            v.ready = (atoi(s("StateFlags").c_str()) & 4) != 0;
            v.totalB = _strtoui64(s("BytesToDownload").c_str(), nullptr, 10);
            v.downB = _strtoui64(s("BytesDownloaded").c_str(), nullptr, 10);
            v.diskB = _strtoui64(s("SizeOnDisk").c_str(), nullptr, 10);
            if (!v.totalB) v.totalB = _strtoui64(s("BytesToStage").c_str(), nullptr, 10);
            if (!v.downB && v.totalB) v.downB = _strtoui64(s("BytesStaged").c_str(), nullptr, 10);
            v.pct = v.ready ? 100 : v.totalB > 0 ? (int)std::min<uint64_t>(100, v.downB * 100 / v.totalB) : 0;
            if (uint32_t id = (uint32_t)atoll(s("appid").c_str())) o[id] = v;
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    return o;
}

inline bool signedByValve(const std::wstring& p) { WINTRUST_FILE_INFO f = { sizeof(f), p.c_str(), nullptr, nullptr }; WINTRUST_DATA d = {}; d.cbStruct = sizeof(d); d.dwUIChoice = WTD_UI_NONE; d.fdwRevocationChecks = WTD_REVOKE_NONE; d.dwUnionChoice = WTD_CHOICE_FILE; d.pFile = &f; d.dwStateAction = WTD_STATEACTION_VERIFY; GUID g = WINTRUST_ACTION_GENERIC_VERIFY_V2; bool ok = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &d) == 0; if (ok) { auto* c = WTHelperProvDataFromStateData(d.hWVTStateData); auto* s = c ? WTHelperGetProvSignerFromChain(c, 0, FALSE, 0) : nullptr; wchar_t n[128] = {}; if (s && s->csCertChain) CertGetNameStringW(s->pasCertChain[0].pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, n, 128); ok = !wcsncmp(n, L"Valve", 5); } d.dwStateAction = WTD_STATEACTION_CLOSE; WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &d); return ok; }

// ---- нативная ARM64 загрузка игр через DepotDownloader (SteamRE/DepotDownloader) без UI Steam ----
inline DlInfo dlSnap() { std::lock_guard<std::mutex> l(g_mx); return g_dl; }
inline uint32_t dlApp() { std::lock_guard<std::mutex> l(g_mx); return g_dl.active ? g_dl.app : 0; }
inline std::wstring depotExe() { return g_depotDir.empty() ? L"" : g_depotDir + L"\\DepotDownloader.exe"; }

inline void findIsoDirs(const std::wstring& root, std::vector<std::wstring>& out, int depth = 0) {
    if (depth > 5) return;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == L'.') continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            std::wstring sub = root + L"\\" + fd.cFileName;
            if (!_wcsicmp(fd.cFileName, L"AssemFiles")) out.push_back(sub);
            else findIsoDirs(sub, out, depth + 1);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

inline bool ensureDepot() {
    if (g_depotDir.empty()) return false;
    CreateDirectoryW(g_depotDir.c_str(), nullptr);
    std::wstring exe = depotExe();
    if (opt::has(exe)) return true;
    { std::lock_guard<std::mutex> l(g_mx); g_dl.stage = TR(L"Fetching ARM64 downloader…", L"Скачиваю загрузчик ARM64…"); } poke();
    std::wstring zip = g_depotDir + L"\\depot-arm64.zip";
    bool got = httpDownload(L"github.com", L"/SteamRE/DepotDownloader/releases/download/DepotDownloader_3.4.0/DepotDownloader-windows-arm64.zip", zip, 10000000);
    if (!got) return false;
    STARTUPINFOW si = { sizeof(si) }; PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"tar.exe -xf \"" + zip + L"\" -C \"" + g_depotDir + L"\"";
    if (CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    DeleteFileW(zip.c_str());
    return opt::has(exe);
}

static bool seedDepot() {
    std::string u, t; { std::lock_guard<std::mutex> l(g_mx); u = narrow(g_name); t = g_refresh; }
    std::wstring exe = depotExe();
    if (u.empty() || t.empty() || exe.empty() || !opt::has(exe)) return false;
    wchar_t la[MAX_PATH] = {}; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, la))) return false;
    std::wstring isoRoot = std::wstring(la) + L"\\IsolatedStorage";
    std::vector<std::wstring> dirs;
    findIsoDirs(isoRoot, dirs);
    if (dirs.empty()) {
        // Однократный вызов -V создаёт точный каталог IsolatedStorage\...\AssemFiles для этой сборки DepotDownloader.exe
        STARTUPINFOW si = { sizeof(si) }; PROCESS_INFORMATION pi = {};
        std::wstring cmd = L"\"" + exe + L"\" -V";
        if (CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, g_depotDir.c_str(), &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 15000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
        findIsoDirs(isoRoot, dirs);
    }
    if (dirs.empty()) return false;
    // AccountSettingsStore: field 4 (LoginTokens map entry) -> { field 1: username, field 2: refresh_token }
    Pb entry; entry.b(1, u).b(2, t);
    Pb msg; msg.b(4, entry.s);
    if (msg.s.size() > 65000) return false;
    // RFC 1951 raw DEFLATE stored block: 0x01 (BFINAL=1,BTYPE=00), len (u16 LE), ~len (u16 LE), payload
    uint16_t n = (uint16_t)msg.s.size(), nn = (uint16_t)~n;
    std::string def;
    def.reserve(5 + n);
    def.push_back(1);
    def.push_back((char)(n & 0xFF)); def.push_back((char)(n >> 8));
    def.push_back((char)(nn & 0xFF)); def.push_back((char)(nn >> 8));
    def += msg.s;
    bool wrote = false;
    for (auto& d : dirs) wrote |= opt::spit(d + L"\\account.config", def);
    return wrote;
}

inline std::wstring safeDirName(const std::wstring& title, uint32_t app) {
    std::wstring o;
    for (wchar_t c : title) {
        if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) continue;
        o += c;
    }
    while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
    if (o.empty()) o = L"app_" + std::to_wstring(app);
    return o;
}

inline uint64_t fileSizeOf(const std::wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA d = {};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
}

inline uint64_t dirSizeOf(const std::wstring& p, int depth = 0) {
    if (depth > 8) return 0;
    uint64_t sum = 0;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..") || !_wcsicmp(fd.cFileName, L".DepotDownloader")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) sum += dirSizeOf(p + L"\\" + fd.cFileName, depth + 1);
        else sum += ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return sum;
}

inline void writeAppManifest(const std::wstring& libDir, uint32_t app, const std::wstring& title, const std::wstring& folderName, uint64_t sizeBytes) {
    CreateDirectoryW((libDir + L"\\steamapps").c_str(), nullptr);
    Vdf root;
    Vdf* st = root.sub("AppState");
    st->set("appid", std::to_string(app));
    st->set("Universe", "1");
    st->set("name", narrow(title));
    st->set("StateFlags", "4");
    st->set("installdir", narrow(folderName));
    st->set("LastUpdated", std::to_string((long long)time(nullptr)));
    st->set("SizeOnDisk", std::to_string((unsigned long long)sizeBytes));
    st->set("BytesToDownload", "0");
    st->set("BytesDownloaded", "0");
    vdfSave(libDir + L"\\steamapps\\appmanifest_" + std::to_wstring(app) + L".acf", root);
}

inline void cancelDownload() {
    {
        std::lock_guard<std::mutex> l(g_mx);
        if (g_dlProc) TerminateProcess(g_dlProc, 1);
        g_dl.active = false; g_dl.app = 0; g_dl.pct = -1; g_dl.stage.clear();
    }
    poke();
}

inline void startDownload(uint32_t app, const std::wstring& title, bool validate = false) {
    uint64_t est = sizeOf(app);   // ДО блокировки g_mx: иначе взаимная блокировка на том же mutex
    {
        std::lock_guard<std::mutex> l(g_mx);
        if (g_dl.active) return;
        g_dl = { app, title, validate ? TR(L"Verifying files…", L"Проверка файлов…") : TR(L"Preparing download…", L"Подготовка загрузки…"), L"", 0, 0, est, true };
    }
    poke();
    sys::bg([app, title, validate, est] {
        if (!ensureDepot()) {
            { std::lock_guard<std::mutex> l(g_mx); g_dl.active = false; g_dl.err = TR(L"Could not get DepotDownloader", L"Не удалось загрузить DepotDownloader"); }
            poke(); return;
        }
        std::string u; { std::lock_guard<std::mutex> l(g_mx); u = narrow(g_name); }
        if (u.empty() || !seedDepot()) {
            { std::lock_guard<std::mutex> l(g_mx); g_dl.active = false; g_dl.err = TR(L"Sign in to Steam first", L"Сначала войдите в Steam"); }
            poke(); return;
        }
        // Выбираем библиотеку и папку игры (если уже ставилась — продолжаем в ту же папку)
        std::wstring libDir = dir();
        if (libDir.empty()) libDir = !g_gamesDir.empty() ? g_gamesDir : g_depotDir;
        std::wstring folder = safeDirName(title, app);
        for (auto& l : libraries()) {
            std::wstring acf = l + L"\\steamapps\\appmanifest_" + std::to_wstring(app) + L".acf";
            if (opt::has(acf)) {
                Vdf m = vdfLoad(acf);
                if (Vdf* st = m.sub("AppState", false)) if (Vdf* id = st->sub("installdir", false)) if (!id->v.empty()) {
                    libDir = l; folder = wide(id->v); break;
                }
            }
        }
        CreateDirectoryW(libDir.c_str(), nullptr);
        CreateDirectoryW((libDir + L"\\steamapps").c_str(), nullptr);
        CreateDirectoryW((libDir + L"\\steamapps\\common").c_str(), nullptr);
        std::wstring gameDir = libDir + L"\\steamapps\\common\\" + folder;
        CreateDirectoryW(gameDir.c_str(), nullptr);

        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        HANDLE rd = nullptr, wr = nullptr;
        CreatePipe(&rd, &wr, &sa, 0);
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOW si = { sizeof(si) }; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
        si.hStdOutput = wr; si.hStdError = wr;
        PROCESS_INFORMATION pi = {};
        std::wstring cmd = L"\"" + depotExe() + L"\" -app " + std::to_wstring(app) + L" -os windows -all-archs -dir \"" + gameDir + L"\" -username \"" + wide(u) + L"\" -remember-password" + (validate ? L" -validate" : L"");
        bool ok = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, g_depotDir.c_str(), &si, &pi) != 0;
        CloseHandle(wr);
        if (!ok) {
            CloseHandle(rd);
            { std::lock_guard<std::mutex> l(g_mx); g_dl.active = false; g_dl.err = TR(L"Could not start download", L"Не удалось запустить загрузку"); }
            poke(); return;
        }
        { std::lock_guard<std::mutex> l(g_mx); g_dlProc = pi.hProcess; }
        CloseHandle(pi.hThread);

        std::string acc, lastErr, fullLog;
        int depotTotal = 0, depotIdx = 0;
        uint64_t finishedB = 0, curDepotDoneB = 0, totalUncomp = 0;
        bool authRejected = false;
        char buf[1024]; DWORD got = 0;
        while (ReadFile(rd, buf, sizeof(buf) - 1, &got, nullptr) && got) {
            buf[got] = 0; acc.append(buf, got);
            if (fullLog.size() < 32768) fullLog.append(buf, got);
            size_t nl;
            while ((nl = acc.find_first_of("\r\n")) != std::string::npos) {
                std::string ln = acc.substr(0, nl); acc.erase(0, nl + 1);
                if (ln.empty()) continue;
                // Прогресс по файлам: " 12.34% C:\...\file"
                double fpct = -1;
                size_t pPos = ln.find('%');
                if (pPos != std::string::npos && pPos <= 8 && sscanf(ln.c_str(), " %lf%%", &fpct) == 1 && fpct >= 0 && fpct <= 100.1) {
                    std::string fpath = (pPos + 2 < ln.size()) ? ln.substr(pPos + 2) : "";
                    if (!fpath.empty()) curDepotDoneB += fileSizeOf(wide(fpath));
                    int dtot = std::max(1, depotTotal);
                    int didx = std::clamp(depotIdx, 1, dtot);
                    double overall = ((didx - 1) + std::clamp(fpct, 0.0, 100.0) / 100.0) / (double)dtot * 100.0;
                    uint64_t estDepot = (fpct >= 2.0 && curDepotDoneB > 0) ? (uint64_t)(curDepotDoneB / (fpct / 100.0)) : 0;
                    uint64_t totB = std::max<uint64_t>({ est, finishedB + estDepot, finishedB + curDepotDoneB });
                    uint64_t dnB = std::min<uint64_t>(totB, finishedB + curDepotDoneB);
                    if (dnB == 0 && totB > 0) dnB = (uint64_t)(totB * overall / 100.0);
                    {
                        std::lock_guard<std::mutex> l(g_mx);
                        g_dl.stage = validate ? TR(L"Verifying", L"Проверка") : TR(L"Downloading", L"Скачивается");
                        g_dl.pct = std::clamp((int)(overall + .5), 0, 100);
                        g_dl.downB = dnB;
                        if (totB > 0) g_dl.totalB = totB;
                    }
                    poke();
                } else if (ln.find("Connecting to Steam3") != std::string::npos || ln.find("Logging '") != std::string::npos) {
                    { std::lock_guard<std::mutex> l(g_mx); g_dl.stage = TR(L"Connecting to Steam…", L"Подключение к Steam…"); }
                    poke();
                } else if (ln.find("Processing depot ") != std::string::npos) {
                    depotTotal++;
                    { std::lock_guard<std::mutex> l(g_mx); g_dl.stage = TR(L"Checking game files…", L"Проверка файлов игры…"); }
                    poke();
                } else if (ln.find("Downloading depot ") != std::string::npos && ln.find("manifest") == std::string::npos) {
                    depotIdx++; curDepotDoneB = 0;
                    { std::lock_guard<std::mutex> l(g_mx); g_dl.stage = validate ? TR(L"Verifying", L"Проверка") : TR(L"Downloading", L"Скачивается"); }
                    poke();
                } else if (ln.find(" - Downloaded ") != std::string::npos) {
                    unsigned long long cmpB = 0, uncB = 0;
                    size_t p = ln.find("Downloaded ");
                    if (p != std::string::npos && sscanf(ln.c_str() + p, "Downloaded %llu bytes (%llu bytes", &cmpB, &uncB) >= 1) {
                        finishedB += uncB ? uncB : cmpB;
                    }
                } else if (ln.find("Total downloaded:") != std::string::npos) {
                    unsigned long long cmpB = 0, uncB = 0;
                    if (sscanf(ln.c_str(), "Total downloaded: %llu bytes (%llu bytes", &cmpB, &uncB) >= 1) {
                        totalUncomp = uncB ? uncB : cmpB;
                    }
                } else if (ln.find("Access token was rejected") != std::string::npos || ln.find("Unable to get steam3 credentials") != std::string::npos) {
                    authRejected = true;
                    lastErr = ln;
                } else if (ln.find("Error:") != std::string::npos || ln.find("Aborting") != std::string::npos || ln.find("Failed") != std::string::npos || ln.find("No depots") != std::string::npos) {
                    lastErr = ln;
                }
            }
        }
        CloseHandle(rd);
        opt::spit(g_depotDir + L"\\last.log", fullLog);
        WaitForSingleObject(pi.hProcess, 5000);
        DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code);
        bool cancelled = false;
        {
            std::lock_guard<std::mutex> l(g_mx);
            cancelled = !g_dl.active;
            if (g_dlProc == pi.hProcess) g_dlProc = nullptr;
        }
        CloseHandle(pi.hProcess);
        if (!cancelled && code == 0) {
            uint64_t finalSz = dirSizeOf(gameDir);
            if (!finalSz) finalSz = totalUncomp ? totalUncomp : finishedB;
            writeAppManifest(libDir, app, title, folder, finalSz);
            {
                std::lock_guard<std::mutex> l(g_mx);
                g_dl.active = false; g_dl.pct = 100; g_dl.err.clear();
                if (finalSz > 0) { g_dl.downB = g_dl.totalB = finalSz; g_sizes[app] = finalSz; }
            }
            saveSizes();
        } else if (!cancelled) {
            if (authRejected) {
                DeleteFileW(g_file.c_str());
                std::lock_guard<std::mutex> l(g_mx);
                g_dl.active = false;
                g_st = OUT_; g_refresh.clear(); g_access.clear();
                g_err = g_dl.err = TR(L"Steam session expired. Sign in again", L"Сеанс Steam истёк. Войдите снова");
            } else {
                std::lock_guard<std::mutex> l(g_mx);
                g_dl.active = false;
                g_dl.err = !lastErr.empty()
                    ? TR(L"Download stopped: ", L"Загрузка прервана: ") + wide(lastErr.substr(0, 72))
                    : TR(L"Download stopped", L"Загрузка прервана");
            }
        }
        poke();
    });
}

inline bool needsSteamApi(const std::wstring& dirPath) {
    if (dirPath.empty()) return false;
    auto check = [&](const std::wstring& d, auto& self, int depth) -> bool {
        if (depth > 3) return false;
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return false;
        bool found = false;
        do {
            if (fd.cFileName[0] == L'.') continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (self(d + L"\\" + fd.cFileName, self, depth + 1)) { found = true; break; }
            } else if (!_wcsicmp(fd.cFileName, L"steam_api.dll") || !_wcsicmp(fd.cFileName, L"steam_api64.dll")) {
                found = true; break;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h); return found;
    };
    return check(dirPath, check, 0);
}
inline void uninstallHeadless(uint32_t app, const std::wstring& gameDir) {
    sys::bg([app, gameDir] {
        auto rmDir = [](const std::wstring& p, auto& self) -> void {
            WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
                    std::wstring c = p + L"\\" + fd.cFileName;
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) self(c, self);
                    else { SetFileAttributesW(c.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(c.c_str()); }
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
            RemoveDirectoryW(p.c_str());
        };
        if (!gameDir.empty() && gameDir.find(L"\\steamapps\\common\\") != std::wstring::npos) rmDir(gameDir, rmDir);
        std::wstring acf = L"\\steamapps\\appmanifest_" + std::to_wstring(app) + L".acf";
        for (auto& l : libraries()) DeleteFileW((l + acf).c_str());
        poke();
    });
}

static volatile long g_setup = 0;   // 1 - загрузка, 2 - установка
inline void install() {
    if (InterlockedCompareExchange(&g_setup, 1, 0)) return; poke(); wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); std::wstring p = std::wstring(t) + L"SteamSetup.exe"; auto r = http(L"cdn.fastly.steamstatic.com", L"/client/installer/SteamSetup.exe"); bool ok = r.code == 200 && r.body.size() > 1000000 && opt::spit(p, r.body) && signedByValve(p);
    if (ok) { g_setup = 2; poke(); STARTUPINFOW s = { sizeof(s) }; PROCESS_INFORMATION q; std::wstring c = L"\"" + p + L"\" /S"; ok = CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &q); if (ok) { WaitForSingleObject(q.hProcess, 240000); CloseHandle(q.hThread); CloseHandle(q.hProcess); } ok = ok && !dir().empty(); } DeleteFileW(p.c_str()); { std::lock_guard<std::mutex> l(g_mx); g_err = ok ? L"" : TR(L"Couldn't install Steam", L"Не удалось установить Steam"); } if (ok) seed(); g_setup = 0; poke();
}
}  // namespace steam
