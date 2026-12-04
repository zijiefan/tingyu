//
//    Copyright (C) 2026
//

#include "TingYuCandidateView.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace TingYu {

namespace {

bool contains(const Gdiplus::RectF& rc, float x, float y) {
    return x >= rc.X && x < rc.X + rc.Width && y >= rc.Y && y < rc.Y + rc.Height;
}

Gdiplus::RectF inflate(const Gdiplus::RectF& rc, float d) {
    return rectF(rc.X - d, rc.Y - d, rc.Width + d * 2, rc.Height + d * 2);
}

} // namespace

CandidateView::CandidateView() {
    ensureGraphicsRuntime();
    measure_.resize(16, 16);
}

void CandidateView::setStyle(const CandidateStyle& style) {
    style_ = style;
}

void CandidateView::setModel(const CandidateModel& model) {
    model_ = model;
}

const Gdiplus::Font* CandidateView::candidateFont() const {
    return fonts_.font(style_.fontFace, style_.fontSize * style_.dpiScale, Gdiplus::FontStyleRegular);
}

const Gdiplus::Font* CandidateView::commentFont() const {
    return fonts_.font(style_.commentFontFace, style_.commentFontSize * style_.dpiScale,
                       Gdiplus::FontStyleRegular);
}

const Gdiplus::Font* CandidateView::preeditFont() const {
    return fonts_.font(style_.fontFace, style_.preeditFontSize * style_.dpiScale, Gdiplus::FontStyleBold);
}

const Gdiplus::Font* CandidateView::badgeFont() const {
    const float size = (std::max)(9.0f, style_.fontSize * 0.66f) * style_.dpiScale;
    return fonts_.font(style_.fontFace, size, Gdiplus::FontStyleBold);
}

const Gdiplus::Font* CandidateView::pageFont() const {
    const float size = (std::max)(9.0f, style_.fontSize * 0.68f) * style_.dpiScale;
    return fonts_.font(style_.fontFace, size, Gdiplus::FontStyleRegular);
}

