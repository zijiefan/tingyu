//
//    Copyright (C) 2026
//

#include "TingYuDraw.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace TingYu {

void ensureGraphicsRuntime() {
    struct Runtime {
        ULONG_PTR token = 0;
        Runtime() {
            Gdiplus::GdiplusStartupInput input;
            Gdiplus::GdiplusStartup(&token, &input, nullptr);
        }
    };
    static Runtime runtime;
    (void)runtime;
}

void appendRoundedRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rc, float radius) {
    const float limit = (std::min)(rc.Width, rc.Height) * 0.5f;
    const float r = (std::max)(0.0f, (std::min)(radius, limit));
    if (r <= 0.01f) {
        path.AddRectangle(rc);
        return;
    }
    const float d = r * 2.0f;
    const float right = rc.X + rc.Width;
    const float bottom = rc.Y + rc.Height;
    path.AddArc(rc.X, rc.Y, d, d, 180.0f, 90.0f);
    path.AddArc(right - d, rc.Y, d, d, 270.0f, 90.0f);
    path.AddArc(right - d, bottom - d, d, d, 0.0f, 90.0f);
    path.AddArc(rc.X, bottom - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fillRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                 const Gdiplus::Color& c) {
    if (rc.Width <= 0 || rc.Height <= 0 || c.GetAlpha() == 0) {
        return;
    }
    Gdiplus::GraphicsPath path;
    appendRoundedRect(path, rc, radius);
    Gdiplus::SolidBrush brush(c);
    g.FillPath(&brush, &path);
}

void strokeRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                   const Gdiplus::Color& c, float width) {
    if (rc.Width <= 0 || rc.Height <= 0 || c.GetAlpha() == 0 || width <= 0) {
        return;
    }
    Gdiplus::GraphicsPath path;
    // Inset by half the pen width so the stroke stays inside the surface.
    const float inset = width * 0.5f;
    appendRoundedRect(path, rectF(rc.X + inset, rc.Y + inset,
                                  rc.Width - width, rc.Height - width),
                      (std::max)(0.0f, radius - inset));
    Gdiplus::Pen pen(c, width);
    pen.SetAlignment(Gdiplus::PenAlignmentCenter);
    g.DrawPath(&pen, &path);
}

void fillRoundedGradient(Gdiplus::Graphics& g, const Gdiplus::RectF& rc, float radius,
                         const Gdiplus::Color& from, const Gdiplus::Color& to,
                         bool horizontal) {
    if (rc.Width <= 0 || rc.Height <= 0) {
        return;
    }
    Gdiplus::GraphicsPath path;
    appendRoundedRect(path, rc, radius);
    Gdiplus::LinearGradientBrush brush(
        rc, from, to,
        horizontal ? Gdiplus::LinearGradientModeHorizontal
                   : Gdiplus::LinearGradientModeVertical);
    g.FillPath(&brush, &path);
}

