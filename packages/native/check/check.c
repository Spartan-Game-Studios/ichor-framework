// Sends requests to server.py through one system's file of ../host, reads an asset, and uses files.
// Run it in this folder. Give it an https address to also try a real certificate.
#define _DEFAULT_SOURCE // for usleep, which glibc hides from strict C23
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define pause_ms(n) Sleep(n)
#else
#include <unistd.h>
#define pause_ms(n) usleep((n) * 1000)
#endif

uint64_t ichor_net_open(void);
void ichor_net_start(uint64_t, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t *, size_t);
bool ichor_net_next(uint64_t, uint64_t *, size_t);
bool ichor_net_take(uint64_t, uint8_t *, size_t, uint8_t *, size_t, uint8_t *, size_t);
uint64_t ichor_asset_path(const uint8_t *, size_t, uint8_t *, size_t);
uint64_t ichor_asset_read(const uint8_t *, size_t, uint8_t *, size_t);
void ichor_file_start(uint64_t, uint64_t, uint32_t, const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t *, size_t);

enum { READ = 1, WRITE, REMOVE, LIST, OPEN, SAVE };

#define TEXT_OF(s) (const uint8_t *)(s), strlen(s)
#define HERE "http://127.0.0.1:4431"

static int bad;

static void result(bool ok, const char *what) {
    printf("%s %s\n", ok ? "ok " : "BAD", what);
    fflush(stdout);
    if (!ok) bad++;
}

