// Linux: libcurl, which nearly every desktop has. It is opened when the first request starts, so that
// an app also runs without it and does not need its headers to build.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <unistd.h>
#include "ichor_native.h"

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
