#include "jo_draftui/canvas_skia.hpp"

#include <windows.h>

#include <cstdint>
#include <map>
#include <string>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkFontMetrics.h"
#include "include/core/SkImageInfo.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkRRect.h"
#include "include/core/SkRect.h"
#include "include/core/SkSurface.h"
#include "include/core/SkTypeface.h"
#include "include/ports/SkFontMgr_directory.h"
#include "include/ports/SkFontMgr_empty.h"

namespace jo::draftui {
namespace {

SkColor4f to_sk(Color color) {
    return SkColor4f{color.r, color.g, color.b, color.a};
}

SkRect to_sk(const Rect& rect) {
    return SkRect::MakeLTRB(rect.left, rect.top, rect.right, rect.bottom);
}

std::string to_utf8(std::wstring_view text) {
    if (text.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                           static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (length <= 0) return {};
    std::string out(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        out.data(), length, nullptr, nullptr);
    return out;
}

sk_sp<SkFontMgr> make_font_mgr() {
    // 用空字体管理器 + 显式加载字体文件，避免扫描整个系统字体目录。
    return SkFontMgr_New_Custom_Empty();
}

}  // namespace

struct SkiaCanvas::Impl {
    HWND window = nullptr;
    unsigned width = 0;
    unsigned height = 0;
    sk_sp<SkSurface> surface;
    sk_sp<SkFontMgr> font_mgr;
    std::map<int, sk_sp<SkTypeface>> faces;
};

SkiaCanvas::SkiaCanvas(HWND window) : impl_(std::make_unique<Impl>()) {
    impl_->window = window;
    impl_->font_mgr = make_font_mgr();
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
    if (!impl_->font_mgr) return false;
    auto typeface = impl_->font_mgr->makeFromFile(path.string().c_str());
    if (!typeface) return false;
    impl_->faces[static_cast<int>(family)] = std::move(typeface);
    return true;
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
    if (!impl_->surface || text.empty()) return;

    sk_sp<SkTypeface> typeface;
    auto it = impl_->faces.find(static_cast<int>(style.family));
    if (it != impl_->faces.end()) typeface = it->second;

    SkFont font(typeface, style.size);
    font.setEdging(SkFont::Edging::kAntiAlias);
    if (style.weight != FontWeight::normal) font.setEmbolden(true);

    const std::string utf8 = to_utf8(text);
    const float text_width =
        font.measureText(utf8.data(), utf8.size(), SkTextEncoding::kUTF8);

    float x = rect.left;
    if (style.align == TextAlign::center) {
        x = rect.left + (rect.width() - text_width) * 0.5f;
    } else if (style.align == TextAlign::trailing) {
        x = rect.right - text_width;
    }

    SkFontMetrics metrics{};
    font.getMetrics(&metrics);
    float y = rect.top - metrics.fAscent;
    if (style.center_vertical) {
        const float text_height = metrics.fDescent - metrics.fAscent;
        y = rect.top + (rect.height() - text_height) * 0.5f - metrics.fAscent;
    }

    SkPaint paint;
    paint.setColor4f(to_sk(style.color));
    paint.setAntiAlias(true);

    SkCanvas* canvas = impl_->surface->getCanvas();
    if (style.wrap) {
        canvas->save();
        canvas->clipRect(to_sk(rect));
        canvas->drawSimpleText(utf8.data(), utf8.size(), SkTextEncoding::kUTF8,
                               x, y, font, paint);
        canvas->restore();
    } else {
        canvas->drawSimpleText(utf8.data(), utf8.size(), SkTextEncoding::kUTF8,
                               x, y, font, paint);
    }
}

float SkiaCanvas::measure_text(std::wstring_view text,
                               const TextStyle& style) {
    if (text.empty()) return 0.0f;

    sk_sp<SkTypeface> typeface;
    auto it = impl_->faces.find(static_cast<int>(style.family));
    if (it != impl_->faces.end()) typeface = it->second;

    SkFont font(typeface, style.size);
    const std::string utf8 = to_utf8(text);
    return font.measureText(utf8.data(), utf8.size(), SkTextEncoding::kUTF8);
}

void SkiaCanvas::push_clip(const Rect& rect) {
    if (!impl_->surface) return;
    SkCanvas* canvas = impl_->surface->getCanvas();
    canvas->save();
    canvas->clipRect(to_sk(rect), true);
}

void SkiaCanvas::pop_clip() {
    if (!impl_->surface) return;
    impl_->surface->getCanvas()->restore();
}

void SkiaCanvas::push_translate(float x, float y) {
    if (!impl_->surface) return;
    SkCanvas* canvas = impl_->surface->getCanvas();
    canvas->save();
    canvas->translate(x, y);
}

void SkiaCanvas::pop_transform() {
    if (!impl_->surface) return;
    impl_->surface->getCanvas()->restore();
}

}  // namespace jo::draftui
