// FenixUi.cpp -- nemo-w10m: see FenixUi.h.
#include "pch.h"
#include "client/FenixUi.h"

#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>

#include <chrono>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "client/AcornIcons.h"
#include "client/DrmBridge.h"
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
      ShowState();
    } else if (op == L"nemo.tablist") {
      FillTabs(msg.GetNamedArray(L"tabs", JsonArray()));
    } else if (op == L"nemo.list") {
      FillList(msg.GetNamedArray(L"items", JsonArray()));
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
    pillText = Label(L"Pesquisar ou digitar endereço", 16, true);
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
      pillText.Text(L"Pesquisar ou digitar endereço");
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
      desktopState.Text(desktop ? L"Ativado" : L"Desativado");
    }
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
    editBox.PlaceholderText(L"Pesquisar ou digitar endereço");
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
    fieldGrid.Children().Append(editBox);
    auto clear = Tap(Icon(acorn::k_cross_circle_fill, 20, true), [this]() {
      editBox.Text(L"");
      editBox.Focus(FocusState::Programmatic);
    }, 40, 40);
    Grid::SetColumn(clear, 1);
    fieldGrid.Children().Append(clear);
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
    item(acorn::k_plus, L"Nova aba", [this]() { MenuDo(L"nemo.newtab"); });
    item(acorn::k_bookmark, L"Favoritos", [this]() { OpenList(L"bookmarks"); });
    item(acorn::k_history, L"Histórico", [this]() { OpenList(L"history"); });
    item(acorn::k_download, L"Downloads",
         [this]() { MenuOpen(L"about:downloads"); });
    item(acorn::k_extension, L"Extensões", [this]() { MenuOpen(L"about:addons"); });
    item(acorn::k_find_in_page, L"Localizar na página",
         [this]() { MenuDo(L"nemo.find"); });
    item(acorn::k_device_desktop, L"Site para computador",
         [this]() { MenuDo(L"nemo.desktop"); }, &desktopState);
    item(acorn::k_settings, L"Configurações",
         [this]() { MenuOpen(L"about:preferences"); });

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
    tabsTitle.Text(hstring(L"Abas abertas (" + std::to_wstring(tabCount) + L")"));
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
    tabsTitle.Text(hstring(L"Abas abertas (" + std::to_wstring(tabCount) + L")"));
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
    listTitle.Text(kind == L"history" ? L"Histórico" : L"Favoritos");
    listItems.Children().Clear();
    listItems.Children().Append(Label(L"   Carregando...", 14, true));
    listLayer.Visibility(Visibility::Visible);
    Op(kind == L"history" ? L"nemo.history" : L"nemo.bookmarks");
  }

  void FillList(JsonArray const& items) {
    if (listLayer.Visibility() != Visibility::Visible) return;
    listItems.Children().Clear();
    if (items.Size() == 0) {
      auto empty = Label(L"Nada por aqui ainda.", 16, true);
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

  // ---- common --------------------------------------------------------------
  void CloseAll() {
    if (editLayer.Visibility() == Visibility::Visible) CloseEdit();
    menuLayer.Visibility(Visibility::Collapsed);
    tabsLayer.Visibility(Visibility::Collapsed);
    listLayer.Visibility(Visibility::Collapsed);
  }

  bool OnBack() {
    if (editLayer.Visibility() == Visibility::Visible) { CloseEdit(); return true; }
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
    toolbar.Visibility(fullscreen ? Visibility::Collapsed : Visibility::Visible);
  }
};

FenixUi::FenixUi(Grid const& root, int toolbarRow, int rowCount)
    : impl_(std::make_unique<Impl>()) {
  Impl& m = *impl_;
  m.root = root;
  m.toolbarRow = toolbarRow;
  m.rowCount = rowCount;
  gDispatcher = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread().Dispatcher();
  gImpl = &m;

  m.uiSettings = UISettings();
  m.ReadTheme();
  m.BuildToolbar();
  m.BuildEdit();
  m.BuildMenu();
  m.BuildTabs();
  m.BuildList();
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
