// Profile-local persistence and file picker. Only invoked via explicit Blood
// services.
void qh_note(const char *s, size_t n) {
  if (n >= sizeof(message))
    n = sizeof(message) - 1;
  memcpy(message, s, n);
  message[n] = 0;
}
static int problem(const char *s) {
  qh_note(s, strlen(s));
  return -1;
}
int qh_reason(void) { return copy(message, (int)strlen(message)); }
void qh_desktop(const char *s, size_t n) {
  if (notify)
    notify(s, n);
}
static int utf(const wchar_t *s) {
  char path[16384];
  int n =
      WideCharToMultiByte(CP_UTF8, 0, s, -1, path, sizeof(path), NULL, NULL);
  return n ? copy(path, n - 1) : -1;
}
static int pick(wchar_t *out, int sql) {
  if (testing) {
    const wchar_t *p = _wgetenv(L"QH_FIXTURE");
    if (!p || wcslen(p) >= 4096)
      return 0;
    wcscpy_s(out, 4096, p);
    return 1;
  }
  OPENFILENAMEW dlg = {sizeof(dlg)};
  dlg.lpstrFile = out;
  dlg.nMaxFile = 4096;
  dlg.hwndOwner = GetActiveWindow();
  dlg.lpstrFilter =
      sql ? L"QuestHUD SQLite\0*.sqlite\0\0" : L"QuestHUD v4 JSON\0*.json\0\0";
  dlg.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
              OFN_DONTADDTORECENT;
  return GetOpenFileNameW(&dlg);
}
static int passes(sqlite3 *c, const char *sql) {
  sqlite3_stmt *s = NULL;
  int ok = sqlite3_prepare_v2(c, sql, -1, &s, NULL) == SQLITE_OK &&
           sqlite3_step(s) == SQLITE_ROW && sqlite3_column_int(s, 0) == 1;
  sqlite3_finalize(s);
  return ok;
}
static int valid(sqlite3 *c) {
  return passes(c, "SELECT user_version=1 FROM pragma_user_version") &&
         passes(
             c,
             "SELECT count(*)=5 FROM sqlite_master WHERE type='table' AND name "
             "IN ('records','events','legacy','sync_heads','sync_seen')") &&
         passes(c, "SELECT count(*)=0 FROM sqlite_master WHERE type IN "
                   "('view','trigger')") &&
         passes(c, "SELECT count(*)=1 AND min(integrity_check)='ok' FROM "
                   "pragma_integrity_check") &&
         passes(
             c,
             "SELECT count(*)=0 FROM records WHERE json_type(body)!='object' "
             "OR (k GLOB 't:*' AND json_type(body,'$.title') IS NOT 'text') OR "
             "((k GLOB 's:*' OR k GLOB 'a:*') AND NOT EXISTS(SELECT 1 FROM "
             "records t WHERE t.k='t:'||(records.body->>'task')))") &&
         passes(c, "SELECT count(*)=0 FROM events WHERE json_valid(patch)=0 OR "
                   "rev<1 OR op IS NULL");
}
static int duplicate(sqlite3 *dst, sqlite3 *src) {
  sqlite3_backup *b = sqlite3_backup_init(dst, "main", src, "main");
  if (!b)
    return 0;
  int rc = sqlite3_backup_step(b, -1);
  return sqlite3_backup_finish(b) == SQLITE_OK && rc == SQLITE_DONE;
}
static int archive_file(const char *op, const char *arg, size_t n) {
  wchar_t file[4096] = {0};
  int restore = !strcmp(op, "restore"), exporting = !strcmp(op, "export");
  if (restore || !strcmp(op, "import")) {
    if (!pick(file, restore))
      return problem("No file selected");
    if (!restore) {
      FILE *f = _wfopen(file, L"rb");
      if (!f)
        return problem("Cannot read file");
      _fseeki64(f, 0, SEEK_END);
      int64_t z = _ftelli64(f);
      rewind(f);
      int ret = -1;
      if (z > 0 && z < 134217728) {
        char *data = malloc((size_t)z);
        if (data && fread(data, 1, (size_t)z, f) == (size_t)z)
          ret = copy(data, (int)z);
        free(data);
      }
      fclose(f);
      return ret;
    }
  } else {
    CreateDirectoryW(L"backups", NULL);
    GUID id;
    if (FAILED(CoCreateGuid(&id)))
      return -1;
    wchar_t tag[64];
    StringFromGUID2(&id, tag, 64);
    swprintf_s(file, 4096, L"%ls\\backups\\%ls-%ls.%ls", home,
               exporting ? L"history" : L"snapshot", tag,
               exporting ? L"json" : L"sqlite");
    if (exporting) {
      HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, NULL);
      if (h == INVALID_HANDLE_VALUE)
        return -1;
      DWORD done = 0;
      int ok = WriteFile(h, arg, (DWORD)n, &done, NULL) && done == n &&
               FlushFileBuffers(h);
      CloseHandle(h);
      return ok ? utf(file) : problem("History write failed");
    }
  }
  char path[16384];
  if (!WideCharToMultiByte(CP_UTF8, 0, file, -1, path, sizeof(path), NULL,
                           NULL))
    return -1;
  sqlite3 *other = NULL;
  if (sqlite3_open_v2(path, &other,
                      restore ? SQLITE_OPEN_READONLY
                              : SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                      NULL) != SQLITE_OK) {
    sqlite3_close(other);
    return problem("Could not open backup");
  }
  sqlite3_exec(other, "PRAGMA trusted_schema=OFF", NULL, NULL, NULL);
  if (restore)
    clear_plans();
  int ok = restore ? (valid(other) && duplicate(db, other))
                   : (duplicate(other, db) && valid(other));
  sqlite3_close(other);
  return ok ? utf(file)
            : problem("Backup verification failed. Check schema, records and "
                      "references.");
}
static int platform(const char *op, const char *a, size_t n, const char *b,
                    size_t m);