void CandidateView::layout() {
    Gdiplus::Graphics& mg = measure_.graphics();
    mg.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    const int padX = style_.px(style_.padX);
    const int padY = style_.px(style_.padY);
    const int itemPadX = style_.px(style_.itemPadX);
    const int itemPadY = style_.px(style_.itemPadY);
    const int rowGap = style_.px(style_.rowGap);
    const int columnGap = style_.px(style_.columnGap);
    const int badgeSize = style_.px(style_.badgeSize);
    const int badgeGap = style_.px(style_.badgeGap);
    const int commentGap = style_.px(style_.commentGap);
    const int headerGap = style_.px(style_.headerGap);
    const int minWidth = style_.px(style_.minWidth);

    columns_ = (std::max)(1, style_.columns);
    const int count = static_cast<int>(model_.items.size());

    const Gdiplus::Font* candFont = candidateFont();
    const Gdiplus::Font* cmtFont = commentFont();

    items_.assign(count, ItemMetrics{});
    float maxTextH = 0.0f;
    float maxNaturalW = 0.0f;
    for (int i = 0; i < count; ++i) {
        const CandidateItem& item = model_.items[i];
        ItemMetrics& m = items_[i];
        const Gdiplus::SizeF ts = measureText(mg, item.text, *candFont);
        m.textW = ts.Width;
        m.textH = ts.Height;
        if (!item.comment.empty()) {
            const Gdiplus::SizeF cs = measureText(mg, item.comment, *cmtFont);
            m.commentW = cs.Width;
            m.commentH = cs.Height;
        }
        m.naturalW = (style_.showBadges ? badgeSize + badgeGap : 0) + m.textW +
                     (m.commentW > 0 ? commentGap + m.commentW : 0);
        m.boxW = m.naturalW + itemPadX * 2;
        maxTextH = (std::max)(maxTextH, (std::max)(m.textH, m.commentH));
        maxNaturalW = (std::max)(maxNaturalW, m.boxW);
    }

    const float badgePart = style_.showBadges ? static_cast<float>(badgeSize) : 0.0f;
    itemH_ = (std::max)(maxTextH, badgePart) + itemPadY * 2;
    if (count == 0) {
        itemH_ = 0;
    }

    // header -------------------------------------------------------------
    hasPreedit_ = !model_.preedit.empty();
    hasPage_ = style_.showPage && model_.page.visible && model_.page.total > 1;
    hasHeader_ = hasPreedit_ || hasPage_;

    const int chipPadX = style_.px(7);
    const int chipPadY = style_.px(3);
    const int pageBtn = style_.px(20);
    float chipW = 0, chipH = 0, pageW = 0, pageH = 0;
    Gdiplus::SizeF preeditSize;

    if (hasPreedit_) {
        preeditSize = measureText(mg, model_.preedit, *preeditFont());
        chipW = preeditSize.Width + chipPadX * 2;
        chipH = preeditSize.Height + chipPadY * 2;
    }
    if (hasPage_) {
        pageText_ = std::to_wstring((std::max)(1, model_.page.current)) + L"/" +
                    std::to_wstring((std::max)(1, model_.page.total));
        const Gdiplus::SizeF ps = measureText(mg, pageText_, *pageFont());
        pageW = pageBtn * 2 + style_.px(4) * 2 + ps.Width + style_.px(6);
        pageH = (std::max)(static_cast<float>(pageBtn), ps.Height);
    }

    const float headerH = (std::max)(hasPreedit_ ? chipH : 0.0f, hasPage_ ? pageH : 0.0f);
    const float headerW = (hasPreedit_ ? chipW : 0.0f) +
                          (hasPreedit_ && hasPage_ ? style_.px(14) : 0.0f) +
                          (hasPage_ ? pageW : 0.0f);

    // rows ---------------------------------------------------------------
    const int rows = count > 0 ? (count + columns_ - 1) / columns_ : 0;
    float candidateW = 0.0f;
    if (columns_ == 1) {
        candidateW = maxNaturalW;
    } else {
        for (int row = 0; row < rows; ++row) {
            const int start = row * columns_;
            const int end = (std::min)(start + columns_, count);
            float rowW = 0;
            for (int i = start; i < end; ++i) {
                rowW += items_[i].boxW;
                if (i > start) {
                    rowW += columnGap;
                }
            }
            candidateW = (std::max)(candidateW, rowW);
        }
    }

    contentW_ = (std::max)({static_cast<float>(minWidth - padX * 2), candidateW, headerW});
    contentW_ = (std::max)(0.0f, contentW_);
    const float panelW = contentW_ + padX * 2;
    const float contentH = rows > 0 ? rows * itemH_ + (rows - 1) * rowGap : 0.0f;
    const float panelH = padY * 2 + (hasHeader_ ? headerH + headerGap : 0.0f) + contentH;

    const int shadow = style_.showShadow ? style_.px(style_.shadowSize) : 0;
    const int offsetY = style_.showShadow ? style_.px(style_.shadowOffsetY) : 0;
    marginL_ = static_cast<float>(shadow);
    marginT_ = static_cast<float>(shadow);
    surfaceW_ = static_cast<int>(panelW) + shadow * 2;
    surfaceH_ = static_cast<int>(panelH) + shadow * 2 + offsetY;
    panel_ = rectF(marginL_, marginT_, panelW, panelH);

    contentX_ = panel_.X + padX;
    contentY_ = panel_.Y + padY + (hasHeader_ ? headerH + headerGap : 0.0f);
    header_ = rectF(contentX_, panel_.Y + padY, contentW_, headerH);
    dividerY_ = panel_.Y + padY + headerH + headerGap * 0.5f;

    if (hasPreedit_) {
        preeditChip_ = rectF(header_.X, header_.Y + (headerH - chipH) * 0.5f, chipW, chipH);
    }
    if (hasPage_) {
        const float blockX = header_.X + contentW_ - pageW;
        const float blockY = header_.Y + (headerH - pageH) * 0.5f;
        pagePrev_ = rectF(blockX, blockY + (pageH - pageBtn) * 0.5f,
                          static_cast<float>(pageBtn), static_cast<float>(pageBtn));
        const Gdiplus::SizeF ps = measureText(mg, pageText_, *pageFont());
        pageLabel_ = rectF(pagePrev_.X + pageBtn + style_.px(4),
                           blockY + (pageH - ps.Height) * 0.5f, ps.Width, ps.Height);
        pageNext_ = rectF(pageLabel_.X + ps.Width + style_.px(6),
                          blockY + (pageH - pageBtn) * 0.5f,
                          static_cast<float>(pageBtn), static_cast<float>(pageBtn));
    }

    // item positions -----------------------------------------------------
    for (int row = 0; row < rows; ++row) {
        const int start = row * columns_;
        const int end = (std::min)(start + columns_, count);
        float x = contentX_;
        const float y = contentY_ + row * (itemH_ + rowGap);
        for (int i = start; i < end; ++i) {
            ItemMetrics& m = items_[i];
            m.boxW = columns_ == 1 ? contentW_ : m.naturalW + itemPadX * 2;
            m.x = x;
            m.y = y;
            x += m.boxW + columnGap;
        }
    }
}

