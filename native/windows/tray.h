// The native popup retains keyboard navigation, accessible names and dismissal.
UINT taskbarCreated = 0;
void addTray() {
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  Shell_NotifyIconW(NIM_ADD, &tray);
}
enum TrayAction : UINT { OpenMain = 1, Unlock, ToggleThrough, ResetWidget, QuitApp, DisplayBase = 100 };
struct TrayItem { UINT id; wstring label; };
struct TrayMenu {
  HMENU menu = CreatePopupMenu();
  HBRUSH background = nullptr;
  HFONT font = nullptr;
  std::vector<TrayItem> items;
  int dpi;
  int width = 0, height = 0;
  bool dark;
  int px(int value) const { return MulDiv(value, dpi, 96); }
  TrayMenu(int scale, bool preferDark) : dpi(scale) {
    HIGHCONTRASTW hc{sizeof(hc)};
    dark = preferDark && SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)
           && !(hc.dwFlags & HCF_HIGHCONTRASTON);
    monitors();
    items = {{OpenMain, L"Open QuestHUD"}, {Unlock, L"Show / unlock widget"},
             {ToggleThrough, L"Widget click-through"}, {ResetWidget, L"Reset widget size and position"}};
    for (UINT i = 0; i < screens.size(); ++i)
      items.push_back({DisplayBase+i, L"Widget to display " + std::to_wstring(i+1)});
    items.push_back({QuitApp, L"Pause timers and quit"});
    if (dark) {
      NONCLIENTMETRICSW metrics{sizeof(metrics)};
      if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
        font = CreateFontIndirectW(&metrics.lfMenuFont);
      background = CreateSolidBrush(RGB(43,43,43));
      MENUINFO info{sizeof(info)};
      info.fMask = MIM_BACKGROUND;
      info.hbrBack = background;
      dark = font && background && SetMenuInfo(menu, &info);
    }
    if (dark) {
      HDC dc = GetDC(nullptr);
      auto old = SelectObject(dc, font);
      for (auto &item : items) {
        SIZE size{};
        GetTextExtentPoint32W(dc, item.label.c_str(), int(item.label.size()), &size);
        width = std::max<int>(width, size.cx+px(44));
        height = std::max<int>(height, size.cy+px(11));
      }
      SelectObject(dc, old);
      ReleaseDC(nullptr, dc);
    }
    for (auto &item : items) {
      MENUITEMINFOW entry{sizeof(entry)};
      entry.fMask = MIIM_ID | MIIM_STRING | MIIM_STATE | MIIM_FTYPE | MIIM_DATA;
      entry.fType = dark ? MFT_OWNERDRAW : MFT_STRING;
      entry.wID = item.id;
      entry.fState = item.id == ToggleThrough && through ? MFS_CHECKED : MFS_UNCHECKED;
      entry.dwTypeData = item.label.data();
      entry.dwItemData = reinterpret_cast<ULONG_PTR>(&item);
      InsertMenuItemW(menu, UINT(-1), TRUE, &entry);
    }
  }
  ~TrayMenu() {
    DestroyMenu(menu);
    if (font) DeleteObject(font);
    if (background) DeleteObject(background);
  }
};
TrayMenu *activeTray = nullptr;
bool measureTray(MEASUREITEMSTRUCT *m) {
  if (!activeTray || !m || m->CtlType != ODT_MENU) return false;
  m->itemWidth = activeTray->width;
  m->itemHeight = activeTray->height;
  return true;
}
bool drawTray(DRAWITEMSTRUCT *d) {
  if (!activeTray || !d || d->CtlType != ODT_MENU ||
      HMENU(d->hwndItem) != activeTray->menu) return false;
  auto &popup = *activeTray;
  auto &item = *reinterpret_cast<TrayItem *>(d->itemData);
  HDC dc = d->hDC;
  int saved = SaveDC(dc);
  RECT r = d->rcItem;
  SetDCBrushColor(dc, (d->itemState & ODS_SELECTED) ? RGB(65,65,65) : RGB(43,43,43));
  FillRect(dc, &r, HBRUSH(GetStockObject(DC_BRUSH)));
  SelectObject(dc, popup.font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, RGB(250,250,250));
  const UINT format = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
  if (d->itemState & ODS_CHECKED) {
    RECT tick = r;
    tick.right = tick.left + popup.px(30);
    DrawTextW(dc,L"✔",-1,&tick,format|DT_CENTER);
  }
  r.left += popup.px(34);
  DrawTextW(dc,item.label.c_str(),-1,&r,format);
  RestoreDC(dc, saved);
  return true;
}
void trayAction(UINT id) {
  switch(id) {
    case OpenMain: show(0); break;
    case Unlock: pass(false); show(1); break;
    case ToggleThrough: pass(!through); break;
    case ResetWidget: place(0,true); break;
    case QuitApp: PostQuitMessage(0); break;
    default: if (id >= DisplayBase) place(int(id-DisplayBase),false);
  }
}
void openTray(HWND h) {
  if (activeTray) return;
  POINT pt{};
  GetCursorPos(&pt);
  TrayMenu popup(GetDpiForWindow(h),darkCaption);
  activeTray = &popup;
  SetForegroundWindow(h);
  UINT id = TrackPopupMenu(popup.menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                           pt.x, pt.y, 0, h, nullptr);
  activeTray = nullptr;
  PostMessageW(h,WM_NULL,0,0);
  if (id) trayAction(id);
}
// Exercise the real menu and window commands on the disposable test widget.
bool checkTray() {
  TrayMenu light(96,false);
  if (light.dark || screens.empty() || GetMenuItemCount(light.menu) != int(screens.size()+5))
    return false;
  trayAction(ToggleThrough);
  TrayMenu popup(96,true);
  if (!through || !(GetMenuState(popup.menu,ToggleThrough,MF_BYCOMMAND)&MF_CHECKED))
    return false;
  for (UINT i=0;i<popup.items.size();++i)
    if (GetMenuItemID(popup.menu,i)!=popup.items[i].id) return false;
  HIGHCONTRASTW hc{sizeof(hc)};
  if (SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) &&
      !(hc.dwFlags & HCF_HIGHCONTRASTON) && !popup.dark) return false;
  if (popup.dark) {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateBitmap(popup.width,popup.height,1,32,nullptr);
    auto old = SelectObject(dc,bitmap);
    DRAWITEMSTRUCT d{};
    d.CtlType = ODT_MENU;
    d.hwndItem = HWND(popup.menu);
    d.itemData = reinterpret_cast<ULONG_PTR>(&popup.items[0]);
    d.hDC = dc;
    d.rcItem = {0,0,popup.width,popup.height};
    activeTray = &popup;
    bool ok = drawTray(&d) && GetPixel(dc,1,1)==RGB(43,43,43);
    d.itemState = ODS_SELECTED;
    ok = ok && drawTray(&d) && GetPixel(dc,1,1)==RGB(65,65,65);
    activeTray = nullptr;
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    if (!ok) return false;
  }
  for (UINT i=0;i<screens.size();++i) {
    trayAction(DisplayBase+i);
    RECT b{};
    GetWindowRect(views[1].h,&b);
    if (through || b.left!=screens[i].rcWork.left+12 || b.top!=screens[i].rcWork.top+12)
      return false;
  }
  resize(50);
  trayAction(ToggleThrough);
  trayAction(ResetWidget);
  RECT b{};
  GetWindowRect(views[1].h,&b);
  int dpi = GetDpiForWindow(views[1].h);
  for (auto &s : screens)
    if (s.dwFlags & MONITORINFOF_PRIMARY)
      return !expanded && !through && b.left==s.rcWork.left+12 && b.top==s.rcWork.top+12 &&
        b.right-b.left==std::min<int>(MulDiv(300,dpi,96),s.rcWork.right-b.left) &&
        b.bottom-b.top==std::min<int>(MulDiv(560,dpi,96),s.rcWork.bottom-b.top);
  return false;
}