// Every answer is one that worked, with `status` and `in` in its body, or an error with `in` in its text.
static void one(uint64_t owner, const char *method, const char *url, const char *headers, const char *body, uint64_t status, const char *in,
                const char *not_in, const char *in_headers) {
    static uint64_t id;
    id++;
    char what[300];
    snprintf(what, sizeof what, "%s %s", method, url);
    ichor_net_start(owner, id, TEXT_OF(method), TEXT_OF(url), TEXT_OF(headers), TEXT_OF(body));
    uint64_t about[5];
    for (int i = 0; !ichor_net_next(owner, about, 5); i++) {
        if (i > 4000) { result(false, what); return; }
        pause_ms(5);
    }
    char *h = calloc(1, about[2] + 1), *b = calloc(1, about[3] + 1), *e = calloc(1, about[4] + 1);
    bool ok = ichor_net_take(owner, (uint8_t *)h, about[2], (uint8_t *)b, about[3], (uint8_t *)e, about[4]);
    ok = ok && about[0] == id && about[1] == status && (status ? !about[4] : about[4] && !about[3]);
    ok = ok && (!in || strstr(status ? b : e, in)) && (!not_in || !strstr(b, not_in));
    // Names of headers can come in lower case.
    for (char *c = h; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
    ok = ok && (!in_headers || strstr(h, in_headers));
    result(ok, what);
    if (!ok || e[0]) printf("    %llu, %llu bytes. %s\n", (unsigned long long)about[1], (unsigned long long)about[3], e);
    if (!ok) printf("%.400s\n%.400s\n", h, b);
    free(h);
    free(b);
    free(e);
}

// The app whose folder it is.
static const char *whose = "com.ichorframework.check";

// One call, whose answer has this status, and this as its body, or part of its error when that is 0.
static void file(uint64_t owner, uint32_t op, const char *name, const void *body, size_t len, uint64_t status, const void *want, size_t want_len) {
    static uint64_t id;
    id++;
    static const char *const ops[] = {"", "read", "write", "remove", "list", "open", "save"};
    char what[400];
    snprintf(what, sizeof what, "%s %s", ops[op], name);
    ichor_file_start(owner, id, op, TEXT_OF(whose), TEXT_OF(name), body, len);
    uint64_t about[5];
    for (int i = 0; !ichor_net_next(owner, about, 5); i++) {
        // Files are done at once. Only a dialog may take its time.
        if (op < OPEN || i > 2000) { result(false, what); return; }
        pause_ms(5);
    }
    char *h = calloc(1, about[2] + 1), *b = calloc(1, about[3] + 1), *e = calloc(1, about[4] + 1);
    bool ok = ichor_net_take(owner, (uint8_t *)h, about[2], (uint8_t *)b, about[3], (uint8_t *)e, about[4]) && about[0] == id && about[1] == status;
    ok = ok && (status ? !about[4] && (op == LIST || (about[3] == want_len && !memcmp(b, want, want_len))) : strstr(e, want) != NULL);
    if (ok && op == LIST) {
        // In any order.
        ok = about[3] == want_len;
        char *copy = calloc(1, want_len + 1);
        memcpy(copy, want, want_len);
        for (char *one = strtok(copy, "\n"); one; one = strtok(NULL, "\n")) ok = ok && strstr(b, one);
        free(copy);
    }
    if (ok && op == OPEN && status == 200) ok = !strcmp(h, "picked one.txt");
    result(ok, what);
    if (!ok) printf("    %llu, %llu bytes, name '%s'. %s\n%.200s\n", (unsigned long long)about[1], (unsigned long long)about[3], h, e, b);
    free(h);
    free(b);
    free(e);
}

static void files(void) {
    uint64_t app = ichor_net_open();
#define F(op, name, body, status, want) file(app, op, name, body, strlen(body), status, want, strlen(want))
    // An app that has written nothing has no folder yet. The other one keeps its empty folders
    // from one run to the next.
    const char *mine = whose;
    whose = "com.ichorframework.check.new";
    F(LIST, "", "", 200, "");
    whose = mine;
    F(READ, "a.txt", "", 404, "");
    F(WRITE, "a.txt", "first and long", 200, "");
    F(READ, "a.txt", "", 200, "first and long");
    F(WRITE, "a.txt", "second", 200, "");
    F(READ, "a.txt", "", 200, "second");
    F(WRITE, "notes/deep/Zo\xc3\xab 1.txt", "x", 200, "");
    F(READ, "notes/deep/Zo\xc3\xab 1.txt", "", 200, "x");
    file(app, WRITE, "bytes", "\0\n\xff\r\n\x1a", 6, 200, "", 0);
    file(app, READ, "bytes", "", 0, 200, "\0\n\xff\r\n\x1a", 6);
    F(WRITE, "empty", "", 200, "");
    F(READ, "empty", "", 200, "");
    F(LIST, "", "", 200, "a.txt\nnotes/\nbytes\nempty\n");
    F(LIST, "notes/deep", "", 200, "Zo\xc3\xab 1.txt\n");
    F(LIST, "none", "", 200, "");
    F(READ, "notes", "", 0, "folder");
    F(WRITE, "notes", "x", 0, "folder");
    F(REMOVE, "notes", "", 0, "folder");
    F(WRITE, "a.txt/b", "x", 0, "");
    F(READ, "a.txt/b", "", 404, "");
    F(REMOVE, "a.txt", "", 200, "");
    F(REMOVE, "a.txt", "", 404, "");
    F(REMOVE, "notes/deep/Zo\xc3\xab 1.txt", "", 200, "");
    F(REMOVE, "bytes", "", 200, "");
    F(REMOVE, "empty", "", 200, "");
    size_t much = (64u << 20) + 1;
    char *large = calloc(1, much);
    file(app, WRITE, "large", large, much - 1, 200, "", 0);
    file(app, READ, "large", "", 0, 200, large, much - 1);
    file(app, WRITE, "large", large, much, 200, "", 0);
    F(READ, "large", "", 0, "larger than 64");
    F(REMOVE, "large", "", 200, "");
    free(large);
}

// With portal.py in the place of the desktop.
static void dialogs(void) {
    uint64_t app = ichor_net_open();
    F(OPEN, "txt\nmd", "", 200, "from the portal");
    F(SAVE, "picked one.txt", "saved by Ichor", 200, "");
    F(OPEN, "", "", 200, "saved by Ichor");
    F(OPEN, "close", "", 204, "");
    F(SAVE, "close", "x", 204, "");
    F(OPEN, "fail", "", 0, "without an answer");
}

int main(int argc, char **argv) {
    files();
    if (argc > 1 && !strcmp(argv[1], "--files")) { printf("%d bad\n", bad); return bad != 0; }
    if (argc > 1 && !strcmp(argv[1], "--dialogs")) { dialogs(); printf("%d bad\n", bad); return bad != 0; }
    uint64_t app = ichor_net_open(), other = ichor_net_open();
    one(app, "GET", HERE "/echo?q=%20a#part", "X-A: 1: 2\nX-Name: Zoe\n", "", 200, "GET /echo?q=%20a\n", "part", "x-test: a: b\n");
    one(app, "GET", HERE "/echo", "X-A: 1: 2\n", "", 200, "X-A: 1: 2\n", NULL, NULL);
    one(app, "GET", HERE "/echo", "", "", 200, "User-Agent: Ichor\n", "Cookie", NULL);
    one(app, "GET", HERE "/echo", "User-Agent: Mine\n", "", 200, "User-Agent: Mine\n", "Ichor", NULL);
    one(app, "POST", HERE "/echo", "Content-Type: application/json\n", "{\"a\":1}", 200, "\n\n{\"a\":1}", NULL, NULL);
    one(app, "POST", HERE "/echo", "Content-Type: application/json\n", "{}", 200, "Content-Type: application/json\n", "urlencoded", NULL);
    one(app, "PATCH", HERE "/echo", "", "x", 200, "PATCH /echo\n", NULL, NULL);
    one(app, "PUT", HERE "/echo", "", "", 200, "PUT /echo\n", NULL, NULL);
    one(app, "POST", HERE "/echo", "", "", 200, "Content-Length: 0\n", NULL, NULL);
    one(app, "DELETE", HERE "/echo", "", "", 200, "DELETE /echo\n", NULL, NULL);
    one(app, "HEAD", HERE "/echo", "", "", 200, NULL, NULL, "x-test");
    one(app, "GET", HERE "/moved", "", "", 0, "another address", NULL, NULL);
    one(app, "POST", HERE "/moved", "", "x", 0, "another address", NULL, NULL);
    one(app, "GET", HERE "/404", "", "", 404, "n\xc3\xb6", NULL, NULL);
    one(app, "GET", HERE "/empty", "", "", 204, NULL, NULL, NULL);
    one(app, "GET", HERE "/gzip", "", "", 200, "unpacked", NULL, NULL);
    one(app, "GET", HERE "/large", "", "", 200, "aaaa", NULL, NULL);
    one(app, "GET", HERE "/too-large", "", "", 0, "larger than 64", NULL, NULL);
    one(app, "GET", HERE "/hang-up", "", "", 0, NULL, NULL, NULL);
    one(app, "GET", "http://127.0.0.1:1/", "", "", 0, NULL, NULL, NULL);
    if (argc > 1) one(app, "GET", argv[1], "", "", 200, NULL, NULL, "content-type");

    for (int i = 0; i < 30; i++) ichor_net_start(app, 1000 + (uint64_t)i, TEXT_OF("GET"), TEXT_OF(HERE "/"), TEXT_OF(""), TEXT_OF(""));
    int got = 0;
    bool leaked = false;
    for (int i = 0; i < 2000 && got < 30; i++) {
        uint64_t about[5];
        uint8_t h[4096], b[64], e[256];
        leaked = leaked || ichor_net_next(other, about, 5);
        if (ichor_net_take(app, h, sizeof h, b, sizeof b, e, sizeof e)) got++;
        else pause_ms(5);
    }
    result(got == 30, "30 requests at once");
    result(!leaked, "another app does not see the answers");

    uint8_t out[1024];
    result(ichor_asset_read(TEXT_OF("assets/hello.txt"), out, 2) == 5, "the size of an asset");
    result(ichor_asset_read(TEXT_OF("assets/hello.txt"), out, sizeof out) == 5 && !memcmp(out, "hello", 5), "an asset");
    result(ichor_asset_read(TEXT_OF("assets/none"), out, sizeof out) == 0, "an asset that is not there");
    result(ichor_asset_path(TEXT_OF("assets/hello.txt"), out, sizeof out) > 16, "the path of an asset");
    printf("%d bad\n", bad);
    return bad != 0;
}
