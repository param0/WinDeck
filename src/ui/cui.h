// cui.h - общий набор элементов WinDeck: цвета меню UEFI, шрифты, пружины и рисование на Direct2D.
// Всё рисуется в логических точках (96 на дюйм): плотность задаёт SetDpi цели, множителей в коде нет.
#pragma once
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>

namespace ui {

// ---- цвета ----
struct C { float r, g, b, a; };
constexpr C hex(unsigned v, float a = 1.f) { return { ((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f, a }; }
constexpr C Bg = hex(0x080808), S1 = hex(0x151517), S2 = hex(0x1F1F22), S3 = hex(0x37373C);
constexpr C T1 = hex(0xF4F4F5), T2 = hex(0xA3A3AB), T3 = hex(0x6C6C75), OnT = hex(0x0B0B0C);
constexpr C Red = hex(0xFF6B6B), Amber = hex(0xFFB951), Green = hex(0x5AD784), White = hex(0xFFFFFF), Black = hex(0x000000);
inline C fade(C c, float k) { c.a *= k; return c; }
inline C mix(C a, C b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t }; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float sat(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }

// ---- прямоугольник ----
struct R {
    float x = 0, y = 0, w = 0, h = 0;
    float r() const { return x + w; }
    float b() const { return y + h; }
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
    bool has(float px, float py) const { return w > 0 && px >= x && px <= x + w && py >= y && py <= y + h; }
    R in(float d) const { return { x + d, y + d, w - 2 * d, h - 2 * d }; }
    R in(float dx, float dy) const { return { x + dx, y + dy, w - 2 * dx, h - 2 * dy }; }
    R mv(float dx, float dy) const { return { x + dx, y + dy, w, h }; }
    R scaled(float k) const { return { cx() - w * k / 2, cy() - h * k / 2, w * k, h * k }; }
    operator D2D1_RECT_F() const { return { x, y, x + w, y + h }; }
};

// ---- время и движение ----
inline double now() { static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart / (double)f.QuadPart; }

// Пружина без колебаний, точное решение: не зависит от частоты кадров
struct Spring {
    float x = 0, v = 0, to = 0;
    void set(float p) { x = to = p; v = 0; }
    bool step(float dt, float w) {
        float d = x - to, e = std::exp(-w * dt), t = (v + w * d) * dt;
        v = (v - w * t) * e; x = to + (d + t) * e;
        if (std::fabs(x - to) < 0.0008f && std::fabs(v) < 0.01f) { x = to; v = 0; return false; }
        return true;
    }
    bool still() const { return x == to && v == 0; }
};

// ---- рисование ----
enum Face { Text, Display, Icon, Num };
enum Align { Left, Center, Right };

struct Kit {
    IDWriteFactory* dw = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* br = nullptr;
    ID2D1StrokeStyle* cap = nullptr;
    std::unordered_map<uint32_t, IDWriteTextFormat*> fmt;

    bool init() { return dw || SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw))); }
    void attach(ID2D1RenderTarget* t) {
        detach(); rt = t; rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br);
        ID2D1Factory* f = nullptr; rt->GetFactory(&f);
        if (f) { f->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &cap); f->Release(); }
        rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    void detach() { if (br) br->Release(); if (cap) cap->Release(); br = nullptr; cap = nullptr; rt = nullptr; }

    ID2D1SolidColorBrush* ink(C c) { br->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a)); return br; }
    void fill(const R& r, C c) { rt->FillRectangle(r, ink(c)); }
    void box(const R& r, float rad, C c) { rad = std::min(rad, std::min(r.w, r.h) / 2); rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), ink(c)); }
    void ring(const R& r, float rad, C c, float w = 1) { rad = std::min(rad, std::min(r.w, r.h) / 2); rt->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), ink(c), w); }
    void disc(float x, float y, float rad, C c) { rt->FillEllipse(D2D1::Ellipse({ x, y }, rad, rad), ink(c)); }
    void circle(float x, float y, float rad, C c, float w = 1) { rt->DrawEllipse(D2D1::Ellipse({ x, y }, rad, rad), ink(c), w); }
    void line(float x0, float y0, float x1, float y1, C c, float w = 1) { rt->DrawLine({ x0, y0 }, { x1, y1 }, ink(c), w, cap); }
    void chevron(float x, float y, float s, int dir, C c, float w = 1.8f) { line(x - dir * s * .45f, y - s, x + dir * s * .55f, y, c, w); line(x + dir * s * .55f, y, x - dir * s * .45f, y + s, c, w); }

    IDWriteTextFormat* font(Face f, float size, int weight) {
        uint32_t key = (uint32_t)f << 28 | (uint32_t)(weight / 50) << 20 | (uint32_t)(size * 10 + .5f);
        auto it = fmt.find(key); if (it != fmt.end()) return it->second;
        static const wchar_t* fam[] = { L"Segoe UI Variable Text", L"Segoe UI Variable Display", L"Segoe Fluent Icons", L"Bahnschrift" };
        IDWriteTextFormat* o = nullptr;
        dw->CreateTextFormat(fam[f], nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, f == Num ? DWRITE_FONT_STRETCH_SEMI_CONDENSED : DWRITE_FONT_STRETCH_NORMAL, size, L"", &o);
        if (o) {
            o->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); o->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            if (f != Icon) { IDWriteInlineObject* e = nullptr; dw->CreateEllipsisTrimmingSign(o, &e); DWRITE_TRIMMING t = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 }; o->SetTrimming(&t, e); if (e) e->Release(); }
        }
        return fmt[key] = o;
    }
    void text(const std::wstring& s, const R& r, Face f, float size, int weight, C c, Align a = Left) {
        IDWriteTextFormat* o = font(f, size, weight); if (!o || s.empty()) return;
        o->SetTextAlignment(a == Left ? DWRITE_TEXT_ALIGNMENT_LEADING : a == Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
        rt->DrawTextW(s.c_str(), (UINT32)s.size(), o, r, ink(c), D2D1_DRAW_TEXT_OPTIONS_NONE);
    }
    void glyph(wchar_t g, float cx, float cy, float size, C c) { text(std::wstring(1, g), { cx - size, cy - size, size * 2, size * 2 }, Icon, size, 400, c, Center); }
    float width(const std::wstring& s, Face f, float size, int weight) {
        IDWriteTextFormat* o = font(f, size, weight); IDWriteTextLayout* l = nullptr; DWRITE_TEXT_METRICS m = {};
        if (!o || FAILED(dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), o, 4000, 200, &l))) return 0;
        l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); l->GetMetrics(&m); l->Release(); return m.widthIncludingTrailingWhitespace;
    }
    // Картинка со скруглением; k - непрозрачность, zoom - увеличение внутри той же рамки
    void image(ID2D1Bitmap* b, const R& r, float rad, float k = 1, float zoom = 1) {
        if (!b) return; D2D1_SIZE_F z = b->GetSize(); ID2D1BitmapBrush* q = nullptr; if (z.width <= 0) return; float m = std::max(r.w / z.width, r.h / z.height) * zoom;   // картинка заполняет рамку без искажений, лишнее обрезается
        if (FAILED(rt->CreateBitmapBrush(b, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), D2D1::BrushProperties(k, D2D1::Matrix3x2F::Scale(m, m) * D2D1::Matrix3x2F::Translation(r.cx() - z.width * m / 2, r.cy() - z.height * m / 2)), &q))) return;
        rad = std::min(rad, std::min(r.w, r.h) / 2); rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), q); q->Release();
    }
    // Переключатель, t = 0..1
    void toggle(float right, float cy, float t) {
        R r = { right - 46, cy - 13, 46, 26 }; box(r, 13, mix(S3, T1, t));
        disc(lerp(r.x + 13, r.r() - 13, t), cy, lerp(8, 9.5f, t), mix(T2, OnT, t));
    }
    // Ползунок, t = 0..1
    void slider(const R& r, float t) {
        float y = r.cy(), k = r.x + 9 + (r.w - 18) * sat(t); box({ r.x, y - 2, r.w, 4 }, 2, S3); box({ r.x, y - 2, k - r.x, 4 }, 2, T1); disc(k, y, 9, T1);
    }
    // Батарея: контур, заполнение, молния при зарядке
    void battery(float x, float cy, int pct, bool charging, C c) {
        R o = { x, cy - 6, 24, 12 }; ring(o, 3.5f, fade(c, .55f), 1.2f); box({ x + 25.5f, cy - 2.2f, 2, 4.4f }, 1, fade(c, .55f));
        box({ x + 2, cy - 4, std::max(2.f, 20.f * pct / 100), 8 }, 2, charging ? Green : pct <= 15 ? Red : c);
    }
};

