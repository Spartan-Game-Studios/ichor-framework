// Linux: libcurl, which nearly every desktop has. It is opened when the first request starts, so that
// an app also runs without it and does not need its headers to build. Dialogs are those of the desktop,
// through its portal, and libdbus is opened in the same way.
#define _GNU_SOURCE
#include <dlfcn.h>
#include "ichor_files.h"

// From curl/curl.h, whose numbers never change.
enum {
    OPT_WRITEDATA = 10001, OPT_URL = 10002, OPT_ERRORBUFFER = 10010, OPT_POSTFIELDS = 10015, OPT_USERAGENT = 10018, OPT_HTTPHEADER = 10023,
    OPT_HEADERDATA = 10029, OPT_CUSTOMREQUEST = 10036, OPT_ACCEPT_ENCODING = 10102, OPT_WRITEFUNCTION = 20011, OPT_HEADERFUNCTION = 20079,
    OPT_NOBODY = 44, OPT_FOLLOWLOCATION = 52, OPT_CONNECTTIMEOUT = 78, OPT_NOSIGNAL = 99, OPT_LOW_SPEED_LIMIT = 19, OPT_LOW_SPEED_TIME = 20,
    OPT_PROTOCOLS = 181, OPT_POSTFIELDSIZE_LARGE = 30120, INFO_RESPONSE_CODE = 0x200002,
    HTTP_AND_HTTPS = 3, WRITE_ERROR = 23,
};

static struct {
    int (*global_init)(long);
    void *(*easy_init)(void);
    int (*setopt)(void *, int, ...);
    int (*perform)(void *);
    int (*getinfo)(void *, int, ...);
    void (*cleanup)(void *);
    const char *(*strerror)(int);
    void *(*append)(void *, const char *);
    void (*free_all)(void *);
    bool ok;
} curl;

