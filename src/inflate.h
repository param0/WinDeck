// inflate.h - компактный распаковщик RFC 1951 (Deflate) и GZIP без внешних библиотек.
// Нужен для распаковки сжатых пакетов CMsgMulti от серверов Steam3 CM.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace infl {

struct Bits {
    const uint8_t* p;
    size_t n, pos = 0;
    uint32_t buf = 0;
    int cnt = 0;
    bool ok = true;

    uint32_t get(int k) {
        while (cnt < k) {
            if (pos >= n) { ok = false; return 0; }
            buf |= (uint32_t)p[pos++] << cnt;
            cnt += 8;
        }
        uint32_t v = buf & ((1u << k) - 1u);
        buf >>= k;
        cnt -= k;
        return v;
    }
    void align() {
        int r = cnt & 7;
        buf >>= r;
        cnt -= r;
        pos -= (size_t)(cnt / 8);
        buf = 0;
        cnt = 0;
    }
};

struct Huff {
    int count[16] = {};
    uint16_t sym[288] = {};

    bool build(const int* lens, int n) {
        memset(count, 0, sizeof(count));
        for (int i = 0; i < n; i++) {
            if (lens[i] < 0 || lens[i] > 15) return false;
            count[lens[i]]++;
        }
        if (count[0] == n) return true;
        int left = 1;
        for (int b = 1; b <= 15; b++) {
            left <<= 1;
            left -= count[b];
            if (left < 0) return false;
        }
        int offs[16] = {};
        for (int b = 1; b < 15; b++) offs[b + 1] = offs[b] + count[b];
        for (int i = 0; i < n; i++)
            if (lens[i]) sym[offs[lens[i]]++] = (uint16_t)i;
        return true;
    }

    int decode(Bits& bs) const {
        int code = 0, first = 0, idx = 0;
        for (int len = 1; len <= 15; len++) {
            code |= (int)bs.get(1);
            if (!bs.ok) return -1;
            int c = count[len];
            if (code - c < first) return sym[idx + (code - first)];
            idx += c;
            first = (first + c) << 1;
            code <<= 1;
        }
        return -1;
    }
};

inline bool decodeBlock(Bits& bs, const Huff& lit, const Huff& dst, std::string& out, size_t maxOut) {
    static const uint16_t lbase[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t lextra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dbase[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t dextra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    for (;;) {
        int s = lit.decode(bs);
        if (s < 0) return false;
        if (s < 256) {
            if (out.size() >= maxOut) return false;
            out.push_back((char)s);
        } else if (s == 256) {
            return true;
        } else {
            s -= 257;
            if (s >= 29) return false;
            size_t len = lbase[s] + bs.get(lextra[s]);
            int ds = dst.decode(bs);
            if (ds < 0 || ds >= 30 || !bs.ok) return false;
            size_t dist = dbase[ds] + bs.get(dextra[ds]);
            if (!bs.ok || dist == 0 || dist > out.size() || out.size() + len > maxOut) return false;
            for (size_t i = 0; i < len; i++) out.push_back(out[out.size() - dist]);
        }
    }
}

inline bool inflateRaw(const uint8_t* data, size_t len, std::string& out, size_t maxOut = 16u << 20) {
    out.clear();
    Bits bs{ data, len };
    uint32_t last = 0;
    do {
        last = bs.get(1);
        uint32_t type = bs.get(2);
        if (!bs.ok) return false;
        if (type == 0) {
            bs.align();
            if (bs.cnt != 0) return false;
            if (bs.pos + 4 > bs.n) return false;
            uint16_t n = (uint16_t)(bs.p[bs.pos] | (bs.p[bs.pos + 1] << 8));
            uint16_t nn = (uint16_t)(bs.p[bs.pos + 2] | (bs.p[bs.pos + 3] << 8));
            bs.pos += 4;
            if ((uint16_t)~n != nn || bs.pos + n > bs.n || out.size() + n > maxOut) return false;
            out.append((const char*)bs.p + bs.pos, n);
            bs.pos += n;
        } else if (type == 1) {
            int ll[288], dl[32];
            int i = 0;
            for (; i < 144; i++) ll[i] = 8;
            for (; i < 256; i++) ll[i] = 9;
            for (; i < 280; i++) ll[i] = 7;
            for (; i < 288; i++) ll[i] = 8;
            for (i = 0; i < 32; i++) dl[i] = 5;
            Huff lh, dh;
            if (!lh.build(ll, 288) || !dh.build(dl, 32) || !decodeBlock(bs, lh, dh, out, maxOut)) return false;
        } else if (type == 2) {
            static const uint8_t ord[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
            int nlit = (int)bs.get(5) + 257;
            int ndst = (int)bs.get(5) + 1;
            int ncl = (int)bs.get(4) + 4;
            if (!bs.ok || nlit > 286 || ndst > 30) return false;
            int cl[19] = {};
            for (int i = 0; i < ncl; i++) cl[ord[i]] = (int)bs.get(3);
            Huff ch;
            if (!bs.ok || !ch.build(cl, 19)) return false;
            int lens[320] = {};
            int idx = 0, total = nlit + ndst;
            while (idx < total) {
                int s = ch.decode(bs);
                if (s < 0) return false;
                if (s < 16) {
                    lens[idx++] = s;
                } else {
                    int rep = 0, val = 0;
                    if (s == 16) {
                        if (idx == 0) return false;
                        val = lens[idx - 1];
                        rep = 3 + (int)bs.get(2);
                    } else if (s == 17) {
                        rep = 3 + (int)bs.get(3);
                    } else {
                        rep = 11 + (int)bs.get(7);
                    }
                    if (!bs.ok || idx + rep > total) return false;
                    while (rep--) lens[idx++] = val;
                }
            }
            Huff lh, dh;
            if (!lh.build(lens, nlit) || !dh.build(lens + nlit, ndst) || !decodeBlock(bs, lh, dh, out, maxOut)) return false;
        } else {
            return false;
        }
    } while (!last);
    return true;
}

inline bool gunzip(const std::string& in, std::string& out, size_t maxOut = 16u << 20) {
    const uint8_t* p = (const uint8_t*)in.data();
    size_t n = in.size();
    if (n < 18 || p[0] != 0x1F || p[1] != 0x8B || p[2] != 8) return false;
    uint8_t flg = p[3];
    size_t pos = 10;
    if (flg & 4) {
        if (pos + 2 > n) return false;
        size_t xl = (size_t)(p[pos] | (p[pos + 1] << 8));
        pos += 2 + xl;
    }
    if (flg & 8) { while (pos < n && p[pos]) pos++; pos++; }
    if (flg & 16) { while (pos < n && p[pos]) pos++; pos++; }
    if (flg & 2) pos += 2;
    if (pos + 8 > n) return false;
    return inflateRaw(p + pos, n - pos - 8, out, maxOut);
}

}  // namespace infl