// ---- обработка картинок на процессоре: размытие считается один раз при загрузке значка ----
struct Img {
    int w = 0, h = 0; std::vector<float> p;   // RGBA, цвет умножен на альфу
    Img() {} Img(int W, int H) : w(W), h(H), p((size_t)W * H * 4, 0.f) {}
    float* at(int x, int y) { return &p[((size_t)y * w + x) * 4]; }
    const float* at(int x, int y) const { return &p[((size_t)y * w + x) * 4]; }
    static Img from(const uint32_t* s, int W, int H, int stride) { Img o(W, H); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint32_t v = s[y * stride + x]; float* d = o.at(x, y); d[0] = ((v >> 16) & 255) / 255.f; d[1] = ((v >> 8) & 255) / 255.f; d[2] = (v & 255) / 255.f; d[3] = (v >> 24) / 255.f; } return o; }
    Img crop(int x0, int y0, int W, int H) const { Img o(W, H); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int sx = x0 + x, sy = y0 + y; if (sx >= 0 && sy >= 0 && sx < w && sy < h) std::copy(at(sx, sy), at(sx, sy) + 4, o.at(x, y)); } return o; }
    // уменьшение усреднением, увеличение линейное
    Img scale(int W, int H) const {
        Img o(W, H); if (!w || !h) return o; float kx = (float)w / W, ky = (float)h / H;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float* d = o.at(x, y);
            if (kx > 1 || ky > 1) {
                int x0 = (int)(x * kx), x1 = std::max(x0 + 1, std::min(w, (int)std::ceil((x + 1) * kx))), y0 = (int)(y * ky), y1 = std::max(y0 + 1, std::min(h, (int)std::ceil((y + 1) * ky))); float n = 0;
                for (int j = y0; j < y1 && j < h; j++) for (int i = x0; i < x1 && i < w; i++) { const float* s = at(i, j); for (int c = 0; c < 4; c++) d[c] += s[c]; n++; }
                if (n) for (int c = 0; c < 4; c++) d[c] /= n;
            } else {
                float fx = std::clamp((x + .5f) * kx - .5f, 0.f, (float)w - 1), fy = std::clamp((y + .5f) * ky - .5f, 0.f, (float)h - 1); int i = (int)fx, j = (int)fy, i1 = std::min(i + 1, w - 1), j1 = std::min(j + 1, h - 1); fx -= i; fy -= j;
                for (int c = 0; c < 4; c++) d[c] = lerp(lerp(at(i, j)[c], at(i1, j)[c], fx), lerp(at(i, j1)[c], at(i1, j1)[c], fx), fy);
            }
        }
        return o;
    }
    // три прохода скользящего среднего - почти гауссово размытие
    void blur(int rad) {
        if (rad < 1) return; std::vector<float> t(p.size());
        auto pass = [&](const std::vector<float>& s, std::vector<float>& d, int n, int m, int step, int line) {
            for (int j = 0; j < m; j++) for (int c = 0; c < 4; c++) {
                size_t b = (size_t)j * line * 4 + c; auto S = [&](int i) { return s[b + (size_t)std::clamp(i, 0, n - 1) * step * 4]; };
                float a = 0; for (int i = -rad; i <= rad; i++) a += S(i);
                for (int i = 0; i < n; i++) { d[b + (size_t)i * step * 4] = a / (2 * rad + 1); a += S(i + rad + 1) - S(i - rad); }
            }
        };
        for (int k = 0; k < 3; k++) { pass(p, t, w, h, 1, w); pass(t, p, h, w, w, 1); }
    }
    // Средний цвет: насыщенные точки весят больше, поэтому серый фон значка не гасит его цвет
    C mean() const {
        double r = 0, g = 0, b = 0, n = 0;
        for (size_t i = 0; i < p.size(); i += 4) { float a = p[i + 3]; if (a < .2f) continue; float R = p[i] / a, G = p[i + 1] / a, B = p[i + 2] / a, mx = std::max({ R, G, B }), mn = std::min({ R, G, B }); double k = a * (.06 + (mx - mn) * mx); r += R * k; g += G * k; b += B * k; n += k; }
        return n > 0 ? C{ (float)(r / n), (float)(g / n), (float)(b / n), 1 } : C{ .2f, .2f, .21f, 1 };
    }
    void over(C c) { for (size_t i = 0; i < p.size(); i += 4) { float k = 1 - p[i + 3]; p[i] += c.r * k; p[i + 1] += c.g * k; p[i + 2] += c.b * k; p[i + 3] = 1; } }
    void tone(float satur, float gain, float top) {
        for (size_t i = 0; i < p.size(); i += 4) { float l = p[i] * .3f + p[i + 1] * .59f + p[i + 2] * .11f; for (int c = 0; c < 3; c++) p[i + c] = std::clamp((l + (p[i + c] - l) * satur) * gain, 0.f, p[i + 3]); float m = std::max({ p[i], p[i + 1], p[i + 2] }); if (m > top) for (int c = 0; c < 3; c++) p[i + c] *= top / m; }
    }
    // Затемнение в цвет фона: k(x, y) - доля фона, координаты 0..1
    template <class F> void shade(C c, F k) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float* d = at(x, y), t = k((x + .5f) / w, (y + .5f) / h); d[0] = lerp(d[0], c.r, t); d[1] = lerp(d[1], c.g, t); d[2] = lerp(d[2], c.b, t); } }
    // В 8 бит с шумом, чтобы на тёмных переходах не было полос
    std::vector<uint32_t> pack(bool dither) const {
        std::vector<uint32_t> o((size_t)w * h); uint32_t s = 0x9E3779B9u;
        for (size_t i = 0; i < o.size(); i++) { float n = .5f; if (dither) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; n = (s & 0xFFFF) / 65536.f; } auto q = [&](float v) { return (uint32_t)std::clamp((int)std::floor(v * 255.f + n), 0, 255); }; uint32_t a = (uint32_t)std::clamp((int)(p[i * 4 + 3] * 255.f + .5f), 0, 255); o[i] = a << 24 | std::min(a, q(p[i * 4])) << 16 | std::min(a, q(p[i * 4 + 1])) << 8 | std::min(a, q(p[i * 4 + 2])); }
        return o;
    }
    ID2D1Bitmap* bitmap(ID2D1RenderTarget* rt, bool dither = false) const;
};
// Готовая картинка в 8 бит: вчетверо меньше памяти, чем Img
struct Pix {
    int w = 0, h = 0; std::vector<uint32_t> p; Pix() {} Pix(const Img& i, bool dither) : w(i.w), h(i.h), p(i.pack(dither)) {}
    ID2D1Bitmap* bitmap(ID2D1RenderTarget* rt) const { ID2D1Bitmap* b = nullptr; if (!p.empty()) rt->CreateBitmap(D2D1::SizeU(w, h), p.data(), w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b); return b; }
};
inline ID2D1Bitmap* Img::bitmap(ID2D1RenderTarget* rt, bool dither) const { return Pix(*this, dither).bitmap(rt); }