static void open_curl(void) {
    void *lib = NULL;
    for (const char *const *n = (const char *const[]){"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so", NULL}; *n && !lib; n++) lib = dlopen(*n, RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    *(void **)&curl.global_init = dlsym(lib, "curl_global_init");
    *(void **)&curl.easy_init = dlsym(lib, "curl_easy_init");
    *(void **)&curl.setopt = dlsym(lib, "curl_easy_setopt");
    *(void **)&curl.perform = dlsym(lib, "curl_easy_perform");
    *(void **)&curl.getinfo = dlsym(lib, "curl_easy_getinfo");
    *(void **)&curl.cleanup = dlsym(lib, "curl_easy_cleanup");
    *(void **)&curl.strerror = dlsym(lib, "curl_easy_strerror");
    *(void **)&curl.append = dlsym(lib, "curl_slist_append");
    *(void **)&curl.free_all = dlsym(lib, "curl_slist_free_all");
    curl.ok = curl.global_init && curl.easy_init && curl.setopt && curl.perform && curl.getinfo && curl.cleanup && curl.strerror && curl.append &&
              curl.free_all && curl.global_init(3) == 0;
}

typedef struct Job {
    IchorAnswer *answer;
    char *method, *url;
    void *headers;
    uint8_t *body;
    size_t body_len;
} Job;

static size_t on_body(char *data, size_t size, size_t n, void *answer) {
    return ichor_add(&((IchorAnswer *)answer)->body, data, size * n) ? size * n : 0;
}

static size_t on_header(char *data, size_t size, size_t n, void *answer) {
    IchorAnswer *a = answer;
    size_t len = size * n, end = len;
    // A new status line: what came before was of an interim answer.
    if (len >= 5 && !memcmp(data, "HTTP/", 5)) { a->headers.len = 0; return len; }
    while (end && (data[end - 1] == '\r' || data[end - 1] == '\n')) end--;
    if (!end) return len;
    return ichor_add(&a->headers, data, end) && ichor_add(&a->headers, "\n", 1) ? len : 0;
}

static void *work(void *arg) {
    Job *j = arg;
    IchorAnswer *a = j->answer;
    char why[256] = "";
    void *h = curl.easy_init();
    if (!h) ichor_fail(a, "curl did not start");
    else {
        curl.setopt(h, OPT_URL, j->url);
        curl.setopt(h, OPT_PROTOCOLS, (long)HTTP_AND_HTTPS);
        curl.setopt(h, OPT_FOLLOWLOCATION, 0L);
        curl.setopt(h, OPT_NOSIGNAL, 1L);
        curl.setopt(h, OPT_CONNECTTIMEOUT, (long)ICHOR_SECONDS);
        curl.setopt(h, OPT_LOW_SPEED_LIMIT, 1L);
        curl.setopt(h, OPT_LOW_SPEED_TIME, (long)ICHOR_SECONDS);
        curl.setopt(h, OPT_USERAGENT, ICHOR_AGENT);
        curl.setopt(h, OPT_ACCEPT_ENCODING, "");
        curl.setopt(h, OPT_ERRORBUFFER, why);
        curl.setopt(h, OPT_WRITEFUNCTION, on_body);
        curl.setopt(h, OPT_WRITEDATA, a);
        curl.setopt(h, OPT_HEADERFUNCTION, on_header);
        curl.setopt(h, OPT_HEADERDATA, a);
        if (j->headers) curl.setopt(h, OPT_HTTPHEADER, j->headers);
        // Some servers refuse a POST that does not say its length, also when that is 0.
        if (j->body_len || !strcmp(j->method, "POST") || !strcmp(j->method, "PUT") || !strcmp(j->method, "PATCH")) {
            curl.setopt(h, OPT_POSTFIELDSIZE_LARGE, (int64_t)j->body_len);
            curl.setopt(h, OPT_POSTFIELDS, j->body_len ? (const char *)j->body : "");
        }
        if (!strcmp(j->method, "HEAD")) curl.setopt(h, OPT_NOBODY, 1L);
        curl.setopt(h, OPT_CUSTOMREQUEST, j->method);
        int code = curl.perform(h);
        long status = 0;
        curl.getinfo(h, INFO_RESPONSE_CODE, &status);
        if (code == WRITE_ERROR) ichor_fail(a, ICHOR_TOO_LARGE);
        else if (code) ichor_fail(a, why[0] ? why : curl.strerror(code));
        else a->status = (uint32_t)status;
        curl.cleanup(h);
    }
    if (j->headers) curl.free_all(j->headers);
    free(j->method);
    free(j->url);
    free(j->body);
    free(j);
    ichor_answer(a);
    return NULL;
}

void ichor_net_start(uint64_t owner, uint64_t id, const uint8_t *method, size_t method_len, const uint8_t *url, size_t url_len,
                     const uint8_t *headers, size_t headers_len, const uint8_t *body, size_t body_len) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, open_curl);
    IchorAnswer *a = ichor_new_answer(owner, id);
    if (!a) return;
    if (!curl.ok) { ichor_fail(a, "requests need libcurl, which is not installed"); ichor_answer(a); return; }
    Job *j = calloc(1, sizeof *j);
    if (!j) { ichor_fail(a, "no memory"); ichor_answer(a); return; }
    j->answer = a;
    j->method = ichor_text(method, method_len);
    j->url = ichor_text(url, url_len);
    j->body = body_len ? (uint8_t *)ichor_text(body, body_len) : NULL;
    j->body_len = body_len;
    const char *at = (const char *)headers, *end = at + headers_len, *name, *value;
    size_t name_len, value_len;
    while (headers_len && ichor_line(&at, end, &name, &name_len, &value, &value_len)) {
        size_t size = name_len + value_len + 3;
        char *line = malloc(size);
        if (!line) continue;
        // curl wants "Name;" for a header without a value.
        if (value_len) snprintf(line, size, "%.*s: %.*s", (int)name_len, name, (int)value_len, value);
        else snprintf(line, size, "%.*s;", (int)name_len, name);
        void *more = curl.append(j->headers, line);
        if (more) j->headers = more;
        free(line);
    }
    pthread_t thread;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    bool ok = j->method && j->url && (j->body || !body_len) && pthread_create(&thread, &attr, work, j) == 0;
    pthread_attr_destroy(&attr);
    if (!ok) {
        if (j->headers) curl.free_all(j->headers);
        free(j->method);
        free(j->url);
        free(j->body);
        free(j);
        ichor_fail(a, "no thread for the request");
        ichor_answer(a);
    }
}

