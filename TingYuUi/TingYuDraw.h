//
//    Copyright (C) 2026
//
//    Drawing primitives shared by the 听雨 candidate window and the appearance
//    tuner. Everything renders into a premultiplied 32-bit DIB through GDI+, so
//    the same code can be presented as a per-pixel-alpha layered window or
//    alpha-blitted into an ordinary window.
//

#pragma once

#include <windows.h>
// WIN32_LEAN_AND_MEAN drops the COM headers that declare PROPID, which the
// GDI+ imaging API needs.
#include <objbase.h>
#include <gdiplus.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "TingYuStyle.h"

namespace TingYu {

// GDI+ must be started once per process. The token is intentionally kept for
// the process lifetime: the text service DLL is loaded into arbitrary hosts and
// tearing GDI+ down while another module still uses it is not safe.
void ensureGraphicsRuntime();

inline Gdiplus::Color color(COLORREF c, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

inline Gdiplus::Color colorA(COLORREF c, float alpha01) {
    const int a = static_cast<int>(alpha01 * 255.0f + 0.5f);
    return color(c, static_cast<BYTE>((std::max)(0, (std::min)(255, a))));
}

inline Gdiplus::RectF rectF(float x, float y, float w, float h) {
    return Gdiplus::RectF(x, y, w, h);
}

void appendRoundedRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rc, float radius);

void fillRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                 const Gdiplus::Color& c);

void strokeRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                   const Gdiplus::Color& c, float width);

void fillRoundedGradient(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                         const Gdiplus::Color& from, const Gdiplus::Color& to,
                         bool horizontal);

// Analytic signed-distance soft shadow. Unlike stacked translucent rings this
// has no banding, and it costs one pass over the shadow margin.
void paintSoftShadow(std::uint32_t* pixels, int width, int height,
                     const Gdiplus::RectF& panel, float radius, float spread,
                     float offsetY, COLORREF tint, int maxAlpha);

// ---------------------------------------------------------------------------
// Font store: resolves an available family from a preference chain and caches
// GDI+ font objects so a repaint never allocates a font.
// ---------------------------------------------------------------------------
class FontStore {
public:
    const Gdiplus::FontFamily* family(const std::wstring& preferred) const;
    const Gdiplus::Font* font(const std::wstring& preferred, float pixelSize, int style) const;

private:
    mutable std::map<std::wstring, std::unique_ptr<Gdiplus::FontFamily>> families_;
    mutable std::map<std::tuple<std::wstring, int, int>, std::unique_ptr<Gdiplus::Font>> fonts_;
};

Gdiplus::StringFormat& textFormat();

Gdiplus::SizeF measureText(Gdiplus::Graphics& g, const std::wstring& text,
                           const Gdiplus::Font& font);

void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
              const Gdiplus::Color& c, float x, float y);

void drawTextCentered(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                      const Gdiplus::Color& c, const Gdiplus::RectF& box);

// ---------------------------------------------------------------------------
// Surface: a top-down premultiplied DIB plus the GDI+ graphics that draws on it.
// ---------------------------------------------------------------------------
class Surface {
public:
    Surface();
    ~Surface();

    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;

    bool resize(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }
    bool valid() const { return bits_ != nullptr; }

    std::uint32_t* pixels() { return static_cast<std::uint32_t*>(bits_); }
    Gdiplus::Bitmap* bitmap() { return bitmap_.get(); }
    Gdiplus::Graphics& graphics();
    HDC dc() const { return dc_; }

    void clearTransparent();
    void scaleAlpha(float factor);
    void blitTo(HDC target, int x, int y);

private:
    void release();

    HDC dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    void* bits_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    std::unique_ptr<Gdiplus::Bitmap> bitmap_;
    std::unique_ptr<Gdiplus::Graphics> graphics_;
};

} // namespace TingYu