// ---- где лежат данные и соседние программы ----
static const wchar_t* const kPanel = L"C:\\nubia\\panel\\cerropanel.exe"; static const wchar_t* const kPhone = L"C:\\nubia\\apps\\QmiPhone\\QmiPhone.exe";
inline std::wstring dataDir(const wchar_t* appData) {   // %APPDATA%\WinDeck; данные ранней версии переезжают сами
    std::wstring d = std::wstring(appData) + L"\\WinDeck", o = std::wstring(appData) + L"\\CerroHub"; if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES && !MoveFileW(o.c_str(), d.c_str())) CreateDirectoryW(d.c_str(), nullptr); return d;
}
inline std::wstring ownDir() { wchar_t b[MAX_PATH] = {}; GetModuleFileNameW(nullptr, b, MAX_PATH); std::wstring d = b; d.resize(d.find_last_of(L'\\')); return d; }
inline std::wstring layersDir() {   // DXVK и VKD3D-Proton: рядом с программой или из комплекта для телефона
    std::wstring d = ownDir() + L"\\gamedx"; return GetFileAttributesW((d + L"\\gamedx.ps1").c_str()) != INVALID_FILE_ATTRIBUTES ? d : L"C:\\nubia\\gamedx";
}

// ---- реестр и язык интерфейса (0=авто, 1=EN, 2=RU, 3=ZH) ----
// Общие с панелью телефона ключи лежат в HKLM; без прав администратора настройки хранятся у пользователя
inline DWORD regGet(PCWSTR n, DWORD d) { DWORD v = d, c = 4; if (!RegGetValueW(HKEY_CURRENT_USER, L"Software\\WinDeck", n, RRF_RT_REG_DWORD, nullptr, &v, &c)) return v; c = 4; return RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Cerro", n, RRF_RT_REG_DWORD, nullptr, &v, &c) ? d : v; }
inline void regSet(PCWSTR n, DWORD v) { if (RegSetKeyValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Cerro", n, REG_DWORD, &v, 4)) RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\WinDeck", n, REG_DWORD, &v, 4); else RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\WinDeck", n); }
inline int sysLang() {
    LANGID id = PRIMARYLANGID(GetUserDefaultUILanguage());
    return id == LANG_RUSSIAN ? 2 : id == LANG_CHINESE ? 3 : 1;
}
inline int& langCache() { static int m = -1; return m; }
inline double& langAt() { static double t = -9; return t; }
inline int langMode() {
#ifdef CUI_SHOT
    static int env = []() {
        const wchar_t* e = _wgetenv(L"CUI_LANG");
        if (!e) return 0;
        if (!wcscmp(e, L"en")) return 1;
        if (!wcscmp(e, L"ru")) return 2;
        if (!wcscmp(e, L"zh")) return 3;
        return 0;
    }();
    return env;
#else
    double t = now();
    if (langCache() < 0 || t - langAt() > .35) { langAt() = t; langCache() = std::clamp((int)regGet(L"Lang", 0), 0, 3); }
    return langCache();
#endif
}
inline void setLangMode(int m) { m = std::clamp(m, 0, 3); regSet(L"Lang", (DWORD)m); langCache() = m; langAt() = now(); }
inline int lang() { int m = langMode(); return m ? m : sysLang(); }
inline bool russian() { return lang() == 2; }
inline PCWSTR langCode() { int m = langMode(); return m == 1 ? L"EN" : m == 2 ? L"RU" : m == 3 ? L"中文" : (lang() == 2 ? L"RU" : lang() == 3 ? L"中文" : L"EN"); }
}  // namespace ui
#include "cui_zh.h"
namespace ui {
inline PCWSTR tr(PCWSTR en, PCWSTR ru) { int l = lang(); return l == 2 ? ru : l == 3 ? trZh(en) : en; }
#define TR(en, ru) ui::tr(en, ru)

#ifdef CUI_SHOT
// Только для проверочных сборок: сохранить точки BGRA в PNG
inline bool savePng(const wchar_t* file, const uint32_t* px, int w, int h) {
    IWICImagingFactory* f = nullptr; IWICStream* s = nullptr; IWICBitmapEncoder* e = nullptr; IWICBitmapFrameEncode* fr = nullptr; IPropertyBag2* pb = nullptr; bool ok = false;
    std::vector<uint32_t> o(px, px + (size_t)w * h); for (auto& v : o) v |= 0xFF000000u;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateStream(&s)) && SUCCEEDED(s->InitializeFromFilename(file, GENERIC_WRITE)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&fr, &pb)) && SUCCEEDED(fr->Initialize(pb))) {
        fr->SetSize(w, h); WICPixelFormatGUID g = GUID_WICPixelFormat32bppBGRA; fr->SetPixelFormat(&g); ok = SUCCEEDED(fr->WritePixels(h, w * 4, (UINT)o.size() * 4, (BYTE*)o.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
    }
    if (pb) pb->Release(); if (fr) fr->Release(); if (e) e->Release(); if (s) s->Release(); if (f) f->Release(); return ok;
}
#endif
}  // namespace ui
