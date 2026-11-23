#include "flutter_window.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "flutter/generated_plugin_registrant.h"
#include "jo_draftui/win32/cursor_image.hpp"

namespace {

const flutter::EncodableValue* Lookup(const flutter::EncodableMap& map,
                                      const char* key) {
  const auto it = map.find(flutter::EncodableValue(std::string(key)));
  return it == map.end() ? nullptr : &it->second;
}

int64_t ReadInt(const flutter::EncodableMap& map, const char* key,
                int64_t fallback) {
  const flutter::EncodableValue* value = Lookup(map, key);
  if (value == nullptr) return fallback;
  if (const int64_t* v = std::get_if<int64_t>(value)) return *v;
  if (const int32_t* v = std::get_if<int32_t>(value)) return *v;
  return fallback;
}

double ReadDouble(const flutter::EncodableMap& map, const char* key,
                  double fallback) {
  const flutter::EncodableValue* value = Lookup(map, key);
  if (value == nullptr) return fallback;
  if (const double* v = std::get_if<double>(value)) return *v;
  if (const int64_t* v = std::get_if<int64_t>(value)) {
    return static_cast<double>(*v);
  }
  if (const int32_t* v = std::get_if<int32_t>(value)) {
    return static_cast<double>(*v);
  }
  return fallback;
}

const std::vector<uint8_t>* ReadBytes(const flutter::EncodableMap& map,
                                      const char* key) {
  const flutter::EncodableValue* value = Lookup(map, key);
  return value == nullptr ? nullptr : std::get_if<std::vector<uint8_t>>(value);
}

}  // namespace

FlutterWindow::FlutterWindow(const flutter::DartProject& project)
    : project_(project) {}

FlutterWindow::~FlutterWindow() {}

bool FlutterWindow::OnCreate() {
  if (!Win32Window::OnCreate()) {
    return false;
  }

  RECT frame = GetClientArea();

  // The size here must match the window dimensions to avoid unnecessary surface
  // creation / destruction in the startup path.
  flutter_controller_ = std::make_unique<flutter::FlutterViewController>(
      frame.right - frame.left, frame.bottom - frame.top, project_);
  // Ensure that basic setup of the controller was successful.
  if (!flutter_controller_->engine() || !flutter_controller_->view()) {
    return false;
  }
  RegisterPlugins(flutter_controller_->engine());
  SetChildContent(flutter_controller_->view()->GetNativeWindow());

  // Let Dart drive the title bar colors so they always match the app
  // background (and stay opaque: no Mica / Acrylic).
  window_channel_ = std::make_unique<
      flutter::MethodChannel<flutter::EncodableValue>>(
      flutter_controller_->engine()->messenger(), "jodraft/window",
      &flutter::StandardMethodCodec::GetInstance());
  window_channel_->SetMethodCallHandler(
      [this](const flutter::MethodCall<flutter::EncodableValue>& call,
             std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>>
                 result) {
        if (call.method_name() != "setCaption") {
          result->NotImplemented();
          return;
        }
        const auto* args =
            std::get_if<flutter::EncodableMap>(call.arguments());
        if (args == nullptr) {
          result->Error("bad_args", "expected a map");
          return;
        }
        auto read = [args](const char* key, int64_t fallback) -> int64_t {
          auto it = args->find(flutter::EncodableValue(std::string(key)));
          if (it == args->end()) {
            return fallback;
          }
          if (const int64_t* v = std::get_if<int64_t>(&it->second)) {
            return *v;
          }
          if (const int32_t* v = std::get_if<int32_t>(&it->second)) {
            return *v;
          }
          return fallback;
        };
        auto to_colorref = [](int64_t argb) -> COLORREF {
          const BYTE r = static_cast<BYTE>((argb >> 16) & 0xFF);
          const BYTE g = static_cast<BYTE>((argb >> 8) & 0xFF);
          const BYTE b = static_cast<BYTE>(argb & 0xFF);
          return RGB(r, g, b);
        };
        SetCaptionColors(to_colorref(read("caption", 0)),
                         to_colorref(read("text", 0xFFFFFF)),
                         to_colorref(read("border", 0)), read("dark", 0) != 0);
        result->Success();
      });

  // 图片光标：Dart 把 PNG 解成直通 RGBA 再送过来，这里只管做成 HCURSOR。
  cursor_channel_ = std::make_unique<
      flutter::MethodChannel<flutter::EncodableValue>>(
      flutter_controller_->engine()->messenger(), "jodraft/cursor",
      &flutter::StandardMethodCodec::GetInstance());
  cursor_channel_->SetMethodCallHandler(
      [this](const flutter::MethodCall<flutter::EncodableValue>& call,
             std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>>
                 result) {
        const auto* args =
            std::get_if<flutter::EncodableMap>(call.arguments());
        if (args == nullptr) {
          result->Error("bad_args", "expected a map");
          return;
        }

        if (call.method_name() == "register") {
          const int64_t id = ReadInt(*args, "id", 0);
          const auto list_it =
              args->find(flutter::EncodableValue(std::string("images")));
          const auto* list =
              list_it == args->end()
                  ? nullptr
                  : std::get_if<flutter::EncodableList>(&list_it->second);
          if (id <= 0 || list == nullptr || list->empty()) {
            result->Error("bad_args", "missing id or images");
            return;
          }

          std::vector<CursorImage> loaded;
          for (const flutter::EncodableValue& item : *list) {
            const auto* map = std::get_if<flutter::EncodableMap>(&item);
            const std::vector<uint8_t>* pixels =
                map == nullptr ? nullptr : ReadBytes(*map, "pixels");
            const int width = map == nullptr ? 0 : static_cast<int>(
                                                  ReadInt(*map, "width", 0));
            const int height = map == nullptr ? 0 : static_cast<int>(
                                                   ReadInt(*map, "height", 0));
            const std::size_t expected =
                static_cast<std::size_t>(width) * height * 4;
            if (map == nullptr || pixels == nullptr || width <= 0 ||
                height <= 0 || pixels->size() != expected) {
              for (const CursorImage& image : loaded) {
                if (image.cursor != nullptr) DestroyCursor(image.cursor);
              }
              result->Error("bad_args", "bad image");
              return;
            }

            std::vector<uint8_t> bgra(expected);
            for (std::size_t i = 0; i + 3 < expected; i += 4) {
              bgra[i] = (*pixels)[i + 2];
              bgra[i + 1] = (*pixels)[i + 1];
              bgra[i + 2] = (*pixels)[i];
              bgra[i + 3] = (*pixels)[i + 3];
            }
            HCURSOR cursor = jo::draftui::win32::cursor_from_bgra(
                bgra.data(), width, height,
                static_cast<int>(std::lround(ReadDouble(*map, "hotspotX", 0))),
                static_cast<int>(
                    std::lround(ReadDouble(*map, "hotspotY", 0))));
            if (cursor == nullptr) {
              for (const CursorImage& image : loaded) {
                if (image.cursor != nullptr) DestroyCursor(image.cursor);
              }
              result->Error("cursor", "create failed");
              return;
            }
            loaded.push_back(CursorImage{ReadDouble(*map, "scale", 1.0),
                                         cursor});
          }

          std::vector<CursorImage>& slot =
              custom_cursors_[static_cast<int>(id)];
          for (const CursorImage& image : slot) {
            if (image.cursor != nullptr) DestroyCursor(image.cursor);
          }
          slot = std::move(loaded);
          result->Success(flutter::EncodableValue(true));
          return;
        }

        if (call.method_name() == "set") {
          const int id = static_cast<int>(ReadInt(*args, "id", 0));
          if (id <= 0) {
            active_cursor_id_ = 0;
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            result->Success();
            return;
          }
          const auto it = custom_cursors_.find(id);
          if (it == custom_cursors_.end() || it->second.empty()) {
            result->Error("cursor", "id not registered");
            return;
          }
          active_cursor_id_ = id;
          SetCursor(ActiveCursor());
          result->Success();
          return;
        }

        result->NotImplemented();
      });

  flutter_controller_->engine()->SetNextFrameCallback([&]() {
    this->Show();
  });

  // Flutter can complete the first frame before the "show window" callback is
  // registered. The following call ensures a frame is pending to ensure the
  // window is shown. It is a no-op if the first frame hasn't completed yet.
  flutter_controller_->ForceRedraw();

  return true;
}

