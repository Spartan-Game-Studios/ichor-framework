// Windows: WinHTTP, and the common dialogs.
#include "ichor_files.h"
#include <commdlg.h>
#include <objbase.h>
#include <wchar.h>
#include <winhttp.h>

typedef struct Job {
    IchorAnswer *answer;
    wchar_t *method, *url, *headers;
    uint8_t *body;
    size_t body_len;
} Job;

static wchar_t *wide(const uint8_t *at, size_t len) {
    int n = len ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)at, (int)len, NULL, 0) : 0;
    if (len && n <= 0) return NULL;
    wchar_t *w = calloc((size_t)n + 1, sizeof *w);
    if (w && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)at, (int)len, w, n);
    return w;
}

static char *narrow(const wchar_t *w, int len) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, len, NULL, 0, NULL, NULL);
    char *s = calloc((size_t)n + 1, 1);
    if (s && n) WideCharToMultiByte(CP_UTF8, 0, w, len, s, n, NULL, NULL);
    return s;
}

static void fail_last(IchorAnswer *a) {
    DWORD code = GetLastError();
    wchar_t *text = NULL;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             GetModuleHandleW(L"winhttp.dll"), code, 0, (LPWSTR)&text, 0, NULL);
    while (n && (text[n - 1] == L'\r' || text[n - 1] == L'\n' || text[n - 1] == L' ')) n--;
    char *said = n ? narrow(text, (int)n) : NULL;
    char number[48];
    snprintf(number, sizeof number, "the request failed (%lu)", (unsigned long)code);
    ichor_fail(a, said && said[0] ? said : number);
    free(said);
    if (text) LocalFree(text);
}

static void read_headers(IchorAnswer *a, HINTERNET r) {
    DWORD size = 0;
    WinHttpQueryHeaders(r, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, NULL, &size, WINHTTP_NO_HEADER_INDEX);
    wchar_t *raw = size ? calloc(1, size + sizeof *raw) : NULL;
    if (!raw || !WinHttpQueryHeaders(r, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, raw, &size, WINHTTP_NO_HEADER_INDEX)) { free(raw); return; }
    char *all = narrow(raw, -1);
    free(raw);
    // The first line is the status.
    for (char *at = all ? strstr(all, "\r\n") : NULL; at;) {
        at += 2;
        char *end = strstr(at, "\r\n");
        size_t n = end ? (size_t)(end - at) : strlen(at);
        if (n) { (void)ichor_add(&a->headers, at, n); (void)ichor_add(&a->headers, "\n", 1); }
        at = end;
    }
    free(all);
}