void CandidateView::paintShadow() {
    if (!style_.showShadow || style_.shadowAlpha <= 0 || surfaceW_ <= 0 || surfaceH_ <= 0) {
        return;
    }
    const float radius = static_cast<float>(style_.px(style_.radius));
    const float spread = static_cast<float>(style_.px(style_.shadowSize));
    const float offset = static_cast<float>(style_.px(style_.shadowOffsetY));

    const bool cached = shadowW_ == surfaceW_ && shadowH_ == surfaceH_ &&
                        shadowPanelW_ == panel_.Width && shadowPanelH_ == panel_.Height &&
                        shadowRadius_ == radius && shadowSpread_ == spread &&
                        shadowOffset_ == offset && shadowTint_ == style_.shadowColor &&
                        shadowAlpha_ == style_.shadowAlpha;
    if (!cached) {
        shadow_.assign(static_cast<size_t>(surfaceW_) * surfaceH_, 0);
        paintSoftShadow(shadow_.data(), surfaceW_, surfaceH_, panel_, radius, spread,
                        offset, style_.shadowColor, style_.shadowAlpha);
        shadowW_ = surfaceW_;
        shadowH_ = surfaceH_;
        shadowPanelW_ = panel_.Width;
        shadowPanelH_ = panel_.Height;
        shadowRadius_ = radius;
        shadowSpread_ = spread;
        shadowOffset_ = offset;
        shadowTint_ = style_.shadowColor;
        shadowAlpha_ = style_.shadowAlpha;
    }
    std::memcpy(surface_.pixels(), shadow_.data(), shadow_.size() * sizeof(std::uint32_t));
}

void CandidateView::paintPageButton(Gdiplus::Graphics& g, const Gdiplus::RectF& box,
                                    bool next, bool hovered, bool pressed) {
    const float r = static_cast<float>(style_.px(6));
    if (pressed) {
        fillRounded(g, box, r, colorA(style_.accent, 0.22f));
    } else if (hovered) {
        fillRounded(g, box, r, style_.dark ? colorA(Palette::kWhite, 0.10f)
                                           : colorA(style_.accent, 0.10f));
    }
    strokeRounded(g, box, r,
                  hovered ? colorA(style_.accent, 0.55f) : colorA(style_.border, 0.9f),
                  (std::max)(1.0f, style_.dpiScale));

    const float cx = box.X + box.Width * 0.5f;
    const float cy = box.Y + box.Height * 0.5f;
    const float arm = box.Height * 0.20f;
    const float back = box.Width * 0.11f;
    const float dir = next ? 1.0f : -1.0f;
    Gdiplus::PointF pts[3] = {
        Gdiplus::PointF(cx - dir * back, cy - arm),
        Gdiplus::PointF(cx + dir * back, cy),
        Gdiplus::PointF(cx - dir * back, cy + arm),
    };
    Gdiplus::Pen pen(hovered ? color(style_.accent) : color(style_.pageText),
                     (std::max)(1.2f, 1.5f * style_.dpiScale));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawLines(&pen, pts, 3);
}

