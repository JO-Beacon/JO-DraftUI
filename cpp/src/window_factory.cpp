#include "jo_draftui/window.hpp"

#include "jo_draftui/win32/window.hpp"

namespace jo::draftui {

std::unique_ptr<WindowHost> create_window(WindowPlatform platform) {
    switch (platform) {
        case WindowPlatform::win32:
            return std::make_unique<win32::Window>();
        case WindowPlatform::sdl3:
            // SDL3 宿主随桌面端 SDL3 窗口一起进来；现在还没有实现。
            return nullptr;
    }
    return nullptr;
}

}  // namespace jo::draftui
