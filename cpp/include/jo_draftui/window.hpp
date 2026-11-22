#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "jo_draftui/canvas.hpp"

namespace jo::draftui {

/// 平台无关的键码。
///
/// 数值沿用 Win32 虚拟键码（VK_*）：宿主实现负责把自己的键码映射进来，
/// 上层代码按下面的常量比较，不直接写魔数。将来若要彻底脱离 Win32，
/// 再把这层换成独立枚举，调用方的写法不用变。
using KeyCode = std::uint32_t;

namespace keys {

inline constexpr KeyCode k_escape = 0x1B;
inline constexpr KeyCode k_backspace = 0x08;
inline constexpr KeyCode k_tab = 0x09;
inline constexpr KeyCode k_enter = 0x0D;
inline constexpr KeyCode k_space = 0x20;
inline constexpr KeyCode k_insert = 0x2D;
inline constexpr KeyCode k_delete = 0x2E;
inline constexpr KeyCode k_home = 0x24;
inline constexpr KeyCode k_end = 0x23;
inline constexpr KeyCode k_page_up = 0x21;
inline constexpr KeyCode k_page_down = 0x22;
inline constexpr KeyCode k_left = 0x25;
inline constexpr KeyCode k_up = 0x26;
inline constexpr KeyCode k_right = 0x27;
inline constexpr KeyCode k_down = 0x28;
inline constexpr KeyCode k_shift = 0x10;
inline constexpr KeyCode k_control = 0x11;
inline constexpr KeyCode k_alt = 0x12;

inline constexpr KeyCode k_f1 = 0x70;
inline constexpr KeyCode k_f2 = 0x71;
inline constexpr KeyCode k_f3 = 0x72;
inline constexpr KeyCode k_f4 = 0x73;
inline constexpr KeyCode k_f5 = 0x74;
inline constexpr KeyCode k_f6 = 0x75;
inline constexpr KeyCode k_f7 = 0x76;
inline constexpr KeyCode k_f8 = 0x77;
inline constexpr KeyCode k_f9 = 0x78;
inline constexpr KeyCode k_f10 = 0x79;
inline constexpr KeyCode k_f11 = 0x7A;
inline constexpr KeyCode k_f12 = 0x7B;

/// 数字键 0–9 与字母 A–Z：VK 值恰好等于 ASCII 大写字符。
inline constexpr KeyCode k_digit_0 = '0';
inline constexpr KeyCode k_digit_1 = '1';
inline constexpr KeyCode k_digit_2 = '2';
inline constexpr KeyCode k_digit_3 = '3';
inline constexpr KeyCode k_digit_4 = '4';
inline constexpr KeyCode k_digit_5 = '5';
inline constexpr KeyCode k_digit_6 = '6';
inline constexpr KeyCode k_digit_7 = '7';
inline constexpr KeyCode k_digit_8 = '8';
inline constexpr KeyCode k_digit_9 = '9';

inline constexpr KeyCode k_a = 'A';
inline constexpr KeyCode k_b = 'B';
inline constexpr KeyCode k_c = 'C';
inline constexpr KeyCode k_d = 'D';
inline constexpr KeyCode k_e = 'E';
inline constexpr KeyCode k_f = 'F';
inline constexpr KeyCode k_g = 'G';
inline constexpr KeyCode k_h = 'H';
inline constexpr KeyCode k_i = 'I';
inline constexpr KeyCode k_j = 'J';
inline constexpr KeyCode k_k = 'K';
inline constexpr KeyCode k_l = 'L';
inline constexpr KeyCode k_m = 'M';
inline constexpr KeyCode k_n = 'N';
inline constexpr KeyCode k_o = 'O';
inline constexpr KeyCode k_p = 'P';
inline constexpr KeyCode k_q = 'Q';
inline constexpr KeyCode k_r = 'R';
inline constexpr KeyCode k_s = 'S';
inline constexpr KeyCode k_t = 'T';
inline constexpr KeyCode k_u = 'U';
inline constexpr KeyCode k_v = 'V';
inline constexpr KeyCode k_w = 'W';
inline constexpr KeyCode k_x = 'X';
inline constexpr KeyCode k_y = 'Y';
inline constexpr KeyCode k_z = 'Z';

}  // namespace keys

/// 光标形状。宿主实现负责映射到自己平台的光标资源。
enum class CursorShape { arrow, text, hand, resize_ns, resize_we, move };

/// 定时器模式：单次触发后自动注销；周期触发直到 kill_timer。
enum class TimerMode { once, repeat };

/// 窗口平台。
enum class WindowPlatform { win32, sdl3 };

/// 平台无关的窗口宿主：只承诺“窗口 + 事件 + 画布宿主”，不承诺标题栏外观。
///
/// 约定：
/// - 所有回调都在事件循环线程（主线程）里调用；绘制只发生在 paint 回调内。
/// - 坐标与尺寸一律是物理像素；逻辑缩放由 scale() 给出，上层自己乘。
/// - 定时器默认单次；要周期触发就传 TimerMode::repeat，直到 kill_timer(id)。
/// - 回调可以在 create() 前后任意时刻设置；宿主负责把“已经发生过”的一次性
///   初始化补调一次（例如画布初始化回调）。
class WindowHost {
public:
    using PaintCallback =
        std::function<void(Canvas& canvas, const Rect& client, float scale)>;
    using CanvasInitCallback = std::function<void(Canvas&)>;
    using MouseMoveCallback = std::function<void(float x, float y)>;
    using MouseButtonCallback =
        std::function<void(float x, float y, bool down)>;
    using DoubleClickCallback = std::function<void(float x, float y)>;
    using LeaveCallback = std::function<void()>;
    using WheelCallback = std::function<void(int delta)>;
    using KeyCallback = std::function<bool(KeyCode key)>;
    using CharCallback = std::function<bool(wchar_t character)>;
    using ImeCallback = std::function<void(std::wstring_view text,
                                          bool committed)>;
    using CursorCallback = std::function<CursorShape()>;
    using TimerCallback = std::function<void()>;

