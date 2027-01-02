// The files of an app, in a folder of its own, and the start of the system's dialogs.
//
// An answer goes into the same list as those of requests, with the name as its headers, and 200,
// 204 (the person closed the dialog) or 404 (no such file) as its status. Ichor has checked the
// names: no part of one is empty or starts with a dot, and none has a character that Windows refuses.
#pragma once

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include "ichor_native.h"
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>
#endif

enum { ICHOR_READ = 1, ICHOR_WRITE, ICHOR_REMOVE, ICHOR_LIST, ICHOR_OPEN, ICHOR_SAVE };
enum { ICHOR_DONE = 200, ICHOR_CANCELLED = 204, ICHOR_MISSING = 404, ICHOR_PATH = 4096 };
#define ICHOR_FILE_TOO_LARGE "the file is larger than 64 MB"

// Each system has these two. The first writes where the files of `app` are, without a / at the end.
// The second shows a dialog and answers later, from any thread. `name` is the extensions, one on a
// line, or the name to offer.
static bool ichor_data_folder(const char *app, char out[ICHOR_PATH]);
static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len);

static void ichor_done(IchorAnswer *a, uint32_t status) {
    a->status = status;
    ichor_answer(a);
}

static void ichor_failed(IchorAnswer *a, const char *why) {
    ichor_fail(a, why && *why ? why : "the file could not be used");
    ichor_answer(a);
}

#ifdef _WIN32
static wchar_t *wide(const uint8_t *at, size_t len);
static char *narrow(const wchar_t *w, int len);

static FILE *ichor_fopen(const char *path, bool write) {
    wchar_t *w = wide((const uint8_t *)path, strlen(path));
    FILE *f = w ? _wfopen(w, write ? L"wb" : L"rb") : NULL;
    free(w);
    return f;
}
static bool ichor_make_folder(const char *path) {
    wchar_t *w = wide((const uint8_t *)path, strlen(path));
    bool ok = w && (_wmkdir(w) == 0 || errno == EEXIST);
    free(w);
    return ok;
}
static bool ichor_unlink(const char *path) {
    wchar_t *w = wide((const uint8_t *)path, strlen(path));
    bool ok = w && _wremove(w) == 0;
    free(w);
    return ok;
}
static bool ichor_is_folder(const char *path) {
    wchar_t *w = wide((const uint8_t *)path, strlen(path));
    DWORD about = w ? GetFileAttributesW(w) : INVALID_FILE_ATTRIBUTES;
    free(w);
    return about != INVALID_FILE_ATTRIBUTES && (about & FILE_ATTRIBUTE_DIRECTORY);
}
static bool ichor_replace(const char *from, const char *to) {
    wchar_t *f = wide((const uint8_t *)from, strlen(from)), *t = wide((const uint8_t *)to, strlen(to));
    bool ok = f && t && MoveFileExW(f, t, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) errno = GetLastError() == ERROR_DISK_FULL ? ENOSPC : EACCES;
    free(f);
    free(t);
    return ok;
}
static bool ichor_to_disk(FILE *f) { return _commit(_fileno(f)) == 0; }
static void ichor_private(FILE *f) { (void)f; } // The folder is private already.
static unsigned long ichor_process(void) { return GetCurrentProcessId(); }
#else
static FILE *ichor_fopen(const char *path, bool write) {
    int fd = open(path, write ? O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC : O_RDONLY | O_CLOEXEC, 0666);
    FILE *f = fd >= 0 ? fdopen(fd, write ? "wb" : "rb") : NULL;
    if (fd >= 0 && !f) close(fd);
    return f;
}
static bool ichor_make_folder(const char *path) { return mkdir(path, 0700) == 0 || errno == EEXIST; }
static bool ichor_unlink(const char *path) { return unlink(path) == 0; }
static bool ichor_is_folder(const char *path) {
    struct stat s;
    return stat(path, &s) == 0 && S_ISDIR(s.st_mode);
}
static bool ichor_replace(const char *from, const char *to) { return rename(from, to) == 0; }
static bool ichor_to_disk(FILE *f) { return fsync(fileno(f)) == 0; }
// Only this person may read what the app keeps.
static void ichor_private(FILE *f) { (void)fchmod(fileno(f), 0600); }
static unsigned long ichor_process(void) { return (unsigned long)getpid(); }
#endif

