#pragma once

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <windows.h>

#include "jo_draftui/window.hpp"

namespace jo::draftui::win32 {

/// Win32 宿主：平台无关窗口接口的一个实现。
/// 标题栏外观（暗色、DWM 配色）是 Windows 专属能力，留在本类上，不进接口。
class Window final : public jo::draftui::WindowHost {
public:
    using PaintCallback = WindowHost::PaintCallback;
    using MouseMoveCallback = WindowHost::MouseMoveCallback;
    using MouseButtonCallback = WindowHost::MouseButtonCallback;
    using LeaveCallback = WindowHost::LeaveCallback;
    using CanvasInitCallback = WindowHost::CanvasInitCallback;
    using KeyCallback = WindowHost::KeyCallback;
    using CharCallback = WindowHost::CharCallback;
    using WheelCallback = WindowHost::WheelCallback;
    using DoubleClickCallback = WindowHost::DoubleClickCallback;
    using CursorCallback = WindowHost::CursorCallback;
    using WarningCallback = WindowHost::WarningCallback;
    using ImeCallback = WindowHost::ImeCallback;
    using TimerCallback = WindowHost::TimerCallback;

    Window();
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const std::wstring& title, int width, int height) override;
    int run() override;
    void quit() override;
    void invalidate() override;

    HWND hwnd() const;
    float scale() const override;

    void set_dark_titlebar(bool dark);
    /// 必须在 create() 之前调用，决定使用哪个画布后端。
    void set_canvas_backend(CanvasBackend backend) override;
    void set_titlebar_theme(bool dark, Color background, Color border,
                            Color text);
    void set_canvas_init_callback(CanvasInitCallback callback) override;
    void set_key_callback(KeyCallback callback) override;
    void set_char_callback(CharCallback callback) override;
    void set_wheel_callback(WheelCallback callback) override;
    void set_paint_callback(PaintCallback callback) override;
    void set_mouse_move_callback(MouseMoveCallback callback) override;
    void set_mouse_button_callback(MouseButtonCallback callback) override;
    void set_middle_button_callback(MouseButtonCallback callback) override;
    void set_right_button_callback(MouseButtonCallback callback) override;
    void set_double_click_callback(DoubleClickCallback callback) override;
    void set_cursor_callback(CursorCallback callback) override;
    bool register_cursor(int id,
                         const std::vector<CursorImage>& images) override;
    void set_warning_callback(WarningCallback callback) override;
    void set_ime_callback(ImeCallback callback) override;
    void set_ime_position(const Rect& caret) override;
    void set_timer(std::uint32_t id, std::uint32_t delay_ms,
                   TimerCallback callback,
                   TimerMode mode = TimerMode::once) override;
    void kill_timer(std::uint32_t id) override;
    void set_mouse_leave_callback(LeaveCallback callback) override;

private:
    static LRESULT CALLBACK window_proc(HWND window, UINT message,
                                        WPARAM wparam, LPARAM lparam);
    LRESULT handle_message(HWND window, UINT message, WPARAM wparam,
                           LPARAM lparam);
    void paint(HWND window);
    void ensure_canvas(HWND window, UINT width, UINT height);
    float dpi_scale(HWND window) const;
    HCURSOR resolve_cursor(CursorRef ref);
    void warn(std::wstring_view message) const;

    HWND window_ = nullptr;
    std::unique_ptr<Canvas> canvas_;
    CanvasBackend backend_ = CanvasBackend::direct2d;
    UINT canvas_width_ = 0;
    UINT canvas_height_ = 0;
    CanvasInitCallback canvas_init_callback_;
    KeyCallback key_callback_;
    CharCallback char_callback_;
    WheelCallback wheel_callback_;
    PaintCallback paint_callback_;
    MouseMoveCallback mouse_move_callback_;
    MouseButtonCallback mouse_button_callback_;
    MouseButtonCallback middle_button_callback_;
    MouseButtonCallback right_button_callback_;
    DoubleClickCallback double_click_callback_;
    CursorCallback cursor_callback_;
    /// 图片光标：每个 id 一组按 scale 排好的句柄，由本类创建和销毁。
    struct LoadedCursor {
        float scale = 1.0f;
        HCURSOR cursor = nullptr;
    };
    std::map<int, std::vector<LoadedCursor>> custom_cursors_;
    /// 未注册 id 只警告一次，避免 WM_SETCURSOR 每帧刷屏。
    std::set<int> warned_cursors_;
    WarningCallback warning_callback_;
    ImeCallback ime_callback_;
    struct TimerEntry {
        TimerMode mode = TimerMode::once;
        TimerCallback callback;
    };
    std::map<std::uint32_t, TimerEntry> timers_;
    LeaveCallback mouse_leave_callback_;
    bool tracking_leave_ = false;
    bool dark_titlebar_ = false;
    bool titlebar_theme_set_ = false;
    Color titlebar_bg_{};
    Color titlebar_border_{};
    Color titlebar_text_{};
    void apply_titlebar_theme();
    bool canvas_initialized_ = false;
};

}  // namespace jo::draftui::win32
