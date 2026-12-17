// FenixUi.cpp -- nemo-w10m: see FenixUi.h.
#include "pch.h"
#include "client/FenixUi.h"
#include "client/FileBridge.h"

#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.UserProfile.h>
#include <winrt/Windows.UI.StartScreen.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>

#include <chrono>
#include <thread>
#include <cwctype>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "client/AcornIcons.h"
#include "client/DrmBridge.h"
#include "client/NemoStrings.h"
#include "client/EngineView.h"
#include "client/Log.h"

namespace gecko_w10m::client {

namespace {

using namespace winrt;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Input;
using namespace winrt::Windows::UI::Xaml::Media;
using winrt::Windows::Data::Json::JsonArray;
using winrt::Windows::Data::Json::JsonObject;
using winrt::Windows::Data::Json::JsonValue;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::UI::Color;
using winrt::Windows::UI::ColorHelper;
using winrt::Windows::UI::ViewManagement::InputPane;
using winrt::Windows::UI::ViewManagement::UISettings;
namespace Shapes = winrt::Windows::UI::Xaml::Shapes;
namespace Imaging = winrt::Windows::UI::Xaml::Media::Imaging;

std::string Narrow(std::wstring_view w) {
  if (w.empty()) return {};
  int n = ::WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0,
                                nullptr, nullptr);
  std::string out(n, '\0');
  ::WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), out.data(), n,
                        nullptr, nullptr);
  return out;
}

std::wstring Widen(const char* s) {
  if (!s || !*s) return {};
  int n = ::MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
  std::wstring out(n ? n - 1 : 0, L'\0');
  if (n) ::MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), n);
  return out;
}

Color Rgb(uint32_t rgb, uint8_t a = 255) {
  return ColorHelper::FromArgb(a, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff,
                               rgb & 0xff);
}

SolidColorBrush Brush(Color c) { return SolidColorBrush(c); }

// Fenix's colour roles (Acorn tokens), dark and light.
struct Palette {
  Color layer1;   // toolbar, screens
  Color layer2;   // sheets, cards
  Color field;    // address field
  Color text;     // primary text and icons
  Color text2;    // secondary text
  Color accent;   // selection, FAB
  Color onAccent;
  Color divider;
  Color pressed;  // touch feedback
};

const Palette kDark{Rgb(0x1C1B22), Rgb(0x2B2A33), Rgb(0x42414D),
                    Rgb(0xFBFBFE), Rgb(0xCFCFD8), Rgb(0xA77AFF),
                    Rgb(0x15141A), Rgb(0x52525E), Rgb(0xFFFFFF, 0x22)};
const Palette kLight{Rgb(0xF9F9FB), Rgb(0xFFFFFF), Rgb(0xEAEAEE),
                     Rgb(0x15141A), Rgb(0x5B5B66), Rgb(0x7542E5),
                     Rgb(0xFBFBFE), Rgb(0xE0E0E6), Rgb(0x000000, 0x18)};

winrt::Windows::UI::Core::CoreDispatcher gDispatcher{nullptr};

}  // namespace

FenixUi::Impl* gImpl = nullptr;

struct FenixUi::Impl {
  // ---- state ---------------------------------------------------------------
  Grid root{nullptr};
  int toolbarRow = 2;
  int rowCount = 3;
  bool dark = true;
  const Palette* pal = &kDark;
  std::vector<std::function<void()>> themers;  // re-applied on theme change
  UISettings uiSettings{nullptr};
  DispatcherTimer timer{nullptr};
  DispatcherTimer suggestTimer{nullptr};
  bool chromeAnswered = false;
  ULONGLONG lastHello = 0;

  std::wstring url, host, title, secure = L"none";
  bool loading = false, canBack = false, canForward = false;
  bool bookmarked = false, desktop = false;
  double progress = 0;
  int tabCount = 1;
  // A pinned site in front: no toolbar, like an installed app.
  bool appMode = false;
  // A tile launch that came before chrome was listening.
  bool launchPending = false;
  std::wstring launchUrl;

  // ---- views ---------------------------------------------------------------
  Grid toolbar{nullptr};
  Shapes::Rectangle progressBar{nullptr};
  TextBlock pillText{nullptr};
  Shapes::Path pillLock{nullptr};
  TextBlock tabCountText{nullptr};

  Grid editLayer{nullptr};
  TextBox editBox{nullptr};
  StackPanel suggestions{nullptr};

  Grid menuLayer{nullptr};
  Grid menuBack{nullptr}, menuForward{nullptr};
  Shapes::Path menuStar{nullptr}, menuReload{nullptr};
  TextBlock desktopState{nullptr};

  Grid tabsLayer{nullptr};
  StackPanel tabsGrid{nullptr};
  TextBlock tabsTitle{nullptr};

  Grid listLayer{nullptr};
  TextBlock listTitle{nullptr};
  StackPanel listItems{nullptr};

  // Round 2: home, settings, add-ons, dialog, toast.
  Grid homeLayer{nullptr};
  Grid homeTop{nullptr};
  StackPanel homeRecent{nullptr};
  TextBlock homeRecentTitle{nullptr};
  Grid settingsLayer{nullptr};
  TextBlock settingsTitle{nullptr};
  StackPanel settingsBody{nullptr};
  std::wstring settingsPage = L"main";
  JsonObject settings{nullptr};
  bool clearHistory = true, clearCookies = false, clearCache = true;
  Grid addonsLayer{nullptr};
  TextBox addonsSearch{nullptr};
  StackPanel addonsBody{nullptr};
  Grid dialogLayer{nullptr};
  Border dialogCard{nullptr};
  Border toast{nullptr};
  TextBlock toastText{nullptr};
  Grid toastAction{nullptr};
  TextBlock toastActionText{nullptr};
  std::function<void()> toastActionFn;
  DispatcherTimer toastTimer{nullptr};
  std::wstring themeMode = L"system";

  // ---- small builders ------------------------------------------------------
  void Themed(std::function<void()> apply) {
    apply();
    themers.push_back(std::move(apply));
  }

  Shapes::Path Icon(std::wstring_view data, double size = 24,
                    bool secondary = false) {
    std::wstring xaml =
        L"<Path xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' "
        L"Data='" + std::wstring(data) + L"'/>";
    auto path = Markup::XamlReader::Load(xaml).as<Shapes::Path>();
    path.Width(24);
    path.Height(24);
    path.Stretch(Stretch::None);
    path.HorizontalAlignment(HorizontalAlignment::Center);
    path.VerticalAlignment(VerticalAlignment::Center);
    if (size != 24) {
      ScaleTransform s;
      s.ScaleX(size / 24);
      s.ScaleY(size / 24);
      s.CenterX(12);
      s.CenterY(12);
      path.RenderTransform(s);
    }
    Themed([this, path, secondary]() {
      path.Fill(Brush(secondary ? pal->text2 : pal->text));
    });
    return path;
  }

  TextBlock Label(std::wstring_view text, double size = 16,
                  bool secondary = false) {
    TextBlock t;
    t.Text(hstring(text));
    t.FontSize(size);
    t.FontFamily(FontFamily(L"Segoe UI"));
    t.TextTrimming(TextTrimming::CharacterEllipsis);
    t.TextWrapping(TextWrapping::NoWrap);
    t.VerticalAlignment(VerticalAlignment::Center);
    Themed([this, t, secondary]() {
      t.Foreground(Brush(secondary ? pal->text2 : pal->text));
    });
    return t;
  }

  // A touch target with Fenix's pressed state, without Button's template.
  Grid Tap(UIElement const& content, std::function<void()> onTap,
           double width = 48, double height = 48) {
    Grid g;
    if (width > 0) g.Width(width);
    if (height > 0) g.Height(height);
    g.Background(Brush(Rgb(0, 0)));
    if (content) g.Children().Append(content);
    auto clear = [g](IInspectable const&, PointerRoutedEventArgs const&) {
      g.Background(Brush(Rgb(0, 0)));
    };
    g.PointerPressed([this, g](IInspectable const&, PointerRoutedEventArgs const&) {
      g.Background(Brush(pal->pressed));
    });
    g.PointerReleased(clear);
    g.PointerExited(clear);
    g.PointerCanceled(clear);
    g.PointerCaptureLost(clear);
    g.Tapped([onTap](IInspectable const&, TappedRoutedEventArgs const& e) {
      e.Handled(true);
      if (onTap) onTap();
    });
    return g;
  }

  Shapes::Rectangle Divider() {
    Shapes::Rectangle r;
    r.Height(1);
    r.HorizontalAlignment(HorizontalAlignment::Stretch);
    Themed([this, r]() { r.Fill(Brush(pal->divider)); });
    return r;
  }

  // An overlay across every row of the root, hidden until opened.
  Grid Layer(int z) {
    Grid g;
    Grid::SetRow(g, 0);
    Grid::SetRowSpan(g, rowCount);
    Canvas::SetZIndex(g, z);
    g.Visibility(Visibility::Collapsed);
    root.Children().Append(g);
    return g;
  }

  // Screen header: back arrow + title (tab tray and lists).
  Grid Header(TextBlock& titleOut, std::function<void()> onBack,
              UIElement const& trailing = nullptr) {
    Grid h;
    h.Height(56);
    auto c0 = ColumnDefinition();
    c0.Width(GridLengthHelper::FromPixels(56));
    auto c1 = ColumnDefinition();
    c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto c2 = ColumnDefinition();
    c2.Width(GridLengthHelper::Auto());
    h.ColumnDefinitions().Append(c0);
    h.ColumnDefinitions().Append(c1);
    h.ColumnDefinitions().Append(c2);
    auto back = Tap(Icon(acorn::k_back), onBack, 56, 56);
    h.Children().Append(back);
    titleOut = Label(L"", 20);
    titleOut.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    Grid::SetColumn(titleOut, 1);
    h.Children().Append(titleOut);
    if (trailing) {
      Grid::SetColumn(trailing.as<FrameworkElement>(), 2);
      h.Children().Append(trailing);
    }
    return h;
  }

  ScrollViewer Scroller(UIElement const& content) {
    ScrollViewer s;
    s.VerticalScrollBarVisibility(ScrollBarVisibility::Hidden);
    s.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    s.Content(content);
    return s;
  }

  // ---- bridge --------------------------------------------------------------
  bool Send(JsonObject const& obj) {
    return DrmBridge::SendRaw(Narrow(obj.Stringify()));
  }
  bool Op(std::wstring_view op) {
    JsonObject o;
    o.Insert(L"op", JsonValue::CreateStringValue(hstring(op)));
    return Send(o);
  }
  bool Op(std::wstring_view op, std::wstring_view key, std::wstring_view value) {
    JsonObject o;
    o.Insert(L"op", JsonValue::CreateStringValue(hstring(op)));
    o.Insert(hstring(key), JsonValue::CreateStringValue(hstring(value)));
    return Send(o);
  }
  void Hello() {
    JsonObject o;
    o.Insert(L"op", JsonValue::CreateStringValue(L"nemo.hello"));
    o.Insert(L"dark", JsonValue::CreateBooleanValue(dark));
    o.Insert(L"langs", PhoneLanguages());
    o.Insert(L"uiLang", JsonValue::CreateStringValue(LangCode()));
    if (Send(o)) {
      Log::Write(L"nemo: hello sent to chrome");
    }
  }

