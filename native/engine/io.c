#define _CRT_SECURE_NO_WARNINGS
// Narrow bindings for a single-threaded Blood owner. No domain decisions in C.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <commdlg.h>
#include <fcntl.h>
#include <io.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <winsqlite/winsqlite3.h>
static char message[1024];
static void (*notify)(const char *, size_t);
static int testing, guest;
static wchar_t home[4096];
static sqlite3 *db;
static HANDLE lock;
static char *buf;
static size_t cap;
static int (*next_msg)(const char **);
static void (*reply)(const char *, size_t);
static int copy(const char *p, int n) {
  if (n < 0 || n > 134217728)
    return -1;
  if (cap < (size_t)n + 1) {
    char *b = realloc(buf, n + 1);
    if (!b)
      return -1;
    buf = b;
    cap = n + 1;
  }
  if (n)
    memcpy(buf, p, n);
  buf[n] = 0;
  return n;
}
int qh_cli(void) {
  return wcsstr(GetCommandLineW(), L" --questhud-json") != NULL;
}

static int own(void) {
  lock = CreateFileW(L"writer.lock", GENERIC_READ | GENERIC_WRITE,
                     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0,
                     NULL);
  if (lock == INVALID_HANDLE_VALUE || !LockFile(lock, 0, 0, MAXDWORD, MAXDWORD))
    return -1;
  return 0;
}
static int sink(void) {
  wchar_t exe[4096];
  DWORD n = GetModuleFileNameW(NULL, exe, 4096);
  if (!n || n > 4000)
    return 1;
  wcscpy(wcsrchr(exe, L'\\') + 1, L"qh-webview.dll");
  HMODULE h = LoadLibraryExW(exe, NULL,
                             LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!h)
    return 5;
  next_msg = (void *)GetProcAddress(h, "next_msg");
  reply = (void *)GetProcAddress(h, "reply");
  notify = (void *)GetProcAddress(h, "notify");
  return (!next_msg || !notify || !reply) ? 6 : 0;
}
int qh_open(void) {
  const wchar_t *test = _wgetenv(L"QUESTHUD_BLOOD_TEST");
  testing = test != NULL;
  if (testing) {
    DWORD n = GetFullPathNameW(test, 4096, home, NULL);
    if (!n || n >= 3900 || !wcsstr(home, L"\\artifacts\\runs\\") ||
        !SetCurrentDirectoryW(home) ||
        GetFileAttributesW(L".questhud-lab") == INVALID_FILE_ATTRIBUTES)
      return 1;
  } else {
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, home)))
      return 1;
    wcscat_s(home, 4096, L"\\local.questhud.blood.preview");
    if (!qh_cli())
      CreateDirectoryW(home, NULL);
    if (!SetCurrentDirectoryW(home))
      return 1;
  }
  guest = qh_cli();
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
  if (guest)
    return sqlite3_open_v2("questhud.sqlite", &db, SQLITE_OPEN_READONLY,
                           NULL) == SQLITE_OK
               ? 0
               : 3;
  if (own()) {
    if (!testing) {
      HWND w = FindWindowW(L"QuestHUDBloodPreview",
                           L"QuestHUD Next - Blood Preview");
      if (w) {
        ShowWindow(w, SW_RESTORE);
        SetForegroundWindow(w);
      } else
        MessageBoxW(NULL, L"Preview profile is busy.", L"QuestHUD Blood",
                    MB_OK);
    }
    return 2;
  }
  if (sqlite3_open("questhud.sqlite", &db) != SQLITE_OK)
    return 3;
  sqlite3_busy_timeout(db, 3000);
  if (testing && wcsstr(GetCommandLineW(), L" --pipe"))
    return 0;
  int code = sink();
  if (code && !testing)
    MessageBoxW(
        NULL,
        L"Cannot load the Windows host. Keep the complete package together.",
        L"QuestHUD Blood", MB_OK);
  return code;
}
void qh_close(void) {
  sqlite3_close(db);
  if (lock)
    CloseHandle(lock);
  free(buf);
  buf = NULL;
  db = NULL;
  lock = NULL;
  cap = 0;
}
int64_t qh_clock(void) {
  FILETIME t;
  GetSystemTimePreciseAsFileTime(&t);
  ULARGE_INTEGER x;
  x.LowPart = t.dwLowDateTime;
  x.HighPart = t.dwHighDateTime;
  return (x.QuadPart - 116444736000000000ULL) / 10000;
}
int qh_read(void) {
  if (next_msg) {
    const char *p = 0;
    int n = next_msg(&p);
    return n > 0 ? copy(p, n) : n;
  }
  int n = 0, c;
  while ((c = fgetc(stdin)) != EOF && (guest || c != '\n')) {
    if (n >= 1048576)
      return -1;
    if (n + 1 >= cap) {
      size_t k = cap * 2 + 4096;
      char *b = realloc(buf, k);
      if (!b)
        return -1;
      buf = b;
      cap = k;
    }
    if (c != '\r')
      buf[n++] = c;
  }
  return n;
}
void qh_copy(char *out, size_t n) {
  if (n && n < cap)
    memcpy(out, buf, n);
}
void qh_send(const char *p, size_t n) {
  if (reply) {
    reply(p, n);
    return;
  }
  fwrite(p, 1, n, stdout);
  fputc('\n', stdout);
  fflush(stdout);
}
int qh_query(const char *sql, size_t len, const char *a, size_t na,
             const char *b, size_t nb, const char *c, size_t nc) {
  sqlite3_stmt *s = NULL;
  int rc = sqlite3_prepare_v2(db, sql, (int)len, &s, NULL), result = -1;
  if (rc == SQLITE_OK && s) {
    int count = sqlite3_bind_parameter_count(s);
    if (count > 0)
      rc = sqlite3_bind_text(s, 1, a, (int)na, SQLITE_STATIC);
    if (count > 1 && !rc)
      rc = sqlite3_bind_text(s, 2, b, (int)nb, SQLITE_STATIC);
    if (count > 2 && !rc)
      rc = sqlite3_bind_text(s, 3, c, (int)nc, SQLITE_STATIC);
    if (!rc)
      rc = sqlite3_step(s);
    if (rc == SQLITE_ROW) {
      const unsigned char *v = sqlite3_column_text(s, 0);
      result = copy((const char *)v, sqlite3_column_bytes(s, 0));
    } else if (rc == SQLITE_DONE)
      result = 0;
  }
  if (result < 0 && testing)
    fprintf(stderr, "SQLite %d: %s\n", rc, sqlite3_errmsg(db));
  sqlite3_finalize(s);
  return result;
}
int64_t qh_local_seconds(void) {
  SYSTEMTIME st;
  FILETIME ft;
  ULARGE_INTEGER x;
  GetLocalTime(&st);
  SystemTimeToFileTime(&st, &ft);
  x.LowPart = ft.dwLowDateTime;
  x.HighPart = ft.dwHighDateTime;
  return (x.QuadPart - 116444736000000000ULL) / 10000000;
}
int qh_memory(void) { return sqlite3_open(":memory:", &db); }
#include "files.h"
#include "platform.h"
