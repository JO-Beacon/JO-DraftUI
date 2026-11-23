#ifndef RUNNER_FLUTTER_WINDOW_H_
#define RUNNER_FLUTTER_WINDOW_H_

#include <flutter/dart_project.h>
#include <flutter/flutter_view_controller.h>
#include <flutter/method_channel.h>
#include <flutter/standard_method_codec.h>

#include <map>
#include <memory>
#include <vector>

#include "win32_window.h"

// A window that does nothing but host a Flutter view.
class FlutterWindow : public Win32Window {
 public:
  // Creates a new FlutterWindow hosting a Flutter view running |project|.
  explicit FlutterWindow(const flutter::DartProject& project);
  virtual ~FlutterWindow();

 protected:
  // Win32Window:
  bool OnCreate() override;
  void OnDestroy() override;
  LRESULT MessageHandler(HWND window, UINT const message, WPARAM const wparam,
                         LPARAM const lparam) noexcept override;

 private:
  // The project to run.
  flutter::DartProject project_;

  // The Flutter instance hosted by this window.
  std::unique_ptr<flutter::FlutterViewController> flutter_controller_;

  // Channel used by Dart to set the caption colors (joenws/window).
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>>
      window_channel_;

  // 图片光标：Dart 送来同一 id 的多个 DPI 版本，窗口按当前 DPI 选一张。
  struct CursorImage {
    double scale = 1.0;
    HCURSOR cursor = nullptr;
  };
  std::map<int, std::vector<CursorImage>> custom_cursors_;
  int active_cursor_id_ = 0;
  std::unique_ptr<flutter::MethodChannel<flutter::EncodableValue>>
      cursor_channel_;

  HCURSOR CursorForScale(int id);
  HCURSOR ActiveCursor();
  void DestroyCustomCursors();
};

#endif  // RUNNER_FLUTTER_WINDOW_H_
