#pragma once

#include "jo_draftui/canvas.hpp"

#include <memory>

namespace jo::draftui {

/// Skia 后端。当前是软件光栅（SkSurfaces::Raster），通过 GDI 呈现到 HWND。
/// 只依赖 Skia 的 Core；GPU 后端（GrDirectContext）留给后续接 Vulkan。
class SkiaCanvas final : public Canvas {
public:
    explicit SkiaCanvas(HWND window);
    ~SkiaCanvas() override;

    SkiaCanvas(const SkiaCanvas&) = delete;
    SkiaCanvas& operator=(const SkiaCanvas&) = delete;

    bool valid() const override;
    bool resize(unsigned width, unsigned height) override;
    bool begin_draw() override;
    void end_draw() override;
    bool add_font_file(const std::filesystem::path& path,
                       FontFamily family) override;

    void clear(Color color) override;
    void fill_rect(const Rect& rect, Color color) override;
    void fill_rounded_rect(const Rect& rect, float radius, Color color) override;
    void stroke_rect(const Rect& rect, Color color, float width = 1.0f) override;
    void stroke_rounded_rect(const Rect& rect, float radius, Color color,
                             float width = 1.0f) override;
    void draw_line(float x1, float y1, float x2, float y2, Color color,
                   float width = 1.0f) override;
    void draw_text(const Rect& rect, std::wstring_view text,
                   const TextStyle& style) override;
    float measure_text(std::wstring_view text, const TextStyle& style) override;
    void push_clip(const Rect& rect) override;
    void pop_clip() override;
    void push_translate(float x, float y) override;
    void pop_transform() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace jo::draftui
