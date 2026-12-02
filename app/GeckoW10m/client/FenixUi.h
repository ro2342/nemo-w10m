// FenixUi.h -- nemo-w10m: Firefox for Android's (Fenix) browser UI, native.
//
// Built in code like the rest of the shell (no XAML markup): the bottom
// toolbar (address pill, tab counter, menu), the address editor with
// suggestions, the three-dot menu sheet, the tab tray with thumbnails, and the
// bookmarks / history lists. Colours follow the phone's light/dark setting.
//
// The engine side is nemo/chrome/nemo-ui.js; the two talk over the existing
// chrome bridge (DrmBridge::SendRaw / SetNemoSink) in "nemo.*" JSON ops. Until
// chrome answers the shell's hello, Firefox's own toolbars stay on screen, so
// a shell without this UI (or a chrome without the script) still works.
#pragma once

#include <memory>

#include <winrt/Windows.UI.Xaml.Controls.h>

namespace gecko_w10m::client {

class FenixUi {
 public:
  // The toolbar goes into `toolbarRow` of `root`; overlays span all of its
  // `rowCount` rows.
  FenixUi(winrt::Windows::UI::Xaml::Controls::Grid const& root, int toolbarRow,
          int rowCount);
  ~FenixUi();

  // A pinned site opens as an app (its own tab, no toolbar); empty = the
  // browser again. Waits for chrome when the engine is still starting.
  void LaunchApp(std::wstring const& url);

  FenixUi(const FenixUi&) = delete;
  FenixUi& operator=(const FenixUi&) = delete;

  struct Impl;  // public so the bridge callbacks in the .cpp can name it

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace gecko_w10m::client
