#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include <windows.h>

namespace jo::draftui::win32 {

/// 把 32bpp BGRA（自上而下、带直通 alpha）像素做成 Win32 光标。
///
/// 返回 nullptr 表示创建失败；调用方负责 DestroyCursor。
/// 热点按像素夹到图内，超出范围不会失败。
inline HCURSOR cursor_from_bgra(const std::uint8_t* pixels, int width,
                                int height, int hotspot_x, int hotspot_y) {
    if (pixels == nullptr || width <= 0 || height <= 0) return nullptr;

    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = width;
    header.bV5Height = -height;  // 自上而下
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000u;
    header.bV5GreenMask = 0x0000FF00u;
    header.bV5BlueMask = 0x000000FFu;
    header.bV5AlphaMask = 0xFF000000u;

    void* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(
        screen, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits,
        nullptr, 0);
    if (screen != nullptr) ReleaseDC(nullptr, screen);
    if (color == nullptr || bits == nullptr) {
        if (color != nullptr) DeleteObject(color);
        return nullptr;
    }
    std::memcpy(bits, pixels,
                static_cast<std::size_t>(width) * height * 4);

    // 32bpp 光标靠 alpha 通道，掩码全 0 即可。
    const int mask_stride = ((width + 15) / 16) * 2;
    std::vector<std::uint8_t> mask(
        static_cast<std::size_t>(mask_stride) * height, 0);
    HBITMAP monochrome = CreateBitmap(width, height, 1, 1, mask.data());

    ICONINFO info{};
    info.fIcon = FALSE;
    info.xHotspot = static_cast<DWORD>(std::clamp(hotspot_x, 0, width - 1));
    info.yHotspot = static_cast<DWORD>(std::clamp(hotspot_y, 0, height - 1));
    info.hbmMask = monochrome;
    info.hbmColor = color;
    HCURSOR cursor = CreateIconIndirect(&info);

    if (monochrome != nullptr) DeleteObject(monochrome);
    DeleteObject(color);
    return cursor;
}

}  // namespace jo::draftui::win32