// Makes the folders that `path` is in. Starts at the last one, as it may not look at all of them.
static bool ichor_make_parents(const char *path) {
    const char *slash = strrchr(path, '/');
    if (!slash || slash == path) return true;
    char parent[ICHOR_PATH];
    size_t n = (size_t)(slash - path);
    if (n >= sizeof parent) { errno = ENAMETOOLONG; return false; }
    memcpy(parent, path, n);
    parent[n] = 0;
    return ichor_is_folder(parent) || (ichor_make_parents(parent) && ichor_make_folder(parent));
}

// Writes next to the file and then puts it in its place, so that nobody finds half of one.
static bool ichor_write(const char *path, const uint8_t *body, size_t len) {
    static uint64_t turns;
    ichor_enter();
    uint64_t turn = ++turns;
    ichor_leave();
    const char *slash = strrchr(path, '/');
    char part[ICHOR_PATH];
    int n = snprintf(part, sizeof part, "%.*s.ichor-%lu-%llu", slash ? (int)(slash - path + 1) : 0, path, ichor_process(), (unsigned long long)turn);
    if (n < 0 || n >= (int)sizeof part) { errno = ENAMETOOLONG; return false; }
    FILE *f = ichor_fopen(part, true);
    if (!f) return false;
    ichor_private(f);
    bool ok = (!len || fwrite(body, 1, len, f) == len) && fflush(f) == 0 && ichor_to_disk(f);
    int why = errno;
    if (fclose(f) != 0 && ok) { ok = false; why = errno; }
    if (ok && !(ok = ichor_replace(part, path))) why = errno;
    if (!ok) { ichor_unlink(part); errno = why; }
    return ok;
}

// Adds all of the file to the answer's body.
static bool ichor_read_all(IchorAnswer *a, FILE *f) {
    uint8_t *part = malloc(65536);
    bool ok = part != NULL;
    size_t n;
    while (ok && (n = fread(part, 1, 65536, f)) > 0) {
        if (!ichor_add(&a->body, part, n)) { ichor_fail(a, ICHOR_FILE_TOO_LARGE); ok = false; }
    }
    if (ok && ferror(f)) { ichor_fail(a, strerror(errno)); ok = false; }
    if (!part) ichor_fail(a, "no memory");
    free(part);
    return ok;
}

static void ichor_list_one(IchorAnswer *a, const char *name, bool folder) {
    // What starts with a dot is not one of the app's, and a name with a new line never was.
    if (name[0] == '.' || strchr(name, '\n')) return;
    (void)(ichor_add(&a->body, name, strlen(name)) && (!folder || ichor_add(&a->body, "/", 1)) && ichor_add(&a->body, "\n", 1));
}

static void ichor_list(IchorAnswer *a, const char *path) {
#ifdef _WIN32
    char all[ICHOR_PATH + 2];
    snprintf(all, sizeof all, "%s/*", path);
    wchar_t *w = wide((const uint8_t *)all, strlen(all));
    WIN32_FIND_DATAW found;
    HANDLE h = w ? FindFirstFileW(w, &found) : INVALID_HANDLE_VALUE;
    free(w);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char *name = narrow(found.cFileName, -1);
        if (name) ichor_list_one(a, name, found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
        free(name);
    } while (FindNextFileW(h, &found));
    FindClose(h);
#else
    DIR *d = opendir(path);
    if (!d) {
        if (errno != ENOENT && errno != ENOTDIR) ichor_fail(a, strerror(errno));
        return;
    }
    for (struct dirent *e; (e = readdir(d));) {
        char one[ICHOR_PATH];
        int n = snprintf(one, sizeof one, "%s/%s", path, e->d_name);
        ichor_list_one(a, e->d_name, n > 0 && n < (int)sizeof one && ichor_is_folder(one));
    }
    closedir(d);
#endif
}