int qh_system(const char *key, size_t kn, const char *a, size_t n,
              const char *b, size_t m) {
  char op[40] = {0};
  if (kn >= sizeof(op))
    return -1;
  memcpy(op, key, kn);
  if (!strcmp(op, "clone")) {
    sqlite3 *tmp = NULL;
    if (sqlite3_open(":memory:", &tmp) != SQLITE_OK || !duplicate(tmp, db)) {
      sqlite3_close(tmp);
      return -1;
    }
    sqlite3_close(db);
    db = tmp;
    return 0;
  }
  if (!strcmp(op, "own")) {
    if (!guest || own())
      return problem("Profile in use. Quit QuestHUD Blood first.");
    sqlite3_close(db);
    db = NULL;
    if (sqlite3_open_v2("questhud.sqlite", &db, SQLITE_OPEN_READWRITE, NULL) !=
            SQLITE_OK ||
        !valid(db))
      return problem("Profile verification failed");
    return sqlite3_exec(db, "PRAGMA synchronous=FULL; PRAGMA foreign_keys=ON",
                        NULL, NULL, NULL) == SQLITE_OK
               ? 0
               : -1;
  }
  if (!strcmp(op, "local")) {
    char x[40] = {0};
    if (n >= sizeof(x))
      return -1;
    memcpy(x, a, n);
    ULARGE_INTEGER ft;
    ft.QuadPart = (_strtoi64(x, NULL, 10) + 11644473600000LL) * 10000ULL;
    FILETIME f = {ft.LowPart, ft.HighPart};
    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&f, &utc) ||
        !SystemTimeToTzSpecificLocalTime(NULL, &utc, &local) ||
        !SystemTimeToFileTime(&local, &f))
      return -1;
    ft.LowPart = f.dwLowDateTime;
    ft.HighPart = f.dwHighDateTime;
    int len =
        sprintf_s(x, sizeof(x), "%lld",
                  ((int64_t)ft.QuadPart - 116444736000000000LL) / 10000000);
    return copy(x, len);
  }
  if (!strcmp(op, "backup") || !strcmp(op, "restore") ||
      !strcmp(op, "import") || !strcmp(op, "export"))
    return archive_file(op, a, n);
  return platform(op, a, n, b, m);
}
