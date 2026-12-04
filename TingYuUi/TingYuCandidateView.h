//
//    Copyright (C) 2026
//
//    The 听雨 candidate window renderer. Pure Win32 + GDI+: no TSF, no libIME2,
//    so the exact same pixels are produced inside the text service DLL and
//    inside the appearance tuner.
//

#pragma once

#include <string>
#include <vector>

#include "TingYuDraw.h"
#include "TingYuStyle.h"

namespace TingYu {

struct CandidateItem {
    std::wstring text;
    std::wstring comment;
    wchar_t selKey = L'1';
};

struct PageInfo {
    bool visible = false;
    int current = 1;
    int total = 1;
};

enum class PageButton { None, Prev, Next };

struct CandidateModel {
    std::wstring preedit;
    int preeditCursor = 0;
    std::vector<CandidateItem> items;
    int selection = 0;
    int hover = -1;
    int pressed = -1;
    bool useCursor = true;
    PageInfo page;
    PageButton hoverPage = PageButton::None;
    PageButton pressedPage = PageButton::None;
};

class CandidateView {
public:
    CandidateView();

    void setStyle(const CandidateStyle& style);
    const CandidateStyle& style() const { return style_; }
    CandidateStyle& style() { return style_; }

    void setModel(const CandidateModel& model);
    const CandidateModel& model() const { return model_; }
    CandidateModel& model() { return model_; }

    // Recomputes geometry, repaints, and returns the finished surface.
    Surface& render();
    Surface& surface() { return surface_; }

    int width() const { return surfaceW_; }
    int height() const { return surfaceH_; }

    // The visible panel inside the surface; the rest is shadow margin.
    Gdiplus::RectF panelRect() const { return panel_; }
    float marginLeft() const { return marginL_; }
    float marginTop() const { return marginT_; }

    int hitTest(float x, float y) const;
    PageButton hitTestPage(float x, float y) const;
    bool insidePanel(float x, float y) const;
    Gdiplus::RectF itemRect(int index) const;

private:
    struct ItemMetrics {
        float textW = 0, textH = 0;
        float commentW = 0, commentH = 0;
        float naturalW = 0;
        float boxW = 0;
        float x = 0, y = 0;
    };

    void layout();
    void paintShadow();
    void paintPanel(Gdiplus::Graphics& g);
    void paintHeader(Gdiplus::Graphics& g);
    void paintItem(Gdiplus::Graphics& g, int index);
    void paintPageButton(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
                         bool next, bool hovered, bool pressed);

    const Gdiplus::Font* candidateFont() const;
    const Gdiplus::Font* commentFont() const;
    const Gdiplus::Font* preeditFont() const;
    const Gdiplus::Font* badgeFont() const;
    const Gdiplus::Font* pageFont() const;

    CandidateStyle style_;
    CandidateModel model_;
    FontStore fonts_;
    Surface surface_;
    Surface measure_;

    // cached geometry (surface pixels)
    int surfaceW_ = 0, surfaceH_ = 0;
    float marginL_ = 0, marginT_ = 0;
    Gdiplus::RectF panel_;
    Gdiplus::RectF header_;
    Gdiplus::RectF preeditChip_;
    Gdiplus::RectF pagePrev_;
    Gdiplus::RectF pageNext_;
    Gdiplus::RectF pageLabel_;
    float dividerY_ = 0;
    float contentX_ = 0, contentY_ = 0, contentW_ = 0;
    float itemH_ = 0;
    int columns_ = 1;
    bool hasHeader_ = false;
    bool hasPreedit_ = false;
    bool hasPage_ = false;
    std::vector<ItemMetrics> items_;
    std::wstring pageText_;

    // shadow cache
    std::vector<std::uint32_t> shadow_;
    int shadowW_ = 0, shadowH_ = 0;
    float shadowRadius_ = -1, shadowSpread_ = -1, shadowOffset_ = 0;
    COLORREF shadowTint_ = 0;
    int shadowAlpha_ = -1;
    float shadowPanelW_ = -1, shadowPanelH_ = -1;
};

} // namespace TingYu