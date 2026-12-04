//
//    Copyright (C) 2026
//
//    听雨 design tokens: a rain-on-celadon palette, two themes, and every
//    geometric knob the candidate window and the appearance tuner share.
//

#pragma once

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace TingYu {

// ---------------------------------------------------------------------------
// Palette. Hues are drawn from the subject: 天青 celadon after rain, ink night,
// mist paper, plus full-chroma semantic accents used across the tuner.
// ---------------------------------------------------------------------------
namespace Palette {

inline constexpr COLORREF kInk = RGB(11, 22, 32);          // 夜雨深墨
inline constexpr COLORREF kInkSoft = RGB(22, 36, 47);
inline constexpr COLORREF kMist = RGB(242, 246, 248);      // 雨霁薄雾
inline constexpr COLORREF kPaper = RGB(253, 254, 254);

inline constexpr COLORREF kRain = RGB(23, 120, 143);       // 天青（主色）
inline constexpr COLORREF kRainBright = RGB(47, 163, 189);
inline constexpr COLORREF kRainGlow = RGB(79, 201, 224);
inline constexpr COLORREF kRainDeep = RGB(12, 74, 92);

inline constexpr COLORREF kDroplet = RGB(87, 214, 180);    // 成功 / 荷珠
inline constexpr COLORREF kAmber = RGB(233, 166, 59);      // 警告 / 暮色
inline constexpr COLORREF kCrimson = RGB(228, 87, 107);    // 危险 / 落红
inline constexpr COLORREF kIris = RGB(139, 123, 232);      // 信息 / 紫电
inline constexpr COLORREF kSand = RGB(217, 199, 180);      // 暖中性
inline constexpr COLORREF kSlate = RGB(91, 114, 128);      // 冷中性

inline constexpr COLORREF kWhite = RGB(255, 255, 255);
inline constexpr COLORREF kBlack = RGB(0, 0, 0);

} // namespace Palette

inline COLORREF mix(COLORREF a, COLORREF b, float t) {
    t = (std::max)(0.0f, (std::min)(1.0f, t));
    const auto ch = [t](int x, int y) -> BYTE {
        return static_cast<BYTE>(x + (y - x) * t + 0.5f);
    };
    return RGB(ch(GetRValue(a), GetRValue(b)),
               ch(GetGValue(a), GetGValue(b)),
               ch(GetBValue(a), GetBValue(b)));
}

inline COLORREF lighten(COLORREF c, float t) { return mix(c, Palette::kWhite, t); }
inline COLORREF darken(COLORREF c, float t) { return mix(c, Palette::kBlack, t); }

// Relative luminance, used to keep badge/label text readable on any accent.
inline float luminance(COLORREF c) {
    const auto lin = [](BYTE v) {
        const float s = v / 255.0f;
        return s <= 0.03928f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * lin(GetRValue(c)) + 0.7152f * lin(GetGValue(c)) + 0.0722f * lin(GetBValue(c));
}

inline COLORREF readableOn(COLORREF background) {
    return luminance(background) > 0.42f ? Palette::kInk : Palette::kWhite;
}

// ---------------------------------------------------------------------------
// Candidate window style. All lengths are logical pixels at 96 dpi; the view
// multiplies them by dpiScale so the window is crisp on any monitor.
// ---------------------------------------------------------------------------
struct CandidateStyle {
    bool dark = false;

    // surfaces
    COLORREF background = Palette::kPaper;
    COLORREF backgroundEnd = RGB(238, 244, 247);
    COLORREF border = RGB(201, 216, 224);
    COLORREF divider = RGB(216, 228, 234);

    // text
    COLORREF text = RGB(20, 35, 44);
    COLORREF comment = RGB(107, 132, 148);
    COLORREF preeditText = Palette::kRain;
    COLORREF caret = Palette::kRainBright;
    COLORREF pageText = RGB(124, 147, 161);

    // selection
    COLORREF accent = Palette::kRain;
    COLORREF accentEnd = Palette::kRainBright;
    COLORREF accentText = Palette::kWhite;
    COLORREF commentSelected = RGB(226, 244, 249);

    // index badges
    COLORREF badgeBackground = RGB(223, 235, 241);
    COLORREF badgeText = RGB(61, 100, 117);

    // pointer states
    COLORREF hoverBackground = RGB(232, 242, 246);
    COLORREF hoverBorder = RGB(178, 205, 217);
    COLORREF pressedOverlay = Palette::kInk;

    // depth
    COLORREF shadowColor = RGB(27, 58, 75);
    int shadowAlpha = 78;
    int shadowSize = 18;
    int shadowOffsetY = 5;
    float opacity = 1.0f;

    // geometry
    int radius = 12;
    int borderWidth = 1;
    int padX = 12;
    int padY = 10;
    int itemPadX = 9;
    int itemPadY = 6;
    int rowGap = 3;
    int pillRadius = 8;
    int badgeSize = 21;
    int badgeRadius = 6;
    int badgeGap = 9;
    int commentGap = 9;
    int headerGap = 9;
    int minWidth = 220;
    int columns = 1;
    int columnGap = 18;

    // type
    int fontSize = 16;
    int commentFontSize = 13;
    int preeditFontSize = 15;
    std::wstring fontFace = L"Microsoft YaHei UI";
    std::wstring commentFontFace = L"Consolas";

    // feature switches
    bool showBadges = true;
    bool showPage = true;
    bool showShadow = true;
    bool showPreeditChip = true;
    bool glowSelection = true;

    float dpiScale = 1.0f;

    int px(int logical) const {
        return (std::max)(0, static_cast<int>(logical * dpiScale + 0.5f));
    }
};

inline CandidateStyle lightStyle() {
    CandidateStyle s;
    s.dark = false;
    return s;
}

inline CandidateStyle darkStyle() {
    CandidateStyle s;
    s.dark = true;
    s.background = RGB(27, 44, 54);
    s.backgroundEnd = RGB(16, 30, 38);
    s.border = RGB(46, 71, 86);
    s.divider = RGB(42, 65, 78);

    s.text = RGB(233, 243, 247);
    s.comment = RGB(140, 168, 183);
    s.preeditText = RGB(95, 208, 230);
    s.caret = Palette::kRainGlow;
    s.pageText = RGB(127, 160, 176);

    s.accent = RGB(38, 150, 176);
    s.accentEnd = Palette::kRainGlow;
    s.accentText = RGB(6, 26, 34);
    s.commentSelected = RGB(214, 240, 247);

    s.badgeBackground = RGB(36, 58, 71);
    s.badgeText = RGB(159, 196, 212);

    s.hoverBackground = RGB(34, 54, 66);
    s.hoverBorder = RGB(62, 96, 114);
    s.pressedOverlay = Palette::kBlack;

    s.shadowColor = RGB(0, 8, 12);
    s.shadowAlpha = 120;
    return s;
}

// Named presets offered by the tuner and by the tray "主题" entry.
struct StylePreset {
    const wchar_t* id;
    const wchar_t* label;
    CandidateStyle style;
};

inline const std::vector<StylePreset>& stylePresets() {
    static const std::vector<StylePreset> presets = [] {
        std::vector<StylePreset> out;

        CandidateStyle celadon = lightStyle();
        out.push_back({L"tingyu", L"听雨 · 天青", celadon});

        CandidateStyle night = darkStyle();
        out.push_back({L"night", L"听雨 · 夜雨", night});

        CandidateStyle mist = lightStyle();
        mist.background = RGB(246, 248, 249);
        mist.backgroundEnd = RGB(233, 238, 241);
        mist.accent = Palette::kSlate;
        mist.accentEnd = RGB(122, 146, 161);
        mist.preeditText = Palette::kSlate;
        mist.caret = Palette::kSlate;
        mist.badgeBackground = RGB(226, 232, 236);
        mist.badgeText = RGB(74, 94, 107);
        mist.shadowAlpha = 60;
        out.push_back({L"mist", L"听雨 · 薄雾", mist});

        CandidateStyle amber = lightStyle();
        amber.background = RGB(253, 250, 244);
        amber.backgroundEnd = RGB(246, 238, 226);
        amber.border = RGB(226, 209, 186);
        amber.divider = RGB(232, 219, 200);
        amber.text = RGB(45, 36, 26);
        amber.comment = RGB(140, 118, 92);
        amber.accent = RGB(196, 128, 32);
        amber.accentEnd = Palette::kAmber;
        amber.preeditText = RGB(170, 106, 20);
        amber.caret = Palette::kAmber;
        amber.badgeBackground = RGB(243, 231, 213);
        amber.badgeText = RGB(122, 88, 40);
        amber.hoverBackground = RGB(248, 240, 228);
        amber.hoverBorder = RGB(219, 195, 160);
        amber.shadowColor = RGB(74, 54, 28);
        out.push_back({L"dusk", L"听雨 · 暮笺", amber});

        CandidateStyle iris = darkStyle();
        iris.background = RGB(30, 28, 52);
        iris.backgroundEnd = RGB(18, 17, 34);
        iris.border = RGB(58, 54, 96);
        iris.accent = RGB(112, 96, 214);
        iris.accentEnd = Palette::kIris;
        iris.accentText = Palette::kWhite;
        iris.preeditText = RGB(178, 166, 255);
        iris.caret = Palette::kIris;
        iris.badgeBackground = RGB(45, 42, 78);
        iris.badgeText = RGB(186, 178, 240);
        iris.hoverBackground = RGB(42, 39, 72);
        iris.shadowColor = RGB(8, 6, 20);
        out.push_back({L"iris", L"听雨 · 紫电", iris});

        CandidateStyle contrast = lightStyle();
        contrast.background = Palette::kWhite;
        contrast.backgroundEnd = Palette::kWhite;
        contrast.border = RGB(20, 35, 44);
        contrast.borderWidth = 2;
        contrast.text = Palette::kBlack;
        contrast.comment = RGB(60, 76, 88);
        contrast.accent = RGB(0, 84, 106);
        contrast.accentEnd = RGB(0, 84, 106);
        contrast.badgeBackground = RGB(228, 236, 240);
        contrast.badgeText = RGB(0, 54, 70);
        contrast.shadowAlpha = 0;
        contrast.showShadow = false;
        contrast.fontSize = 19;
        contrast.commentFontSize = 15;
        out.push_back({L"contrast", L"听雨 · 素墨（高对比）", contrast});

        return out;
    }();
    return presets;
}

// ---------------------------------------------------------------------------
// System theme detection. Reads the per-user AppsUseLightTheme value; absent
// key means light, which matches Windows' own default.
// ---------------------------------------------------------------------------
inline bool systemPrefersDark() {
    HKEY key = nullptr;
    const LONG opened = ::RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        0, KEY_QUERY_VALUE, &key);
    if (opened != ERROR_SUCCESS) {
        return false;
    }
    DWORD value = 1;
    DWORD size = sizeof(value);
    DWORD type = REG_DWORD;
    const LONG queried = ::RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, &type,
                                            reinterpret_cast<LPBYTE>(&value), &size);
    ::RegCloseKey(key);
    return queried == ERROR_SUCCESS && type == REG_DWORD && value == 0;
}

// ---------------------------------------------------------------------------
// DPI. GetDpiForWindow only exists on Windows 10 1607+, and the project targets
// 0x0602, so resolve it at runtime instead of raising the target.
// ---------------------------------------------------------------------------
inline UINT dpiForWindow(HWND hwnd) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static GetDpiForWindowFn fn = []() -> GetDpiForWindowFn {
        HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
        if (!user32) {
            return nullptr;
        }
        return reinterpret_cast<GetDpiForWindowFn>(
            reinterpret_cast<void*>(::GetProcAddress(user32, "GetDpiForWindow")));
    }();
    if (fn && hwnd) {
        const UINT dpi = fn(hwnd);
        if (dpi >= 96 && dpi <= 768) {
            return dpi;
        }
    }
    HDC dc = ::GetDC(hwnd);
    const int dpi = dc ? ::GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) {
        ::ReleaseDC(hwnd, dc);
    }
    return dpi > 0 ? static_cast<UINT>(dpi) : 96;
}

} // namespace TingYu