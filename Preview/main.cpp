//
//    Copyright (C) 2026
//
//    听雨 · 外观调校 — a live appearance studio for the 听雨 candidate window.
//    The stage renders the exact renderer the text service uses, so what you
//    tune here is what ships in the IME.
//

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <functional>
#include <string>
#include <vector>

#include "TingYuBrand.h"
#include "TingYuCandidateView.h"
#include "TingYuDraw.h"
#include "TingYuStyle.h"

namespace {

using namespace TingYu;

constexpr wchar_t kClassName[] = L"TingYuAppearanceStudio";
constexpr UINT_PTR kRainTimer = 1;
constexpr UINT_PTR kPlayTimer = 2;

struct Chrome {
    COLORREF appTop, appBottom, panel, panelBorder, text, muted, faint, track, accent, accentEnd;
    bool dark;
};

Chrome makeChrome(const CandidateStyle& s) {
    Chrome c{};
    c.dark = s.dark;
    c.accent = s.accent;
    c.accentEnd = s.accentEnd;
    if (s.dark) {
        c.appTop = RGB(9, 18, 26);
        c.appBottom = RGB(14, 26, 35);
        c.panel = RGB(18, 32, 42);
        c.panelBorder = RGB(38, 62, 76);
        c.text = RGB(233, 243, 247);
        c.muted = RGB(140, 168, 183);
        c.faint = RGB(96, 122, 138);
        c.track = RGB(34, 54, 66);
    } else {
        c.appTop = RGB(232, 238, 242);
        c.appBottom = RGB(214, 226, 233);
        c.panel = RGB(252, 253, 254);
        c.panelBorder = RGB(198, 214, 223);
        c.text = RGB(20, 35, 44);
        c.muted = RGB(107, 132, 148);
        c.faint = RGB(146, 165, 178);
        c.track = RGB(223, 235, 241);
    }
    return c;
}

struct Sample {
    const wchar_t* label;
    std::wstring preedit;
    int cursor;
    std::vector<CandidateItem> items;
    int columns;
};

const std::vector<Sample>& samples() {
    static const std::vector<Sample> data = {
        {L"词语", L"ting'yuv", 8,
         {{L"听雨", L"ting yu", L'1'}, {L"停雨", L"", L'2'}, {L"亭宇", L"", L'3'},
          {L"庭宇", L"", L'4'}, {L"汀屿", L"", L'5'}}, 1},
        {L"整句", L"yi'lian'shu'yu'man'zhi'qing'yin", 30,
         {{L"一帘疏雨，满纸清音", L"", L'1'}, {L"一帘疏雨满纸清音", L"", L'2'},
          {L"一帘书雨，满纸清音", L"", L'3'}}, 1},
        {L"横排", L"", 0,
         {{L"现在", L"xian'zai", L'1'}, {L"先在", L"", L'2'}, {L"陷在", L"", L'3'},
          {L"线", L"", L'4'}, {L"限", L"", L'5'}, {L"显", L"", L'6'},
          {L"县", L"", L'7'}, {L"鲜", L"", L'8'}, {L"闲", L"", L'9'}}, 3},
        {L"かな", L"あっt", 3,
         {{L"あっ", L"", L'1'}, {L"アッ", L"", L'2'}, {L"合っ", L"", L'3'},
          {L"会っ", L"", L'4'}, {L"あッ", L"", L'5'}}, 1},
    };
    return data;
}

struct Control {
    enum Kind { Section, Slider, Toggle, Stepper, Segmented, Swatches, Button };
    Kind kind = Section;
    std::wstring label;
    float y = 0, h = 0;
    Gdiplus::RectF rect;

    int* ival = nullptr;
    float* fval = nullptr;
    float minv = 0, maxv = 1, step = 1;
    std::wstring unit;

    bool* bval = nullptr;
    int smin = 1, smax = 5;

    std::vector<std::wstring> options;
    int* segval = nullptr;

    std::vector<COLORREF> colors;
    COLORREF* cval = nullptr;

    std::function<void()> action;
    bool primary = false;
    int slot = 2; // 0 left half, 1 right half, 2 full width

    float value() const { return fval ? *fval : static_cast<float>(ival ? *ival : 0); }
    void setValue(float v) {
        v = (std::max)(minv, (std::min)(maxv, v));
        if (step > 0) v = std::round(v / step) * step;
        if (fval) *fval = v;
        if (ival) *ival = static_cast<int>(v + 0.5f);
    }
    bool isPresetRow() const { return kind == Swatches && cval == nullptr; }
};

bool hitRect(const Gdiplus::RectF& r, float x, float y) {
    return x >= r.X && x < r.X + r.Width && y >= r.Y && y < r.Y + r.Height;
}

class Studio {
public:
    bool create(HINSTANCE inst) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Studio::proc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        wc.hIcon = ::LoadIconW(nullptr, IDI_APPLICATION);
        if (!::RegisterClassExW(&wc) && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return false;
        }
        hwnd_ = ::CreateWindowExW(0, kClassName, L"听雨 · 外观调校", WS_OVERLAPPEDWINDOW,
                                  CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
                                  nullptr, nullptr, inst, this);
        if (!hwnd_) {
            return false;
        }
        dpi_ = static_cast<float>(TingYu::dpiForWindow(hwnd_)) / 96.0f;
        buildControls();
        layout();
        syncModel();
        ::SetTimer(hwnd_, kRainTimer, 33, nullptr);
        ::SetTimer(hwnd_, kPlayTimer, 620, nullptr);
        ::ShowWindow(hwnd_, SW_SHOW);
        ::UpdateWindow(hwnd_);
        return true;
    }

