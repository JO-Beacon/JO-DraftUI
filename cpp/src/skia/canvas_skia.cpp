#include "jo_draftui/canvas_skia.hpp"

#include <windows.h>

#include <cstdint>
#include <string>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkImageInfo.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkRRect.h"
#include "include/core/SkRect.h"
#include "include/core/SkSurface.h"

#include "jo_draftui/skia_text.hpp"

namespace jo::draftui {
namespace {

SkColor4f to_sk(Color color) {
    return SkColor4f{color.r, color.g, color.b, color.a};
}

SkRect to_sk(const Rect& rect) {
    return SkRect::MakeLTRB(rect.left, rect.top, rect.right, rect.bottom);
}

}  // namespace

struct SkiaCanvas::Impl {
    HWND window = nullptr;
    unsigned width = 0;
    unsigned height = 0;
    sk_sp<SkSurface> surface;
    std::unique_ptr<skia::TextLayout> text;
};

SkiaCanvas::SkiaCanvas(HWND window) : impl_(std::make_unique<Impl>()) {
    impl_->window = window;
    impl_->text = std::make_unique<skia::TextLayout>();
}

SkiaCanvas::~SkiaCanvas() = default;

bool SkiaCanvas::valid() const { return impl_->surface != nullptr; }

bool SkiaCanvas::resize(unsigned width, unsigned height) {
    if (width == 0 || height == 0) return false;
    if (impl_->surface && width == impl_->width && height == impl_->height) {
        return true;
    }
    impl_->surface = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(
        static_cast<int>(width), static_cast<int>(height)));
    impl_->width = width;
    impl_->height = height;
    return impl_->surface != nullptr;
}

bool SkiaCanvas::begin_draw() {
    if (!impl_->surface) return false;
    // 每帧重置画布状态，避免上一帧的 save 泄漏到这一帧。
    impl_->surface->getCanvas()->restoreToCount(1);
    return true;
}

void SkiaCanvas::end_draw() {
    if (!impl_->surface || impl_->window == nullptr) return;

    SkPixmap pixmap;
    if (!impl_->surface->peekPixels(&pixmap)) return;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = static_cast<LONG>(impl_->width);
    info.bmiHeader.biHeight = -static_cast<LONG>(impl_->height);  // 自上而下
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC dc = GetDC(impl_->window);
    if (dc != nullptr) {
        StretchDIBits(dc, 0, 0, static_cast<int>(impl_->width),
                      static_cast<int>(impl_->height), 0, 0,
                      static_cast<int>(impl_->width),
                      static_cast<int>(impl_->height), pixmap.addr(), &info,
                      DIB_RGB_COLORS, SRCCOPY);
        ReleaseDC(impl_->window, dc);
    }
}

bool SkiaCanvas::add_font_file(const std::filesystem::path& path,
                               FontFamily family) {
    return impl_->text && impl_->text->add_font_file(path, family);
}

void SkiaCanvas::clear(Color color) {
    if (!impl_->surface) return;
    impl_->surface->getCanvas()->clear(to_sk(color));
}

void SkiaCanvas::fill_rect(const Rect& rect, Color color) {
    if (!impl_->surface) return;
    SkPaint paint;
    paint.setColor4f(to_sk(color));
    paint.setAntiAlias(true);
    impl_->surface->getCanvas()->drawRect(to_sk(rect), paint);
}

void SkiaCanvas::fill_rounded_rect(const Rect& rect, float radius,
                                   Color color) {
    if (!impl_->surface) return;
    SkPaint paint;
    paint.setColor4f(to_sk(color));
    paint.setAntiAlias(true);
    impl_->surface->getCanvas()->drawRRect(
        SkRRect::MakeRectXY(to_sk(rect), radius, radius), paint);
}

void SkiaCanvas::stroke_rect(const Rect& rect, Color color, float width) {
    if (!impl_->surface) return;
    SkPaint paint;
    paint.setColor4f(to_sk(color));
    paint.setAntiAlias(true);
    paint.setStyle(SkPaint::kStroke_Style);
    paint.setStrokeWidth(width);
    impl_->surface->getCanvas()->drawRect(to_sk(rect), paint);
}

void SkiaCanvas::stroke_rounded_rect(const Rect& rect, float radius,
                                     Color color, float width) {
    if (!impl_->surface) return;
    SkPaint paint;
    paint.setColor4f(to_sk(color));
    paint.setAntiAlias(true);
    paint.setStyle(SkPaint::kStroke_Style);
    paint.setStrokeWidth(width);
    impl_->surface->getCanvas()->drawRRect(
        SkRRect::MakeRectXY(to_sk(rect), radius, radius), paint);
}

void SkiaCanvas::draw_line(float x1, float y1, float x2, float y2, Color color,
                           float width) {
    if (!impl_->surface) return;
    SkPaint paint;
    paint.setColor4f(to_sk(color));
    paint.setAntiAlias(true);
    paint.setStrokeWidth(width);
    impl_->surface->getCanvas()->drawLine(x1, y1, x2, y2, paint);
}

void SkiaCanvas::draw_text(const Rect& rect, std::wstring_view text,
                           const TextStyle& style) {
    if (!impl_->surface) return;
    impl_->text->draw(impl_->surface->getCanvas(), rect, text, style);
}

float SkiaCanvas::measure_text(std::wstring_view text,
                               const TextStyle& style) {
    if (!impl_->text) return 0.0f;
    return impl_->text->measure(text, style);
}

void SkiaCanvas::push_clip(const Rect& rect) {
    if (!impl_->surface) return;
    SkCanvas* canvas = impl_->surface->getCanvas();
    canvas->save();
    canvas->clipRect(to_sk(rect), true);
}

void SkiaCanvas::pop_clip() {
    if (impl_->surface) impl_->surface->getCanvas()->restore();
}

void SkiaCanvas::push_translate(float x, float y) {
    if (!impl_->surface) return;
    SkCanvas* canvas = impl_->surface->getCanvas();
    canvas->save();
    canvas->translate(x, y);
}

void SkiaCanvas::pop_transform() {
    if (impl_->surface) impl_->surface->getCanvas()->restore();
}

}  // namespace jo::draftui