  static void OnMessage(const char* json) {
    std::wstring text = Widen(json);
    if (!gDispatcher) return;
    gDispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
                         [text]() {
                           if (gImpl) gImpl->Handle(text);
                         });
  }

  void Handle(std::wstring const& text) {
    JsonObject msg{nullptr};
    if (!JsonObject::TryParse(hstring(text), msg)) return;
    std::wstring op(msg.GetNamedString(L"op", L""));
    if (op == L"nemo.state") {
      if (!chromeAnswered) {
        chromeAnswered = true;
        Log::Write(L"nemo: chrome answered, the native UI is live");
      }
      url = msg.GetNamedString(L"url", L"");
      host = msg.GetNamedString(L"host", L"");
      title = msg.GetNamedString(L"title", L"");
      secure = msg.GetNamedString(L"secure", L"none");
      loading = msg.GetNamedBoolean(L"loading", false);
      progress = msg.GetNamedNumber(L"progress", 0);
      canBack = msg.GetNamedBoolean(L"back", false);
      canForward = msg.GetNamedBoolean(L"forward", false);
      bookmarked = msg.GetNamedBoolean(L"bookmarked", false);
      desktop = msg.GetNamedBoolean(L"desktop", false);
      tabCount = static_cast<int>(msg.GetNamedNumber(L"tabs", 1));
      const bool nowApp = msg.GetNamedBoolean(L"app", false);
      if (nowApp != appMode) {
        appMode = nowApp;
        if (appMode) CloseAll();
        ApplyToolbar();
      }
      if (launchPending) SendLaunch();
      ShowState();
    } else if (op == L"nemo.tablist") {
      FillTabs(msg.GetNamedArray(L"tabs", JsonArray()));
    } else if (op == L"nemo.list") {
      FillList(msg.GetNamedArray(L"items", JsonArray()));
    } else if (op == L"nemo.homedata") {
      FillHome(msg);
    } else if (op == L"nemo.settingsdata") {
      settings = msg;
      ShowSettings();
    } else if (op == L"nemo.addonsdata") {
      FillAddons(msg);
    } else if (op == L"nemo.addons.confirm") {
      ConfirmAddon(msg);
    } else if (op == L"nemo.downloaded") {
      const std::wstring id(msg.GetNamedString(L"id", L""));
      ToastWithAction(std::wstring(msg.GetNamedString(L"text", L"")), Tr(L"Abrir"),
                      [this, id]() { Op(L"nemo.openDownload", L"id", id); });
    } else if (op == L"nemo.pin") {
      Pin(msg);
    } else if (op == L"nemo.toast") {
      Toast(std::wstring(msg.GetNamedString(L"text", L"")));
    } else if (op == L"nemo.suggestions") {
      if (editLayer.Visibility() == Visibility::Visible &&
          std::wstring(editBox.Text()) == std::wstring(msg.GetNamedString(L"text", L""))) {
        FillSuggestions(msg.GetNamedArray(L"items", JsonArray()));
      }
    }
  }

  // ---- toolbar -------------------------------------------------------------
  void BuildToolbar() {
    toolbar = Grid();
    toolbar.Height(56);
    Grid::SetRow(toolbar, toolbarRow);
    Themed([this]() { toolbar.Background(Brush(pal->layer1)); });

    auto c0 = ColumnDefinition();
    c0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto c1 = ColumnDefinition();
    c1.Width(GridLengthHelper::FromPixels(48));
    auto c2 = ColumnDefinition();
    c2.Width(GridLengthHelper::FromPixels(48));
    toolbar.ColumnDefinitions().Append(c0);
    toolbar.ColumnDefinitions().Append(c1);
    toolbar.ColumnDefinitions().Append(c2);

    // The address pill.
    Border pill;
    pill.Height(40);
    pill.Margin(ThicknessHelper::FromLengths(8, 0, 4, 0));
    pill.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
    Themed([this, pill]() { pill.Background(Brush(pal->field)); });
    Grid inner;
    auto i0 = ColumnDefinition();
    i0.Width(GridLengthHelper::Auto());
    auto i1 = ColumnDefinition();
    i1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    inner.ColumnDefinitions().Append(i0);
    inner.ColumnDefinitions().Append(i1);
    pillLock = Icon(acorn::k_lock, 18, true);
    pillLock.Margin(ThicknessHelper::FromLengths(10, 0, 0, 0));
    pillLock.Visibility(Visibility::Collapsed);
    inner.Children().Append(pillLock);
    pillText = Label(Tr(L"Pesquisar ou digitar endereço"), 16, true);
    pillText.Margin(ThicknessHelper::FromLengths(10, 0, 12, 0));
    Grid::SetColumn(pillText, 1);
    inner.Children().Append(pillText);
    pill.Child(inner);
    auto pillTap = Tap(pill, [this]() { OpenEdit(); }, -1, 56);
    toolbar.Children().Append(pillTap);

    // The tab counter: Fenix's rounded square with the number in it.
    Border counter;
    counter.Width(22);
    counter.Height(22);
    counter.BorderThickness(ThicknessHelper::FromUniformLength(2));
    counter.CornerRadius(CornerRadiusHelper::FromUniformRadius(5));
    counter.HorizontalAlignment(HorizontalAlignment::Center);
    counter.VerticalAlignment(VerticalAlignment::Center);
    Themed([this, counter]() { counter.BorderBrush(Brush(pal->text)); });
    tabCountText = Label(L"1", 12);
    tabCountText.FontWeight(winrt::Windows::UI::Text::FontWeights::Bold());
    tabCountText.HorizontalAlignment(HorizontalAlignment::Center);
    tabCountText.TextAlignment(TextAlignment::Center);
    counter.Child(tabCountText);
    auto tabsTap = Tap(counter, [this]() { OpenTabs(); });
    Grid::SetColumn(tabsTap, 1);
    toolbar.Children().Append(tabsTap);

    auto menuTap = Tap(Icon(acorn::k_ellipsis_vertical), [this]() { OpenMenu(); });
    Grid::SetColumn(menuTap, 2);
    toolbar.Children().Append(menuTap);

    // Page-load progress along the top edge, Fenix's violet-to-orange.
    progressBar = Shapes::Rectangle();
    progressBar.Height(3);
    progressBar.HorizontalAlignment(HorizontalAlignment::Left);
    progressBar.VerticalAlignment(VerticalAlignment::Top);
    progressBar.Width(0);
    Grid::SetColumnSpan(progressBar, 3);
    LinearGradientBrush grad;
    grad.StartPoint({0, 0});
    grad.EndPoint({1, 0});
    for (auto [color, offset] : {std::pair{Rgb(0x9059FF), 0.0},
                                 std::pair{Rgb(0xFF4AA2), 0.5},
                                 std::pair{Rgb(0xFFBD4F), 1.0}}) {
      GradientStop s;
      s.Color(color);
      s.Offset(offset);
      grad.GradientStops().Append(s);
    }
    progressBar.Fill(grad);
    toolbar.Children().Append(progressBar);
    toolbar.SizeChanged([this](IInspectable const&, SizeChangedEventArgs const&) {
      ShowProgress();
    });

    root.Children().Append(toolbar);
  }

  void ShowProgress() {
    if (!progressBar) return;
    const double w = toolbar.ActualWidth();
    if (loading && progress < 1 && w > 0) {
      progressBar.Width(w * (progress > 0.05 ? progress : 0.05));
      progressBar.Visibility(Visibility::Visible);
    } else {
      progressBar.Visibility(Visibility::Collapsed);
    }
  }

  bool IsHomeUrl() const {
    return url.empty() || url == L"about:blank" || url == L"about:home" ||
           url == L"about:newtab";
  }

  void ShowState() {
    if (IsHomeUrl()) {
      pillText.Text(Tr(L"Pesquisar ou digitar endereço"));
      pillText.Foreground(Brush(pal->text2));
      pillLock.Visibility(Visibility::Collapsed);
    } else {
      pillText.Text(hstring(host.empty() ? url : host));
      pillText.Foreground(Brush(pal->text));
      pillLock.Visibility(secure == L"secure" ? Visibility::Visible
                                              : Visibility::Collapsed);
    }
    tabCountText.Text(tabCount > 99 ? hstring(L":D")
                                    : hstring(std::to_wstring(tabCount)));
    ShowProgress();
    if (menuBack) {
      menuBack.Opacity(canBack ? 1.0 : 0.35);
      menuForward.Opacity(canForward ? 1.0 : 0.35);
      menuStar.Data(PathData(bookmarked ? acorn::k_bookmark_fill
                                        : acorn::k_bookmark));
      menuStar.Fill(Brush(bookmarked ? pal->accent : pal->text));
      menuReload.Data(PathData(loading ? acorn::k_cross
                                       : acorn::k_arrow_clockwise));
      desktopState.Text(desktop ? Tr(L"Ativado") : Tr(L"Desativado"));
    }
    if (homeLayer) UpdateHome();
  }

  Geometry PathData(std::wstring_view data) {
    std::wstring xaml =
        L"<Path xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' "
        L"Data='" + std::wstring(data) + L"'/>";
    auto path = Markup::XamlReader::Load(xaml).as<Shapes::Path>();
    auto g = path.Data();
    path.Data(nullptr);  // a geometry can have one owner
    return g;
  }

  // ---- address editor ------------------------------------------------------
  void BuildEdit() {
    editLayer = Layer(20);
    Themed([this]() { editLayer.Background(Brush(pal->layer1)); });
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::Auto());
    editLayer.RowDefinitions().Append(r0);
    editLayer.RowDefinitions().Append(r1);

    suggestions = StackPanel();
    suggestions.VerticalAlignment(VerticalAlignment::Bottom);
    auto scroller = Scroller(suggestions);
    scroller.VerticalAlignment(VerticalAlignment::Bottom);
    editLayer.Children().Append(scroller);

    Grid bar;
    bar.Height(56);
    Grid::SetRow(bar, 1);
    Themed([this, bar]() { bar.Background(Brush(pal->layer1)); });
    auto top = Divider();
    top.VerticalAlignment(VerticalAlignment::Top);
    bar.Children().Append(top);

    Border field;
    field.Height(40);
    field.Margin(ThicknessHelper::FromLengths(8, 0, 8, 0));
    field.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
    Themed([this, field]() { field.Background(Brush(pal->field)); });
    Grid fieldGrid;
    auto f0 = ColumnDefinition();
    f0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto f1 = ColumnDefinition();
    f1.Width(GridLengthHelper::FromPixels(40));
    fieldGrid.ColumnDefinitions().Append(f0);
    fieldGrid.ColumnDefinitions().Append(f1);

    editBox = TextBox();
    editBox.FontSize(16);
    editBox.BorderThickness(ThicknessHelper::FromUniformLength(0));
    editBox.VerticalAlignment(VerticalAlignment::Center);
    editBox.Padding(ThicknessHelper::FromLengths(12, 6, 4, 6));
    editBox.PlaceholderText(Tr(L"Pesquisar ou digitar endereço"));
    editBox.IsSpellCheckEnabled(false);
    editBox.IsTextPredictionEnabled(false);
    {
      InputScope scope;
      InputScopeName name;
      name.NameValue(InputScopeNameValue::Url);
      scope.Names().Append(name);
      editBox.InputScope(scope);
    }
    // The template's own states (a white box when focused) give way to the
    // field's colour, in both themes.
    Themed([this]() {
      auto res = editBox.Resources();
      const Color clear = Rgb(0, 0);
      for (auto key : {L"TextControlBackground", L"TextControlBackgroundPointerOver",
                       L"TextControlBackgroundFocused", L"TextControlBackgroundDisabled"}) {
        res.Insert(box_value(key), Brush(clear));
      }
      for (auto key : {L"TextControlBorderBrush", L"TextControlBorderBrushPointerOver",
                       L"TextControlBorderBrushFocused"}) {
        res.Insert(box_value(key), Brush(clear));
      }
      for (auto key : {L"TextControlForeground", L"TextControlForegroundPointerOver",
                       L"TextControlForegroundFocused"}) {
        res.Insert(box_value(key), Brush(pal->text));
      }
      res.Insert(box_value(L"TextControlPlaceholderForeground"), Brush(pal->text2));
      res.Insert(box_value(L"TextControlPlaceholderForegroundFocused"), Brush(pal->text2));
      res.Insert(box_value(L"TextControlSelectionHighlightColor"), Brush(pal->accent));
      editBox.RequestedTheme(dark ? ElementTheme::Dark : ElementTheme::Light);
      editBox.Foreground(Brush(pal->text));
    });
    editBox.GotFocus([](IInspectable const&, RoutedEventArgs const&) {
      EngineView::SetNativeFieldFocused(true);
    });
    editBox.LostFocus([](IInspectable const&, RoutedEventArgs const&) {
      EngineView::SetNativeFieldFocused(false);
    });
    editBox.KeyDown([this](IInspectable const&, KeyRoutedEventArgs const& e) {
      if (e.Key() == winrt::Windows::System::VirtualKey::Enter) {
        e.Handled(true);
        Go(std::wstring(editBox.Text()));
      }
    });
    editBox.TextChanged([this](IInspectable const&, TextChangedEventArgs const&) {
      suggestTimer.Stop();
      suggestTimer.Start();
      FillSuggestions(JsonArray());
    });
    // The TextBox brings its own clear (x) button while typing; a second one
    // of ours showed next to it, so the field takes the whole row.
    Grid::SetColumnSpan(editBox, 2);
    fieldGrid.Children().Append(editBox);
    field.Child(fieldGrid);
    bar.Children().Append(field);
    editLayer.Children().Append(bar);

    suggestTimer = DispatcherTimer();
    suggestTimer.Interval(std::chrono::milliseconds(180));
    suggestTimer.Tick([this](IInspectable const&, IInspectable const&) {
      suggestTimer.Stop();
      std::wstring text(editBox.Text());
      if (!text.empty()) Op(L"nemo.suggest", L"text", text);
    });

    // The keyboard covers the bottom: the editor sits on top of it.
    auto pane = InputPane::GetForCurrentView();
    pane.Showing([this](InputPane const&,
                        winrt::Windows::UI::ViewManagement::InputPaneVisibilityEventArgs const& args) {
      const double covered = args.OccludedRect().Height;
      gDispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
                           [this, covered]() {
                             if (editLayer) editLayer.Padding(
                                 ThicknessHelper::FromLengths(0, 0, 0, covered));
                           });
    });
    pane.Hiding([this](InputPane const&,
                       winrt::Windows::UI::ViewManagement::InputPaneVisibilityEventArgs const&) {
      gDispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
                           [this]() {
                             if (editLayer) editLayer.Padding(
                                 ThicknessHelper::FromUniformLength(0));
                           });
    });
  }

  Grid SuggestionRow(std::wstring_view icon, std::wstring const& main,
                     std::wstring const& sub, std::function<void()> onTap) {
    Grid row;
    auto c0 = ColumnDefinition();
    c0.Width(GridLengthHelper::FromPixels(56));
    auto c1 = ColumnDefinition();
    c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    row.ColumnDefinitions().Append(c0);
    row.ColumnDefinitions().Append(c1);
    row.Children().Append(Icon(icon, 20, true));
    StackPanel texts;
    texts.VerticalAlignment(VerticalAlignment::Center);
    texts.Margin(ThicknessHelper::FromLengths(0, 0, 16, 0));
    texts.Children().Append(Label(main, 16));
    if (!sub.empty()) texts.Children().Append(Label(sub, 13, true));
    Grid::SetColumn(texts, 1);
    row.Children().Append(texts);
    return Tap(row, std::move(onTap), -1, sub.empty() ? 48 : 60);
  }

  void FillSuggestions(JsonArray const& items) {
    suggestions.Children().Clear();
    std::wstring text(editBox.Text());
    if (text.empty()) return;
    for (auto const& v : items) {
      auto o = v.GetObject();
      std::wstring u(o.GetNamedString(L"url", L""));
      std::wstring t(o.GetNamedString(L"title", L""));
      if (o.GetNamedString(L"kind", L"") == L"search") {
        // An engine suggestion: tapping it searches for that phrase.
        suggestions.Children().Append(SuggestionRow(
            acorn::k_search, t, L"", [this, t]() { Go(t); }));
        continue;
      }
      suggestions.Children().Append(SuggestionRow(
          acorn::k_globe, t.empty() ? u : t, t.empty() ? L"" : u,
          [this, u]() { Go(u); }));
    }
    // Fenix puts the search itself nearest the field.
    suggestions.Children().Append(SuggestionRow(
        acorn::k_search, text, L"", [this, text]() { Go(text); }));
  }

  void OpenEdit() {
    CloseAll();
    editLayer.Visibility(Visibility::Visible);
    editBox.Text(hstring(IsHomeUrl() ? L"" : url));
    editBox.SelectAll();
    editBox.Focus(FocusState::Programmatic);
  }

  void CloseEdit() {
    EngineView::SetNativeFieldFocused(false);
    editLayer.Visibility(Visibility::Collapsed);
    suggestions.Children().Clear();
    try {
      InputPane::GetForCurrentView().TryHide();
    } catch (...) {
    }
  }

  void Go(std::wstring const& text) {
    if (text.empty()) return;
    Op(L"nemo.go", L"text", text);
    CloseEdit();
  }

  // ---- menu ----------------------------------------------------------------
  void BuildMenu() {
    menuLayer = Layer(21);
    Shapes::Rectangle scrim;
    scrim.Fill(Brush(Rgb(0x000000, 0x66)));
    scrim.Tapped([this](IInspectable const&, TappedRoutedEventArgs const& e) {
      e.Handled(true);
      menuLayer.Visibility(Visibility::Collapsed);
    });
    menuLayer.Children().Append(scrim);

    Border sheet;
    sheet.VerticalAlignment(VerticalAlignment::Bottom);
    sheet.CornerRadius(CornerRadiusHelper::FromRadii(16, 16, 0, 0));
    sheet.Padding(ThicknessHelper::FromLengths(0, 8, 0, 8));
    Themed([this, sheet]() { sheet.Background(Brush(pal->layer2)); });
    StackPanel list;

    // The row of page actions along the top of Fenix's menu.
    Grid actions;
    actions.Height(56);
    for (int i = 0; i < 5; ++i) {
      auto c = ColumnDefinition();
      c.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      actions.ColumnDefinitions().Append(c);
    }
    auto place = [&actions](Grid const& g, int col) {
      g.Width(std::numeric_limits<double>::quiet_NaN());
      Grid::SetColumn(g, col);
      actions.Children().Append(g);
    };
    menuBack = Tap(Icon(acorn::k_back), [this]() { MenuDo(L"nemo.back"); });
    place(menuBack, 0);
    menuForward = Tap(Icon(acorn::k_forward), [this]() { MenuDo(L"nemo.forward"); });
    place(menuForward, 1);
    menuStar = Icon(acorn::k_bookmark);
    place(Tap(menuStar, [this]() { MenuDo(L"nemo.bookmark"); }), 2);
    place(Tap(Icon(acorn::k_share_android), [this]() { Share(); }), 3);
    menuReload = Icon(acorn::k_arrow_clockwise);
    place(Tap(menuReload, [this]() { MenuDo(loading ? L"nemo.stop" : L"nemo.reload"); }), 4);
    list.Children().Append(actions);
    list.Children().Append(Divider());

    auto item = [this, &list](std::wstring_view icon, std::wstring_view text,
                              std::function<void()> onTap,
                              TextBlock* trailing = nullptr) {
      Grid row;
      auto c0 = ColumnDefinition();
      c0.Width(GridLengthHelper::FromPixels(56));
      auto c1 = ColumnDefinition();
      c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      auto c2 = ColumnDefinition();
      c2.Width(GridLengthHelper::Auto());
      row.ColumnDefinitions().Append(c0);
      row.ColumnDefinitions().Append(c1);
      row.ColumnDefinitions().Append(c2);
      row.Children().Append(Icon(icon));
      auto label = Label(text, 16);
      Grid::SetColumn(label, 1);
      row.Children().Append(label);
      if (trailing) {
        *trailing = Label(L"", 14, true);
        trailing->Margin(ThicknessHelper::FromLengths(0, 0, 16, 0));
        Grid::SetColumn(*trailing, 2);
        row.Children().Append(*trailing);
      }
      list.Children().Append(Tap(row, std::move(onTap), -1, 48));
    };
    item(acorn::k_plus, Tr(L"Nova aba"), [this]() { MenuDo(L"nemo.newtab"); });
    item(acorn::k_bookmark, Tr(L"Favoritos"), [this]() { OpenList(L"bookmarks"); });
    item(acorn::k_history, Tr(L"Histórico"), [this]() { OpenList(L"history"); });
    item(acorn::k_download, Tr(L"Downloads"),
         [this]() {
           CloseAll();
           OpenDownloadsFolder([this]() { MenuOpen(L"about:downloads"); });
         });
    item(acorn::k_home, Tr(L"Fixar na tela Início"), [this]() { MenuDo(L"nemo.pinInfo"); });
    item(acorn::k_extension, Tr(L"Extensões"), [this]() { OpenAddons(); });
    item(acorn::k_find_in_page, Tr(L"Localizar na página"),
         [this]() { MenuDo(L"nemo.find"); });
    item(acorn::k_device_desktop, Tr(L"Site para computador"),
         [this]() { MenuDo(L"nemo.desktop"); }, &desktopState);
    item(acorn::k_settings, Tr(L"Configurações"), [this]() { OpenSettings(); });

    sheet.Child(list);
    menuLayer.Children().Append(sheet);
  }

  void MenuDo(std::wstring_view op) {
    Op(op);
    menuLayer.Visibility(Visibility::Collapsed);
  }
  void MenuOpen(std::wstring_view where) {
    Op(L"nemo.open", L"url", where);
    menuLayer.Visibility(Visibility::Collapsed);
  }
  void OpenMenu() {
    CloseAll();
    ShowState();
    menuLayer.Visibility(Visibility::Visible);
  }

  void Share() {
    menuLayer.Visibility(Visibility::Collapsed);
    if (IsHomeUrl()) return;
    try {
      winrt::Windows::ApplicationModel::DataTransfer::DataTransferManager::ShowShareUI();
    } catch (...) {
    }
  }

  void WireShare() {
    try {
      auto dtm = winrt::Windows::ApplicationModel::DataTransfer::
          DataTransferManager::GetForCurrentView();
      dtm.DataRequested([this](auto const&, auto const& args) {
        auto data = args.Request().Data();
        data.Properties().Title(hstring(title.empty() ? url : title));
        try {
          data.SetWebLink(winrt::Windows::Foundation::Uri(hstring(url)));
        } catch (...) {
          data.SetText(hstring(url));
        }
      });
    } catch (...) {
    }
  }

  // ---- tab tray ------------------------------------------------------------
  void BuildTabs() {
    tabsLayer = Layer(22);
    Themed([this]() { tabsLayer.Background(Brush(pal->layer1)); });
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::Auto());
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    tabsLayer.RowDefinitions().Append(r0);
    tabsLayer.RowDefinitions().Append(r1);
    tabsLayer.Children().Append(
        Header(tabsTitle, [this]() { tabsLayer.Visibility(Visibility::Collapsed); }));

    tabsGrid = StackPanel();
    tabsGrid.Padding(ThicknessHelper::FromLengths(8, 0, 8, 96));
    auto scroller = Scroller(tabsGrid);
    Grid::SetRow(scroller, 1);
    tabsLayer.Children().Append(scroller);

    // Fenix's "+" floating button.
    Border fab;
    fab.Width(56);
    fab.Height(56);
    fab.CornerRadius(CornerRadiusHelper::FromUniformRadius(16));
    Themed([this, fab]() { fab.Background(Brush(pal->accent)); });
    auto plus = Icon(acorn::k_plus);
    Themed([this, plus]() { plus.Fill(Brush(pal->onAccent)); });
    fab.Child(plus);
    auto fabTap = Tap(fab, [this]() {
      Op(L"nemo.newtab");
      tabsLayer.Visibility(Visibility::Collapsed);
    }, 56, 56);
    fabTap.HorizontalAlignment(HorizontalAlignment::Right);
    fabTap.VerticalAlignment(VerticalAlignment::Bottom);
    fabTap.Margin(ThicknessHelper::FromLengths(0, 0, 16, 16));
    Grid::SetRow(fabTap, 1);
    tabsLayer.Children().Append(fabTap);
  }

  void OpenTabs() {
    CloseAll();
    tabsTitle.Text(hstring(Tr(L"Abas abertas (") + std::to_wstring(tabCount) + L")"));
    tabsGrid.Children().Clear();
    tabsLayer.Visibility(Visibility::Visible);
    Op(L"nemo.tabs");
  }

  static fire_and_forget LoadThumb(Image image, std::wstring dataUrl) {
    auto comma = dataUrl.find(L',');
    if (comma == std::wstring::npos) co_return;
    auto buffer = winrt::Windows::Security::Cryptography::CryptographicBuffer::
        DecodeFromBase64String(hstring(dataUrl.substr(comma + 1)));
    winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
    co_await stream.WriteAsync(buffer);
    stream.Seek(0);
    Imaging::BitmapImage bmp;
    image.Source(bmp);
    co_await bmp.SetSourceAsync(stream);
  }

  Grid TabCard(JsonObject const& tab) {
    const std::wstring id(tab.GetNamedString(L"id", L""));
    const std::wstring tabTitle(tab.GetNamedString(L"title", L""));
    const bool selected = tab.GetNamedBoolean(L"selected", false);
    const std::wstring thumb(tab.GetNamedString(L"thumb", L""));

    Border card;
    card.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
    card.BorderThickness(ThicknessHelper::FromUniformLength(selected ? 2 : 0));
    card.Margin(ThicknessHelper::FromUniformLength(6));
    card.Background(Brush(pal->layer2));
    card.BorderBrush(Brush(pal->accent));
    Grid inner;
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::FromPixels(40));
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::FromPixels(190));
    inner.RowDefinitions().Append(r0);
    inner.RowDefinitions().Append(r1);
    Grid head;
    auto h0 = ColumnDefinition();
    h0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto h1 = ColumnDefinition();
    h1.Width(GridLengthHelper::FromPixels(40));
    head.ColumnDefinitions().Append(h0);
    head.ColumnDefinitions().Append(h1);
    auto label = Label(tabTitle, 14);
    label.Margin(ThicknessHelper::FromLengths(10, 0, 0, 0));
    head.Children().Append(label);
    auto close = Tap(Icon(acorn::k_cross, 18), [this, id]() {
      Op(L"nemo.close", L"id", id);
    }, 40, 40);
    Grid::SetColumn(close, 1);
    head.Children().Append(close);
    inner.Children().Append(head);
    Image image;
    image.Stretch(Stretch::UniformToFill);
    image.VerticalAlignment(VerticalAlignment::Top);
    Grid::SetRow(image, 1);
    inner.Children().Append(image);
    if (!thumb.empty()) LoadThumb(image, thumb);
    card.Child(inner);
    return Tap(card, [this, id]() {
      Op(L"nemo.select", L"id", id);
      tabsLayer.Visibility(Visibility::Collapsed);
    }, -1, -1);
  }

  void FillTabs(JsonArray const& tabs) {
    if (tabsLayer.Visibility() != Visibility::Visible) return;
    tabsGrid.Children().Clear();
    tabCount = static_cast<int>(tabs.Size());
    tabsTitle.Text(hstring(Tr(L"Abas abertas (") + std::to_wstring(tabCount) + L")"));
    Grid row{nullptr};
    int col = 0;
    for (auto const& v : tabs) {
      if (!row || col == 2) {
        row = Grid();
        for (int i = 0; i < 2; ++i) {
          auto c = ColumnDefinition();
          c.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
          row.ColumnDefinitions().Append(c);
        }
        tabsGrid.Children().Append(row);
        col = 0;
      }
      auto card = TabCard(v.GetObject());
      Grid::SetColumn(card, col++);
      row.Children().Append(card);
    }
  }

  // ---- bookmarks / history -------------------------------------------------
  void BuildList() {
    listLayer = Layer(23);
    Themed([this]() { listLayer.Background(Brush(pal->layer1)); });
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::Auto());
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    listLayer.RowDefinitions().Append(r0);
    listLayer.RowDefinitions().Append(r1);
    listLayer.Children().Append(
        Header(listTitle, [this]() { listLayer.Visibility(Visibility::Collapsed); }));
    listItems = StackPanel();
    auto scroller = Scroller(listItems);
    Grid::SetRow(scroller, 1);
    listLayer.Children().Append(scroller);
  }

  void OpenList(std::wstring_view kind) {
    CloseAll();
    listTitle.Text(kind == L"history" ? Tr(L"Histórico") : Tr(L"Favoritos"));
    listItems.Children().Clear();
    listItems.Children().Append(Label(Tr(L"   Carregando..."), 14, true));
    listLayer.Visibility(Visibility::Visible);
    Op(kind == L"history" ? L"nemo.history" : L"nemo.bookmarks");
  }

  void FillList(JsonArray const& items) {
    if (listLayer.Visibility() != Visibility::Visible) return;
    listItems.Children().Clear();
    if (items.Size() == 0) {
      auto empty = Label(Tr(L"Nada por aqui ainda."), 16, true);
      empty.Margin(ThicknessHelper::FromLengths(16, 16, 16, 16));
      listItems.Children().Append(empty);
      return;
    }
    for (auto const& v : items) {
      auto o = v.GetObject();
      std::wstring u(o.GetNamedString(L"url", L""));
      std::wstring t(o.GetNamedString(L"title", L""));
      listItems.Children().Append(SuggestionRow(
          acorn::k_globe, t.empty() ? u : t, u, [this, u]() {
            Op(L"nemo.go", L"text", u);
            listLayer.Visibility(Visibility::Collapsed);
          }));
    }
  }

  // ---- images --------------------------------------------------------------
  void LoadImage(Image const& image, std::wstring const& source) {
    if (source.empty()) return;
    if (source.rfind(L"data:", 0) == 0) {
      if (source.find(L";base64,") != std::wstring::npos &&
          source.find(L"svg") == std::wstring::npos) {
        LoadThumb(image, source);
      }
      return;
    }
    if (source.rfind(L"http", 0) == 0) {
      try {
        image.Source(Imaging::BitmapImage(winrt::Windows::Foundation::Uri(hstring(source))));
      } catch (...) {
      }
    }
  }

  // A letter on a rounded square, with the real icon (if it loads) over it.
  Grid Avatar(std::wstring const& name, std::wstring const& icon, double size,
              double radius) {
    Grid g;
    g.Width(size);
    g.Height(size);
    Border bg;
    bg.CornerRadius(CornerRadiusHelper::FromUniformRadius(radius));
    bg.Background(Brush(pal->layer2));
    g.Children().Append(bg);
    std::wstring letter = L"?";
    for (wchar_t c : name) {
      if (iswalnum(c)) { letter = std::wstring(1, (wchar_t)towupper(c)); break; }
    }
    auto t = Label(letter, size * 0.4, true);
    t.HorizontalAlignment(HorizontalAlignment::Center);
    g.Children().Append(t);
    Image img;
    img.Width(size * 0.55);
    img.Height(size * 0.55);
    img.Stretch(Stretch::Uniform);
    LoadImage(img, icon);
    g.Children().Append(img);
    return g;
  }

  static std::wstring HostOf(std::wstring const& u) {
    auto s = u.find(L"://");
    std::wstring h = s == std::wstring::npos ? u : u.substr(s + 3);
    auto e = h.find_first_of(L"/?#");
    if (e != std::wstring::npos) h = h.substr(0, e);
    if (h.rfind(L"www.", 0) == 0) h = h.substr(4);
    return h;
  }

  // ---- home (Fenix's homescreen) ---------------------------------------------
  void BuildHome() {
    homeLayer = Grid();
    Grid::SetRow(homeLayer, 1);
    Canvas::SetZIndex(homeLayer, 5);
    homeLayer.Visibility(Visibility::Collapsed);
    Themed([this]() { homeLayer.Background(Brush(pal->layer1)); });
    StackPanel body;
    body.Padding(ThicknessHelper::FromLengths(16, 24, 16, 24));

    // Wordmark: no Firefox logo (Mozilla's trademark), the app's own name.
    StackPanel mark;
    mark.Orientation(Orientation::Horizontal);
    mark.Margin(ThicknessHelper::FromLengths(4, 8, 0, 28));
    Image logo;
    logo.Width(44);
    logo.Height(44);
    logo.VerticalAlignment(VerticalAlignment::Center);
    logo.Source(Imaging::BitmapImage(winrt::Windows::Foundation::Uri(
        L"ms-appx:///Assets/Square44x44Logo.targetsize-256_altform-unplated.png")));
    mark.Children().Append(logo);
    auto word = Label(L"Nemo", 28);
    word.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    word.Margin(ThicknessHelper::FromLengths(10, 0, 0, 0));
    word.VerticalAlignment(VerticalAlignment::Center);
    mark.Children().Append(word);
    body.Children().Append(mark);

    homeTop = Grid();
    for (int i = 0; i < 4; ++i) {
      auto c = ColumnDefinition();
      c.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      homeTop.ColumnDefinitions().Append(c);
    }
    body.Children().Append(homeTop);

    homeRecentTitle = Label(Tr(L"Visitados recentemente"), 16);
    homeRecentTitle.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    homeRecentTitle.Margin(ThicknessHelper::FromLengths(4, 24, 0, 8));
    homeRecentTitle.Visibility(Visibility::Collapsed);
    body.Children().Append(homeRecentTitle);
    homeRecent = StackPanel();
    body.Children().Append(homeRecent);

    homeLayer.Children().Append(Scroller(body));
    root.Children().Append(homeLayer);
  }

  void UpdateHome() {
    const bool show = chromeAnswered && IsHomeUrl() && !loading;
    const bool was = homeLayer.Visibility() == Visibility::Visible;
    homeLayer.Visibility(show ? Visibility::Visible : Visibility::Collapsed);
    if (show && !was) Op(L"nemo.homedata");
  }

  void FillHome(JsonObject const& msg) {
    homeTop.Children().Clear();
    homeTop.RowDefinitions().Clear();
    auto top = msg.GetNamedArray(L"top", JsonArray());
    uint32_t i = 0;
    for (auto const& v : top) {
      auto o = v.GetObject();
      std::wstring u(o.GetNamedString(L"url", L""));
      std::wstring t(o.GetNamedString(L"title", L""));
      std::wstring name = HostOf(u);
      auto dotPos = name.find(L'.');
      if (dotPos != std::wstring::npos && dotPos > 0) name = name.substr(0, dotPos);
      if (!name.empty()) name[0] = (wchar_t)towupper(name[0]);
      StackPanel tile;
      tile.HorizontalAlignment(HorizontalAlignment::Center);
      auto av = Avatar(name, std::wstring(o.GetNamedString(L"icon", L"")), 56, 12);
      av.HorizontalAlignment(HorizontalAlignment::Center);
      tile.Children().Append(av);
      auto label = Label(name, 12, true);
      label.HorizontalAlignment(HorizontalAlignment::Center);
      label.MaxWidth(76);
      label.Margin(ThicknessHelper::FromLengths(0, 6, 0, 0));
      tile.Children().Append(label);
      auto tap = Tap(tile, [this, u]() { Op(L"nemo.go", L"text", u); }, -1, 96);
      if (i % 4 == 0) {
        auto r = RowDefinition();
        r.Height(GridLengthHelper::Auto());
        homeTop.RowDefinitions().Append(r);
      }
      Grid::SetRow(tap, (int)(i / 4));
      Grid::SetColumn(tap, (int)(i % 4));
      homeTop.Children().Append(tap);
      ++i;
    }
    homeRecent.Children().Clear();
    auto recent = msg.GetNamedArray(L"recent", JsonArray());
    homeRecentTitle.Visibility(recent.Size() ? Visibility::Visible : Visibility::Collapsed);
    for (auto const& v : recent) {
      auto o = v.GetObject();
      std::wstring u(o.GetNamedString(L"url", L""));
      std::wstring t(o.GetNamedString(L"title", L""));
      Grid row;
      auto c0 = ColumnDefinition();
      c0.Width(GridLengthHelper::FromPixels(56));
      auto c1 = ColumnDefinition();
      c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      row.ColumnDefinitions().Append(c0);
      row.ColumnDefinitions().Append(c1);
      row.Children().Append(Avatar(HostOf(u), std::wstring(o.GetNamedString(L"icon", L"")), 40, 8));
      StackPanel texts;
      texts.VerticalAlignment(VerticalAlignment::Center);
      texts.Children().Append(Label(t.empty() ? u : t, 15));
      texts.Children().Append(Label(HostOf(u), 13, true));
      Grid::SetColumn(texts, 1);
      row.Children().Append(texts);
      homeRecent.Children().Append(Tap(row, [this, u]() { Op(L"nemo.go", L"text", u); }, -1, 60));
    }
  }

  // ---- dialog and toast --------------------------------------------------------
  void BuildDialog() {
    dialogLayer = Layer(40);
    Shapes::Rectangle scrim;
    scrim.Fill(Brush(Rgb(0x000000, 0x88)));
    scrim.Tapped([this](IInspectable const&, TappedRoutedEventArgs const& e) {
      e.Handled(true);
      CloseDialog();
    });
    dialogLayer.Children().Append(scrim);
    dialogCard = Border();
    dialogCard.VerticalAlignment(VerticalAlignment::Center);
    // Room above and below: a long dialog (an extension's permissions) scrolls
    // inside the card, and its buttons stay on screen.
    dialogCard.Margin(ThicknessHelper::FromLengths(24, 48, 24, 48));
    dialogCard.CornerRadius(CornerRadiusHelper::FromUniformRadius(12));
    dialogCard.Padding(ThicknessHelper::FromLengths(20, 20, 12, 8));
    dialogLayer.Children().Append(dialogCard);

    toast = Border();
    Grid::SetRow(toast, 1);
    Canvas::SetZIndex(toast, 50);
    toast.VerticalAlignment(VerticalAlignment::Bottom);
    toast.HorizontalAlignment(HorizontalAlignment::Stretch);
    toast.Margin(ThicknessHelper::FromLengths(12, 0, 12, 12));
    toast.Padding(ThicknessHelper::FromLengths(16, 12, 16, 12));
    toast.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
    toast.Visibility(Visibility::Collapsed);
    toastText = TextBlock();
    toastText.FontSize(15);
    toastText.TextWrapping(TextWrapping::Wrap);
    toastText.VerticalAlignment(VerticalAlignment::Center);
    // Snackbar: message, and an optional action on the right (Fenix's "Open").
    Grid toastGrid;
    {
      auto c0 = ColumnDefinition();
      c0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      auto c1 = ColumnDefinition();
      c1.Width(GridLengthHelper::Auto());
      toastGrid.ColumnDefinitions().Append(c0);
      toastGrid.ColumnDefinitions().Append(c1);
    }
    toastGrid.Children().Append(toastText);
    toastActionText = TextBlock();
    toastActionText.FontSize(15);
    toastActionText.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    toastActionText.VerticalAlignment(VerticalAlignment::Center);
    toastActionText.Margin(ThicknessHelper::FromLengths(16, 0, 4, 0));
    toastAction = Tap(toastActionText, [this]() {
      toastTimer.Stop();
      toast.Visibility(Visibility::Collapsed);
      if (toastActionFn) toastActionFn();
    }, -1, 40);
    toastAction.Visibility(Visibility::Collapsed);
    Grid::SetColumn(toastAction, 1);
    toastGrid.Children().Append(toastAction);
    toast.Child(toastGrid);
    Themed([this]() {
      toast.Background(Brush(dark ? Rgb(0xFBFBFE) : Rgb(0x2B2A33)));
      toastText.Foreground(Brush(dark ? Rgb(0x15141A) : Rgb(0xFBFBFE)));
      toastActionText.Foreground(Brush(dark ? Rgb(0x592ACB) : Rgb(0xA77AFE)));
    });
    root.Children().Append(toast);
    toastTimer = DispatcherTimer();
    toastTimer.Interval(std::chrono::milliseconds(3500));
    toastTimer.Tick([this](IInspectable const&, IInspectable const&) {
      toastTimer.Stop();
      toast.Visibility(Visibility::Collapsed);
    });
  }

  void Toast(std::wstring const& text) {
    toastText.Text(hstring(text));
    toastActionFn = nullptr;
    toastAction.Visibility(Visibility::Collapsed);
    toastTimer.Interval(std::chrono::milliseconds(3500));
    toast.Visibility(Visibility::Visible);
    toastTimer.Stop();
    toastTimer.Start();
  }

  void ToastWithAction(std::wstring const& text, std::wstring const& action,
                       std::function<void()> fn) {
    Toast(text);
    toastActionText.Text(hstring(action));
    toastActionFn = std::move(fn);
    toastAction.Visibility(Visibility::Visible);
    // Longer than a plain toast: there is something to tap.
    toastTimer.Stop();
    toastTimer.Interval(std::chrono::milliseconds(8000));
    toastTimer.Start();
  }

  void OpenDialog(std::wstring const& heading, std::vector<UIElement> const& content,
                  std::vector<std::pair<std::wstring, std::function<void()>>> buttons) {
    dialogCard.Background(Brush(pal->layer2));
    Grid stack;
    for (auto h : {GridLengthHelper::Auto(), GridLengthHelper::FromValueAndType(1, GridUnitType::Star),
                   GridLengthHelper::Auto()}) {
      RowDefinition r;
      r.Height(h);
      stack.RowDefinitions().Append(r);
    }
    auto t = Label(heading, 20);
    t.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    t.TextWrapping(TextWrapping::Wrap);
    t.Margin(ThicknessHelper::FromLengths(0, 0, 8, 12));
    stack.Children().Append(t);
    StackPanel body;
    for (auto const& c : content) body.Children().Append(c);
    auto scroller = Scroller(body);
    Grid::SetRow(scroller, 1);
    stack.Children().Append(scroller);
    StackPanel row;
    row.Orientation(Orientation::Horizontal);
    row.HorizontalAlignment(HorizontalAlignment::Right);
    row.Margin(ThicknessHelper::FromLengths(0, 12, 0, 0));
    for (auto& [label, action] : buttons) {
      auto text = Label(label, 15);
      text.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
      text.Foreground(Brush(pal->accent));
      text.Margin(ThicknessHelper::FromLengths(12, 0, 12, 0));
      auto fn = action;
      row.Children().Append(Tap(text, [this, fn]() {
        CloseDialog();
        if (fn) fn();
      }, -1, 44));
    }
    Grid::SetRow(row, 2);
    stack.Children().Append(row);
    dialogCard.Child(stack);
    dialogLayer.Visibility(Visibility::Visible);
  }

  void CloseDialog() { dialogLayer.Visibility(Visibility::Collapsed); }

  TextBlock Para(std::wstring const& text, bool secondary = true) {
    auto t = Label(text, 15, secondary);
    t.TextWrapping(TextWrapping::Wrap);
    t.TextTrimming(TextTrimming::None);
    t.Margin(ThicknessHelper::FromLengths(0, 0, 8, 8));
    return t;
  }

  // Fenix-style switch, drawn.
  Grid Switch(bool on) {
    Grid g;
    g.Width(44);
    g.Height(24);
    g.VerticalAlignment(VerticalAlignment::Center);
    Border track;
    track.CornerRadius(CornerRadiusHelper::FromUniformRadius(12));
    track.Background(Brush(on ? pal->accent : pal->divider));
    g.Children().Append(track);
    Shapes::Ellipse knob;
    knob.Width(18);
    knob.Height(18);
    knob.Margin(ThicknessHelper::FromUniformLength(3));
    knob.HorizontalAlignment(on ? HorizontalAlignment::Right : HorizontalAlignment::Left);
    knob.Fill(Brush(Rgb(0xFFFFFF)));
    g.Children().Append(knob);
    return g;
  }

  // A settings row: title, optional subtitle, optional trailing element.
  Grid SettingRow(std::wstring const& heading, std::wstring const& sub,
                  std::function<void()> onTap, UIElement const& trailing = nullptr,
                  std::wstring_view icon = {}) {
    Grid row;
    auto c0 = ColumnDefinition();
    c0.Width(GridLengthHelper::FromPixels(icon.empty() ? 16 : 56));
    auto c1 = ColumnDefinition();
    c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    auto c2 = ColumnDefinition();
    c2.Width(GridLengthHelper::Auto());
    row.ColumnDefinitions().Append(c0);
    row.ColumnDefinitions().Append(c1);
    row.ColumnDefinitions().Append(c2);
    if (!icon.empty()) row.Children().Append(Icon(icon));
    StackPanel texts;
    texts.VerticalAlignment(VerticalAlignment::Center);
    texts.Children().Append(Label(heading, 16));
    if (!sub.empty()) texts.Children().Append(Label(sub, 13, true));
    Grid::SetColumn(texts, 1);
    row.Children().Append(texts);
    if (trailing) {
      auto fe = trailing.as<FrameworkElement>();
      fe.Margin(ThicknessHelper::FromLengths(8, 0, 16, 0));
      Grid::SetColumn(fe, 2);
      row.Children().Append(trailing);
    }
    return Tap(row, std::move(onTap), -1, sub.empty() ? 52 : 64);
  }

  TextBlock Section(std::wstring const& text) {
    auto t = Label(text, 14);
    t.FontWeight(winrt::Windows::UI::Text::FontWeights::SemiBold());
    t.Foreground(Brush(pal->accent));
    t.Margin(ThicknessHelper::FromLengths(16, 20, 16, 6));
    return t;
  }

  // ---- settings ----------------------------------------------------------------
  void BuildSettings() {
    settingsLayer = Layer(24);
    Themed([this]() { settingsLayer.Background(Brush(pal->layer1)); });
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::Auto());
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    settingsLayer.RowDefinitions().Append(r0);
    settingsLayer.RowDefinitions().Append(r1);
    settingsLayer.Children().Append(Header(settingsTitle, [this]() { SettingsBack(); }));
    settingsBody = StackPanel();
    settingsBody.Padding(ThicknessHelper::FromLengths(0, 0, 0, 24));
    auto scroller = Scroller(settingsBody);
    Grid::SetRow(scroller, 1);
    settingsLayer.Children().Append(scroller);
  }

  void OpenSettings() {
    CloseAll();
    settingsPage = L"main";
    settingsTitle.Text(Tr(L"Configurações"));
    settingsBody.Children().Clear();
    settingsLayer.Visibility(Visibility::Visible);
    Op(L"nemo.settings");
  }

  void SettingsBack() {
    if (settingsPage != L"main") {
      settingsPage = L"main";
      ShowSettings();
    } else {
      settingsLayer.Visibility(Visibility::Collapsed);
    }
  }

  void SetPref(std::wstring const& key, winrt::Windows::Data::Json::IJsonValue const& value) {
    JsonObject o;
    o.Insert(L"op", JsonValue::CreateStringValue(L"nemo.set"));
    o.Insert(L"key", JsonValue::CreateStringValue(hstring(key)));
    o.Insert(L"value", value);
    Send(o);
  }

  std::wstring ThemeLabel() const {
    if (themeMode == L"light") return Tr(L"Claro");
    if (themeMode == L"dark") return Tr(L"Escuro");
    return Tr(L"Seguir o celular");
  }

  void Choices(std::wstring const& heading,
               std::vector<std::pair<std::wstring, std::wstring>> const& options,
               std::wstring const& current,
               std::function<void(std::wstring const&)> pick) {
    settingsTitle.Text(hstring(heading));
    settingsBody.Children().Clear();
    for (auto const& [value, label] : options) {
      Grid mark;
      mark.Width(24);
      if (value == current) {
        auto check = Label(L"✓", 20);
        check.Foreground(Brush(pal->accent));
        mark.Children().Append(check);
      }
      auto v = value;
      settingsBody.Children().Append(SettingRow(label, L"", [this, v, pick]() {
        pick(v);
        settingsPage = L"main";
        ShowSettings();
      }, mark));
    }
  }

  void ShowSettings() {
    if (settingsLayer.Visibility() != Visibility::Visible || !settings) return;
    auto& s = settings;
    const std::wstring engine(s.GetNamedString(L"engine", L""));
    const std::wstring tracking(s.GetNamedString(L"tracking", L"standard"));
    const int font = (int)s.GetNamedNumber(L"fontScale", 100);
    const bool alwaysPrivate = s.GetNamedBoolean(L"alwaysPrivate", false);
    const bool askSave = s.GetNamedBoolean(L"askSave", true);

    if (settingsPage == L"engine") {
      std::vector<std::pair<std::wstring, std::wstring>> opts;
      for (auto const& v : s.GetNamedArray(L"engines", JsonArray())) {
        std::wstring n(v.GetString());
        opts.push_back({n, n});
      }
      Choices(Tr(L"Mecanismo de pesquisa"), opts, engine, [this](std::wstring const& v) {
        SetPref(L"engine", JsonValue::CreateStringValue(hstring(v)));
      });
      if (opts.empty()) {
        // Never leave the page blank: say why, with the real error when there is one.
        std::wstring err(s.GetNamedString(L"engineError", L""));
        settingsBody.Children().Append(SettingRow(Tr(L"Nenhum mecanismo disponível"), err, []() {}));
      }
      return;
    }
    if (settingsPage == L"theme") {
      Choices(Tr(L"Tema"), {{L"system", Tr(L"Seguir o celular")}, {L"light", Tr(L"Claro")}, {L"dark", Tr(L"Escuro")}},
              themeMode, [this](std::wstring const& v) {
                themeMode = v;
                winrt::Windows::Storage::ApplicationData::Current().LocalSettings().Values().Insert(
                    L"nemo.theme", box_value(hstring(v)));
                const bool was = dark;
                ReadTheme();
                if (dark != was) ApplyTheme();
              });
      return;
    }
    if (settingsPage == L"font") {
      std::vector<std::pair<std::wstring, std::wstring>> opts;
      for (int p : {80, 90, 100, 110, 125, 150, 175, 200}) {
        opts.push_back({std::to_wstring(p), std::to_wstring(p) + L"%"});
      }
      Choices(Tr(L"Tamanho do texto"), opts, std::to_wstring(font), [this](std::wstring const& v) {
        SetPref(L"fontScale", JsonValue::CreateNumberValue(_wtoi(v.c_str())));
      });
      return;
    }
    if (settingsPage == L"tracking") {
      Choices(Tr(L"Proteção contra rastreamento"),
              {{L"standard", Tr(L"Padrão")}, {L"strict", Tr(L"Rigorosa")}}, tracking,
              [this](std::wstring const& v) {
                SetPref(L"tracking", JsonValue::CreateStringValue(hstring(v)));
              });
      return;
    }
    if (settingsPage == L"clear") {
      settingsTitle.Text(Tr(L"Apagar dados de navegação"));
      settingsBody.Children().Clear();
      auto toggle = [this](std::wstring const& label, bool& flag) {
        bool* f = &flag;
        settingsBody.Children().Append(SettingRow(label, L"", [this, f]() {
          *f = !*f;
          ShowSettings();
        }, Switch(flag)));
      };
      toggle(Tr(L"Histórico de navegação e downloads"), clearHistory);
      toggle(Tr(L"Cookies e dados de sites"), clearCookies);
      toggle(Tr(L"Imagens e arquivos em cache"), clearCache);
      Border btn;
      btn.Height(44);
      btn.Margin(ThicknessHelper::FromLengths(16, 16, 16, 0));
      btn.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
      btn.Background(Brush(pal->accent));
      auto bl = Label(Tr(L"Apagar dados"), 16);
      bl.Foreground(Brush(pal->onAccent));
      bl.HorizontalAlignment(HorizontalAlignment::Center);
      btn.Child(bl);
      settingsBody.Children().Append(Tap(btn, [this]() {
        JsonObject v;
        v.Insert(L"history", JsonValue::CreateBooleanValue(clearHistory));
        v.Insert(L"cookies", JsonValue::CreateBooleanValue(clearCookies));
        v.Insert(L"cache", JsonValue::CreateBooleanValue(clearCache));
        SetPref(L"clear", v);
        settingsPage = L"main";
        ShowSettings();
      }, -1, 60));
      return;
    }

    settingsTitle.Text(Tr(L"Configurações"));
    auto& b = settingsBody;
    b.Children().Clear();
    b.Children().Append(Section(Tr(L"Geral")));
    b.Children().Append(SettingRow(Tr(L"Mecanismo de pesquisa"), engine,
                                   [this]() { settingsPage = L"engine"; ShowSettings(); }, nullptr,
                                   acorn::k_search));
    b.Children().Append(SettingRow(Tr(L"Tema"), ThemeLabel(),
                                   [this]() { settingsPage = L"theme"; ShowSettings(); }, nullptr,
                                   acorn::k_globe));
    b.Children().Append(SettingRow(Tr(L"Tamanho do texto"), std::to_wstring(font) + L"%",
                                   [this]() { settingsPage = L"font"; ShowSettings(); }, nullptr,
                                   acorn::k_find_in_page));
    b.Children().Append(Section(Tr(L"Downloads")));
    b.Children().Append(SettingRow(Tr(L"Perguntar onde salvar cada arquivo"),
                                   askSave ? Tr(L"Você escolhe a pasta e o nome")
                                           : Tr(L"Vai direto para Downloads\\Nemo"),
                                   [this, askSave]() {
                                     SetPref(L"askSave", JsonValue::CreateBooleanValue(!askSave));
                                   },
                                   Switch(askSave), acorn::k_download));
    b.Children().Append(Section(Tr(L"Privacidade e segurança")));
    b.Children().Append(SettingRow(Tr(L"Proteção contra rastreamento"),
                                   tracking == L"strict" ? Tr(L"Rigorosa") : Tr(L"Padrão"),
                                   [this]() { settingsPage = L"tracking"; ShowSettings(); }, nullptr,
                                   acorn::k_lock));
    b.Children().Append(SettingRow(Tr(L"Sempre usar navegação privada"),
                                   Tr(L"Vale depois de reabrir o app"),
                                   [this, alwaysPrivate]() {
                                     SetPref(L"alwaysPrivate", JsonValue::CreateBooleanValue(!alwaysPrivate));
                                   },
                                   Switch(alwaysPrivate), acorn::k_private_mode));
    b.Children().Append(SettingRow(Tr(L"Apagar dados de navegação"), L"",
                                   [this]() { settingsPage = L"clear"; ShowSettings(); }, nullptr,
                                   acorn::k_cross));
    b.Children().Append(Section(Tr(L"Avançado")));
    b.Children().Append(SettingRow(Tr(L"Extensões"), L"", [this]() { OpenAddons(); }, nullptr,
                                   acorn::k_extension));
    b.Children().Append(SettingRow(Tr(L"Configurações completas do motor"), L"about:preferences",
                                   [this]() {
                                     settingsLayer.Visibility(Visibility::Collapsed);
                                     Op(L"nemo.open", L"url", L"about:preferences");
                                   }, nullptr, acorn::k_settings));
    b.Children().Append(Section(Tr(L"Sobre")));
    b.Children().Append(SettingRow(
        L"Nemo " + std::wstring(s.GetNamedString(L"version", L"")),
        Tr(L"Motor Gecko ") + std::wstring(s.GetNamedString(L"engineVersion", L"")) + Tr(L" · idioma ") +
            std::wstring(s.GetNamedString(L"appLocale", L"")),
        nullptr, nullptr, acorn::k_globe));
  }

  // ---- add-ons -------------------------------------------------------------------
  void BuildAddons() {
    addonsLayer = Layer(25);
    Themed([this]() { addonsLayer.Background(Brush(pal->layer1)); });
    auto r0 = RowDefinition();
    r0.Height(GridLengthHelper::Auto());
    auto r1 = RowDefinition();
    r1.Height(GridLengthHelper::Auto());
    auto r2 = RowDefinition();
    r2.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    addonsLayer.RowDefinitions().Append(r0);
    addonsLayer.RowDefinitions().Append(r1);
    addonsLayer.RowDefinitions().Append(r2);
    TextBlock title{nullptr};
    addonsLayer.Children().Append(
        Header(title, [this]() { addonsLayer.Visibility(Visibility::Collapsed); }));
    title.Text(Tr(L"Extensões"));

    Border field;
    field.Height(40);
    field.Margin(ThicknessHelper::FromLengths(16, 0, 16, 8));
    field.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
    Themed([this, field]() { field.Background(Brush(pal->field)); });
    addonsSearch = TextBox();
    addonsSearch.FontSize(16);
    addonsSearch.BorderThickness(ThicknessHelper::FromUniformLength(0));
    addonsSearch.VerticalAlignment(VerticalAlignment::Center);
    addonsSearch.Padding(ThicknessHelper::FromLengths(12, 6, 12, 6));
    addonsSearch.PlaceholderText(Tr(L"Procurar extensões"));
    StyleField(addonsSearch);
    addonsSearch.GotFocus([](IInspectable const&, RoutedEventArgs const&) {
      EngineView::SetNativeFieldFocused(true);
    });
    addonsSearch.LostFocus([](IInspectable const&, RoutedEventArgs const&) {
      EngineView::SetNativeFieldFocused(false);
    });
    addonsSearch.KeyDown([this](IInspectable const&, KeyRoutedEventArgs const& e) {
      if (e.Key() == winrt::Windows::System::VirtualKey::Enter) {
        e.Handled(true);
        try { InputPane::GetForCurrentView().TryHide(); } catch (...) {}
        LoadAddons(std::wstring(addonsSearch.Text()));
      }
    });
    field.Child(addonsSearch);
    Grid::SetRow(field, 1);
    addonsLayer.Children().Append(field);

    addonsBody = StackPanel();
    addonsBody.Padding(ThicknessHelper::FromLengths(0, 0, 0, 24));
    auto scroller = Scroller(addonsBody);
    Grid::SetRow(scroller, 2);
    addonsLayer.Children().Append(scroller);
  }

  void LoadAddons(std::wstring const& q) {
    addonsBody.Children().Clear();
    auto wait = Label(Tr(L"Carregando..."), 15, true);
    wait.Margin(ThicknessHelper::FromLengths(16, 16, 16, 16));
    addonsBody.Children().Append(wait);
    Op(L"nemo.addons", L"q", q);
  }

  void OpenAddons() {
    CloseAll();
    addonsSearch.Text(L"");
    addonsLayer.Visibility(Visibility::Visible);
    LoadAddons(L"");
  }

  static std::wstring PermissionText(std::wstring const& p) {
    if (p == L"<all_urls>" || p == L"*://*/*" || p == L"http://*/*" || p == L"https://*/*")
      return Tr(L"Acessar seus dados em todos os sites");
    if (p == L"tabs") return Tr(L"Acessar as abas do navegador");
    if (p == L"history") return Tr(L"Acessar o histórico de navegação");
    if (p == L"bookmarks") return Tr(L"Ler e alterar favoritos");
    if (p == L"downloads") return Tr(L"Baixar arquivos e ler o histórico de downloads");
    if (p == L"clipboardWrite") return Tr(L"Colocar dados na área de transferência");
    if (p == L"clipboardRead") return Tr(L"Ler dados da área de transferência");
    if (p == L"notifications") return Tr(L"Mostrar notificações");
    if (p == L"privacy") return Tr(L"Ler e alterar configurações de privacidade");
    if (p == L"webNavigation") return Tr(L"Acessar a atividade do navegador ao navegar");
    if (p == L"geolocation") return Tr(L"Acessar sua localização");
    if (p == L"storage" || p == L"alarms" || p == L"contextMenus" || p == L"menus" ||
        p == L"webRequest" || p == L"webRequestBlocking" || p == L"activeTab" ||
        p == L"scripting" || p == L"unlimitedStorage" || p == L"cookies" ||
        p == L"declarativeNetRequest" || p == L"dns")
      return L"";
    if (p.find(L"://") != std::wstring::npos) return Tr(L"Acessar seus dados em ") + HostOf(p);
    return p;
  }

  void FillAddons(JsonObject const& msg) {
    if (addonsLayer.Visibility() != Visibility::Visible) return;
    addonsBody.Children().Clear();
    auto installed = msg.GetNamedArray(L"installed", JsonArray());
    auto found = msg.GetNamedArray(L"found", JsonArray());
    const bool searching = !std::wstring(msg.GetNamedString(L"q", L"")).empty();
    if (installed.Size()) {
      addonsBody.Children().Append(Section(Tr(L"Instaladas")));
      for (auto const& v : installed) {
        auto a = v.GetObject();
        const std::wstring id(a.GetNamedString(L"id", L""));
        const std::wstring name(a.GetNamedString(L"name", L""));
        const bool enabled = a.GetNamedBoolean(L"enabled", true);
        const bool action = a.GetNamedBoolean(L"action", false);
        const bool options = a.GetNamedBoolean(L"options", false);
        Grid row;
        auto c0 = ColumnDefinition();
        c0.Width(GridLengthHelper::FromPixels(64));
        auto c1 = ColumnDefinition();
        c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        auto c2 = ColumnDefinition();
        c2.Width(GridLengthHelper::Auto());
        row.ColumnDefinitions().Append(c0);
        row.ColumnDefinitions().Append(c1);
        row.ColumnDefinitions().Append(c2);
        row.Children().Append(Avatar(name, std::wstring(a.GetNamedString(L"icon", L"")), 40, 8));
        StackPanel texts;
        texts.VerticalAlignment(VerticalAlignment::Center);
        texts.Children().Append(Label(name, 16));
        texts.Children().Append(Label(enabled ? Tr(L"Ativada") : Tr(L"Desativada"), 13, true));
        Grid::SetColumn(texts, 1);
        row.Children().Append(texts);
        auto sw = Tap(Switch(enabled), [this, id, enabled]() {
          JsonObject o;
          o.Insert(L"op", JsonValue::CreateStringValue(L"nemo.addons.toggle"));
          o.Insert(L"id", JsonValue::CreateStringValue(hstring(id)));
          o.Insert(L"enabled", JsonValue::CreateBooleanValue(!enabled));
          Send(o);
        }, 64, 56);
        Grid::SetColumn(sw, 2);
        row.Children().Append(sw);
        addonsBody.Children().Append(Tap(row, [this, id, name, action, options]() {
          std::vector<std::pair<std::wstring, std::function<void()>>> buttons;
          buttons.push_back({Tr(L"Remover"), [this, id]() { Op(L"nemo.addons.remove", L"id", id); }});
          if (options) buttons.push_back({Tr(L"Opções"), [this, id]() {
            addonsLayer.Visibility(Visibility::Collapsed);
            Op(L"nemo.addons.options", L"id", id);
          }});
          if (action) buttons.push_back({Tr(L"Abrir"), [this, id]() {
            addonsLayer.Visibility(Visibility::Collapsed);
            Op(L"nemo.addons.action", L"id", id);
          }});
          OpenDialog(name, {Para(Tr(L"O que fazer com esta extensão?"))}, buttons);
        }, -1, 64));
      }
    }
    addonsBody.Children().Append(Section(searching ? Tr(L"Resultados") : Tr(L"Recomendadas")));
    const std::wstring error(msg.GetNamedString(L"error", L""));
    if (!error.empty()) {
      addonsBody.Children().Append(Para(Tr(L"Não deu pra falar com o site de extensões: ") + error, true));
    } else if (found.Size() == 0) {
      addonsBody.Children().Append(Para(Tr(L"Nada encontrado. Tente outro nome."), true));
    }
    for (auto const& v : found) {
      auto a = v.GetObject();
      const std::wstring guid(a.GetNamedString(L"guid", L""));
      const std::wstring name(a.GetNamedString(L"name", L""));
      const std::wstring summary(a.GetNamedString(L"summary", L""));
      const bool have = a.GetNamedBoolean(L"installed", false);
      const int users = (int)a.GetNamedNumber(L"users", 0);
      Grid row;
      auto c0 = ColumnDefinition();
      c0.Width(GridLengthHelper::FromPixels(64));
      auto c1 = ColumnDefinition();
      c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
      auto c2 = ColumnDefinition();
      c2.Width(GridLengthHelper::Auto());
      row.ColumnDefinitions().Append(c0);
      row.ColumnDefinitions().Append(c1);
      row.ColumnDefinitions().Append(c2);
      row.Children().Append(Avatar(name, std::wstring(a.GetNamedString(L"icon", L"")), 40, 8));
      StackPanel texts;
      texts.VerticalAlignment(VerticalAlignment::Center);
      texts.Children().Append(Label(name, 16));
      auto sum = Label(summary, 13, true);
      texts.Children().Append(sum);
      std::wstring meta = users >= 1000 ? std::to_wstring(users / 1000) + Tr(L" mil usuários")
                                        : std::to_wstring(users) + Tr(L" usuários");
      texts.Children().Append(Label(meta, 12, true));
      Grid::SetColumn(texts, 1);
      row.Children().Append(texts);
      UIElement trailing{nullptr};
      if (have) {
        auto done = Label(Tr(L"Instalada"), 13, true);
        done.Margin(ThicknessHelper::FromLengths(8, 0, 16, 0));
        trailing = done;
      } else {
        auto plus = Icon(acorn::k_plus);
        plus.Fill(Brush(pal->accent));
        trailing = Tap(plus, [this, guid]() {
          Toast(Tr(L"Buscando detalhes..."));
          Op(L"nemo.addons.prepare", L"guid", guid);
        }, 56, 56);
      }
      Grid::SetColumn(trailing.as<FrameworkElement>(), 2);
      row.Children().Append(trailing);
      addonsBody.Children().Append(Tap(row, [this, guid, have]() {
        if (!have) {
          Toast(Tr(L"Buscando detalhes..."));
          Op(L"nemo.addons.prepare", L"guid", guid);
        }
      }, -1, 76));
    }
  }

  void ConfirmAddon(JsonObject const& msg) {
    const std::wstring name(msg.GetNamedString(L"name", L""));
    const std::wstring xpi(msg.GetNamedString(L"url", L""));
    if (xpi.empty()) {
      Toast(Tr(L"Essa extensão não tem versão compatível."));
      return;
    }
    std::vector<UIElement> body;
    std::vector<std::wstring> seen;
    for (auto const& v : msg.GetNamedArray(L"permissions", JsonArray())) {
      std::wstring t = PermissionText(std::wstring(v.GetString()));
      if (t.empty()) continue;
      bool dup = false;
      for (auto const& s : seen) dup = dup || s == t;
      if (dup) continue;
      seen.push_back(t);
    }
    if (seen.empty()) {
      body.push_back(Para(Tr(L"Ela não pede permissões especiais.")));
    } else {
      body.push_back(Para(Tr(L"Ela vai poder:"), false));
      for (auto const& t : seen) body.push_back(Para(L"• " + t));
    }
    OpenDialog(Tr(L"Adicionar ") + name + L"?", body,
               {{Tr(L"Cancelar"), nullptr},
                {Tr(L"Adicionar"), [this, xpi, name]() {
                   JsonObject o;
                   o.Insert(L"op", JsonValue::CreateStringValue(L"nemo.addons.install"));
                   o.Insert(L"url", JsonValue::CreateStringValue(hstring(xpi)));
                   o.Insert(L"name", JsonValue::CreateStringValue(hstring(name)));
                   Send(o);
                 }}});
  }

  void StyleField(TextBox const& box) {
    Themed([this, box]() {
      auto res = box.Resources();
      const Color clear = Rgb(0, 0);
      for (auto key : {L"TextControlBackground", L"TextControlBackgroundPointerOver",
                       L"TextControlBackgroundFocused", L"TextControlBackgroundDisabled",
                       L"TextControlBorderBrush", L"TextControlBorderBrushPointerOver",
                       L"TextControlBorderBrushFocused"}) {
        res.Insert(box_value(key), Brush(clear));
      }
      for (auto key : {L"TextControlForeground", L"TextControlForegroundPointerOver",
                       L"TextControlForegroundFocused"}) {
        res.Insert(box_value(key), Brush(pal->text));
      }
      res.Insert(box_value(L"TextControlPlaceholderForeground"), Brush(pal->text2));
      res.Insert(box_value(L"TextControlPlaceholderForegroundFocused"), Brush(pal->text2));
      res.Insert(box_value(L"TextControlSelectionHighlightColor"), Brush(pal->accent));
      box.RequestedTheme(dark ? ElementTheme::Dark : ElementTheme::Light);
      box.Foreground(Brush(pal->text));
    });
  }

  static JsonArray PhoneLanguages() {
    JsonArray langs;
    try {
      for (auto const& l :
           winrt::Windows::System::UserProfile::GlobalizationPreferences::Languages()) {
        langs.Append(JsonValue::CreateStringValue(l));
      }
    } catch (...) {
    }
    return langs;
  }

  // ---- common --------------------------------------------------------------
  void CloseAll() {
    if (editLayer.Visibility() == Visibility::Visible) CloseEdit();
    menuLayer.Visibility(Visibility::Collapsed);
    tabsLayer.Visibility(Visibility::Collapsed);
    listLayer.Visibility(Visibility::Collapsed);
    settingsLayer.Visibility(Visibility::Collapsed);
    addonsLayer.Visibility(Visibility::Collapsed);
    dialogLayer.Visibility(Visibility::Collapsed);
  }

  bool OnBack() {
    if (dialogLayer.Visibility() == Visibility::Visible) { CloseDialog(); return true; }
    if (editLayer.Visibility() == Visibility::Visible) { CloseEdit(); return true; }
    if (addonsLayer.Visibility() == Visibility::Visible) {
      addonsLayer.Visibility(Visibility::Collapsed);
      return true;
    }
    if (settingsLayer.Visibility() == Visibility::Visible) { SettingsBack(); return true; }
    if (menuLayer.Visibility() == Visibility::Visible) {
      menuLayer.Visibility(Visibility::Collapsed);
      return true;
    }
    if (listLayer.Visibility() == Visibility::Visible) {
      listLayer.Visibility(Visibility::Collapsed);
      return true;
    }
    if (tabsLayer.Visibility() == Visibility::Visible) {
      tabsLayer.Visibility(Visibility::Collapsed);
      return true;
    }
    return false;
  }

  void ReadTheme() {
    if (themeMode == L"light" || themeMode == L"dark") {
      dark = themeMode == L"dark";
      pal = dark ? &kDark : &kLight;
      return;
    }
    bool now = true;
    try {
      auto bg = uiSettings.GetColorValue(
          winrt::Windows::UI::ViewManagement::UIColorType::Background);
      now = (bg.R + bg.G + bg.B) < 384;
    } catch (...) {
    }
    dark = now;
    pal = dark ? &kDark : &kLight;
  }

  void ApplyTheme() {
    for (auto& apply : themers) apply();
    root.Background(Brush(pal->layer1));
    if (winrt::Windows::Foundation::Metadata::ApiInformation::IsTypePresent(
            L"Windows.UI.ViewManagement.StatusBar")) {
      try {
        auto status = winrt::Windows::UI::ViewManagement::StatusBar::GetForCurrentView();
        status.BackgroundColor(pal->layer1);
        status.BackgroundOpacity(1.0);
        status.ForegroundColor(pal->text);
      } catch (...) {
      }
    }
    if (chromeAnswered) {
      JsonObject o;
      o.Insert(L"op", JsonValue::CreateStringValue(L"nemo.theme"));
      o.Insert(L"dark", JsonValue::CreateBooleanValue(dark));
      Send(o);
    }
    ShowState();
  }

  void Tick() {
    // Say hello until chrome answers; the bridge arms itself some seconds
    // into the engine's start.
    const ULONGLONG now = ::GetTickCount64();
    if (!chromeAnswered && now - lastHello > 1500) {
      lastHello = now;
      Hello();
    }
    // A page's fullscreen (video) gets the whole screen: no toolbar.
    bool fullscreen = false;
    try {
      fullscreen = winrt::Windows::UI::ViewManagement::ApplicationView::
                       GetForCurrentView().IsFullScreenMode();
    } catch (...) {
    }
    pageFullscreen = fullscreen;
    ApplyToolbar();
  }

  // ---- pinned sites -----------------------------------------------------
  bool pageFullscreen = false;
  void ApplyToolbar() {
    toolbar.Visibility(pageFullscreen || appMode ? Visibility::Collapsed
                                                 : Visibility::Visible);
  }

  void SendLaunch() {
    launchPending = false;
    if (launchUrl.empty()) {
      Op(L"nemo.leaveApp");
    } else {
      Op(L"nemo.openApp", L"url", launchUrl);
    }
  }

  void Launch(std::wstring const& url) {
    launchUrl = url;
    launchPending = true;
    // A cold start from the app's own tile has nothing to undo.
    if (url.empty() && !appMode) {
      launchPending = false;
      return;
    }
    if (chromeAnswered) SendLaunch();
  }

  // chrome measured the site (nemo-ui.js "nemo.pinInfo") and drew its tile
  // as a PNG data URL. The shell writes it to LocalState\tiles itself and
  // makes the tile, which launches the app with "nemo-app:<url>". No image,
  // or one Start refuses: the tile gets Nemo's own logo instead.
  void Pin(JsonObject const& msg) {
    const std::wstring id(msg.GetNamedString(L"id", L""));
    const std::wstring name(msg.GetNamedString(L"name", L""));
    const std::wstring target(msg.GetNamedString(L"url", L""));
    const std::wstring png(msg.GetNamedString(L"png", L""));
    if (id.empty() || target.empty()) return;
    const size_t comma = png.find(L',');
    if (comma == std::wstring::npos) {
      CreateTile(id, name, target, L"");
      return;
    }
    const std::wstring base64 = png.substr(comma + 1);
    std::thread([id, name, target, base64]() {
      try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
      } catch (...) {
      }
      std::wstring image;
      try {
        using namespace winrt::Windows::Storage;
        auto buffer = winrt::Windows::Security::Cryptography::CryptographicBuffer::
            DecodeFromBase64String(hstring(base64));
        auto folder = ApplicationData::Current()
                          .LocalFolder()
                          .CreateFolderAsync(L"tiles", CreationCollisionOption::OpenIfExists)
                          .get();
        // A new name each time: Start keeps an image it has seen by its URI.
        const std::wstring file = id + L"-" + std::to_wstring(::GetTickCount64()) + L".png";
        auto out = folder.CreateFileAsync(hstring(file),
                                          CreationCollisionOption::ReplaceExisting).get();
        FileIO::WriteBufferAsync(out, buffer).get();
        image = L"ms-appdata:///local/tiles/" + file;
      } catch (winrt::hresult_error const& error) {
        Log::Write(L"pin: could not write the image", std::wstring(error.message()));
      } catch (...) {
        Log::Write(L"pin: could not write the image");
      }
      if (!gDispatcher) return;
      gDispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
                           [id, name, target, image]() {
                             if (gImpl) gImpl->CreateTile(id, name, target, image);
                           });
    }).detach();
  }

  void CreateTile(std::wstring const& id, std::wstring const& name,
                  std::wstring const& target, std::wstring const& image) {
    using namespace winrt::Windows::UI::StartScreen;
    const std::wstring logoUri =
        image.empty() ? std::wstring(L"ms-appx:///Assets/Square150x150Logo.png") : image;
    try {
      winrt::Windows::Foundation::Uri logo{hstring(logoUri)};
      SecondaryTile tile;
      tile.TileId(hstring(id));
      tile.DisplayName(hstring(name.empty() ? target : name));
      tile.Arguments(hstring(L"nemo-app:" + target));
      auto visuals = tile.VisualElements();
      visuals.Square150x150Logo(logo);
      visuals.ShowNameOnSquare150x150Logo(true);
      try {
        visuals.Square71x71Logo(logo);
      } catch (...) {
      }
      Log::Write(L"pin: asking for a tile with " + logoUri, target);
      auto op = tile.RequestCreateAsync();
      op.Completed([](winrt::Windows::Foundation::IAsyncOperation<bool> const& done,
                      winrt::Windows::Foundation::AsyncStatus) {
        bool ok = false;
        try {
          ok = done.GetResults();
        } catch (...) {
        }
        Log::Write(ok ? L"pin: tile created" : L"pin: tile not created");
      });
    } catch (winrt::hresult_error const& error) {
      Log::Write(L"pin: failed with " + logoUri, std::wstring(error.message()));
      if (!image.empty()) {
        CreateTile(id, name, target, L"");
        return;
      }
      Toast(std::wstring(Tr(L"Não deu para fixar esta página")) + L" (" +
            std::wstring(error.message()) +
            L")");
    }
  }
};

