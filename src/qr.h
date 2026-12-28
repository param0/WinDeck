// qr.h - QR-код, версии 1-6, коррекция M, байтовый режим: хватает для ссылки входа в Steam (до 106 знаков).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
struct Qr {
    int n = 0; std::vector<uint8_t> m, f; bool at(int x, int y) const { return m[y * n + x]; }
    static uint8_t mul(uint8_t a, uint8_t b) { int r = 0; for (int i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >> 7) * 0x11D); r ^= ((b >> i) & 1) * a; } return (uint8_t)r; }
    void set(int x, int y, bool v) { if (x < 0 || y < 0 || x >= n || y >= n) return; m[y * n + x] = v; f[y * n + x] = 1; }
    void format(int mask) { int d = mask, r = d; for (int i = 0; i < 10; i++) r = (r << 1) ^ ((r >> 9) * 0x537); int b = (d << 10 | r) ^ 0x5412; auto g = [&](int i) { return b >> i & 1; }; for (int i = 0; i <= 5; i++) set(8, i, g(i)); set(8, 7, g(6)); set(8, 8, g(7)); set(7, 8, g(8)); for (int i = 9; i < 15; i++) set(14 - i, 8, g(i)); for (int i = 0; i < 8; i++) set(n - 1 - i, 8, g(i)); for (int i = 8; i < 15; i++) set(8, n - 15 + i, g(i)); set(8, n - 8, true); }
    int penalty() const { int s = 0, dark = 0; for (int k = 0; k < 2; k++) for (int a = 0; a < n; a++) { int run = 0; bool c = false; for (int b = 0; b < n; b++) { bool v = k ? at(a, b) : at(b, a); if (b && v == c) { if (++run == 5) s += 3; else if (run > 5) s++; } else { c = v; run = 1; } } } for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { dark += at(x, y); if (x + 1 < n && y + 1 < n && at(x, y) == at(x + 1, y) && at(x, y) == at(x, y + 1) && at(x, y) == at(x + 1, y + 1)) s += 3; } int p = dark * 100 / (n * n); return s + std::abs(p - 50) / 5 * 10; }
    bool make(const std::string& t) {
        static const int total[] = { 26, 44, 70, 100, 134, 172 }, ecc[] = { 10, 16, 26, 18, 24, 16 }, blk[] = { 1, 1, 1, 2, 2, 4 }; int v = 0; while (v < 6 && (int)t.size() + 2 > total[v] - ecc[v] * blk[v]) v++; if (v == 6) return false;
        int cap = total[v] - ecc[v] * blk[v], per = cap / blk[v], e = ecc[v]; n = 21 + 4 * v; m.assign(n * n, 0); f.assign(n * n, 0); std::vector<uint8_t> d; int acc = 0, nb = 0; auto put = [&](int x, int c) { for (int i = c - 1; i >= 0; i--) { acc = acc << 1 | (x >> i & 1); if (++nb == 8) { d.push_back((uint8_t)acc); acc = nb = 0; } } };
        put(4, 4); put((int)t.size(), 8); for (uint8_t c : t) put(c, 8); put(0, 4); while (nb) put(0, 1); for (int p = 0xEC; (int)d.size() < cap; p ^= 0xEC ^ 0x11) d.push_back((uint8_t)p);
        std::vector<uint8_t> g(e, 0); g[e - 1] = 1; uint8_t root = 1; for (int i = 0; i < e; i++) { for (int j = 0; j < e; j++) { g[j] = mul(g[j], root); if (j + 1 < e) g[j] ^= g[j + 1]; } root = mul(root, 2); }
        std::vector<std::vector<uint8_t>> rs; for (int b = 0; b < blk[v]; b++) { std::vector<uint8_t> r(e, 0); for (int i = 0; i < per; i++) { uint8_t k = d[b * per + i] ^ r[0]; r.erase(r.begin()); r.push_back(0); for (int j = 0; j < e; j++) r[j] ^= mul(g[j], k); } rs.push_back(r); }
        std::vector<uint8_t> o; for (int i = 0; i < per; i++) for (int b = 0; b < blk[v]; b++) o.push_back(d[b * per + i]); for (int i = 0; i < e; i++) for (int b = 0; b < blk[v]; b++) o.push_back(rs[b][i]);
        for (int i = 0; i < n; i++) { set(6, i, i % 2 == 0); set(i, 6, i % 2 == 0); } auto finder = [&](int cx, int cy) { for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) { int q = std::max(std::abs(x), std::abs(y)); set(cx + x, cy + y, q != 2 && q != 4); } }; finder(3, 3); finder(n - 4, 3); finder(3, n - 4);
        if (v) { int c = n - 7; for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) set(c + x, c + y, std::max(std::abs(x), std::abs(y)) != 1); } format(0);
        size_t i = 0; for (int r = n - 1; r >= 1; r -= 2) { if (r == 6) r = 5; for (int q = 0; q < n; q++) for (int j = 0; j < 2; j++) { int x = r - j, y = ((r + 1) & 2) == 0 ? n - 1 - q : q; if (!f[y * n + x] && i < o.size() * 8) { m[y * n + x] = o[i >> 3] >> (7 - (i & 7)) & 1; i++; } } }
        auto mask = [&](int k) { for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (!f[y * n + x]) { bool b = false; switch (k) { case 0: b = (x + y) % 2 == 0; break; case 1: b = y % 2 == 0; break; case 2: b = x % 3 == 0; break; case 3: b = (x + y) % 3 == 0; break; case 4: b = (x / 3 + y / 2) % 2 == 0; break; case 5: b = x * y % 2 + x * y % 3 == 0; break; case 6: b = (x * y % 2 + x * y % 3) % 2 == 0; break; case 7: b = ((x + y) % 2 + x * y % 3) % 2 == 0; break; } m[y * n + x] ^= b; } };
        int best = 0, bp = 1 << 30; for (int k = 0; k < 8; k++) { mask(k); format(k); int p = penalty(); if (p < bp) { bp = p; best = k; } mask(k); } mask(best); format(best); return true;
    }
};
