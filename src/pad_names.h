// Названия раскладок геймпада: общие для CerroHub и CerroPad
#pragma once
inline std::wstring PadName(const std::wstring& p) {
    if (p.empty()) return TR(L"Off", L"Выключен"); if (p == L"bar") return TR(L"Side panel", L"Только полоска"); if (p == L"fps_shooter") return TR(L"Shooter", L"Шутер"); if (p == L"action_rpg") return TR(L"Action", L"Экшен"); if (p == L"racing") return TR(L"Racing", L"Гонки"); if (p == L"platformer_2d") return TR(L"Platformer", L"Платформер");
    if (!p.compare(0, 7, L"custom_")) return std::wstring(TR(L"Custom ", L"Свой ")) + p.substr(7); return p;
}
