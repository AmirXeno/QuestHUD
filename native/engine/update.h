// Optional update uses a separate process, so the loaded binaries can be
// replaced as a set.
static int updater(const char *version, size_t n) {
  if (testing)
    return problem("Release requests disabled for test profiles");
  if (n > 48)
    return -1;
  wchar_t v[50] = {0};
  for (size_t i = 0; i < n; i++) {
    if (version[i] != '.' && (version[i] < '0' || version[i] > '9'))
      return problem("Invalid version");
    v[i] = version[i];
  }
  GUID id;
  wchar_t tag[64], dir[4096], result[4096], tool[4096], script[4096],
      cmd[16000];
  if (FAILED(CoCreateGuid(&id)))
    return -1;
  StringFromGUID2(&id, tag, 64);
  swprintf_s(dir, 4096, L"%ls\\update-%ls", home, tag);
  swprintf_s(result, 4096, L"%ls\\response.json", dir);
  if (!CreateDirectoryW(dir, NULL) || GetSystemDirectoryW(tool, 4096) > 3900 ||
      GetModuleFileNameW(NULL, script, 4096) > 3900)
    return -1;
  wcscat(tool, L"\\WindowsPowerShell\\v1.0\\powershell.exe");
  wcscpy(wcsrchr(script, L'\\') + 1, L"update.ps1");
  swprintf_s(cmd, 16000,
             L"\"%ls\" -NoProfile -NonInteractive -File \"%ls\" -Result "
             L"\"%ls\" -OwnerPid %lu %ls%ls",
             tool, script, result, GetCurrentProcessId(),
             n ? L"-Version " : L"", v);
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {0};
  if (!CreateProcessW(tool, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, dir,
                      &si, &pi))
    return problem("Could not start the QuestHUD Blood updater");
  CloseHandle(pi.hThread);
  ULONGLONG until = GetTickCount64() + 180000;
  int quit = 0;
  while (GetTickCount64() < until &&
         GetFileAttributesW(result) == INVALID_FILE_ATTRIBUTES) {
    if (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, 100, QS_ALLINPUT) ==
        WAIT_OBJECT_0)
      break;
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) {
        quit = 1;
        continue;
      }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  CloseHandle(pi.hProcess);
  if (quit)
    PostQuitMessage(0);
  FILE *f = _wfopen(result, L"rb");
  if (!f)
    return problem(
        "No update response. Check connectivity and local PowerShell policy.");
  char data[8192];
  size_t len = fread(data, 1, sizeof(data), f);
  fclose(f);
  return len && len < sizeof(data) ? copy(data, (int)len) : -1;
}
