// Window layout is per profile, in physical coordinates with logical folded
// height.
bool testMode = false, ready[3] = {}, preview = false;
int expanded = 0;
ULONGLONG repeatAt = 0, stopAt = 0;
std::vector<MONITORINFO> screens;
BOOL CALLBACK collect(HMONITOR m, HDC, LPRECT, LPARAM) {
  MONITORINFO info{sizeof(info)};
  if (GetMonitorInfoW(m, &info))
    screens.push_back(info);
  return TRUE;
}
void monitors() {
  screens.clear();
  EnumDisplayMonitors(nullptr, nullptr, collect, 0);
}
void show(int i) {
  if (testMode) return;
  ShowWindow(views[i].h, IsIconic(views[i].h) ? SW_RESTORE : SW_SHOW);
  SetForegroundWindow(views[i].h);
}
void resize(int height) {
  HWND w = views[1].h;
  RECT r{}, c{};
  GetWindowRect(w, &r);
  GetClientRect(w, &c);
  int dpi = GetDpiForWindow(w);
  if (height && (height < 36 || height > 480)) return;
  if (height > 0 && !expanded)
    expanded = MulDiv(c.bottom, 96, dpi);
  if (!height) {
    height = expanded;
    expanded = 0;
  }
  if (height > 0 && height <= 4096)
    SetWindowPos(w, 0, 0, 0, r.right - r.left,
                 MulDiv(height, dpi, 96) + r.bottom - r.top - c.bottom,
                 SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
}
void remember(int i);
void place(int index, bool reset) {
  monitors();
  if (reset) {
    index = 0;
    while (index < int(screens.size()) && !(screens[index].dwFlags & MONITORINFOF_PRIMARY))
      ++index;
  }
  if (index < 0 || index >= int(screens.size())) {
    views[0].send(L"!problem:Display disconnected");
    return;
  }
  const RECT a = screens[index].rcWork;
  HWND w = views[1].h;
  RECT r{};
  GetWindowRect(w, &r);
  const int from = GetDpiForWindow(w);
  if (reset) {
    expanded = 0;
    views[1].send(L"!widget-reset");
  }
  pass(false);
  // Move first. Per-monitor Windows can resize the widget during WM_DPICHANGED.
  const int x = a.left + 12, y = a.top + 12;
  SetWindowPos(w, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
  const int dpi = GetDpiForWindow(w);
  const int width = reset ? MulDiv(300,dpi,96) : MulDiv(r.right-r.left,dpi,from);
  const int height = reset ? MulDiv(560,dpi,96) : MulDiv(r.bottom-r.top,dpi,from);
  SetWindowPos(w, HWND_TOPMOST, x, y, std::min<int>(width,a.right-x),
               std::min<int>(height,a.bottom-y), SWP_NOACTIVATE);
  remember(1);
  show(1);
}
void remember(int i) {
  auto w = views[i].h;
  if (IsIconic(w) || IsZoomed(w))
    return;
  RECT b{};
  GetWindowRect(w, &b);
  if (i && expanded) b.bottom = b.top + MulDiv(expanded, GetDpiForWindow(w), 96);
  std::ofstream(i ? "widget.bounds" : "main.bounds")
      << b.left << " " << b.top << " " << b.right << " " << b.bottom;
}
void loadRect(int i) {
  RECT b{};
  if (std::ifstream(i ? "widget.bounds" : "main.bounds") >> b.left >> b.top >>
      b.right >> b.bottom) {
    if (b.right > b.left + 190 && b.bottom > b.top + 100 &&
        MonitorFromRect(&b, MONITOR_DEFAULTTONULL))
      SetWindowPos(views[i].h, 0, b.left, b.top, b.right - b.left,
                   b.bottom - b.top, SWP_NOZORDER | SWP_NOACTIVATE);
  }
}
void startup(View &v, const string &msg) {
  static bool simulated = false;
  const wchar_t *path = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                *key = L"QuestHUD Blood";
  const wchar_t *legacy = L"QuestHUD Blood Preview";
  bool on = false;
  LONG rc = 0;
  if (testMode) {
    if (msg == "!startup:true")
      simulated = true;
    if (msg == "!startup:false")
      simulated = false;
    on = simulated;
  } else {
    wchar_t exe[4096], saved[4100];
    DWORD size = sizeof(saved);
    GetModuleFileNameW(nullptr, exe, 4096);
    wstring val = wstring(L"\"") + exe + L"\"";
    if (msg == "!startup:true")
      rc = RegSetKeyValueW(HKEY_CURRENT_USER, path, key, REG_SZ, val.c_str(),
                           DWORD((val.size() + 1) * sizeof(wchar_t)));
    auto matches = [&](const wchar_t *name) {
      size = sizeof(saved);
      return RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_SZ, nullptr,
                          saved, &size) == ERROR_SUCCESS && saved == val;
    };
    // Keep existing opt-ins working. Only retire entries owned by this install.
    if (msg == "!startup:false" && matches(key))
      rc = RegDeleteKeyValueW(HKEY_CURRENT_USER, path, key);
    if (!rc && (msg == "!startup:true" || msg == "!startup:false") && matches(legacy))
      rc = RegDeleteKeyValueW(HKEY_CURRENT_USER, path, legacy);
    on = matches(key) || matches(legacy);
  }
  v.send(rc && rc != ERROR_FILE_NOT_FOUND
             ? LR"(R{"error":"Cannot change QuestHUD Blood startup"})"
             : (on ? L"Rtrue" : L"Rfalse"));
}
void ring() {
  if (!testMode) {
    show(2);
    MessageBeep(MB_ICONINFORMATION);
  }
}
void bell(bool snooze) {
  ShowWindow(views[2].h, SW_HIDE);
  if (!preview)
    repeatAt = snooze && repeatAt ? GetTickCount64() + 600000 : 0;
  preview = false;
}
#include "tray.h"
void handle(int i, const string &msg) {
  auto h = views[i].h;
  if (i == 0 && (msg == "!caption:dark" || msg == "!caption:light")) {
    darkCaption = msg == "!caption:dark";
    // Caption and text colors are documented as set-only DWM attributes.
    if (configureCaption(h) && testMode)
      testedCaptions |= darkCaption ? 1 : 2;
    return;
  }
  if (testMode && msg.rfind("!fail:", 0) == 0) {
    std::ofstream("ui.error") << msg.substr(6);
    PostQuitMessage(1);
  }
  if (testMode && msg == "!ready") {
    ready[i] = true;
    if (ready[0] && ready[1] && ready[2]) {
      if (testedCaptions != 3) {
        std::ofstream("ui.error") << "Title bar did not follow both appearance modes";
        PostQuitMessage(1);
        return;
      }
      RECT frame{}, area{};
      GetWindowRect(views[1].h, &frame);
      GetClientRect(views[1].h, &area);
      ComPtr<ICoreWebView2Controller2> colors;
      COREWEBVIEW2_COLOR bg{};
      if (!transparentWidget || FAILED(views[1].controller.As(&colors)) ||
          FAILED(colors->get_DefaultBackgroundColor(&bg)) || bg.A != 0 ||
          frame.right - frame.left != area.right ||
          frame.bottom - frame.top != area.bottom) {
        std::ofstream("ui.error") << "Widget alpha or frame mismatch";
        PostQuitMessage(1);
        return;
      }
      if (!checkTray()) {
        std::ofstream("ui.error") << "Tray menu, placement or theme mismatch";
        PostQuitMessage(1);
        return;
      }
      std::ofstream("ui.ok")
          << "main, widget, bell, load, unfinished_view, 84 appearances, "
             "navigation, monitors, simulated startup, widget alpha and frame, dark/light caption, tray menu and placement";
      PostQuitMessage(0);
    }
  }
  if (msg == "!quit")
    PostQuitMessage(0);
  if (msg == "!hide")
    ShowWindow(h, SW_HIDE);
  if (msg == "!main" || msg == "!review" || msg == "!open")
    show(0);
  if (msg == "!widget")
    show(1);
  if (msg == "!through" || msg == "!interactive")
    pass(msg == "!through");
  if (msg == "!review")
    views[0].send(L"!open-review");
  if (msg == "!open")
    views[0].send(L"!open-board");
  if (msg == "!open" || msg == "!later" || msg == "!dismiss")
    bell(msg == "!later");
  if (msg == "!preview" && repeatAt)
    views[i].send(L"!problem:A reminder is already active");
  if (msg == "!preview" && !repeatAt) {
    preview = true;
    ring();
  }
  if (i == 1 && !through && !expanded && msg.size() == 7 && msg.rfind("!size:", 0) == 0 &&
      msg[6] >= '1' && msg[6] <= '8') {
    ReleaseCapture();
    PostMessageW(h, WM_SYSCOMMAND, SC_SIZE | (msg[6] - '0'), 0);
  }
  if (msg == "!drag") {
    ReleaseCapture();
    PostMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
  }
  if (msg.rfind("!height:", 0) == 0 && i == 1)
    resize(atoi(msg.c_str() + 8));
  if (msg.rfind("!startup:", 0) == 0)
    startup(views[i], msg);
  if (msg.rfind("!place:", 0) == 0)
    place(atoi(msg.c_str() + 7), msg == "!place:reset");
  if (msg == "!monitors") {
    monitors();
    wstring s = L"R[";
    int n = 0;
    for (auto &screen : screens) {
      const auto &r = screen.rcMonitor;
      if (n)
        s += L",";
      s += L"\"Display " + std::to_wstring(++n) + L" \u00b7 " +
           std::to_wstring(r.right - r.left) + L" x " +
           std::to_wstring(r.bottom - r.top) + L"\"";
    }
    views[i].send(s + L"]");
  }
}
