// What ichor.native asks of a system, and the list of answers that all of them share.
//
// ichor_net_start gives a request to other threads. They put the answer in the list, and the app's
// thread takes it from there. Texts are UTF-8 with a length and no zero at the end; headers are
// "Name: value\n" lines, which Ichor has checked for control characters.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static SRWLOCK ichor_lock = SRWLOCK_INIT;
static void ichor_enter(void) { AcquireSRWLockExclusive(&ichor_lock); }
static void ichor_leave(void) { ReleaseSRWLockExclusive(&ichor_lock); }
#else
#include <pthread.h>
static pthread_mutex_t ichor_lock = PTHREAD_MUTEX_INITIALIZER;
static void ichor_enter(void) { pthread_mutex_lock(&ichor_lock); }
static void ichor_leave(void) { pthread_mutex_unlock(&ichor_lock); }
#endif

#ifdef __ANDROID__
#define ICHOR_EXPORT __attribute__((visibility("default")))
#else
#define ICHOR_EXPORT
#endif

// Larger answers fail, so that a server cannot fill the memory.
#define ICHOR_MOST_BYTES (64u << 20)
#define ICHOR_SECONDS 60
#define ICHOR_AGENT "Ichor"
#define ICHOR_TOO_LARGE "the answer is larger than 64 MB"
#define ICHOR_MOVED "the server sent the request to another address, which Ichor does not follow"

typedef struct IchorBytes { uint8_t *at; size_t len, cap; } IchorBytes;

typedef struct IchorAnswer {
    struct IchorAnswer *next;
    uint64_t owner, id;
    uint32_t status;
    IchorBytes headers, body;
    char error[256];
} IchorAnswer;

static IchorAnswer *ichor_answers;
static uint64_t ichor_owners;

// False when it would become too large, or there is no memory.
static bool ichor_add(IchorBytes *b, const void *data, size_t len) {
    if (!len) return true;
    if (len > ICHOR_MOST_BYTES || b->len > ICHOR_MOST_BYTES - len) return false;
    if (b->len + len > b->cap) {
        size_t cap = b->cap ? b->cap : 4096;
        while (cap < b->len + len) cap *= 2;
        uint8_t *more = realloc(b->at, cap);
        if (!more) return false;
        b->at = more;
        b->cap = cap;
    }
    memcpy(b->at + b->len, data, len);
    b->len += len;
    return true;
}

static void ichor_fail(IchorAnswer *a, const char *why) {
    size_t n = strlen(why);
    if (n >= sizeof a->error) n = sizeof a->error - 1;
    // Not in the middle of a character.
    while (n && ((uint8_t)why[n] & 0xc0) == 0x80) n--;
    memcpy(a->error, why, n);
    a->error[n] = 0;
}

static void ichor_free(IchorAnswer *a) {
    free(a->headers.at);
    free(a->body.at);
    free(a);
}

// Takes the answer over. An address that was allowed must not lead to one that was not.
static void ichor_answer(IchorAnswer *a) {
    if (!a->error[0] && (a->status == 301 || a->status == 302 || a->status == 303 || a->status == 307 || a->status == 308))
        ichor_fail(a, ICHOR_MOVED);
    if (a->error[0]) {
        a->status = 0;
        a->headers.len = a->body.len = 0;
    }
    ichor_enter();
    IchorAnswer **end = &ichor_answers;
    while (*end) end = &(*end)->next;
    *end = a;
    ichor_leave();
}

static IchorAnswer *ichor_new_answer(uint64_t owner, uint64_t id) {
    IchorAnswer *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->owner = owner;
    a->id = id;
    return a;
}

// Every app that opens gets a number, so that it never sees the answers of one that has closed.
ICHOR_EXPORT uint64_t ichor_net_open(void) {
    ichor_enter();
    uint64_t owner = ++ichor_owners;
    ichor_leave();
    return owner;
}

// Describes the oldest answer: id, status, and the lengths of headers, body and error.
ICHOR_EXPORT bool ichor_net_next(uint64_t owner, uint64_t *out, size_t cap) {
    if (cap < 5) return false;
    ichor_enter();
    IchorAnswer *a = ichor_answers;
    while (a && a->owner != owner) a = a->next;
    if (a) {
        out[0] = a->id;
        out[1] = a->status;
        out[2] = a->headers.len;
        out[3] = a->body.len;
        out[4] = strlen(a->error);
    }
    ichor_leave();
    return a != NULL;
}

// Copies the answer that ichor_net_next described, and forgets it.
ICHOR_EXPORT bool ichor_net_take(uint64_t owner, uint8_t *headers, size_t headers_len, uint8_t *body, size_t body_len, uint8_t *error, size_t error_len) {
    ichor_enter();
    IchorAnswer **from = &ichor_answers;
    while (*from && (*from)->owner != owner) from = &(*from)->next;
    IchorAnswer *a = *from;
    bool ok = a && headers_len >= a->headers.len && body_len >= a->body.len && error_len >= strlen(a->error);
    if (ok) *from = a->next;
    ichor_leave();
    if (!ok) return false;
    if (a->headers.len) memcpy(headers, a->headers.at, a->headers.len);
    if (a->body.len) memcpy(body, a->body.at, a->body.len);
    if (a->error[0]) memcpy(error, a->error, strlen(a->error));
    ichor_free(a);
    return true;
}

// The next "Name: value" line of `text`, without its end. False after the last.
[[maybe_unused]] static bool ichor_line(const char **text, const char *end, const char **name, size_t *name_len, const char **value, size_t *value_len) {
    while (*text < end) {
        const char *stop = memchr(*text, '\n', (size_t)(end - *text));
        if (!stop) stop = end;
        const char *colon = memchr(*text, ':', (size_t)(stop - *text));
        const char *start = *text;
        *text = stop < end ? stop + 1 : end;
        if (!colon) continue;
        *name = start;
        *name_len = (size_t)(colon - start);
        *value = colon + 1;
        while (*value < stop && **value == ' ') ++*value;
        *value_len = (size_t)(stop - *value);
        return true;
    }
    return false;
}

[[maybe_unused]] static char *ichor_text(const uint8_t *at, size_t len) {
    char *s = malloc(len + 1);
    if (!s) return NULL;
    if (len) memcpy(s, at, len);
    s[len] = 0;
    return s;
}

// How many bytes the text has, written if there is room.
[[maybe_unused]] static uint64_t ichor_give(const char *text, uint8_t *out, size_t cap) {
    size_t n = strlen(text);
    if (n <= cap) memcpy(out, text, n);
    return n;
}

#if !defined(__ANDROID__) && !defined(__APPLE__)
#include <stdio.h>
// How many bytes the file has, read if there is room. 0 when it cannot be read.
static uint64_t ichor_read(FILE *f, uint8_t *out, size_t cap) {
    if (!f) return 0;
    uint64_t size = 0;
    if (fseek(f, 0, SEEK_END) == 0) {
        long n = ftell(f);
        if (n > 0 && (uint64_t)n <= ICHOR_MOST_BYTES) size = (uint64_t)n;
    }
    if (size && size <= cap && (fseek(f, 0, SEEK_SET) != 0 || fread(out, 1, (size_t)size, f) != size)) size = 0;
    fclose(f);
    return size;
}
#endif