void paintSoftShadow(std::uint32_t* pixels, int width, int height,
                     const Gdiplus::RectF& panel, float radius, float spread,
                     float offsetY, COLORREF tint, int maxAlpha) {
    if (!pixels || width <= 0 || height <= 0 || spread <= 0 || maxAlpha <= 0) {
        return;
    }
    const float cx = panel.X + panel.Width * 0.5f;
    const float cy = panel.Y + panel.Height * 0.5f + offsetY;
    const float r = (std::max)(0.0f, (std::min)(radius, (std::min)(panel.Width, panel.Height) * 0.5f));
    const float bx = (std::max)(0.0f, panel.Width * 0.5f - r);
    const float by = (std::max)(0.0f, panel.Height * 0.5f - r);
    const float sr = static_cast<float>(GetRValue(tint));
    const float sg = static_cast<float>(GetGValue(tint));
    const float sb = static_cast<float>(GetBValue(tint));
    const float invSpread = 1.0f / spread;

    for (int y = 0; y < height; ++y) {
        const float py = y + 0.5f - cy;
        const float qy = std::fabs(py) - by;
        std::uint32_t* row = pixels + static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            const float px = x + 0.5f - cx;
            const float qx = std::fabs(px) - bx;
            const float ox = (std::max)(qx, 0.0f);
            const float oy = (std::max)(qy, 0.0f);
            const float outside = std::sqrt(ox * ox + oy * oy);
            const float inside = (std::min)((std::max)(qx, qy), 0.0f);
            const float dist = outside + inside - r;
            if (dist >= spread) {
                row[x] = 0;
                continue;
            }
            const float t = (std::max)(0.0f, dist) * invSpread;
            const float falloff = (1.0f - t) * (1.0f - t);
            const int a = static_cast<int>(maxAlpha * falloff + 0.5f);
            if (a <= 0) {
                row[x] = 0;
                continue;
            }
            const float k = a / 255.0f;
            const auto premul = [k](float v) -> std::uint32_t {
                return static_cast<std::uint32_t>(v * k + 0.5f);
            };
            row[x] = (static_cast<std::uint32_t>(a) << 24) |
                     (premul(sr) << 16) | (premul(sg) << 8) | premul(sb);
        }
    }
}

// ---------------------------------------------------------------------------
// FontStore
// ---------------------------------------------------------------------------

const Gdiplus::FontFamily* FontStore::family(const std::wstring& preferred) const {
    const std::wstring key = preferred.empty() ? L"<default>" : preferred;
    auto it = families_.find(key);
    if (it != families_.end()) {
        return it->second.get();
    }

    std::vector<std::wstring> chain;
    if (!preferred.empty()) {
        chain.push_back(preferred);
    }
    chain.push_back(L"Microsoft YaHei UI");
    chain.push_back(L"Microsoft YaHei");
    chain.push_back(L"Segoe UI");
    chain.push_back(L"Yu Gothic UI");
    chain.push_back(L"SimSun");

    std::unique_ptr<Gdiplus::FontFamily> resolved;
    for (const auto& name : chain) {
        auto candidate = std::make_unique<Gdiplus::FontFamily>(name.c_str());
        if (candidate->GetLastStatus() == Gdiplus::Ok) {
            resolved = std::move(candidate);
            break;
        }
    }
    if (!resolved) {
        resolved.reset(Gdiplus::FontFamily::GenericSansSerif()->Clone());
    }
    const Gdiplus::FontFamily* raw = resolved.get();
    families_.emplace(key, std::move(resolved));
    return raw;
}

const Gdiplus::Font* FontStore::font(const std::wstring& preferred, float pixelSize, int style) const {
    const float size = (std::max)(1.0f, pixelSize);
    const int sizeKey = static_cast<int>(size * 100.0f + 0.5f);
    const auto key = std::make_tuple(preferred, sizeKey, style);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) {
        return it->second.get();
    }
    const Gdiplus::FontFamily* fam = family(preferred);
    auto created = std::make_unique<Gdiplus::Font>(fam, size, style, Gdiplus::UnitPixel);
    const Gdiplus::Font* raw = created.get();
    fonts_.emplace(key, std::move(created));
    return raw;
}

Gdiplus::StringFormat& textFormat() {
    // Process-lifetime singleton: GDI+ forbids copying a StringFormat.
    static Gdiplus::StringFormat* format = [] {
        auto* f = new Gdiplus::StringFormat(Gdiplus::StringFormat::GenericTypographic());
        f->SetFormatFlags(f->GetFormatFlags() | Gdiplus::StringFormatFlagsNoWrap |
                          Gdiplus::StringFormatFlagsNoClip);
        f->SetTrimming(Gdiplus::StringTrimmingNone);
        f->SetAlignment(Gdiplus::StringAlignmentNear);
        f->SetLineAlignment(Gdiplus::StringAlignmentNear);
        return f;
    }();
    return *format;
}