    virtual ~WindowHost() = default;

    WindowHost(const WindowHost&) = delete;
    WindowHost& operator=(const WindowHost&) = delete;

    virtual bool create(const std::wstring& title, int width, int height) = 0;
    virtual int run() = 0;
    virtual void quit() = 0;
    virtual void invalidate() = 0;
    virtual float scale() const = 0;

    /// 必须在 create() 之前调用，创建后不可切换。
    virtual void set_canvas_backend(CanvasBackend backend) = 0;

    virtual void set_canvas_init_callback(CanvasInitCallback callback) = 0;
    virtual void set_paint_callback(PaintCallback callback) = 0;
    virtual void set_mouse_move_callback(MouseMoveCallback callback) = 0;
    virtual void set_mouse_button_callback(MouseButtonCallback callback) = 0;
    virtual void set_middle_button_callback(MouseButtonCallback callback) = 0;
    virtual void set_right_button_callback(MouseButtonCallback callback) = 0;
    virtual void set_double_click_callback(DoubleClickCallback callback) = 0;
    virtual void set_mouse_leave_callback(LeaveCallback callback) = 0;
    virtual void set_wheel_callback(WheelCallback callback) = 0;
    virtual void set_key_callback(KeyCallback callback) = 0;
    virtual void set_char_callback(CharCallback callback) = 0;
    virtual void set_ime_callback(ImeCallback callback) = 0;
    virtual void set_cursor_callback(CursorCallback callback) = 0;

    /// 光标矩形（物理像素），用于定位输入法候选窗。
    virtual void set_ime_position(const Rect& caret) = 0;

    virtual void set_timer(std::uint32_t id, std::uint32_t delay_ms,
                           TimerCallback callback,
                           TimerMode mode = TimerMode::once) = 0;
    virtual void kill_timer(std::uint32_t id) = 0;

protected:
    WindowHost() = default;
};

/// 创建窗口宿主。当前只实现 win32；sdl3 随桌面端 SDL3 窗口一起进来。
/// 平台不可用时返回 nullptr。
std::unique_ptr<WindowHost> create_window(WindowPlatform platform);

}  // namespace jo::draftui