    HWND hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        Studio* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = static_cast<Studio*>(cs->lpCreateParams);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd_ = hwnd;
        } else {
            self = reinterpret_cast<Studio*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        return self ? self->wndProc(msg, wp, lp) : ::DefWindowProcW(hwnd, msg, wp, lp);
    }

    LRESULT wndProc(UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_SIZE:
            layout();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        case WM_DPICHANGED: {
            const RECT* r = reinterpret_cast<const RECT*>(lp);
            ::SetWindowPos(hwnd_, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                           SWP_NOACTIVATE | SWP_NOZORDER);
            dpi_ = static_cast<float>(TingYu::dpiForWindow(hwnd_)) / 96.0f;
            layout();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT:
            paint();
            return 0;
        case WM_LBUTTONDOWN:
            onDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            return 0;
        case WM_MOUSEMOVE:
            onMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            return 0;
        case WM_LBUTTONUP:
            onUp();
            return 0;
        case WM_MOUSEWHEEL:
            onWheel(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        case WM_MOUSELEAVE:
            tracking_ = false;
            hoverControl_ = -1;
            hoverScrollbar_ = false;
            stageHover_ = -1;
            syncModel();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        case WM_KEYDOWN:
            onKey(static_cast<UINT>(wp));
            return 0;
        case WM_TIMER:
            if (wp == kRainTimer) {
                rainPhase_ += 0.033f;
                if (rainOn_) ::InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (wp == kPlayTimer) {
                bool dirty = false;
                if (playOn_) {
                    playTick_++;
                    if (playTick_ % 2 == 0) {
                        selection_ = (selection_ + 1) % (std::max)(1, (int)model_.items.size());
                        dirty = true;
                    }
                    if (playTick_ % 8 == 0) {
                        page_ = page_ % 4 + 1;
                        dirty = true;
                    }
                }
                if (toast_.until && ::GetTickCount64() > toast_.until) {
                    toast_.until = 0;
                    dirty = true;
                }
                if (dirty) {
                    syncModel();
                    ::InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
            return 0;
        case WM_DESTROY:
            ::KillTimer(hwnd_, kRainTimer);
            ::KillTimer(hwnd_, kPlayTimer);
            ::PostQuitMessage(0);
            return 0;
        default:
            return ::DefWindowProcW(hwnd_, msg, wp, lp);
        }
    }

    // -- style helpers ----------------------------------------------------
    void applyNeutralSet(bool dark) {
        const CandidateStyle base = dark ? darkStyle() : lightStyle();
        style_.dark = dark;
        style_.background = base.background;
        style_.backgroundEnd = base.backgroundEnd;
        style_.border = base.border;
        style_.divider = base.divider;
        style_.text = base.text;
        style_.comment = base.comment;
        style_.commentSelected = base.commentSelected;
        style_.badgeBackground = base.badgeBackground;
        style_.badgeText = base.badgeText;
        style_.hoverBackground = base.hoverBackground;
        style_.hoverBorder = base.hoverBorder;
        style_.pageText = base.pageText;
        style_.shadowColor = base.shadowColor;
        style_.shadowAlpha = base.shadowAlpha;
        style_.accentText = base.accentText;
        style_.preeditText = dark ? lighten(style_.accent, 0.35f) : style_.accent;
        style_.caret = style_.accentEnd;
    }

    void deriveFromBackground() {
        const bool dark = luminance(style_.background) < 0.35f;
        style_.dark = dark;
        style_.backgroundEnd = dark ? lighten(style_.background, 0.05f) : darken(style_.background, 0.03f);
        style_.border = dark ? lighten(style_.background, 0.16f) : darken(style_.background, 0.16f);
        style_.divider = dark ? lighten(style_.background, 0.12f) : darken(style_.background, 0.10f);
        style_.badgeBackground = dark ? lighten(style_.background, 0.10f) : darken(style_.background, 0.07f);
        style_.hoverBackground = dark ? lighten(style_.background, 0.08f) : darken(style_.background, 0.045f);
        style_.hoverBorder = dark ? lighten(style_.background, 0.20f) : darken(style_.background, 0.18f);
        style_.text = dark ? RGB(233, 243, 247) : RGB(20, 35, 44);
        style_.comment = dark ? RGB(140, 168, 183) : RGB(107, 132, 148);
        style_.badgeText = dark ? lighten(style_.comment, 0.2f) : darken(style_.comment, 0.25f);
        style_.pageText = style_.comment;
        style_.shadowColor = dark ? RGB(0, 6, 10) : darken(style_.background, 0.62f);
    }

    void refreshAccent() {
        style_.accentEnd = lighten(style_.accent, style_.dark ? 0.22f : 0.14f);
        style_.preeditText = style_.dark ? lighten(style_.accent, 0.35f) : style_.accent;
        style_.caret = style_.accentEnd;
        style_.accentText = readableOn(style_.accent);
        style_.commentSelected = mix(style_.accentText, style_.accent, 0.25f);
    }

    void applyThemeAndFont() {
        static const wchar_t* kFaces[] = {L"Microsoft YaHei UI", L"Segoe UI", L"SimSun", L"Consolas"};
        style_.fontFace = kFaces[fontIndex_];
        const bool dark = themeMode_ == 2 || (themeMode_ == 0 && systemPrefersDark());
        applyNeutralSet(dark);
        refreshAccent();
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void applyPreset(int index) {
        const auto& presets = stylePresets();
        if (index < 0 || index >= (int)presets.size()) return;
        const CandidateStyle keep = style_;
        style_ = presets[index].style;
        style_.fontFace = keep.fontFace;
        style_.fontSize = keep.fontSize;
        style_.commentFontSize = keep.commentFontSize;
        style_.columns = keep.columns;
        style_.columnGap = keep.columnGap;
        style_.radius = keep.radius;
        style_.opacity = keep.opacity;
        presetIndex_ = index;
        themeMode_ = style_.dark ? 2 : 1;
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void reset() {
        style_ = lightStyle();
        themeMode_ = 0;
        presetIndex_ = 0;
        fontIndex_ = 0;
        sampleIndex_ = 0;
        selection_ = 0;
        page_ = 1;
        scroll_ = 0;
        applyThemeAndFont();
        layout();
        toast(L"已重置为默认天青主题");
    }

    void randomize() {
        const auto& presets = stylePresets();
        const DWORD tick = ::GetTickCount();
        presetIndex_ = tick % presets.size();
        style_ = presets[presetIndex_].style;
        style_.radius = 4 + tick % 18;
        style_.fontSize = 13 + (tick / 7) % 12;
        style_.shadowSize = 6 + (tick / 13) % 22;
        style_.columns = 1 + (tick / 31) % 3;
        style_.opacity = 0.8f + ((tick / 17) % 20) / 100.0f;
        themeMode_ = style_.dark ? 2 : 1;
        refreshAccent();
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
        toast(L"已随机一套外观");
    }

    void syncModel() {
        const Sample& s = samples()[sampleIndex_];
        model_.preedit = s.preedit;
        model_.preeditCursor = s.cursor;
        model_.items = s.items;
        model_.selection = (std::min)(selection_, (std::max)(0, (int)s.items.size() - 1));
        model_.hover = stageHover_;
        model_.useCursor = true;
        model_.page.visible = style_.showPage;
        model_.page.current = page_;
        model_.page.total = 4;
        view_.setStyle(style_);
        view_.setModel(model_);
    }

    // -- controls ---------------------------------------------------------
    void buildControls() {
        controls_.clear();
        presetNames_.clear();
        int pairSlot = 0;
        auto section = [&](const wchar_t* t) {
            Control c; c.kind = Control::Section; c.label = t; c.h = 34; controls_.push_back(c);
        };
        auto slider = [&](const wchar_t* t, int* iv, float* fv, float lo, float hi, float st,
                          const wchar_t* unit) {
            Control c; c.kind = Control::Slider; c.label = t; c.ival = iv; c.fval = fv;
            c.minv = lo; c.maxv = hi; c.step = st; c.unit = unit ? unit : L""; c.h = 46;
            controls_.push_back(c);
        };
        auto toggle = [&](const wchar_t* t, bool* bv) {
            Control c; c.kind = Control::Toggle; c.label = t; c.bval = bv; c.h = 32;
            controls_.push_back(c);
        };
        auto stepper = [&](const wchar_t* t, int* iv, int lo, int hi) {
            Control c; c.kind = Control::Stepper; c.label = t; c.ival = iv; c.smin = lo; c.smax = hi;
            c.h = 36; controls_.push_back(c);
        };
        auto seg = [&](const wchar_t* t, std::vector<std::wstring> opts, int* iv) {
            Control c; c.kind = Control::Segmented; c.label = t; c.options = std::move(opts);
            c.segval = iv; c.h = 42; controls_.push_back(c);
        };
        auto swatches = [&](const wchar_t* t, std::vector<COLORREF> cols, COLORREF* cv) {
            Control c; c.kind = Control::Swatches; c.label = t; c.colors = std::move(cols);
            c.cval = cv; c.h = 46; controls_.push_back(c);
        };
        auto button = [&](const wchar_t* t, std::function<void()> fn, bool primary, bool wide) {
            Control c; c.kind = Control::Button; c.label = t; c.action = std::move(fn);
            c.primary = primary; c.h = 38;
            c.slot = wide ? 2 : (pairSlot++ % 2);
            controls_.push_back(c);
        };

        section(L"主题");
        seg(L"明暗", {L"跟随系统", L"明亮", L"夜雨"}, &themeMode_);
        {
            Control c; c.kind = Control::Swatches; c.label = L"预设";
            for (const auto& p : stylePresets()) {
                c.colors.push_back(p.style.accent);
                presetNames_.push_back(p.label);
            }
            c.h = 62;
            controls_.push_back(c);
        }

        section(L"字形");
        seg(L"字体", {L"雅黑", L"Segoe", L"宋体", L"等宽"}, &fontIndex_);
        slider(L"候选字号", &style_.fontSize, nullptr, 10, 28, 1, L"px");
        slider(L"注释字号", &style_.commentFontSize, nullptr, 9, 22, 1, L"px");

        section(L"形态");
        slider(L"圆角", &style_.radius, nullptr, 0, 24, 1, L"px");
        slider(L"内边距", &style_.padX, nullptr, 4, 24, 1, L"px");
        slider(L"行距", &style_.rowGap, nullptr, 0, 14, 1, L"px");
        stepper(L"每行列数", &style_.columns, 1, 5);
        slider(L"列间距", &style_.columnGap, nullptr, 0, 40, 1, L"px");
        slider(L"最小宽度", &style_.minWidth, nullptr, 120, 420, 4, L"px");

        section(L"质感");
        slider(L"阴影", &style_.shadowSize, nullptr, 0, 32, 1, L"px");
        slider(L"不透明度", nullptr, &style_.opacity, 0.4f, 1.0f, 0.01f, L"");
        toggle(L"选中光晕", &style_.glowSelection);
        toggle(L"序号徽标", &style_.showBadges);
        toggle(L"页码指示", &style_.showPage);
        toggle(L"拼音 chips", &style_.showPreeditChip);

        section(L"色彩");
        swatches(L"主色", {Palette::kRain, Palette::kRainBright, Palette::kDroplet,
                          Palette::kAmber, Palette::kCrimson, Palette::kIris, Palette::kSlate},
                 &style_.accent);
        swatches(L"底色", {Palette::kPaper, Palette::kMist, RGB(253, 250, 244),
                          RGB(27, 44, 54), RGB(30, 28, 52), Palette::kInk},
                 &style_.background);
        button(L"自定义主色…", [this] { pickColor(true); }, false, false);
        button(L"自定义底色…", [this] { pickColor(false); }, false, false);

        section(L"演示");
        seg(L"示例", {L"词语", L"整句", L"横排", L"かな"}, &sampleIndex_);
        toggle(L"自动演示", &playOn_);
        toggle(L"雨幕背景", &rainOn_);
        toggle(L"文稿底衬", &backdropOn_);

        section(L"操作");
        button(L"重置", [this] { reset(); }, false, false);
        button(L"随机", [this] { randomize(); }, false, false);
        button(L"导出 JSON", [this] { exportFile(false); }, false, false);
        button(L"导出 YAML", [this] { exportFile(true); }, false, false);
        button(L"应用到输入法", [this] { applyToIme(); }, true, true);

        float y = 8;
        float lastButtonY = -1;
        for (auto& c : controls_) {
            if (c.kind == Control::Button && c.slot == 1 && lastButtonY >= 0) {
                c.y = lastButtonY;
            } else {
                c.y = y;
                y += c.h + 6;
                if (c.kind == Control::Button && c.slot == 0) lastButtonY = c.y;
            }
        }
        contentH_ = y + 8;
    }

    void pickColor(bool accent) {
        static COLORREF custom[16] = {0};
        CHOOSECOLORW cc{};
        cc.lStructSize = sizeof(cc);
        cc.hwndOwner = hwnd_;
        cc.lpCustColors = custom;
        cc.rgbResult = accent ? style_.accent : style_.background;
        cc.Flags = CC_FULLOPEN | CC_RGBINIT;
        if (!::ChooseColorW(&cc)) return;
        if (accent) {
            style_.accent = cc.rgbResult;
            refreshAccent();
        } else {
            style_.background = cc.rgbResult;
            deriveFromBackground();
            refreshAccent();
        }
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    // -- export -----------------------------------------------------------
    static std::wstring hexOf(COLORREF c) {
        wchar_t b[16];
        swprintf(b, 16, L"#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
        return b;
    }

    std::wstring jsonText() const {
        std::wstring out = L"{\n";
        const auto line = [&](const wchar_t* k, const std::wstring& v, bool comma = true) {
            out += L"  \"" + std::wstring(k) + L"\": " + v + (comma ? L"," : L"") + L"\n";
        };
        line(L"candFontName", L"\"" + style_.fontFace + L"\"");
        line(L"candCommentFontName", L"\"" + style_.commentFontFace + L"\"");
        line(L"candFontSize", std::to_wstring(style_.fontSize));
        line(L"candCommentFontSize", std::to_wstring(style_.commentFontSize));
        line(L"candPerRow", std::to_wstring(style_.columns));
        line(L"candSpacing", std::to_wstring(style_.columnGap));
        line(L"candUseCursor", L"true");
        line(L"candTheme", themeMode_ == 2 ? L"\"dark\"" : (themeMode_ == 1 ? L"\"light\"" : L"\"auto\""));
        line(L"candRadius", std::to_wstring(style_.radius));
        line(L"candShadowSize", std::to_wstring(style_.shadowSize));
        wchar_t op[32];
        swprintf(op, 32, L"%.2f", style_.opacity);
        line(L"candOpacity", op);
        line(L"candShowBadges", style_.showBadges ? L"true" : L"false");
        line(L"candShowPage", style_.showPage ? L"true" : L"false");
        line(L"candGlow", style_.glowSelection ? L"true" : L"false");
        line(L"candBackgroundColor", L"\"" + hexOf(style_.background) + L"\"");
        line(L"candHighlightColor", L"\"" + hexOf(style_.accent) + L"\"");
        line(L"candTextColor", L"\"" + hexOf(style_.text) + L"\"");
        line(L"candHighlightTextColor", L"\"" + hexOf(style_.accentText) + L"\"");
        line(L"candCommentColor", L"\"" + hexOf(style_.comment) + L"\"");
        line(L"candCommentHighlightColor", L"\"" + hexOf(style_.commentSelected) + L"\"", false);
        out += L"}\n";
        return out;
    }

    std::wstring yamlText() const {
        std::wstring out = L"# 听雨输入法外观皮肤\n";
        const auto kv = [&](const wchar_t* k, const std::wstring& v) {
            out += std::wstring(k) + L": " + v + L"\n";
        };
        kv(L"candFontName", style_.fontFace);
        kv(L"candCommentFontName", style_.commentFontFace);
        kv(L"candFontSize", std::to_wstring(style_.fontSize));
        kv(L"candCommentFontSize", std::to_wstring(style_.commentFontSize));
        kv(L"candPerRow", std::to_wstring(style_.columns));
        kv(L"candSpacing", std::to_wstring(style_.columnGap));
        kv(L"candTheme", themeMode_ == 2 ? L"dark" : (themeMode_ == 1 ? L"light" : L"auto"));
        kv(L"candRadius", std::to_wstring(style_.radius));
        kv(L"candShadowSize", std::to_wstring(style_.shadowSize));
        kv(L"candBackgroundColor", hexOf(style_.background));
        kv(L"candHighlightColor", hexOf(style_.accent));
        kv(L"candTextColor", hexOf(style_.text));
        kv(L"candHighlightTextColor", hexOf(style_.accentText));
        kv(L"candCommentColor", hexOf(style_.comment));
        kv(L"candCommentHighlightColor", hexOf(style_.commentSelected));
        return out;
    }

    bool writeUtf8(const std::wstring& path, const std::wstring& text) {
        HANDLE h = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        const int len = ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(),
                                              nullptr, 0, nullptr, nullptr);
        std::string utf8(len, '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), utf8.data(), len, nullptr, nullptr);
        DWORD written = 0;
        const BOOL ok = ::WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
        ::CloseHandle(h);
        return ok && written == (DWORD)utf8.size();
    }

    void exportFile(bool yaml) {
        wchar_t file[MAX_PATH] = L"tingyu-skin.";
        wcscat_s(file, yaml ? L"yaml" : L"json");
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd_;
        ofn.lpstrFilter = yaml ? L"YAML 皮肤 (*.yaml)\0*.yaml\0所有文件\0*.*\0"
                               : L"JSON 外观配置 (*.json)\0*.json\0所有文件\0*.*\0";
        ofn.lpstrFile = file;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = yaml ? L"yaml" : L"json";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!::GetSaveFileNameW(&ofn)) return;
        if (writeUtf8(file, yaml ? yamlText() : jsonText())) {
            toast(std::wstring(L"已导出 ") + file);
        } else {
            toast(L"导出失败：无法写入文件");
        }
    }

    void applyToIme() {
        const int answer = ::MessageBoxW(hwnd_,
            L"将把当前外观写入输入法的 appearance_config.json。\n"
            L"原有文件会先备份为 appearance_config.json.bak。\n\n继续？",
            L"听雨 · 应用到输入法", MB_OKCANCEL | MB_ICONQUESTION);
        if (answer != IDOK) return;
        wchar_t appdata[MAX_PATH] = L"";
        if (!::GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH)) {
            toast(L"找不到 APPDATA 目录");
            return;
        }
        const std::wstring dir = std::wstring(appdata) + L"\\Moqi";
        ::CreateDirectoryW(dir.c_str(), nullptr);
        const std::wstring path = dir + L"\\appearance_config.json";
        if (::GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
            ::CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
        }
        if (writeUtf8(path, jsonText())) {
            toast(L"已应用，重启输入法引擎后生效");
        } else {
            toast(L"写入失败：无法打开配置文件");
        }
    }

    void toast(const std::wstring& text) {
        toast_.text = text;
        toast_.until = ::GetTickCount64() + 2600;
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    // -- layout -----------------------------------------------------------
    void layout() {
        dpi_ = static_cast<float>(TingYu::dpiForWindow(hwnd_)) / 96.0f;
        RECT rc{};
        ::GetClientRect(hwnd_, &rc);
        clientW_ = rc.right;
        clientH_ = rc.bottom;
        const float s = dpi_;
        headerH_ = 64 * s;
        const float gap = 16 * s;
        panelW_ = 372 * s;
        panelRect_ = rectF(gap, headerH_ + gap * 0.5f, panelW_,
                           (std::max)(120.0f, clientH_ - headerH_ - gap * 1.5f));
        stageRect_ = rectF(panelRect_.X + panelW_ + gap, panelRect_.Y,
                           (std::max)(220.0f, clientW_ - panelRect_.X - panelW_ - gap * 2),
                           panelRect_.Height);
        const float pad = 18 * s;
        const float innerW = panelW_ - pad * 2 - 12 * s;
        for (auto& c : controls_) {
            Gdiplus::RectF r(panelRect_.X + pad, panelRect_.Y + 10 * s + c.y * s - scroll_,
                             innerW, c.h * s);
            if (c.kind == Control::Button && c.slot != 2) {
                const float half = (innerW - 8 * s) * 0.5f;
                r.Width = half;
                if (c.slot == 1) r.X += half + 8 * s;
            }
            c.rect = r;
        }
        contentHpx_ = contentH_ * s;
        const float viewH = panelRect_.Height - 20 * s;
        maxScroll_ = (std::max)(0.0f, contentHpx_ - viewH);
        scroll_ = (std::max)(0.0f, (std::min)(scroll_, maxScroll_));
        for (auto& c : controls_) {
            c.rect.Y = panelRect_.Y + 10 * s + c.y * s - scroll_;
        }
        scrollbarRect_ = rectF(panelRect_.X + panelW_ - 9 * s, panelRect_.Y + 10 * s, 4 * s, viewH);
    }

    // -- paint ------------------------------------------------------------
    void paint() {
        PAINTSTRUCT ps{};
        HDC hdc = ::BeginPaint(hwnd_, &ps);
        if (clientW_ <= 0 || clientH_ <= 0 || !back_.resize(clientW_, clientH_)) {
            ::EndPaint(hwnd_, &ps);
            return;
        }
        Gdiplus::Graphics& g = back_.graphics();
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        chrome_ = makeChrome(style_);
        paintBackground(g);
        paintHeader(g);
        paintPanel(g);
        paintStage(g);
        paintToast(g);
        ::BitBlt(hdc, 0, 0, clientW_, clientH_, back_.dc(), 0, 0, SRCCOPY);
        ::EndPaint(hwnd_, &ps);
    }

    void paintBackground(Gdiplus::Graphics& g) {
        fillRoundedGradient(g, rectF(0, 0, (float)clientW_, (float)clientH_), 0,
                            color(chrome_.appTop), color(chrome_.appBottom), false);
        Gdiplus::GraphicsPath glow;
        glow.AddEllipse(rectF(clientW_ * 0.55f, -clientH_ * 0.35f, clientW_ * 0.7f, clientH_ * 0.9f));
        Gdiplus::PathGradientBrush pg(&glow);
        pg.SetCenterColor(colorA(chrome_.accent, chrome_.dark ? 0.16f : 0.12f));
        Gdiplus::Color edge = colorA(chrome_.accent, 0.0f);
        INT n = 1;
        pg.SetSurroundColors(&edge, &n);
        g.FillPath(&pg, &glow);
    }

    void paintHeader(Gdiplus::Graphics& g) {
        const float s = dpi_;
        const Gdiplus::Font* title = fonts_.font(L"Microsoft YaHei UI", 26 * s, Gdiplus::FontStyleBold);
        const Gdiplus::Font* sub = fonts_.font(L"Microsoft YaHei UI", 12 * s, Gdiplus::FontStyleRegular);
        drawText(g, kProductName, *title, color(chrome_.accent), 22 * s, 10 * s);
        const float titleW = measureText(g, kProductName, *title).Width;
        drawText(g, L"· 外观调校", *title, color(chrome_.text), 22 * s + titleW + 8 * s, 10 * s);
        drawText(g, kTagline, *sub, color(chrome_.muted), 22 * s, 44 * s);
        const float bw = 92 * s, bh = 30 * s;
        float x = clientW_ - 22 * s - bw;
        headerRain_ = rectF(x, 18 * s, bw, bh);
        paintChipToggle(g, headerRain_, L"雨幕", rainOn_);
        x -= bw + 10 * s;
        headerPlay_ = rectF(x, 18 * s, bw, bh);
        paintChipToggle(g, headerPlay_, L"演示", playOn_);
    }

    void paintChipToggle(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
                         const std::wstring& label, bool on) {
        const float r = box.Height * 0.5f;
        fillRounded(g, box, r, on ? colorA(chrome_.accent, 0.20f) : colorA(chrome_.track, 0.7f));
        strokeRounded(g, box, r, on ? colorA(chrome_.accent, 0.7f) : color(chrome_.panelBorder), 1.0f);
        const Gdiplus::Font* f = fonts_.font(L"Microsoft YaHei UI", 12 * dpi_, Gdiplus::FontStyleRegular);
        const float dot = 6 * dpi_;
        fillRounded(g, rectF(box.X + 12 * dpi_, box.Y + (box.Height - dot) * 0.5f, dot, dot),
                    dot * 0.5f, on ? color(chrome_.accentEnd) : color(chrome_.faint));
        drawText(g, label, *f, on ? color(chrome_.text) : color(chrome_.muted),
                 box.X + 24 * dpi_, box.Y + (box.Height - measureText(g, label, *f).Height) * 0.5f);
    }

    void paintPanel(Gdiplus::Graphics& g) {
        const float s = dpi_;
        fillRounded(g, panelRect_, 14 * s, colorA(chrome_.panel, chrome_.dark ? 0.94f : 0.97f));
        strokeRounded(g, panelRect_, 14 * s, color(chrome_.panelBorder), 1.0f);
        Gdiplus::Region clip(Gdiplus::Rect((INT)panelRect_.X, (INT)panelRect_.Y,
                                           (INT)panelRect_.Width, (INT)panelRect_.Height));
        g.SetClip(&clip);
        for (size_t i = 0; i < controls_.size(); ++i) {
            paintControl(g, controls_[i], (int)i);
        }
        g.ResetClip();
        paintScrollbar(g);
    }

    void paintScrollbar(Gdiplus::Graphics& g) {
        if (maxScroll_ <= 0) return;
        const float s = dpi_;
        fillRounded(g, scrollbarRect_, 2 * s, colorA(chrome_.track, 0.6f));
        const float viewH = scrollbarRect_.Height;
        const float thumbH = (std::max)(28 * s, viewH * viewH / (contentHpx_ + viewH));
        const float t = maxScroll_ > 0 ? scroll_ / maxScroll_ : 0;
        const float thumbY = scrollbarRect_.Y + t * (viewH - thumbH);
        const bool hot = hoverScrollbar_ || dragScrollbar_;
        fillRounded(g, rectF(scrollbarRect_.X - (hot ? 1 * s : 0), thumbY,
                             scrollbarRect_.Width + (hot ? 2 * s : 0), thumbH),
                    2 * s, hot ? color(chrome_.accentEnd) : colorA(chrome_.accent, 0.65f));
    }

    void paintControl(Gdiplus::Graphics& g, Control& c, int index) {
        const float s = dpi_;
        if (c.rect.Y + c.rect.Height < panelRect_.Y || c.rect.Y > panelRect_.Y + panelRect_.Height) return;
        const bool hot = hoverControl_ == index;
        const Gdiplus::Font* label = fonts_.font(L"Microsoft YaHei UI", 12.5f * s, Gdiplus::FontStyleRegular);
        const Gdiplus::Font* smallFont = fonts_.font(L"Microsoft YaHei UI", 11 * s, Gdiplus::FontStyleRegular);
        const Gdiplus::Font* bold = fonts_.font(L"Microsoft YaHei UI", 12 * s, Gdiplus::FontStyleBold);

        switch (c.kind) {
        case Control::Section: {
            drawText(g, c.label, *bold, color(chrome_.accent), c.rect.X, c.rect.Y + 8 * s);
            const float w = measureText(g, c.label, *bold).Width;
            Gdiplus::Pen pen(colorA(chrome_.panelBorder, 0.9f), 1.0f);
            g.DrawLine(&pen, c.rect.X + w + 10 * s, c.rect.Y + 15 * s,
                       c.rect.X + c.rect.Width, c.rect.Y + 15 * s);
            break;
        }
        case Control::Slider: {
            drawText(g, c.label, *label, color(chrome_.text), c.rect.X, c.rect.Y);
            wchar_t num[32];
            if (c.fval) swprintf(num, 32, L"%.0f%%", c.value() * 100);
            else swprintf(num, 32, L"%d", (int)c.value());
            const std::wstring val = std::wstring(num) + (c.fval ? L"" : c.unit);
            const float vw = measureText(g, val, *smallFont).Width;
            drawText(g, val, *smallFont, color(chrome_.accentEnd),
                     c.rect.X + c.rect.Width - vw, c.rect.Y + 1 * s);
            const float trackY = c.rect.Y + 26 * s;
            const float trackH = 6 * s;
            fillRounded(g, rectF(c.rect.X, trackY, c.rect.Width, trackH), trackH * 0.5f,
                        color(chrome_.track));
            const float t = (c.value() - c.minv) / (std::max)(0.0001f, c.maxv - c.minv);
            const float fillW = (std::max)(trackH, c.rect.Width * t);
            fillRoundedGradient(g, rectF(c.rect.X, trackY, fillW, trackH), trackH * 0.5f,
                                color(chrome_.accent), color(chrome_.accentEnd), true);
            const float thumbX = c.rect.X + c.rect.Width * t;
            const float tr = (hot || dragControl_ == index ? 9 : 7.5f) * s;
            const Gdiplus::RectF thumb(thumbX - tr, trackY + trackH * 0.5f - tr, tr * 2, tr * 2);
            fillRounded(g, thumb, tr, color(chrome_.panel));
            strokeRounded(g, thumb, tr, color(chrome_.accentEnd), 2 * s);
            break;
        }
        case Control::Toggle: {
            drawText(g, c.label, *label, color(chrome_.text), c.rect.X,
                     c.rect.Y + (c.rect.Height - measureText(g, c.label, *label).Height) * 0.5f);
            const float w = 40 * s, h = 22 * s;
            const Gdiplus::RectF box(c.rect.X + c.rect.Width - w,
                                     c.rect.Y + (c.rect.Height - h) * 0.5f, w, h);
            const bool on = c.bval && *c.bval;
            fillRounded(g, box, h * 0.5f, on ? color(chrome_.accent) : color(chrome_.track));
            const float knob = h - 6 * s;
            const float kx = on ? box.X + w - knob - 3 * s : box.X + 3 * s;
            fillRounded(g, rectF(kx, box.Y + 3 * s, knob, knob), knob * 0.5f,
                        on ? color(Palette::kWhite) : color(chrome_.faint));
            break;
        }
        case Control::Stepper: {
            drawText(g, c.label, *label, color(chrome_.text), c.rect.X,
                     c.rect.Y + (c.rect.Height - measureText(g, c.label, *label).Height) * 0.5f);
            const float bw = 26 * s;
            const float total = bw * 2 + 44 * s;
            const float x0 = c.rect.X + c.rect.Width - total;
            stepMinus_ = rectF(x0, c.rect.Y + (c.rect.Height - bw) * 0.5f, bw, bw);
            stepPlus_ = rectF(x0 + bw + 44 * s, c.rect.Y + (c.rect.Height - bw) * 0.5f, bw, bw);
            paintStepBox(g, stepMinus_, L"−");
            paintStepBox(g, stepPlus_, L"+");
            wchar_t val[16];
            swprintf(val, 16, L"%d", c.ival ? *c.ival : 0);
            drawTextCentered(g, val, *bold, color(chrome_.accentEnd),
                             rectF(x0 + bw, c.rect.Y, 44 * s, c.rect.Height));
            break;
        }
        case Control::Segmented: {
            drawText(g, c.label, *label, color(chrome_.muted), c.rect.X, c.rect.Y);
            const float y = c.rect.Y + 18 * s;
            const float h = c.rect.Height - 18 * s;
            const float w = c.rect.Width / (std::max)(static_cast<size_t>(1), c.options.size());
            fillRounded(g, rectF(c.rect.X, y, c.rect.Width, h), 8 * s, color(chrome_.track));
            for (size_t i = 0; i < c.options.size(); ++i) {
                const Gdiplus::RectF cell(c.rect.X + i * w, y, w, h);
                const bool active = c.segval && *c.segval == (int)i;
                if (active) {
                    fillRoundedGradient(g, rectF(cell.X + 2 * s, cell.Y + 2 * s,
                                                 cell.Width - 4 * s, cell.Height - 4 * s),
                                        6 * s, color(chrome_.accent), color(chrome_.accentEnd), true);
                }
                drawTextCentered(g, c.options[i], *smallFont,
                                 active ? color(readableOn(chrome_.accent)) : color(chrome_.muted),
                                 cell);
            }
            break;
        }
        case Control::Swatches: {
            drawText(g, c.label, *label, color(chrome_.muted), c.rect.X, c.rect.Y);
            const float y = c.rect.Y + 18 * s;
            const float size = c.rect.Height - 18 * s;
            const bool presetRow = c.isPresetRow();
            const float w = presetRow ? (c.rect.Width - 5 * 6 * s) / 6 : size;
            for (size_t i = 0; i < c.colors.size(); ++i) {
                const Gdiplus::RectF cell(c.rect.X + i * (w + 6 * s), y, w, size);
                const bool active = presetRow ? (presetIndex_ == (int)i)
                                              : (c.cval && *c.cval == c.colors[i]);
                fillRounded(g, cell, 6 * s, color(c.colors[i]));
                strokeRounded(g, cell, 6 * s,
                              active ? color(chrome_.accentEnd) : colorA(chrome_.panelBorder, 0.8f),
                              active ? 2 * s : 1 * s);
                if (presetRow && i < presetNames_.size()) {
                    const std::wstring& name = presetNames_[i];
                    const size_t pos = name.find(L"· ");
                    std::wstring shortName = pos == std::wstring::npos ? name : name.substr(pos + 2);
                    if (shortName.size() > 2) shortName.resize(2);
                    drawTextCentered(g, shortName,
                                     *fonts_.font(L"Microsoft YaHei UI", 9.5f * s, Gdiplus::FontStyleRegular),
                                     color(readableOn(c.colors[i])), cell);
                }
            }
            break;
        }
        case Control::Button: {
            if (c.primary) {
                fillRoundedGradient(g, c.rect, 9 * s, color(chrome_.accent), color(chrome_.accentEnd), true);
                drawTextCentered(g, c.label, *bold, color(readableOn(chrome_.accent)), c.rect);
            } else {
                fillRounded(g, c.rect, 9 * s,
                            hot ? colorA(chrome_.accent, 0.14f) : colorA(chrome_.track, 0.6f));
                strokeRounded(g, c.rect, 9 * s,
                              hot ? colorA(chrome_.accent, 0.6f) : color(chrome_.panelBorder), 1.0f);
                drawTextCentered(g, c.label, *label, color(chrome_.text), c.rect);
            }
            break;
        }
        }
    }

    void paintStepBox(Gdiplus::Graphics& g, const Gdiplus::RectF& box, const std::wstring& glyph) {
        fillRounded(g, box, 7 * dpi_, color(chrome_.track));
        strokeRounded(g, box, 7 * dpi_, color(chrome_.panelBorder), 1.0f);
        drawTextCentered(g, glyph,
                         *fonts_.font(L"Microsoft YaHei UI", 14 * dpi_, Gdiplus::FontStyleBold),
                         color(chrome_.text), box);
    }

    void paintStage(Gdiplus::Graphics& g) {
        const float s = dpi_;
        fillRounded(g, stageRect_, 14 * s, colorA(chrome_.panel, chrome_.dark ? 0.55f : 0.7f));
        strokeRounded(g, stageRect_, 14 * s, color(chrome_.panelBorder), 1.0f);
        Gdiplus::Region clip(stageRect_);
        g.SetClip(&clip);
        if (rainOn_) paintRain(g);
        if (backdropOn_) paintDocument(g);
        g.Flush(Gdiplus::FlushIntentionSync);

        syncModel();
        Surface& cand = view_.render();
        const float docX = stageRect_.X + 40 * s;
        const float caretY = stageRect_.Y + (backdropOn_ ? 132 * s : 60 * s);
        const float px = docX - view_.marginLeft();
        const float py = caretY - view_.marginTop();
        cand.blitTo(back_.dc(), (int)px, (int)py);
        stageOrigin_ = Gdiplus::PointF(px, py);
        const float mainBottom = py + view_.height();

        // two live mini previews: horizontal grid and full sentence
        const float miniH = 200 * s;
        float miniY = (std::max)(stageRect_.Y + stageRect_.Height - miniH - 44 * s, mainBottom + 26 * s);
        if (miniY + miniH < stageRect_.Y + stageRect_.Height - 40 * s) {
            const Gdiplus::Font* cap = fonts_.font(L"Microsoft YaHei UI", 11 * s, Gdiplus::FontStyleRegular);
            const struct { int sample; int cols; const wchar_t* label; } minis[] = {
                {2, 3, L"横排 · 多列"}, {1, 1, L"整句 · 长候选"},
            };
            float mx = stageRect_.X + 24 * s;
            for (const auto& m : minis) {
                CandidateStyle ms = style_;
                ms.columns = m.cols;
                ms.showPage = false;
                ms.shadowSize = (std::min)(ms.shadowSize, 12);
                miniView_.setStyle(ms);
                CandidateModel mm;
                mm.preedit = samples()[m.sample].preedit;
                mm.preeditCursor = samples()[m.sample].cursor;
                mm.items = samples()[m.sample].items;
                mm.selection = 0;
                mm.useCursor = true;
                miniView_.setModel(mm);
                Surface& msurf = miniView_.render();
                drawText(g, m.label, *cap, color(chrome_.faint), mx, miniY - 18 * s);
                g.Flush(Gdiplus::FlushIntentionSync);
                msurf.blitTo(back_.dc(), (int)mx, (int)miniY);
                mx += msurf.width() + 32 * s;
                if (mx > stageRect_.X + stageRect_.Width - 120 * s) break;
            }
        }
        g.ResetClip();

        const Gdiplus::Font* mono = fonts_.font(L"Consolas", 11.5f * s, Gdiplus::FontStyleRegular);
        const Gdiplus::Font* hintFont = fonts_.font(L"Microsoft YaHei UI", 11 * s, Gdiplus::FontStyleRegular);
        wchar_t statusNum[96];
        swprintf(statusNum, 96, L"%dx%d  ·  候选 %d  ·  第 %d/4 页  ·  ",
                 view_.width(), view_.height(), (int)model_.items.size(), page_);
        const std::wstring status = std::wstring(statusNum) + (style_.dark ? L"夜雨" : L"明亮");
        drawText(g, status, *mono, color(chrome_.muted),
                 stageRect_.X + 16 * s, stageRect_.Y + stageRect_.Height - 26 * s);
        const std::wstring hint = L"滚轮翻页 · 点击候选上屏 · ↑↓ 选择 · 滑杆即时生效";
        const float hw = measureText(g, hint, *hintFont).Width;
        drawText(g, hint, *hintFont, color(chrome_.faint),
                 stageRect_.X + stageRect_.Width - hw - 16 * s,
                 stageRect_.Y + stageRect_.Height - 26 * s);
    }

    void paintRain(Gdiplus::Graphics& g) {
        const float s = dpi_;
        Gdiplus::Pen pen(colorA(chrome_.accent, chrome_.dark ? 0.14f : 0.10f), 1.0f * s);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        for (int i = 0; i < 46; ++i) {
            const float seed = i * 97.13f;
            const float x = stageRect_.X + std::fmod(seed * 13.7f, stageRect_.Width);
            const float speed = 40 + std::fmod(seed, 60);
            const float len = 14 * s + std::fmod(seed * 3.1f, 26 * s);
            const float y = stageRect_.Y +
                            std::fmod(seed * 31.7f + rainPhase_ * speed, stageRect_.Height + len) - len;
            g.DrawLine(&pen, x, y, x - 2 * s, y + len);
        }
    }

    void paintDocument(Gdiplus::Graphics& g) {
        const float s = dpi_;
        const Gdiplus::RectF doc(stageRect_.X + 24 * s, stageRect_.Y + 24 * s,
                                 stageRect_.Width - 48 * s, 150 * s);
        fillRounded(g, doc, 10 * s, color(chrome_.dark ? RGB(24, 38, 48) : RGB(255, 255, 255)));
        strokeRounded(g, doc, 10 * s, color(chrome_.panelBorder), 1.0f);
        const Gdiplus::Font* body = fonts_.font(L"Microsoft YaHei UI", 14 * s, Gdiplus::FontStyleRegular);
        const float lh = 26 * s;
        const std::wstring lines[] = {
            L"窗外疏雨敲檐，灯下摊开一纸素笺。",
            L"指尖落处，字句如檐溜成串，",
        };
        for (int i = 0; i < 2; ++i) {
            drawText(g, lines[i], *body, color(chrome_.muted), doc.X + 16 * s, doc.Y + 16 * s + i * lh);
        }
        const std::wstring typed = L"ting'yuv";
        const float ty = doc.Y + 16 * s + 2 * lh;
        drawText(g, typed, *body, color(chrome_.accent), doc.X + 16 * s, ty);
        const float tw = measureText(g, typed, *body).Width;
        fillRounded(g, rectF(doc.X + 16 * s + tw + 2 * s, ty + 2 * s, 2 * s, 16 * s), 1 * s,
                    color(chrome_.accentEnd));
    }

    void paintToast(Gdiplus::Graphics& g) {
        if (!toast_.until) return;
        const ULONGLONG now = ::GetTickCount64();
        if (now > toast_.until) { toast_.until = 0; return; }
        const float remain = (float)(toast_.until - now) / 2600.0f;
        const float alpha = (std::min)(1.0f, remain * 4.0f);
        const float s = dpi_;
        const Gdiplus::Font* f = fonts_.font(L"Microsoft YaHei UI", 12.5f * s, Gdiplus::FontStyleRegular);
        const float w = measureText(g, toast_.text, *f).Width + 36 * s;
        const float h = 38 * s;
        const Gdiplus::RectF box(stageRect_.X + stageRect_.Width - w - 16 * s,
                                 stageRect_.Y + 16 * s, w, h);
        fillRounded(g, box, 10 * s, colorA(RGB(16, 32, 42), 0.92f * alpha));
        strokeRounded(g, box, 10 * s, colorA(chrome_.accentEnd, 0.7f * alpha), 1.0f);
        drawText(g, toast_.text, *f, colorA(Palette::kWhite, alpha), box.X + 18 * s,
                 box.Y + (h - measureText(g, toast_.text, *f).Height) * 0.5f);
    }

    // -- input ------------------------------------------------------------
    int controlAt(float x, float y) const {
        for (size_t i = 0; i < controls_.size(); ++i) {
            const Control& c = controls_[i];
            if (c.kind == Control::Section) continue;
            if (hitRect(c.rect, x, y)) return (int)i;
        }
        return -1;
    }

    void onDown(float x, float y) {
        ::SetFocus(hwnd_);
        if (!tracking_) {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd_;
            ::TrackMouseEvent(&tme);
            tracking_ = true;
        }
        if (hitRect(headerRain_, x, y)) {
            rainOn_ = !rainOn_;
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
        if (hitRect(headerPlay_, x, y)) {
            playOn_ = !playOn_;
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
        if (maxScroll_ > 0 &&
            x >= scrollbarRect_.X - 6 * dpi_ && x <= scrollbarRect_.X + scrollbarRect_.Width + 6 * dpi_ &&
            y >= scrollbarRect_.Y && y <= scrollbarRect_.Y + scrollbarRect_.Height) {
            dragScrollbar_ = true;
            ::SetCapture(hwnd_);
            scrollFromPointer(y);
            return;
        }
        if (hitRect(stageRect_, x, y)) {
            const float lx = x - stageOrigin_.X, ly = y - stageOrigin_.Y;
            const int idx = view_.hitTest(lx, ly);
            if (idx >= 0) {
                selection_ = idx;
                playOn_ = false;
                toast(std::wstring(L"上屏：") + model_.items[idx].text);
                syncModel();
                ::InvalidateRect(hwnd_, nullptr, FALSE);
                return;
            }
            const PageButton pb = view_.hitTestPage(lx, ly);
            if (pb != PageButton::None) {
                page_ = pb == PageButton::Prev ? (std::max)(1, page_ - 1) : (std::min)(4, page_ + 1);
                syncModel();
                ::InvalidateRect(hwnd_, nullptr, FALSE);
                return;
            }
        }
        const int idx = controlAt(x, y);
        if (idx < 0) return;
        Control& c = controls_[idx];
        const float s = dpi_;
        switch (c.kind) {
        case Control::Slider:
            dragControl_ = idx;
            ::SetCapture(hwnd_);
            sliderFromPointer(c, x);
            break;
        case Control::Toggle:
            if (c.bval) *c.bval = !*c.bval;
            syncModel();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Control::Stepper:
            if (hitRect(stepMinus_, x, y) && c.ival) *c.ival = (std::max)(c.smin, *c.ival - 1);
            if (hitRect(stepPlus_, x, y) && c.ival) *c.ival = (std::min)(c.smax, *c.ival + 1);
            syncModel();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        case Control::Segmented: {
            if (y < c.rect.Y + 18 * s) break;
            const float w = c.rect.Width / (std::max)(static_cast<size_t>(1), c.options.size());
            const int cell = (int)((x - c.rect.X) / w);
            if (c.segval && cell >= 0 && cell < (int)c.options.size()) {
                *c.segval = cell;
                if (c.segval == &themeMode_ || c.segval == &fontIndex_) {
                    applyThemeAndFont();
                } else if (c.segval == &sampleIndex_) {
                    selection_ = 0;
                    if (samples()[cell].columns > 1) style_.columns = samples()[cell].columns;
                    syncModel();
                }
            }
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        }
        case Control::Swatches: {
            if (y < c.rect.Y + 18 * s) break;
            const bool presetRow = c.isPresetRow();
            const float size = c.rect.Height - 18 * s;
            const float w = presetRow ? (c.rect.Width - 5 * 6 * s) / 6 : size;
            const int cell = (int)((x - c.rect.X) / (w + 6 * s));
            if (cell >= 0 && cell < (int)c.colors.size()) {
                if (presetRow) {
                    applyPreset(cell);
                } else if (c.cval) {
                    *c.cval = c.colors[cell];
                    if (c.cval == &style_.accent) refreshAccent();
                    else deriveFromBackground();
                    syncModel();
                }
            }
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        }
        case Control::Button:
            if (c.action) c.action();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
            break;
        default:
            break;
        }
    }

    void sliderFromPointer(Control& c, float x) {
        const float t = (x - c.rect.X) / (std::max)(1.0f, c.rect.Width);
        c.setValue(c.minv + t * (c.maxv - c.minv));
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void scrollFromPointer(float y) {
        const float viewH = scrollbarRect_.Height;
        const float thumbH = (std::max)(28 * dpi_, viewH * viewH / (contentHpx_ + viewH));
        const float t = (y - scrollbarRect_.Y - thumbH * 0.5f) / (std::max)(1.0f, viewH - thumbH);
        scroll_ = (std::max)(0.0f, (std::min)(maxScroll_, t * maxScroll_));
        layout();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void onMove(float x, float y) {
        if (dragScrollbar_) { scrollFromPointer(y); return; }
        if (dragControl_ >= 0) { sliderFromPointer(controls_[dragControl_], x); return; }
        const int idx = controlAt(x, y);
        const bool sb = maxScroll_ > 0 &&
                        x >= scrollbarRect_.X - 6 * dpi_ &&
                        x <= scrollbarRect_.X + scrollbarRect_.Width + 6 * dpi_ &&
                        y >= scrollbarRect_.Y && y <= scrollbarRect_.Y + scrollbarRect_.Height;
        int stageHover = -1;
        if (hitRect(stageRect_, x, y)) {
            stageHover = view_.hitTest(x - stageOrigin_.X, y - stageOrigin_.Y);
        }
        if (idx != hoverControl_ || sb != hoverScrollbar_ || stageHover != stageHover_) {
            hoverControl_ = idx;
            hoverScrollbar_ = sb;
            stageHover_ = stageHover;
            syncModel();
            ::InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    void onUp() {
        if (::GetCapture() == hwnd_) ::ReleaseCapture();
        dragControl_ = -1;
        dragScrollbar_ = false;
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void onWheel(float x, float y, short delta) {
        if (hitRect(panelRect_, x, y)) {
            scroll_ = (std::max)(0.0f, (std::min)(maxScroll_, scroll_ - delta * 0.6f));
            layout();
        } else if (hitRect(stageRect_, x, y)) {
            page_ = delta > 0 ? (std::max)(1, page_ - 1) : (std::min)(4, page_ + 1);
            syncModel();
        }
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void onKey(UINT key) {
        const int n = (std::max)(1, (int)model_.items.size());
        switch (key) {
        case VK_UP: selection_ = (selection_ + n - 1) % n; break;
        case VK_DOWN: selection_ = (selection_ + 1) % n; break;
        case VK_PRIOR: page_ = (std::max)(1, page_ - 1); break;
        case VK_NEXT: page_ = (std::min)(4, page_ + 1); break;
        case VK_HOME: scroll_ = 0; layout(); break;
        case VK_END: scroll_ = maxScroll_; layout(); break;
        default:
            if (key >= '1' && key <= '9') {
                const int idx = key - '1';
                if (idx < n) {
                    selection_ = idx;
                    playOn_ = false;
                    toast(std::wstring(L"上屏：") + model_.items[idx].text);
                }
            } else {
                return;
            }
        }
        syncModel();
        ::InvalidateRect(hwnd_, nullptr, FALSE);
    }

    struct Toast {
        std::wstring text;
        ULONGLONG until = 0;
    };

    HWND hwnd_ = nullptr;
    float dpi_ = 1.0f;
    int clientW_ = 0, clientH_ = 0;
    float headerH_ = 64, panelW_ = 372;
    Gdiplus::RectF panelRect_, stageRect_, scrollbarRect_, headerRain_, headerPlay_;
    Gdiplus::RectF stepMinus_, stepPlus_;
    Gdiplus::PointF stageOrigin_;
    float scroll_ = 0, maxScroll_ = 0, contentH_ = 0, contentHpx_ = 0;

    CandidateStyle style_ = lightStyle();
    CandidateModel model_;
    CandidateView view_;
    CandidateView miniView_;
    FontStore fonts_;
    Surface back_;
    Chrome chrome_{};
    std::vector<Control> controls_;
    std::vector<std::wstring> presetNames_;

    int themeMode_ = 0;
    int presetIndex_ = 0;
    int fontIndex_ = 0;
    int sampleIndex_ = 0;
    int selection_ = 0;
    int page_ = 1;
    bool playOn_ = true;
    bool rainOn_ = true;
    bool backdropOn_ = true;
    int playTick_ = 0;
    float rainPhase_ = 0;

    int hoverControl_ = -1;
    int dragControl_ = -1;
    bool hoverScrollbar_ = false;
    bool dragScrollbar_ = false;
    int stageHover_ = -1;
    bool tracking_ = false;
    Toast toast_;
};

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    // Per-monitor v2 awareness so the studio is crisp on HiDPI instead of
    // being bitmap-stretched by DWM.
    using SetCtxFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE u32 = ::GetModuleHandleW(L"user32.dll")) {
        if (auto fn = reinterpret_cast<SetCtxFn>(
                reinterpret_cast<void*>(::GetProcAddress(u32, "SetProcessDpiAwarenessContext")))) {
            fn(reinterpret_cast<HANDLE>(-4));
        }
    }
    Studio studio;
    if (!studio.create(inst)) {
        return 1;
    }
    MSG msg{};
    while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}