// ../share/app beside the program, or the folder that it runs in.
static bool asset(const uint8_t *file, size_t len, char out[PATH_MAX]) {
    char exe[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *slash = strrchr(exe, '/');
        if (slash) {
            *slash = 0;
            if (snprintf(out, PATH_MAX, "%s/../share/app/%.*s", exe, (int)len, (const char *)file) < PATH_MAX && access(out, R_OK) == 0) return true;
        }
    }
    return getcwd(exe, sizeof exe) && snprintf(out, PATH_MAX, "%s/%.*s", exe, (int)len, (const char *)file) < PATH_MAX;
}

uint64_t ichor_asset_path(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    char path[PATH_MAX];
    return asset(file, len, path) ? ichor_give(path, out, cap) : 0;
}

uint64_t ichor_asset_read(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    char path[PATH_MAX];
    return asset(file, len, path) ? ichor_read(fopen(path, "rb"), out, cap) : 0;
}

static bool ichor_data_folder(const char *app, char out[ICHOR_PATH]) {
    const char *base = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    int n = base && base[0] == '/' ? snprintf(out, ICHOR_PATH, "%s/%s", base, app)
          : home && home[0] == '/' ? snprintf(out, ICHOR_PATH, "%s/.local/share/%s", home, app) : -1;
    return n > 0 && n < ICHOR_PATH;
}

// From dbus/dbus.h, whose layout never changes.
typedef struct Iter { void *at[16]; } Iter;
typedef struct Trouble { const char *name, *message; unsigned bits; void *more; } Trouble;

static struct {
    void (*error_init)(Trouble *);
    void (*error_free)(Trouble *);
    void *(*bus_get_private)(int, Trouble *);
    const char *(*unique_name)(void *);
    void (*add_match)(void *, const char *, Trouble *);
    void (*exit_on_disconnect)(void *, unsigned);
    void (*close)(void *);
    void (*unref)(void *);
    unsigned (*read_write)(void *, int);
    void *(*pop)(void *);
    void *(*call)(void *, void *, int, Trouble *);
    void *(*new_call)(const char *, const char *, const char *, const char *);
    void (*message_unref)(void *);
    unsigned (*is_signal)(void *, const char *, const char *);
    unsigned (*has_path)(void *, const char *);
    void (*append)(void *, Iter *);
    unsigned (*basic)(Iter *, int, const void *);
    unsigned (*open)(Iter *, int, const char *, Iter *);
    unsigned (*shut)(Iter *, Iter *);
    unsigned (*init)(void *, Iter *);
    int (*type)(Iter *);
    void (*recurse)(Iter *, Iter *);
    void (*get)(Iter *, void *);
    unsigned (*next)(Iter *);
    bool ok;
} dbus;

static void open_dbus(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    struct { void *to; const char *name; } all[] = {
        {&dbus.error_init, "dbus_error_init"}, {&dbus.error_free, "dbus_error_free"}, {&dbus.bus_get_private, "dbus_bus_get_private"},
        {&dbus.unique_name, "dbus_bus_get_unique_name"}, {&dbus.add_match, "dbus_bus_add_match"},
        {&dbus.exit_on_disconnect, "dbus_connection_set_exit_on_disconnect"}, {&dbus.close, "dbus_connection_close"}, {&dbus.unref, "dbus_connection_unref"},
        {&dbus.read_write, "dbus_connection_read_write"}, {&dbus.pop, "dbus_connection_pop_message"},
        {&dbus.call, "dbus_connection_send_with_reply_and_block"}, {&dbus.new_call, "dbus_message_new_method_call"}, {&dbus.message_unref, "dbus_message_unref"},
        {&dbus.is_signal, "dbus_message_is_signal"}, {&dbus.has_path, "dbus_message_has_path"}, {&dbus.append, "dbus_message_iter_init_append"},
        {&dbus.basic, "dbus_message_iter_append_basic"}, {&dbus.open, "dbus_message_iter_open_container"}, {&dbus.shut, "dbus_message_iter_close_container"},
        {&dbus.init, "dbus_message_iter_init"}, {&dbus.type, "dbus_message_iter_get_arg_type"}, {&dbus.recurse, "dbus_message_iter_recurse"},
        {&dbus.get, "dbus_message_iter_get_basic"}, {&dbus.next, "dbus_message_iter_next"},
    };
    dbus.ok = true;
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        void *f = dlsym(lib, all[i].name);
        memcpy(all[i].to, &f, sizeof f);
        if (!f) dbus.ok = false;
    }
    int (*threads)(void) = NULL;
    *(void **)&threads = dlsym(lib, "dbus_threads_init_default");
    if (!threads || !threads()) dbus.ok = false;
}