void CandidateView::paintHeader(Gdiplus::Graphics& g) {
    if (!hasHeader_) {
        return;
    }
    const float s = style_.dpiScale;

    if (hasPreedit_) {
        const float chipRadius = static_cast<float>(style_.px(7));
        if (style_.showPreeditChip) {
            fillRounded(g, preeditChip_, chipRadius,
                        colorA(style_.accent, style_.dark ? 0.18f : 0.09f));
            strokeRounded(g, preeditChip_, chipRadius, colorA(style_.accent, 0.20f),
                          (std::max)(1.0f, s));
        }
        const int chipPadX = style_.px(7);
        const int chipPadY = style_.px(3);
        const float textX = preeditChip_.X + chipPadX;
        const float textY = preeditChip_.Y + chipPadY;
        drawText(g, model_.preedit, *preeditFont(), color(style_.preeditText), textX, textY);

        const int cursor = (std::max)(0, (std::min)(model_.preeditCursor,
                                                    static_cast<int>(model_.preedit.size())));
        if (cursor > 0 || !model_.preedit.empty()) {
            float prefixW = 0;
            if (cursor > 0) {
                prefixW = measureText(g, model_.preedit.substr(0, cursor), *preeditFont()).Width;
            }
            const Gdiplus::SizeF full = measureText(g, model_.preedit, *preeditFont());
            const float caretX = textX + prefixW;
            const float caretH = (std::max)(4.0f, full.Height - 2.0f * s);
            fillRounded(g, rectF(caretX, textY + (full.Height - caretH) * 0.5f,
                                 (std::max)(1.5f, 2.0f * s), caretH),
                        1.0f * s, color(style_.caret));
        }
    }

    if (hasPage_) {
        paintPageButton(g, pagePrev_, false,
                        model_.hoverPage == PageButton::Prev,
                        model_.pressedPage == PageButton::Prev);
        drawText(g, pageText_, *pageFont(), color(style_.pageText),
                 pageLabel_.X, pageLabel_.Y);
        paintPageButton(g, pageNext_, true,
                        model_.hoverPage == PageButton::Next,
                        model_.pressedPage == PageButton::Next);
    }

    // gradient hairline: accent at the left fading into the border colour
    const float lineH = (std::max)(1.0f, s);
    Gdiplus::RectF line(contentX_, dividerY_, contentW_, lineH);
    Gdiplus::LinearGradientBrush brush(line, colorA(style_.accent, 0.45f),
                                       colorA(style_.border, 0.0f),
                                       Gdiplus::LinearGradientModeHorizontal);
    Gdiplus::Color blend[3] = {colorA(style_.accent, 0.45f), color(style_.divider),
                               colorA(style_.border, 0.0f)};
    Gdiplus::REAL positions[3] = {0.0f, 0.35f, 1.0f};
    brush.SetInterpolationColors(blend, positions, 3);
    g.FillRectangle(&brush, line);
}

void CandidateView::paintItem(Gdiplus::Graphics& g, int index) {
    const ItemMetrics& m = items_[index];
    const CandidateItem& item = model_.items[index];
    const Gdiplus::RectF box(m.x, m.y, m.boxW, itemH_);
    const float pillR = static_cast<float>(style_.px(style_.pillRadius));
    const float s = style_.dpiScale;

    const bool selected = model_.useCursor && index == model_.selection;
    const bool pressed = index == model_.pressed;
    const bool hovered = index == model_.hover;

    if (selected) {
        if (style_.glowSelection) {
            fillRounded(g, inflate(box, 3.0f * s), pillR + 3.0f * s, colorA(style_.accent, 0.10f));
            fillRounded(g, inflate(box, 1.5f * s), pillR + 1.5f * s, colorA(style_.accent, 0.16f));
        }
        fillRoundedGradient(g, box, pillR, color(style_.accent), color(style_.accentEnd), true);
        // top sheen keeps the pill from reading as a flat block
        const Gdiplus::RectF sheen(box.X + 1.0f * s, box.Y + 1.0f * s,
                                   (std::max)(0.0f, box.Width - 2.0f * s),
                                   (std::max)(0.0f, box.Height * 0.46f));
        fillRounded(g, sheen, (std::max)(0.0f, pillR - 1.0f * s),
                    colorA(Palette::kWhite, style_.dark ? 0.10f : 0.14f));
    } else if (pressed) {
        fillRounded(g, box, pillR, colorA(style_.pressedOverlay, 0.14f));
        strokeRounded(g, box, pillR, colorA(style_.accent, 0.45f), (std::max)(1.0f, s));
    } else if (hovered) {
        fillRounded(g, box, pillR, color(style_.hoverBackground));
        strokeRounded(g, box, pillR, color(style_.hoverBorder), (std::max)(1.0f, s));
    }

    const int itemPadX = style_.px(style_.itemPadX);
    const int badgeSize = style_.px(style_.badgeSize);
    const int badgeGap = style_.px(style_.badgeGap);
    const int commentGap = style_.px(style_.commentGap);

    float textX = box.X + itemPadX;
    if (style_.showBadges) {
        const Gdiplus::RectF badge(box.X + itemPadX,
                                   box.Y + (itemH_ - badgeSize) * 0.5f,
                                   static_cast<float>(badgeSize), static_cast<float>(badgeSize));
        const float badgeR = static_cast<float>(style_.px(style_.badgeRadius));
        if (selected) {
            fillRounded(g, badge, badgeR, colorA(Palette::kWhite, style_.dark ? 0.20f : 0.24f));
        } else {
            fillRounded(g, badge, badgeR, color(style_.badgeBackground));
            strokeRounded(g, badge, badgeR, colorA(style_.border, 0.7f), (std::max)(1.0f, s));
        }
        const std::wstring key(1, item.selKey);
        drawTextCentered(g, key, *badgeFont(),
                         selected ? color(style_.accentText) : color(style_.badgeText), badge);
        textX = badge.X + badge.Width + badgeGap;
    }

    const float textY = box.Y + (itemH_ - m.textH) * 0.5f;
    drawText(g, item.text, *candidateFont(),
             selected ? color(style_.accentText) : color(style_.text), textX, textY);

    if (m.commentW > 0) {
        const float commentX = textX + m.textW + commentGap;
        const float commentY = box.Y + (itemH_ - m.commentH) * 0.5f;
        drawText(g, item.comment, *commentFont(),
                 selected ? color(style_.commentSelected) : color(style_.comment),
                 commentX, commentY);
    }
}

