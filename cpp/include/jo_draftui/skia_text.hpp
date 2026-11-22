#pragma once

#ifdef JO_DRAFTUI_HAS_SKIA

#include <filesystem>
#include <memory>
#include <string_view>

#include "jo_draftui/canvas.hpp"

class SkCanvas;

namespace jo::draftui::skia {

/// SkParagraph 排版：字体注册、测量、绘制。
///
/// CPU 画布（`SkiaCanvas`）与外部 GPU 画布共用这一份实现，
/// 两条路径的排版结果才可能逐像素对齐。
class TextLayout {
public:
    TextLayout();
    ~TextLayout();

    TextLayout(const TextLayout&) = delete;
    TextLayout& operator=(const TextLayout&) = delete;

    /// 注册字体文件；同一 family 后注册的覆盖先前的。
    bool add_font_file(const std::filesystem::path& path, FontFamily family);

    float measure(std::wstring_view text, const TextStyle& style);
    void draw(SkCanvas* canvas, const Rect& rect, std::wstring_view text,
              const TextStyle& style);

    /// ICU 数据文件缺失时初始化会失败，此时 measure/draw 返回 0 / 不画。
    bool valid() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace jo::draftui::skia

#endif  // JO_DRAFTUI_HAS_SKIA