static void request(Job *j) {
    IchorAnswer *a = j->answer;
    wchar_t host[256];
    URL_COMPONENTS u = {.dwStructSize = sizeof u, .lpszHostName = host, .dwHostNameLength = 256, .dwUrlPathLength = (DWORD)-1, .dwExtraInfoLength = (DWORD)-1};
    if (!WinHttpCrackUrl(j->url, 0, 0, &u)) { ichor_fail(a, "the address is not valid"); return; }
    // The path and what follows, up to a fragment, which stays here.
    wchar_t *path = u.lpszUrlPath ? u.lpszUrlPath : L"/";
    wchar_t *hash = wcschr(path, L'#');
    if (hash) *hash = 0;
    HINTERNET s = WinHttpOpen(L"" ICHOR_AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : NULL;
    HINTERNET r = c ? WinHttpOpenRequest(c, j->method, path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         WINHTTP_FLAG_ESCAPE_DISABLE | (u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)) : NULL;
    bool ok = r != NULL;
    if (ok) {
        int ms = ICHOR_SECONDS * 1000;
        WinHttpSetTimeouts(r, ms, ms, ms, ms);
        DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
        ok = WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
        DWORD unpack = WINHTTP_DECOMPRESSION_FLAG_ALL;
        WinHttpSetOption(r, WINHTTP_OPTION_DECOMPRESSION, &unpack, sizeof unpack);
    }
    if (ok && j->headers[0]) ok = WinHttpAddRequestHeaders(r, j->headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    ok = ok && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, j->body, (DWORD)j->body_len, (DWORD)j->body_len, 0) && WinHttpReceiveResponse(r, NULL);
    DWORD status = 0, size = sizeof status;
    ok = ok && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (!ok) fail_last(a);
    else {
        a->status = status;
        read_headers(a, r);
        static _Thread_local uint8_t part[16384];
        for (;;) {
            DWORD got = 0;
            if (!WinHttpReadData(r, part, sizeof part, &got)) { fail_last(a); break; }
            if (!got) break;
            if (!ichor_add(&a->body, part, got)) { ichor_fail(a, ICHOR_TOO_LARGE); break; }
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
}

static void drop(Job *j) {
    free(j->method);
    free(j->url);
    free(j->headers);
    free(j->body);
    free(j);
}

static DWORD WINAPI work(void *arg) {
    Job *j = arg;
    IchorAnswer *a = j->answer;
    request(j);
    drop(j);
    ichor_answer(a);
    return 0;
}

void ichor_net_start(uint64_t owner, uint64_t id, const uint8_t *method, size_t method_len, const uint8_t *url, size_t url_len,
                     const uint8_t *headers, size_t headers_len, const uint8_t *body, size_t body_len) {
    IchorAnswer *a = ichor_new_answer(owner, id);
    if (!a) return;
    Job *j = calloc(1, sizeof *j);
    if (!j) { ichor_fail(a, "no memory"); ichor_answer(a); return; }
    j->answer = a;
    j->method = wide(method, method_len);
    j->url = wide(url, url_len);
    IchorBytes lines = {0};
    const char *at = (const char *)headers, *end = at + headers_len, *name, *value;
    size_t name_len, value_len;
    while (headers_len && ichor_line(&at, end, &name, &name_len, &value, &value_len)) {
        (void)(ichor_add(&lines, name, name_len) && ichor_add(&lines, ": ", 2) && ichor_add(&lines, value, value_len) && ichor_add(&lines, "\r\n", 2));
    }
    j->headers = wide(lines.at, lines.len);
    free(lines.at);
    j->body = body_len ? (uint8_t *)ichor_text(body, body_len) : NULL;
    j->body_len = body_len;
    bool ok = j->method && j->url && j->headers && (j->body || !body_len) && body_len <= ICHOR_MOST_BYTES;
    HANDLE thread = ok ? CreateThread(NULL, 0, work, j, 0, NULL) : NULL;
    if (thread) { CloseHandle(thread); return; }
    drop(j);
    ichor_fail(a, "the request could not be started");
    ichor_answer(a);
}

// Beside the program, or in the folder that it runs in.
static bool asset(const uint8_t *file, size_t len, wchar_t out[1024]) {
    wchar_t *name = wide(file, len);
    if (!name) return false;
    DWORD n = GetModuleFileNameW(NULL, out, 1024);
    wchar_t *slash = n && n < 1024 ? wcsrchr(out, L'\\') : NULL;
    bool found = false;
    if (slash && (size_t)(slash - out) + wcslen(name) + 2 < 1024) {
        wcscpy(slash + 1, name);
        found = GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES;
    }
    if (!found) {
        n = GetFullPathNameW(name, 1024, out, NULL);
        found = n && n < 1024;
    }
    free(name);
    return found;
}

uint64_t ichor_asset_path(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    wchar_t path[1024];
    char *s = asset(file, len, path) ? narrow(path, -1) : NULL;
    uint64_t n = s ? ichor_give(s, out, cap) : 0;
    free(s);
    return n;
}

uint64_t ichor_asset_read(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    wchar_t path[1024];
    return asset(file, len, path) ? ichor_read(_wfopen(path, L"rb"), out, cap) : 0;
}

static bool ichor_data_folder(const char *app, char out[ICHOR_PATH]) {
    wchar_t base[1024];
    DWORD got = GetEnvironmentVariableW(L"APPDATA", base, 1024);
    char *s = got && got < 1024 ? narrow(base, -1) : NULL;
    int n = s && s[0] ? snprintf(out, ICHOR_PATH, "%s/%s", s, app) : -1;
    free(s);
    for (char *c = out; n > 0 && n < ICHOR_PATH && *c; c++) if (*c == '\\') *c = '/';
    return n > 0 && n < ICHOR_PATH;
}

typedef struct Dialog {
    IchorAnswer *answer;
    HWND owner;
    int op;
    wchar_t *name;
    uint8_t *body;
    size_t len;
} Dialog;

enum { FILE_CHARS = 32768, FILTER_CHARS = 2048 };

// "*.txt;*.md" twice, as what is shown and what is meant, each with a zero at its end.
static void filter_of(const wchar_t *extensions, wchar_t out[FILTER_CHARS]) {
    size_t n = 0;
    for (int twice = 0; twice < 2; twice++) {
        bool first = true;
        for (const wchar_t *at = extensions; *at;) {
            size_t len = wcscspn(at, L"\n");
            if (n + len + 8 > FILTER_CHARS / 2 * (size_t)(twice + 1)) break;
            if (!first) out[n++] = L';';
            first = false;
            out[n++] = L'*';
            out[n++] = L'.';
            wmemcpy(out + n, at, len);
            n += len;
            at += len + (at[len] != 0);
        }
        out[n++] = 0;
    }
    out[n] = 0;
}

static DWORD WINAPI ask(void *arg) {
    Dialog *d = arg;
    IchorAnswer *a = d->answer;
    // The dialog shows things of the shell, which want this.
    bool com = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    wchar_t *file = calloc(FILE_CHARS, sizeof *file), *filter = calloc(FILTER_CHARS, sizeof *filter);
    if (!file || !filter) ichor_failed(a, "no memory for the dialog");
    else {
        OPENFILENAMEW o = {.lStructSize = sizeof o, .hwndOwner = d->owner, .lpstrFile = file, .nMaxFile = FILE_CHARS, .Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_HIDEREADONLY};
        BOOL ok;
        if (d->op == ICHOR_OPEN) {
            if (d->name[0]) { filter_of(d->name, filter); o.lpstrFilter = filter; }
            o.Flags |= OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            ok = GetOpenFileNameW(&o);
        } else {
            wcsncpy(file, d->name, FILE_CHARS - 1);
            // Windows hides the end of the name, and would leave it out of the file without these.
            const wchar_t *dot = wcsrchr(d->name, L'.');
            if (dot && dot[1] && wcslen(dot) < 64) {
                filter_of(dot + 1, filter);
                wchar_t *end = filter;
                while (*end) end += wcslen(end) + 1;
                wmemcpy(end, L"*.*\0*.*\0", 9);
                o.lpstrFilter = filter;
                o.lpstrDefExt = dot + 1;
            }
            o.Flags |= OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            ok = GetSaveFileNameW(&o);
        }
        char *path = ok ? narrow(file, -1) : NULL;
        if (path) ichor_picked(a, d->op, path, d->body, d->len);
        else if (ok || CommDlgExtendedError()) ichor_failed(a, "the file dialog did not open");
        else ichor_done(a, ICHOR_CANCELLED);
        free(path);
    }
    free(file);
    free(filter);
    if (com) CoUninitialize();
    free(d->name);
    free(d->body);
    free(d);
    return 0;
}

static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len) {
    Dialog *d = calloc(1, sizeof *d);
    if (d) {
        *d = (Dialog){a, GetActiveWindow(), op, wide((const uint8_t *)name, strlen(name)), len ? (uint8_t *)ichor_text(body, len) : NULL, len};
        // On a thread of its own, so that the app goes on drawing.
        HANDLE thread = d->name && (d->body || !len) ? CreateThread(NULL, 0, ask, d, 0, NULL) : NULL;
        if (thread) { CloseHandle(thread); return; }
        free(d->name);
        free(d->body);
        free(d);
    }
    ichor_failed(a, "no memory for the dialog");
}