void CandidateView::paintPanel(Gdiplus::Graphics& g) {
    const float radius = static_cast<float>(style_.px(style_.radius));
    const float borderW = (std::max)(1.0f, static_cast<float>(style_.px(style_.borderWidth)));

    fillRoundedGradient(g, panel_, radius, color(style_.background), color(style_.backgroundEnd), false);

    // inner rim: a hair of light along the top edge gives the panel thickness
    const Gdiplus::RectF inner(panel_.X + borderW, panel_.Y + borderW,
                               (std::max)(0.0f, panel_.Width - borderW * 2),
                               (std::max)(0.0f, panel_.Height - borderW * 2));
    strokeRounded(g, inner, (std::max)(0.0f, radius - borderW),
                  colorA(Palette::kWhite, style_.dark ? 0.07f : 0.85f), 1.0f);

    paintHeader(g);
    for (int i = 0, n = static_cast<int>(items_.size()); i < n; ++i) {
        paintItem(g, i);
    }

    strokeRounded(g, panel_, radius, color(style_.border), borderW);
}

Surface& CandidateView::render() {
    layout();
    if (surfaceW_ <= 0 || surfaceH_ <= 0) {
        surfaceW_ = (std::max)(1, surfaceW_);
        surfaceH_ = (std::max)(1, surfaceH_);
    }
    surface_.resize(surfaceW_, surfaceH_);
    surface_.clearTransparent();
    paintShadow();

    Gdiplus::Graphics& g = surface_.graphics();
    g.SetTextRenderingHint(style_.opacity >= 0.999f
                               ? Gdiplus::TextRenderingHintClearTypeGridFit
                               : Gdiplus::TextRenderingHintAntiAliasGridFit);
    paintPanel(g);
    surface_.scaleAlpha(style_.opacity);
    return surface_;
}

Gdiplus::RectF CandidateView::itemRect(int index) const {
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return rectF(0, 0, 0, 0);
    }
    return rectF(items_[index].x, items_[index].y, items_[index].boxW, itemH_);
}

int CandidateView::hitTest(float x, float y) const {
    for (int i = 0, n = static_cast<int>(items_.size()); i < n; ++i) {
        if (contains(itemRect(i), x, y)) {
            return i;
        }
    }
    return -1;
}

PageButton CandidateView::hitTestPage(float x, float y) const {
    if (!hasPage_) {
        return PageButton::None;
    }
    if (contains(pagePrev_, x, y)) {
        return PageButton::Prev;
    }
    if (contains(pageNext_, x, y)) {
        return PageButton::Next;
    }
    return PageButton::None;
}

bool CandidateView::insidePanel(float x, float y) const {
    return contains(panel_, x, y);
}

} // namespace TingYu