typedef struct Dialog {
    IchorAnswer *answer;
    int op;
    char *name;
    uint8_t *body;
    size_t len;
} Dialog;

static void text_option(Iter *options, const char *key, const char *value) {
    Iter pair, v;
    dbus.open(options, 'e', NULL, &pair);
    dbus.basic(&pair, 's', &key);
    dbus.open(&pair, 'v', "s", &v);
    dbus.basic(&v, 's', &value);
    dbus.shut(&pair, &v);
    dbus.shut(options, &pair);
}

// One filter with every extension, in small and in large letters.
static void filter_option(Iter *options, const char *extensions) {
    Iter pair, v, filters, filter, globs, glob;
    const char *key = "filters";
    dbus.open(options, 'e', NULL, &pair);
    dbus.basic(&pair, 's', &key);
    dbus.open(&pair, 'v', "a(sa(us))", &v);
    dbus.open(&v, 'a', "(sa(us))", &filters);
    dbus.open(&filters, 'r', NULL, &filter);
    char title[512] = "";
    for (const char *at = extensions; *at;) {
        size_t n = strcspn(at, "\n"), used = strlen(title);
        if (used + n + 4 < sizeof title) snprintf(title + used, sizeof title - used, "%s*.%.*s", used ? ", " : "", (int)n, at);
        at += n + (at[n] != 0);
    }
    const char *shown = title;
    dbus.basic(&filter, 's', &shown);
    dbus.open(&filter, 'a', "(us)", &globs);
    for (const char *at = extensions; *at;) {
        size_t n = strcspn(at, "\n");
        for (int large = 0; large < 2; large++) {
            char pattern[64];
            snprintf(pattern, sizeof pattern, "*.%.*s", (int)n, at);
            for (char *c = pattern; *c; c++) if (large ? *c >= 'a' && *c <= 'z' : *c >= 'A' && *c <= 'Z') *c ^= 32;
            const char *p = pattern;
            uint32_t kind = 0;
            dbus.open(&globs, 'r', NULL, &glob);
            dbus.basic(&glob, 'u', &kind);
            dbus.basic(&glob, 's', &p);
            dbus.shut(&globs, &glob);
        }
        at += n + (at[n] != 0);
    }
    dbus.shut(&filter, &globs);
    dbus.shut(&filters, &filter);
    dbus.shut(&v, &filters);
    dbus.shut(&pair, &v);
    dbus.shut(options, &pair);
}

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

// The path in `file:///a%20b`.
static bool path_of(const char *uri, char out[ICHOR_PATH]) {
    if (strncmp(uri, "file://", 7)) return false;
    uri = strchr(uri + 7, '/');
    size_t n = 0;
    for (; uri && *uri; n++) {
        if (n + 1 >= ICHOR_PATH) return false;
        int high = uri[0] == '%' ? hex(uri[1]) : -1, low = high >= 0 ? hex(uri[2]) : -1;
        if (high >= 0 && low >= 0) { out[n] = (char)(high * 16 + low); uri += 3; }
        else out[n] = *uri++;
        if (!out[n]) return false;
    }
    out[n] = 0;
    return n > 0;
}

