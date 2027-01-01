#include <ctype.h>
#include <wincred.h>
#include <winhttp.h>
typedef unsigned char byte_t;
typedef unsigned long long length_t;
static HMODULE sodium;
static int (*init_sodium)(void);
static char *(*encode64)(char *, size_t, const byte_t *, size_t, int);
static int (*decode64)(byte_t *, size_t, const char *, size_t, const char *,
                       size_t *, const char **, int);
static void (*random_bytes)(void *, size_t);
static int (*seal)(byte_t *, length_t *, const byte_t *, length_t,
                   const byte_t *, length_t, const byte_t *, const byte_t *,
                   const byte_t *);
static int (*unseal)(byte_t *, length_t *, byte_t *, const byte_t *, length_t,
                     const byte_t *, length_t, const byte_t *, const byte_t *);
static int (*digest)(byte_t *, const byte_t *, length_t);
static int sodium_ready(void) {
  if (sodium)
    return 1;
  wchar_t path[4096];
  if (GetModuleFileNameW(NULL, path, 4096) >= 4000)
    return 0;
  wcscpy(wcsrchr(path, L'\\') + 1, L"libsodium.dll");
  HMODULE h = LoadLibraryExW(path, NULL,
                             LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!h)
    return 0;
#define RESOLVE(p, name)                                                       \
  if (!(p = (void *)GetProcAddress(h, name))) {                                \
    FreeLibrary(h);                                                            \
    return 0;                                                                  \
  }
  RESOLVE(init_sodium, "sodium_init")
  RESOLVE(encode64, "sodium_bin2base64")
  RESOLVE(decode64, "sodium_base642bin")
  RESOLVE(random_bytes, "randombytes_buf")
  RESOLVE(seal, "crypto_aead_xchacha20poly1305_ietf_encrypt")
  RESOLVE(unseal, "crypto_aead_xchacha20poly1305_ietf_decrypt")
  RESOLVE(digest, "crypto_hash_sha256")
#undef RESOLVE
  if (init_sodium() < 0) {
    FreeLibrary(h);
    return 0;
  }
  sodium = h;
  return 1;
}
static int encode(const byte_t *raw, size_t size) {
  size_t max = 4 * size / 3 + 8;
  char *out = malloc(max);
  if (!out)
    return -1;
  int ret = encode64(out, max, raw, size, 7) ? copy(out, (int)strlen(out)) : -1;
  SecureZeroMemory(out, max);
  free(out);
  return ret;
}
static int vault(const char *op, const char *a, size_t n, const char *b,
                 size_t m) {
  if (!sodium_ready())
    return problem("Missing libsodium.dll");
  if (!strcmp(op, "sha256")) {
    byte_t hash[32];
    char hex[65];
    if (digest(hash, (const byte_t *)a, n))
      return -1;
    for (int i = 0; i < 32; i++)
      sprintf(hex + 2 * i, "%02x", hash[i]);
    return copy(hex, 64);
  }
  byte_t key[32] = {0};
  size_t size = 0;
  if (!strcmp(op, "generate")) {
    random_bytes(key, 32);
    int r = encode(key, 32);
    SecureZeroMemory(key, 32);
    return r;
  }
  // First 43 ASCII characters are the recovery key, followed by the
  // owner:version AAD.
  if (n < 43 || decode64(key, 32, a, 43, NULL, &size, NULL, 7) || size != 32)
    return problem("Expected a 32-byte recovery key");
  if (!strcmp(op, "checkkey")) {
    SecureZeroMemory(key, 32);
    return n == 43 ? 0 : -1;
  }
  if (m > 8388608)
    return problem("Vault size limit exceeded");
  const byte_t *aad = (const byte_t *)a + 43;
  byte_t *tmp = malloc(m + 40);
  if (!tmp)
    return -1;
  length_t bytes = 0;
  int ret = -1;
  if (!strcmp(op, "seal")) {
    random_bytes(tmp, 24);
    if (!seal(tmp + 24, &bytes, (const byte_t *)b, m, aad, n - 43, NULL, tmp,
              key))
      ret = encode(tmp, bytes + 24);
  } else {
    byte_t *plain = malloc(m + 1);
    if (plain && !decode64(tmp, m, b, m, NULL, &size, NULL, 7) && size >= 40 &&
        !unseal(plain, &bytes, NULL, tmp + 24, size - 24, aad, n - 43, tmp,
                key))
      ret = copy((const char *)plain, (int)bytes);
    else
      problem("Recovery key mismatch or modified vault. No data replaced.");
    if (plain)
      SecureZeroMemory(plain, m + 1);
    free(plain);
  }
  SecureZeroMemory(key, 32);
  free(tmp);
  return ret;
}
static char fake_secret[4096];
static int secret(const char *op, const char *value, size_t n) {
  wchar_t title[] = L"local.questhud.blood.preview/encrypted-sync";
  if (testing) {
    if (!strcmp(op, "secret"))
      return copy(fake_secret, (int)strlen(fake_secret));
    if (n >= sizeof(fake_secret))
      return -1;
    if (n)
      memcpy(fake_secret, value, n);
    fake_secret[n] = 0;
    return 0;
  }
  if (!strcmp(op, "forget"))
    return CredDeleteW(title, CRED_TYPE_GENERIC, 0) ||
                   GetLastError() == ERROR_NOT_FOUND
               ? 0
               : problem("Cannot disconnect");
  if (!strcmp(op, "remember")) {
    CREDENTIALW c = {0};
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = title;
    c.Persist = CRED_PERSIST_LOCAL_MACHINE;
    c.CredentialBlob = (BYTE *)value;
    c.CredentialBlobSize = (DWORD)n;
    c.UserName = L"encrypted-sync";
    return CredWriteW(&c, 0) ? 0 : problem("Cannot save preview credentials");
  }
  PCREDENTIALW c = NULL;
  if (!CredReadW(title, CRED_TYPE_GENERIC, 0, &c))
    return GetLastError() == ERROR_NOT_FOUND
               ? 0
               : problem("Cannot read preview credentials");
  int ret = copy((char *)c->CredentialBlob, c->CredentialBlobSize);
  CredFree(c);
  return ret;
}
typedef struct {
  wchar_t server[80], path[200], headers[10000], verb[10];
  const char *body;
  DWORD bytes;
  char *out;
  DWORD len, status;
} Request;
static DWORD WINAPI perform(void *v) {
  Request *q = v;
  HINTERNET agent =
                WinHttpOpen(L"QuestHUD-Blood/0.4.4",
                            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0),
            conn = NULL, h = NULL;
  if (!agent)
    return 1;
  WinHttpSetTimeouts(agent, 5000, 5000, 12000, 15000);
  conn = WinHttpConnect(agent, q->server, 443, 0);
  if (conn)
    h = WinHttpOpenRequest(conn, q->verb, q->path, NULL, NULL, NULL,
                           WINHTTP_FLAG_SECURE);
  DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER, sz = sizeof(q->status);
  if (h &&
      WinHttpSetOption(h, WINHTTP_OPTION_REDIRECT_POLICY, &policy,
                       sizeof(policy)) &&
      WinHttpSendRequest(h, q->headers, (DWORD)-1, (LPVOID)q->body, q->bytes,
                         q->bytes, 0) &&
      WinHttpReceiveResponse(h, NULL) &&
      WinHttpQueryHeaders(h,
                          WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          NULL, &q->status, &sz, NULL) &&
      q->status >= 200 && q->status < 300) {
    DWORD got = 0, total = 0;
    q->out = malloc(8400001);
    while (q->out && total < 8400001 &&
           WinHttpReadData(h, q->out + total, 8400001 - total, &got)) {
      if (!got) {
        q->len = total;
        break;
      }
      total += got;
    }
  }
  if (h)
    WinHttpCloseHandle(h);
  if (conn)
    WinHttpCloseHandle(conn);
  WinHttpCloseHandle(agent);
  return 0;
}
static int http(const char *meta, size_t n, const char *body, size_t m) {

  Request q = {0};
  q.body = m ? body : NULL;
  q.bytes = (DWORD)m;
  sqlite3_stmt *s = NULL;
  if (sqlite3_prepare_v2(db,
                         "SELECT "
                         "?1->>'project',?1->>'public',coalesce(?1->>'access','"
                         "'),?1->>'route',?1->>'version'",
                         -1, &s, NULL) != SQLITE_OK)
    return -1;
  sqlite3_bind_text(s, 1, meta, (int)n, SQLITE_STATIC);
  int ok = 0;
  if (sqlite3_step(s) == SQLITE_ROW) {
    const wchar_t *project = sqlite3_column_text16(s, 0),
                  *pub = sqlite3_column_text16(s, 1),
                  *token = sqlite3_column_text16(s, 2),
                  *route = sqlite3_column_text16(s, 3);
    long long version = sqlite3_column_int64(s, 4);
    if (project && pub && token && route && wcslen(project) == 20 &&
        wcsspn(project, L"abcdefghijklmnopqrstuvwxyz0123456789") == 20 &&
        wcslen(pub) < 512 && wcslen(token) < 8192 && !wcspbrk(pub, L"\r\n") &&
        !wcspbrk(token, L"\r\n")) {
      swprintf_s(q.server, 80, L"%ls.supabase.co", project);
      swprintf_s(q.headers, 10000,
                 L"Content-Type: application/json\r\nPrefer: "
                 L"return=representation\r\napikey: %ls\r\n%ls%ls\r\n",
                 pub, *token ? L"Authorization: Bearer " : L"", token);
      ok = 1;
      if (!wcscmp(route, L"password") || !wcscmp(route, L"refresh_token")) {
        wcscpy(q.verb, L"POST");
        swprintf_s(q.path, 200, L"/auth/v1/token?grant_type=%ls", route);
      } else if (!wcscmp(route, L"read")) {
        wcscpy(q.verb, L"GET");
        wcscpy(q.path, L"/rest/v1/questhud_vault?select=version,ciphertext");
      } else if (!wcscmp(route, L"write") && version >= 0) {
        wcscpy(q.verb, version ? L"PATCH" : L"POST");
        if (version)
          swprintf_s(q.path, 200,
                     L"/rest/v1/questhud_vault?version=eq.%lld&select=version",
                     version);
        else
          wcscpy(q.path, L"/rest/v1/questhud_vault?select=version");
      } else
        ok = 0;
    }
  }
  sqlite3_finalize(s);
  if (!ok)
    return problem("Invalid request configuration");
  if (testing) {
    if (!_wgetenv(L"QH_FAKE_VAULT") ||
        wcscmp(q.server, L"aaaaaaaaaaaaaaaaaaaa.supabase.co"))
      return problem("Network disabled for isolated tests");
    if (wcsstr(q.path, L"/auth/")) {
      const char *res = "{\"access_token\":\"test\",\"refresh_token\":\"test\","
                        "\"user\":{\"id\":\"one\"}}";
      return copy(res, (int)strlen(res));
    }
    if (GetFileAttributesW(L"offline") != INVALID_FILE_ATTRIBUTES)
      return problem("Offline");
    if (!m) {
      FILE *f = fopen("mock.json", "rb");
      if (!f)
        return copy("[]", 2);
      char *data = malloc(8400000);
      if (!data) {
        fclose(f);
        return -1;
      }
      size_t z = fread(data, 1, 8400000, f);
      fclose(f);
      int rc = copy(data, (int)z);
      free(data);
      return rc;
    }
    if (GetFileAttributesW(L"concurrent") != INVALID_FILE_ATTRIBUTES)
      return copy("[]", 2);
    FILE *f = fopen("mock.json", "wb");
    if (!f)
      return -1;
    fputc('[', f);
    fwrite(body, 1, m, f);
    fputc(']', f);
    fclose(f);
    char *raw = malloc(m + 2);
    if (!raw)
      return -1;
    raw[0] = '[';
    memcpy(raw + 1, body, m);
    raw[m + 1] = ']';
    int rc = copy(raw, (int)m + 2);
    free(raw);
    return rc;
  }
  HANDLE job = CreateThread(NULL, 0, perform, &q, 0, NULL);
  if (!job)
    return -1;
  BOOL quit = FALSE;
  while (MsgWaitForMultipleObjects(1, &job, FALSE, INFINITE, QS_ALLINPUT) ==
         WAIT_OBJECT_0 + 1) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) {
        quit = TRUE;
        continue;
      }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  WaitForSingleObject(job, INFINITE);
  CloseHandle(job);
  if (quit)
    PostQuitMessage(0);
  int r = q.len ? copy(q.out, (int)q.len)
                : problem("Sync request failed. Check credentials, network and "
                          "vault size.");
  if (q.out)
    SecureZeroMemory(q.out, q.len);
  free(q.out);
  return r;
}
#include "update.h"
static int platform(const char *op, const char *a, size_t n, const char *b,
                    size_t m) {
  if (!strcmp(op, "update"))
    return updater(a, n);
  if (!strcmp(op, "secret") || !strcmp(op, "remember") || !strcmp(op, "forget"))
    return secret(op, a, n);
  if (!strcmp(op, "http"))
    return http(a, n, b, m);
  if (!strcmp(op, "verify"))
    return valid(db) ? 0 : problem("Database validation failed");
  if (!strcmp(op, "sha256") || !strcmp(op, "generate") ||
      !strcmp(op, "checkkey") || !strcmp(op, "seal") || !strcmp(op, "unseal"))
    return vault(op, a, n, b, m);
  return problem("Unknown platform request");
}
