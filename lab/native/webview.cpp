// Win32 and COM transport only. Runs on the Blood owner's STA; no database
// handles.
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <WebView2.h>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <shellapi.h>
#include <shlwapi.h>
#include <string>
#include <utility>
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
} views[2];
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
void pass(bool enable) {
  auto h = views[1].h;
  LONG_PTR style = GetWindowLongPtr(h, GWL_EXSTYLE);
  if (enable) {
    SetWindowLongPtr(h, GWL_EXSTYLE, style | WS_EX_LAYERED | WS_EX_TRANSPARENT);
    SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA);
  } else
    SetWindowLongPtr(h, GWL_EXSTYLE,
                     style & ~(WS_EX_LAYERED | WS_EX_TRANSPARENT));
  through = enable;
  ShowWindow(h, SW_SHOWNOACTIVATE);
}
void recv(int i, const wchar_t *s) {
  int len =
      WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr);
  if (len < 2 || len > 1048576)
    return;
  string msg(len, 0);
  WideCharToMultiByte(CP_UTF8, 0, s, -1, msg.data(), len, nullptr, nullptr);
  msg.pop_back();
  auto h = views[i].h;
  if (msg[0] != '!') {
    waiting.emplace_back(i, std::move(msg));
    return;
  }
  if (msg == "!quit")
    PostQuitMessage(0);
  if (msg == "!ready")
    std::ofstream(i ? "widget.ready" : "main.ready") << "ok";
  if (msg == "!hide")
    ShowWindow(h, SW_HIDE);
  if (msg == "!drag") {
    ReleaseCapture();
    PostMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
  }
  if (msg == "!pass" || msg == "!unlock")
    pass(msg == "!pass");
  if (msg.rfind("!ack", 0) == 0 && i)
    views[0].send(s);
  if (msg.rfind("!metrics", 0) == 0 && !i)
    std::ofstream("metrics.json") << msg.substr(8);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
  if (m == WM_SIZE)
    for (auto &v : views)
      if (v.h == h)
        v.size();
  if (m == WM_CLOSE) {
    if (h == views[1].h)
      ShowWindow(h, SW_HIDE);
    else
      PostQuitMessage(0);
    return 0;
  }
  if (m == WM_APP + 1) {
    if (lp == WM_LBUTTONUP)
      ShowWindow(views[0].h, SW_RESTORE);
    if (lp == WM_RBUTTONUP) {
      HMENU menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING, 1, L"Show main");
      AppendMenuW(menu, MF_STRING, 2, L"Show / unlock widget");
      AppendMenuW(menu, MF_STRING | (through ? MF_CHECKED : 0), 3,
                  L"Widget click-through");
      AppendMenuW(menu, MF_STRING, 4, L"Quit lab");
      POINT p;
      GetCursorPos(&p);
      SetForegroundWindow(h);
      auto id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y,
                               0, h, nullptr);
      DestroyMenu(menu);
      if (id == 1)
        ShowWindow(views[0].h, SW_RESTORE);
      if (id == 2)
        pass(false);
      if (id == 3)
        pass(!through);
      if (id == 4)
        PostQuitMessage(0);
    }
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
  PathRemoveFileSpecW(exe);
  PathAppendW(exe, L"ui\\index.html");
  check(UrlCreateFromPathW(exe, url, &n, 0));
  GetFullPathNameW(L"webview", 4096, folder, nullptr);
  WNDCLASSW cls{};
  cls.hInstance = GetModuleHandleW(nullptr);
  cls.lpfnWndProc = proc;
  cls.lpszClassName = L"QuestHUDTestHost";
  cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
  cls.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  RegisterClassW(&cls);
  for (int i = 0; i < 2; i++) {
    auto &v = views[i];
    v.url = wstring(url) + (i ? L"?window=widget" : L"?window=main") +
            (getenv("QH_BENCH") ? L"&bench=1" : L"&bench=0");
    DWORD style = i ? WS_POPUP | WS_THICKFRAME : WS_OVERLAPPEDWINDOW;
    DWORD ex = i ? WS_EX_TOPMOST | WS_EX_TOOLWINDOW : 0;
    UINT dpi = GetDpiForSystem();
    RECT r{0, 0, MulDiv(i ? 350 : 800, dpi, 96),
           MulDiv(i ? 480 : 600, dpi, 96)};
    AdjustWindowRectExForDpi(&r, style, FALSE, ex, dpi);
    v.h = CreateWindowExW(
        ex, cls.lpszClassName,
        i ? L"QuestHUD Lab · widget" : L"QuestHUD Lab · main", style,
        MulDiv(i ? 860 : 35, dpi, 96), MulDiv(50, dpi, 96), r.right - r.left,
        r.bottom - r.top, nullptr, nullptr, cls.hInstance, nullptr);
    ShowWindow(v.h, SW_SHOWNOACTIVATE);
  }
  tray.hWnd = views[0].h;
  tray.uID = 1;
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  tray.uCallbackMessage = WM_APP + 1;
  tray.hIcon = cls.hIcon;
  wcscpy_s(tray.szTip, L"QuestHUD Lab");
  Shell_NotifyIconW(NIM_ADD, &tray);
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
  views[current.first].send(L"R" + s);
  if (current.second.rfind("{\"cmd\":\"dispatch\"", 0) == 0)
    views[1 - current.first].send(L"E" + s);
}