// Files are done before this returns, so that they happen in the order of the calls.
ICHOR_EXPORT void ichor_file_start(uint64_t owner, uint64_t id, uint32_t op, const uint8_t *app, size_t app_len, const uint8_t *name, size_t name_len,
                                   const uint8_t *body, size_t body_len) {
    IchorAnswer *a = ichor_new_answer(owner, id);
    if (!a) return;
    char *which = ichor_text(app, app_len), *called = ichor_text(name, name_len);
    char folder[ICHOR_PATH], path[ICHOR_PATH];
    if (!which || !called) ichor_failed(a, "no memory");
    else if (op == ICHOR_OPEN || op == ICHOR_SAVE) ichor_dialog(a, (int)op, called, body, body_len);
    else if (!ichor_data_folder(which, folder)) ichor_failed(a, "there is no folder for the app's files");
    else {
        int n = snprintf(path, sizeof path, called[0] ? "%s/%s" : "%s", folder, called);
        (void)ichor_add(&a->headers, called, strlen(called));
        if (n < 0 || n >= (int)sizeof path) ichor_failed(a, "the name is too long");
        else if (op == ICHOR_LIST) { ichor_list(a, path); ichor_done(a, ICHOR_DONE); }
        else if (ichor_is_folder(path)) ichor_failed(a, "that is a folder");
        else if (op == ICHOR_READ) {
            FILE *f = ichor_fopen(path, false);
            if (f) { (void)ichor_read_all(a, f); fclose(f); ichor_done(a, ICHOR_DONE); }
            else if (errno == ENOENT || errno == ENOTDIR) ichor_done(a, ICHOR_MISSING);
            else ichor_failed(a, strerror(errno));
        } else if (op == ICHOR_WRITE) {
            if (ichor_make_parents(path) && ichor_write(path, body, body_len)) ichor_done(a, ICHOR_DONE);
            else ichor_failed(a, strerror(errno));
        } else if (op == ICHOR_REMOVE) {
            if (ichor_unlink(path)) ichor_done(a, ICHOR_DONE);
            else if (errno == ENOENT || errno == ENOTDIR) ichor_done(a, ICHOR_MISSING);
            else ichor_failed(a, strerror(errno));
        } else ichor_failed(a, "there is no such call");
    }
    free(which);
    free(called);
}

// The last part of a path.
[[maybe_unused]] static const char *ichor_leaf(const char *path) {
    const char *leaf = path;
    for (const char *c = path; *c; c++) if (*c == '/' || *c == '\\') leaf = c + 1;
    return leaf;
}

// Ends a dialog in which the person picked `path`.
[[maybe_unused]] static void ichor_picked(IchorAnswer *a, int op, const char *path, const uint8_t *body, size_t len) {
    const char *leaf = ichor_leaf(path);
    (void)ichor_add(&a->headers, leaf, strlen(leaf));
    if (op == ICHOR_OPEN) {
        FILE *f = ichor_fopen(path, false);
        if (!f) { ichor_failed(a, strerror(errno)); return; }
        (void)ichor_read_all(a, f);
        fclose(f);
        ichor_done(a, ICHOR_DONE);
        return;
    }
    // Straight into the file: the dialog gives leave for that one and maybe not for its folder.
    FILE *f = ichor_fopen(path, true);
    bool ok = f && (!len || fwrite(body, 1, len, f) == len) && fflush(f) == 0;
    int why = errno;
    if (f && fclose(f) != 0 && ok) { ok = false; why = errno; }
    if (ok) ichor_done(a, ICHOR_DONE);
    else ichor_failed(a, strerror(why));
}