HCURSOR FlutterWindow::CursorForScale(int id) {
  const auto it = custom_cursors_.find(id);
  if (it == custom_cursors_.end() || it->second.empty()) {
    return LoadCursorW(nullptr, IDC_ARROW);
  }

  double scale = 1.0;
  if (HWND handle = GetHandle()) {
    const UINT dpi = GetDpiForWindow(handle);
    if (dpi != 0) scale = static_cast<double>(dpi) / 96.0;
  }

  const CursorImage* best = &it->second.front();
  double best_distance = std::abs(best->scale - scale);
  for (const CursorImage& image : it->second) {
    const double distance = std::abs(image.scale - scale);
    if (distance < best_distance - 0.001 ||
        (std::abs(distance - best_distance) <= 0.001 &&
         image.scale > best->scale)) {
      best = &image;
      best_distance = distance;
    }
  }
  return best->cursor != nullptr ? best->cursor
                                 : LoadCursorW(nullptr, IDC_ARROW);
}

HCURSOR FlutterWindow::ActiveCursor() {
  if (active_cursor_id_ == 0) return LoadCursorW(nullptr, IDC_ARROW);
  return CursorForScale(active_cursor_id_);
}

void FlutterWindow::DestroyCustomCursors() {
  for (auto& entry : custom_cursors_) {
    for (const CursorImage& image : entry.second) {
      if (image.cursor != nullptr) DestroyCursor(image.cursor);
    }
  }
  custom_cursors_.clear();
  active_cursor_id_ = 0;
}

void FlutterWindow::OnDestroy() {
  DestroyCustomCursors();
  if (flutter_controller_) {
    flutter_controller_ = nullptr;
  }

  Win32Window::OnDestroy();
}

LRESULT
FlutterWindow::MessageHandler(HWND hwnd, UINT const message,
                              WPARAM const wparam,
                              LPARAM const lparam) noexcept {
  // 自定义光标激活期间由我们接管：Flutter 的 MouseRegion 只会画系统光标，
  // 而自动滚动必须保持平移光标。
  if (active_cursor_id_ != 0) {
    if (message == WM_SETCURSOR) {
      if (LOWORD(lparam) == HTCLIENT) {
        SetCursor(ActiveCursor());
        return TRUE;
      }
    } else if (message == WM_MOUSEMOVE) {
      SetCursor(ActiveCursor());
    }
  }

  // Give Flutter, including plugins, an opportunity to handle window messages.
  if (flutter_controller_) {
    std::optional<LRESULT> result =
        flutter_controller_->HandleTopLevelWindowProc(hwnd, message, wparam,
                                                      lparam);
    if (result) {
      return *result;
    }
  }

  switch (message) {
    case WM_FONTCHANGE:
      flutter_controller_->engine()->ReloadSystemFonts();
      break;
  }

  return Win32Window::MessageHandler(hwnd, message, wparam, lparam);
}
