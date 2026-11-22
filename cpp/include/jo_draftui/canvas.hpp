#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

#include <windows.h>

#include "color.hpp"
#include "theme.hpp"

namespace jo::draftui {

struct Rect {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    constexpr float width() const { return right - left; }
    constexpr float height() const { return bottom - top; }
    constexpr bool contains(float x, float y) const {
        return x >= left && x < right && y >= top && y < bottom;
    }
};

enum class FontFamily { sans, serif, mono, icon };
enum class FontWeight { normal, semi_bold, bold };
enum class TextAlign { leading, center, trailing };

struct TextStyle {
    FontFamily family = FontFamily::sans;
    float size = 12.0f;
    Color color{};
    FontWeight weight = FontWeight::normal;
    TextAlign align = TextAlign::leading;
    bool center_vertical = false;
    bool wrap = false;
    /// 行高倍数（1.0 = 单倍行距）。0 表示用字体默认行距。
    float line_height = 0.0f;
};

/// Drawing surface used by JO-DraftUI controls. Coordinates are physical
/// pixels; callers multiply logical tokens through Theme::px.
class Canvas {
public:
    virtual ~Canvas() = default;

    /// 呈现层：由宿主窗口在绘制循环里驱动。后端可以是 GPU 或软件光栅。
    virtual bool valid() const = 0;
    virtual bool resize(unsigned width, unsigned height) = 0;
    virtual bool begin_draw() = 0;
    virtual void end_draw() = 0;

    /// 注册字体文件。后端不支持自定义字体时返回 false。
    virtual bool add_font_file(const std::filesystem::path& path,
                               FontFamily family) = 0;

    virtual void clear(Color color) = 0;
    virtual void fill_rect(const Rect& rect, Color color) = 0;
    virtual void fill_rounded_rect(const Rect& rect, float radius,
                                   Color color) = 0;
    virtual void stroke_rect(const Rect& rect, Color color,
                             float width = 1.0f) = 0;
    virtual void stroke_rounded_rect(const Rect& rect, float radius, Color color,
                                     float width = 1.0f) = 0;
    virtual void draw_line(float x1, float y1, float x2, float y2, Color color,
                           float width = 1.0f) = 0;
    virtual void draw_text(const Rect& rect, std::wstring_view text,
                           const TextStyle& style) = 0;
    virtual float measure_text(std::wstring_view text,
                               const TextStyle& style) = 0;
    virtual void push_clip(const Rect& rect) = 0;
    virtual void pop_clip() = 0;
    virtual void push_translate(float x, float y) = 0;
    virtual void pop_transform() = 0;
};

/// 画布后端。宿主窗口据此选择具体实现。
enum class CanvasBackend { direct2d, skia };

/// 创建画布。窗口句柄由平台层传入；后端不可用时返回 nullptr。
std::unique_ptr<Canvas> create_canvas(CanvasBackend backend, HWND window);

/// Direct2D + DirectWrite implementation. It owns the render target for one
/// HWND and must be resized when the client area changes.
class D2DCanvas final : public Canvas {
public:
    explicit D2DCanvas(HWND window);
    ~D2DCanvas() override;

    D2DCanvas(const D2DCanvas&) = delete;
    D2DCanvas& operator=(const D2DCanvas&) = delete;

    bool add_font_file(const std::filesystem::path& path,
                       FontFamily family) override;
    bool resize(unsigned width, unsigned height) override;
    bool begin_draw() override;
    void end_draw() override;
    bool valid() const override;

    void clear(Color color) override;
    void fill_rect(const Rect& rect, Color color) override;
    void fill_rounded_rect(const Rect& rect, float radius,
                           Color color) override;
    void stroke_rect(const Rect& rect, Color color,
                     float width = 1.0f) override;
    void stroke_rounded_rect(const Rect& rect, float radius, Color color,
                             float width = 1.0f) override;
    void draw_line(float x1, float y1, float x2, float y2, Color color,
                   float width = 1.0f) override;
    void draw_text(const Rect& rect, std::wstring_view text,
                   const TextStyle& style) override;
    float measure_text(std::wstring_view text,
                       const TextStyle& style) override;
    void push_clip(const Rect& rect) override;
    void pop_clip() override;
    void push_translate(float x, float y) override;
    void pop_transform() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace jo::draftui
