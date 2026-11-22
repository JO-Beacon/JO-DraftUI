cmake_minimum_required(VERSION 3.20)

project(jo_draftui_cpp LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT WIN32)
    message(FATAL_ERROR "The current JO-DraftUI C++ adapter targets Win32/Direct2D.")
endif()

add_library(jo_draftui STATIC
    src/canvas_factory.cpp
    src/window_factory.cpp
    src/d2d/canvas_d2d.cpp
    src/controls/basic.cpp
    src/controls/kit.cpp
    src/controls/behavior.cpp
    src/controls/markdown.cpp
    src/win32/window.cpp
)

target_include_directories(jo_draftui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_definitions(jo_draftui PUBLIC
    UNICODE
    _UNICODE
    NOMINMAX
)

target_link_libraries(jo_draftui PUBLIC
    d2d1
    dwrite
    dwmapi
    imm32
    user32
)

if (MSVC)
    target_compile_options(jo_draftui PRIVATE /W4 /permissive- /utf-8)
    set_property(TARGET jo_draftui PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(jo_draftui PRIVATE -Wall -Wextra)
endif()

# 可选的 Skia 画布后端。需要一份已经构建好的 Skia 源码树。
option(JO_DRAFTUI_SKIA "Build the Skia canvas backend" OFF)
set(JO_SKIA_DIR "" CACHE PATH "Skia source checkout (contains include/ and out/)")
set(JO_SKIA_LIB "" CACHE FILEPATH "Path to skia.lib; defaults to <JO_SKIA_DIR>/out/Release/skia.lib")

if (JO_DRAFTUI_SKIA)
    if (NOT EXISTS "${JO_SKIA_DIR}/include/core/SkSurface.h")
        message(FATAL_ERROR
            "JO_DRAFTUI_SKIA 需要有效的 JO_SKIA_DIR，当前为：'${JO_SKIA_DIR}'")
    endif()
    if (NOT JO_SKIA_LIB)
        set(JO_SKIA_LIB "${JO_SKIA_DIR}/out/Release/skia.lib")
    endif()
    if (NOT EXISTS "${JO_SKIA_LIB}")
        message(FATAL_ERROR "找不到 skia 静态库：${JO_SKIA_LIB}")
    endif()

    target_sources(jo_draftui PRIVATE src/skia/canvas_skia.cpp)
    target_include_directories(jo_draftui PRIVATE "${JO_SKIA_DIR}")
    target_link_libraries(jo_draftui PUBLIC "${JO_SKIA_LIB}")
    target_compile_definitions(jo_draftui PUBLIC JO_DRAFTUI_HAS_SKIA=1)
endif()
