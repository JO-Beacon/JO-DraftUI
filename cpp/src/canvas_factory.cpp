#include "jo_draftui/canvas.hpp"

#ifdef JO_DRAFTUI_HAS_SKIA
#include "jo_draftui/canvas_skia.hpp"
#endif

namespace jo::draftui {

std::unique_ptr<Canvas> create_canvas(CanvasBackend backend, HWND window) {
    switch (backend) {
        case CanvasBackend::direct2d:
            return std::make_unique<D2DCanvas>(window);
        case CanvasBackend::skia:
#ifdef JO_DRAFTUI_HAS_SKIA
            return std::make_unique<SkiaCanvas>(window);
#else
            return nullptr;
#endif
    }
    return nullptr;
}

}  // namespace jo::draftui
