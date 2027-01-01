// Win32 and COM transport only. Runs on the Blood owner's STA; no database
// handles.
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <WebView2.h>
#include <cstdlib>
#include <deque>
#include <dwmapi.h>
#include <fstream>
#include <shellapi.h>
#include <shlwapi.h>
#include <string>
#include <utility>
#include <vector>
#include <windows.h>
#include <wrl.h>
using namespace Microsoft::WRL;
using std::string;
using std::wstring;
namespace {
struct View {
  HWND h{};
  ComPtr<ICoreWebView2Controller> controller;
  ComPtr<ICoreWebView2> web;
  wstring url;
  void size() {
    RECT r{};
    if (controller && GetClientRect(h, &r))
      controller->put_Bounds(r);
  }
  void send(const wstring &s) {
    if (web)
      web->PostWebMessageAsString(s.c_str());
  }
} views[3];
NOTIFYICONDATAW tray{sizeof(tray)};
bool through = false;
std::deque<std::pair<int, string>> waiting;
std::pair<int, string> current;
void check(HRESULT hr) {
  if (FAILED(hr)) {
    std::ofstream("error.txt") << "WebView2 HRESULT " << std::hex << hr;
    PostQuitMessage(1);
  }
}
wstring wide(const char *s, int n) {
  int len =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, n, nullptr, 0);
  wstring r(len, 0);
  if (len)
    MultiByteToWideChar(CP_UTF8, 0, s, n, r.data(), len);
  return r;
}
// Both surfaces must preserve alpha. The CSS opacity is applied once, inside
// the WebView. Painting an opaque window behind the page would wash it out.
bool transparentWidget = false;
void configureWidget(HWND h) {
  DWMNCRENDERINGPOLICY nc = DWMNCRP_DISABLED;
  DwmSetWindowAttribute(h, DWMWA_NCRENDERING_POLICY, &nc, sizeof(nc));
  COLORREF none = DWMWA_COLOR_NONE;
  DwmSetWindowAttribute(h, DWMWA_BORDER_COLOR, &none, sizeof(none));
  HRGN empty = CreateRectRgn(0, 0, -1, -1);
  if (!empty)
    return;
  DWM_BLURBEHIND bb{DWM_BB_ENABLE | DWM_BB_BLURREGION, TRUE, empty, FALSE};
  transparentWidget = SUCCEEDED(DwmEnableBlurBehindWindow(h, &bb));
  DeleteObject(empty);
}
void setWidgetBackground(ICoreWebView2Controller *controller) {
  ComPtr<ICoreWebView2Controller2> colors;
  if (FAILED(controller->QueryInterface(IID_PPV_ARGS(&colors)))) {
    check(E_NOINTERFACE);
    return;
  }
  const COREWEBVIEW2_COLOR clear{0, 0, 0, 0}, dark{255, 21, 22, 37};
  check(colors->put_DefaultBackgroundColor(transparentWidget ? clear : dark));
}
void pass(bool enable) {
  auto h = views[1].h;
  LONG_PTR style = GetWindowLongPtr(h, GWL_EXSTYLE);
  if (enable) {
    SetWindowLongPtr(h, GWL_EXSTYLE, style | WS_EX_LAYERED | WS_EX_TRANSPARENT);
    SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA);
  } else
    SetWindowLongPtr(h, GWL_EXSTYLE,
                     style & ~(WS_EX_LAYERED | WS_EX_TRANSPARENT));
  if (through != enable) {
    configureWidget(h);
    if (views[1].controller)
      setWidgetBackground(views[1].controller.Get());
  }
  through = enable;

}
// Windows paints the non-client area outside the WebView. Start dark before
// showing the window, then follow the main workspace's effective appearance.
bool darkCaption = true;
unsigned testedCaptions = 0;
bool configureCaption(HWND h) {
  HIGHCONTRASTW hc{sizeof(hc)};
  const bool system = !SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)
                      || (hc.dwFlags & HCF_HIGHCONTRASTON);
  BOOL dark = !system && darkCaption;
  COLORREF bg = system ? DWMWA_COLOR_DEFAULT
                       : dark ? RGB(32, 32, 32) : RGB(250, 250, 250);
  COLORREF fg = system ? DWMWA_COLOR_DEFAULT
                       : dark ? RGB(255, 255, 255) : RGB(20, 20, 20);
  const auto mode = DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
  const auto background = DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, &bg, sizeof(bg));
  const auto text = DwmSetWindowAttribute(h, DWMWA_TEXT_COLOR, &fg, sizeof(fg));
  return SUCCEEDED(mode) && SUCCEEDED(background) && SUCCEEDED(text);
}
#include "shell.h"
void recv(int i, const wchar_t *s) {
  int len =
      WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
  if (len < 2 || len > 1048576)
    return;
  string msg(len, 0);
  WideCharToMultiByte(CP_UTF8, 0, s, -1, msg.data(), len, nullptr, nullptr);
  msg.pop_back();
  if (testMode)
    std::ofstream("trace", std::ios::app)
        << i << " received " << msg.substr(0, 50) << "\n";
  auto h = views[i].h;
  if (msg[0] != '!') {
    waiting.emplace_back(i, std::move(msg));
    return;
  }
  handle(i, msg);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
  // Keep the resize style but give the page the entire window rectangle.
  if (m == WM_NCCALCSIZE &&
      (GetWindowLongPtrW(h, GWL_STYLE) & (WS_POPUP | WS_THICKFRAME)) ==
          (WS_POPUP | WS_THICKFRAME))
    return 0;
  if (h == views[1].h) {
    if (expanded && m == WM_SYSCOMMAND && (wp & 0xfff0) == SC_SIZE)
      return 0;
    if (m == WM_NCPAINT || m == WM_ERASEBKGND)
      return 1;
    if (m == WM_NCACTIVATE)
      return TRUE;
    if (m == WM_DWMCOMPOSITIONCHANGED) {
      configureWidget(h);
      if (views[1].controller)
        setWidgetBackground(views[1].controller.Get());
    }
    if (m == WM_GETMINMAXINFO) {
      auto limits = reinterpret_cast<MINMAXINFO *>(lp);
      const int dpi = GetDpiForWindow(h);
      limits->ptMinTrackSize = {MulDiv(288, dpi, 96),
                                MulDiv(expanded ? 36 : 180, dpi, 96)};
      return 0;
    }
  }
  if (m == WM_GETMINMAXINFO && h == views[0].h) {
    int dpi = GetDpiForWindow(h);
    RECT minSize{0,0,MulDiv(640,dpi,96),MulDiv(460,dpi,96)};
    AdjustWindowRectExForDpi(&minSize, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    reinterpret_cast<MINMAXINFO *>(lp)->ptMinTrackSize =
        {minSize.right-minSize.left, minSize.bottom-minSize.top};
    return 0;
  }
  if (m == WM_SIZE)
    for (auto &v : views)
      if (v.h == h)
        v.size();
  if (h == views[0].h && (m == WM_THEMECHANGED || m == WM_SETTINGCHANGE ||
                          m == WM_DWMCOMPOSITIONCHANGED))
    configureCaption(h);
  if (m == WM_TIMER && wp == 77) {
    if (waiting.empty())
      waiting.emplace_back(-1, R"({"cmd":"pulse"})");
    auto now = GetTickCount64();
    if (repeatAt && now >= stopAt)
      bell(false);
    if (repeatAt && now >= repeatAt) {
      repeatAt = now + 600000;
      ring();
    }
    return 0;
  }
  if (m == WM_DPICHANGED) {
    RECT r = *(RECT *)lp;
    SetWindowPos(h, 0, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    return 0;
  }
  if (m == WM_EXITSIZEMOVE && h != views[2].h)
    remember(h == views[1].h);
  if (m == WM_CLOSE) {
    if (h == views[2].h)
      bell(true);
    else
      ShowWindow(h, SW_HIDE);
    return 0;
  }
  if (m == WM_APP + 1) {
    if (lp == WM_LBUTTONUP)
      show(0);
    if (lp == WM_RBUTTONUP)
      openTray(h);
    return 0;
  }
  if (m == WM_MEASUREITEM && !wp && measureTray((MEASUREITEMSTRUCT *)lp))
    return TRUE;
  if (m == WM_DRAWITEM && !wp && drawTray((DRAWITEMSTRUCT *)lp))
    return TRUE;
  if (taskbarCreated && m == taskbarCreated && h == views[0].h && !testMode) {
    addTray();
    return 0;
  }
  return DefWindowProcW(h, m, wp, lp);
}
void create(ICoreWebView2Environment *env, int i) {
  auto &v = views[i];
  check(env->CreateCoreWebView2Controller(
      v.h,
      Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [i](HRESULT hr, ICoreWebView2Controller *c) -> HRESULT {
            if (FAILED(hr) || !c) {
              check(E_FAIL);
              return S_OK;
            }
            auto &v = views[i];
            v.controller = c;
            if (i == 1)
              setWidgetBackground(c);
            check(c->get_CoreWebView2(&v.web));
            v.size();
            EventRegistrationToken token{};
            check(v.web->add_NavigationStarting(
                Callback<ICoreWebView2NavigationStartingEventHandler>(
                    [i](ICoreWebView2 *,
                        ICoreWebView2NavigationStartingEventArgs *e)
                        -> HRESULT {
                      LPWSTR uri = nullptr;
                      e->get_Uri(&uri);
                      if (testMode)
                        std::wofstream("trace", std::ios::app)
                            << i << " nav " << (uri ? uri : L"-")
                            << " expected " << views[i].url << "\n";
                      if (!uri || views[i].url != uri)
                        e->put_Cancel(TRUE);
                      CoTaskMemFree(uri);
                      return S_OK;
                    })
                    .Get(),
                &token));
            check(v.web->add_NewWindowRequested(
                Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                    [](ICoreWebView2 *,
                       ICoreWebView2NewWindowRequestedEventArgs *e) -> HRESULT {
                      return e->put_Handled(TRUE);
                    })
                    .Get(),
                &token));
            check(v.web->add_WebMessageReceived(
                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                    [i](ICoreWebView2 *,
                        ICoreWebView2WebMessageReceivedEventArgs *args)
                        -> HRESULT {
                      LPWSTR text = nullptr, src = nullptr;
                      if (SUCCEEDED(args->get_Source(&src)) && src &&
                          views[i].url == src &&
                          SUCCEEDED(args->TryGetWebMessageAsString(&text)) &&
                          text)
                        recv(i, text);
                      CoTaskMemFree(text);
                      CoTaskMemFree(src);
                      return S_OK;
                    })
                    .Get(),
                &token));
            check(v.web->Navigate(v.url.c_str()));
            return S_OK;
          })
          .Get()));
}
void start() {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  check(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
  wchar_t exe[4096], url[8192], folder[4096];
  DWORD n = 8192;
  GetModuleFileNameW(nullptr, exe, 4096);
  wchar_t iconPath[4096];
  wcscpy_s(iconPath, exe);
  PathRemoveFileSpecW(exe);
  PathAppendW(exe, L"ui\\index.html");
  check(UrlCreateFromPathW(exe, url, &n, 0));
  GetFullPathNameW(L"webview", 4096, folder, nullptr);
  WNDCLASSW cls{};
  cls.hInstance = GetModuleHandleW(nullptr);
  cls.lpfnWndProc = proc;
  cls.lpszClassName = L"QuestHUDBloodPreview";
  cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
  cls.hIcon = ExtractIconW(cls.hInstance, iconPath, 0);
  if (!cls.hIcon)
    cls.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  RegisterClassW(&cls);
  testMode = getenv("QUESTHUD_BLOOD_TEST") != nullptr;
  RECT desk{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &desk, 0);
  for (int i = 0; i < 3; i++) {
    auto &v = views[i];
    v.url = wstring(url) +
            (i == 0   ? L"?main"
             : i == 1 ? L"?widget"
                      : L"?bell") +
            (testMode ? L"&test" : L"");
    DWORD style = i == 0   ? WS_OVERLAPPEDWINDOW
                  : i == 1 ? WS_POPUP | WS_THICKFRAME
                           : WS_POPUP;
    DWORD ex = i ? WS_EX_TOPMOST | WS_EX_TOOLWINDOW : 0;
    int dpi = GetDpiForSystem();
    RECT r{0, 0,
           MulDiv(i == 0   ? 1230
                  : i == 1 ? 365
                           : 430,
                  dpi, 96),
           MulDiv(i == 0   ? 800
                  : i == 1 ? 476
                           : 210,
                  dpi, 96)};
    if (i != 1)
      AdjustWindowRectExForDpi(&r, style, FALSE, ex, dpi);
    int w = std::min<int>(desk.right - desk.left, r.right - r.left);
    int height = std::min<int>(desk.bottom - desk.top, r.bottom - r.top);
    v.h = CreateWindowExW(
        ex, cls.lpszClassName,
        i == 0   ? L"QuestHUD Blood"
        : i == 1 ? L"QuestHUD Blood Widget"
                 : L"QuestHUD Blood Reminder",
        style, i == 1 ? desk.right - w - 16 : (desk.right + desk.left - w) / 2,
        (desk.bottom + desk.top - height) / 2, w, height, nullptr, nullptr,
        cls.hInstance, nullptr);
    if (i == 0)
      configureCaption(v.h);
    if (i == 1)
      configureWidget(v.h);
    if (i < 2) {
      loadRect(i);
      if (!testMode && i == 0)
        ShowWindow(v.h, SW_SHOWNOACTIVATE);
    }
  }
  SetTimer(views[0].h, 77, 1000, nullptr);
  tray.hWnd = views[0].h;
  tray.uID = 1;
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  tray.uCallbackMessage = WM_APP + 1;
  tray.hIcon = cls.hIcon;
  wcscpy_s(tray.szTip, L"QuestHUD Blood");
  taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
  if (!testMode) addTray();
  check(CreateCoreWebView2EnvironmentWithOptions(
      nullptr, folder, nullptr,
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [](HRESULT hr, ICoreWebView2Environment *env) -> HRESULT {
            if (FAILED(hr) || !env) {
              check(E_FAIL);
              return S_OK;
            }
            create(env, 0);
            create(env, 1);
            create(env, 2);
            return S_OK;
          })
          .Get()));
}
} // namespace
extern "C" __declspec(dllexport) int next_msg(const char **out) {
  static bool init = false;
  if (!init) {
    start();
    init = true;
  }
  while (waiting.empty()) {
    MSG msg{};
    if (GetMessageW(&msg, nullptr, 0, 0) <= 0) {
      remember(0);
      remember(1);
      Shell_NotifyIconW(NIM_DELETE, &tray);
      for (auto &v : views) {
        if (v.controller)
          v.controller->Close();
        v.web.Reset();
        v.controller.Reset();
        DestroyWindow(v.h);
      }
      CoUninitialize();
      return 0;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  current = std::move(waiting.front());
  waiting.pop_front();
  *out = current.second.data();
  return int(current.second.size());
}
extern "C" __declspec(dllexport) void reply(const char *p, size_t n) {
  auto s = wide(p, int(n));
  if (testMode && current.first >= 0)
    std::ofstream("trace", std::ios::app)
        << current.first << " result " << string(p, n).substr(0, 60) << "\n";
  if (current.first >= 0)
    views[current.first].send(L"R" + s);
  if ((current.first < 0 ||
       current.second.rfind("{\"cmd\":\"dispatch\"", 0) == 0) &&
      s.rfind(L"{\"rev\":", 0) == 0 && s.find(L"\"rows\":{}") == wstring::npos)
    for (int i = 0; i < 2; i++)
      if (i != current.first)
        views[i].send(L"E" + s);
}
extern "C" __declspec(dllexport) void notify(const char *p, size_t n) {
  auto s = wide(p, int(n));
  if (s == L"exit-for-update") {
    PostQuitMessage(0);
    return;
  }
  if (s.rfind(L"alert:", 0) == 0) {
    if (!testMode) {
      tray.uFlags = NIF_INFO;
      tray.dwInfoFlags = NIIF_INFO;
      wcscpy_s(tray.szInfoTitle, L"QuestHUD Blood");
      wcsncpy_s(tray.szInfo, s.c_str() + 6, _TRUNCATE);
      Shell_NotifyIconW(NIM_MODIFY, &tray);
    }
  } else if (s.rfind(L"bell:", 0) == 0) {
    if (!preview && !repeatAt) {
      auto now = GetTickCount64();
      stopAt = now + _wtoi64(s.c_str() + 5);
      repeatAt = now + 600000;
      ring();
    }
  } else if (s == L"quiet") {
    if (!preview && repeatAt)
      bell(false);
  } else
    for (auto &v : views)
      v.send(L"!" + s);
}