// Reads what the portal says at the end: 0 and the files, or 1 when the person closed it.
static uint32_t read_response(void *m, char path[ICHOR_PATH]) {
    Iter i, results, pair, v, uris;
    uint32_t code = 2;
    if (!dbus.init(m, &i) || dbus.type(&i) != 'u') return 2;
    dbus.get(&i, &code);
    if (code || !dbus.next(&i) || dbus.type(&i) != 'a') return code;
    for (dbus.recurse(&i, &results); dbus.type(&results) == 'e'; dbus.next(&results)) {
        const char *key = "", *uri = "";
        dbus.recurse(&results, &pair);
        dbus.get(&pair, &key);
        if (strcmp(key, "uris") || !dbus.next(&pair) || dbus.type(&pair) != 'v') continue;
        dbus.recurse(&pair, &v);
        if (dbus.type(&v) != 'a') continue;
        dbus.recurse(&v, &uris);
        if (dbus.type(&uris) != 's') continue;
        dbus.get(&uris, &uri);
        return path_of(uri, path) ? 0 : 2;
    }
    return 2;
}

static void *ask(void *arg) {
    Dialog *d = arg;
    IchorAnswer *a = d->answer;
    Trouble why;
    dbus.error_init(&why);
    void *bus = dbus.bus_get_private(0, &why);
    void *reply = NULL;
    if (bus) {
        dbus.exit_on_disconnect(bus, 0);
        // The answer comes as a signal, on a path that is known before, so that it cannot be missed.
        static uint64_t turns;
        ichor_enter();
        uint64_t turn = ++turns;
        ichor_leave();
        char token[32], sender[128], path[256], match[512];
        snprintf(token, sizeof token, "ichor%llu", (unsigned long long)turn);
        snprintf(sender, sizeof sender, "%s", dbus.unique_name(bus) + 1);
        for (char *c = sender; *c; c++) if (*c == '.') *c = '_';
        snprintf(path, sizeof path, "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
        snprintf(match, sizeof match, "type='signal',interface='org.freedesktop.portal.Request',member='Response',path='%s'", path);
        dbus.add_match(bus, match, &why);
        void *m = dbus.new_call("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser",
                                d->op == ICHOR_OPEN ? "OpenFile" : "SaveFile");
        Iter i, options;
        const char *parent = "", *title = d->op == ICHOR_OPEN ? "Open" : "Save";
        dbus.append(m, &i);
        dbus.basic(&i, 's', &parent);
        dbus.basic(&i, 's', &title);
        dbus.open(&i, 'a', "{sv}", &options);
        text_option(&options, "handle_token", token);
        if (d->op == ICHOR_SAVE) text_option(&options, "current_name", d->name);
        else if (d->name[0]) filter_option(&options, d->name);
        dbus.shut(&i, &options);
        reply = dbus.call(bus, m, 30000, &why);
        dbus.message_unref(m);
        uint32_t code = 2;
        char file[ICHOR_PATH];
        bool ended = false;
        while (reply && !ended && dbus.read_write(bus, -1)) {
            for (void *s; !ended && (s = dbus.pop(bus));) {
                if (dbus.is_signal(s, "org.freedesktop.portal.Request", "Response") && dbus.has_path(s, path)) {
                    code = read_response(s, file);
                    ended = true;
                }
                dbus.message_unref(s);
            }
        }
        if (reply) {
            dbus.message_unref(reply);
            if (ended && code == 0) ichor_picked(a, d->op, file, d->body, d->len);
            else if (ended && code == 1) ichor_done(a, ICHOR_CANCELLED);
            else ichor_failed(a, "the desktop's file dialog ended without an answer");
        }
        dbus.close(bus);
        dbus.unref(bus);
    }
    if (!reply) ichor_failed(a, "file dialogs need a desktop with xdg-desktop-portal");
    dbus.error_free(&why);
    free(d->name);
    free(d->body);
    free(d);
    return NULL;
}

static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, open_dbus);
    if (!dbus.ok) { ichor_failed(a, "file dialogs need libdbus, which is not installed"); return; }
    Dialog *d = calloc(1, sizeof *d);
    if (d) {
        *d = (Dialog){a, op, ichor_text((const uint8_t *)name, strlen(name)), len ? (uint8_t *)ichor_text(body, len) : NULL, len};
        pthread_t thread;
        if (d->name && (d->body || !len) && pthread_create(&thread, NULL, ask, d) == 0) { pthread_detach(thread); return; }
        free(d->name);
        free(d->body);
        free(d);
    }
    ichor_failed(a, "no memory for the dialog");
}