void FenixUi::LaunchApp(std::wstring const& url) {
  if (impl_) impl_->Launch(url);
}

FenixUi::FenixUi(Grid const& root, int toolbarRow, int rowCount)
    : impl_(std::make_unique<Impl>()) {
  Impl& m = *impl_;
  m.root = root;
  m.toolbarRow = toolbarRow;
  m.rowCount = rowCount;
  gDispatcher = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread().Dispatcher();
  gImpl = &m;

  m.uiSettings = UISettings();
  try {
    auto saved = winrt::Windows::Storage::ApplicationData::Current().LocalSettings().Values().TryLookup(
        L"nemo.theme");
    if (saved) m.themeMode = std::wstring(unbox_value<hstring>(saved));
  } catch (...) {
  }
  m.ReadTheme();
  m.BuildHome();
  m.BuildToolbar();
  m.BuildEdit();
  m.BuildMenu();
  m.BuildTabs();
  m.BuildList();
  m.BuildSettings();
  m.BuildAddons();
  m.BuildDialog();
  m.WireShare();
  m.ApplyTheme();

  m.uiSettings.ColorValuesChanged([](UISettings const&, IInspectable const&) {
    if (!gDispatcher) return;
    gDispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal, []() {
      if (!gImpl) return;
      const bool was = gImpl->dark;
      gImpl->ReadTheme();
      if (gImpl->dark != was) gImpl->ApplyTheme();
    });
  });

  DrmBridge::SetNemoSink(&Impl::OnMessage);
  EngineView::SetBackInterceptor([]() { return gImpl && gImpl->OnBack(); });

  m.timer = DispatcherTimer();
  m.timer.Interval(std::chrono::milliseconds(500));
  m.timer.Tick([](IInspectable const&, IInspectable const&) {
    if (gImpl) gImpl->Tick();
  });
  m.timer.Start();
  Log::Write(L"nemo: native Fenix UI built");
}

FenixUi::~FenixUi() {
  DrmBridge::SetNemoSink(nullptr);
  EngineView::SetBackInterceptor(nullptr);
  if (impl_ && impl_->timer) impl_->timer.Stop();
  gImpl = nullptr;
}

}  // namespace gecko_w10m::client