Gdiplus::SizeF measureText(Gdiplus::Graphics& g, const std::wstring& text,
                           const Gdiplus::Font& font) {
    if (text.empty()) {
        return Gdiplus::SizeF(0.0f, 0.0f);
    }
    Gdiplus::SizeF size;
    g.MeasureString(text.c_str(), static_cast<INT>(text.size()), &font,
                    Gdiplus::SizeF(0.0f, 0.0f), &textFormat(), &size);
    return size;
}

void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
              const Gdiplus::Color& c, float x, float y) {
    if (text.empty() || c.GetAlpha() == 0) {
        return;
    }
    Gdiplus::SolidBrush brush(c);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), &font,
                 Gdiplus::PointF(x, y), &textFormat(), &brush);
}

void drawTextCentered(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
                      const Gdiplus::Color& c, const Gdiplus::RectF& box) {
    const Gdiplus::SizeF size = measureText(g, text, font);
    drawText(g, text, font, c,
             box.X + (box.Width - size.Width) * 0.5f,
             box.Y + (box.Height - size.Height) * 0.5f);
}

// ---------------------------------------------------------------------------
// Surface
// ---------------------------------------------------------------------------

Surface::Surface() {
    ensureGraphicsRuntime();
}

Surface::~Surface() {
    release();
}

void Surface::release() {
    graphics_.reset();
    bitmap_.reset();
    if (dib_) {
        ::DeleteObject(dib_);
        dib_ = nullptr;
    }
    if (dc_) {
        ::DeleteDC(dc_);
        dc_ = nullptr;
    }
    bits_ = nullptr;
    width_ = 0;
    height_ = 0;
}

bool Surface::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    if (bits_ && width_ == width && height_ == height) {
        return true;
    }
    release();

    dc_ = ::CreateCompatibleDC(nullptr);
    if (!dc_) {
        return false;
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    dib_ = ::CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib_ || !bits) {
        release();
        return false;
    }
    ::SelectObject(dc_, dib_);
    bits_ = bits;
    width_ = width;
    height_ = height;

    bitmap_ = std::make_unique<Gdiplus::Bitmap>(width, height, width * 4,
                                                PixelFormat32bppPARGB,
                                                static_cast<BYTE*>(bits_));
    if (bitmap_->GetLastStatus() != Gdiplus::Ok) {
        release();
        return false;
    }
    clearTransparent();
    return true;
}

Gdiplus::Graphics& Surface::graphics() {
    if (!graphics_ && bitmap_) {
        graphics_ = std::make_unique<Gdiplus::Graphics>(bitmap_.get());
        graphics_->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics_->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        graphics_->SetCompositingQuality(Gdiplus::CompositingQualityGammaCorrected);
        graphics_->SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    }
    return *graphics_;
}

void Surface::clearTransparent() {
    if (bits_) {
        std::memset(bits_, 0, static_cast<size_t>(width_) * height_ * 4);
    }
}

void Surface::scaleAlpha(float factor) {
    if (!bits_ || factor >= 0.999f) {
        return;
    }
    const float f = (std::max)(0.0f, factor);
    auto* px = pixels();
    const size_t count = static_cast<size_t>(width_) * height_;
    for (size_t i = 0; i < count; ++i) {
        const std::uint32_t v = px[i];
        const std::uint32_t a = static_cast<std::uint32_t>((v >> 24) * f);
        const std::uint32_t r = static_cast<std::uint32_t>(((v >> 16) & 0xFF) * f);
        const std::uint32_t g = static_cast<std::uint32_t>(((v >> 8) & 0xFF) * f);
        const std::uint32_t b = static_cast<std::uint32_t>((v & 0xFF) * f);
        px[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }
}

void Surface::blitTo(HDC target, int x, int y) {
    if (!bits_ || !target) {
        return;
    }
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.BlendFlags = 0;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    ::AlphaBlend(target, x, y, width_, height_, dc_, 0, 0, width_, height_, blend);
}

} // namespace TingYu