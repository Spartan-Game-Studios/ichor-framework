// macOS and iOS: NSURLSession.
#import <Foundation/Foundation.h>
#include "ichor_native.h"

@interface IchorTask : NSObject
@property(nonatomic) IchorAnswer *answer;
@property(nonatomic) BOOL full, moved;
@end
@implementation IchorTask
@end

@interface IchorSession : NSObject <NSURLSessionDataDelegate>
// Only the session's queue uses it, which runs one thing at a time.
@property(nonatomic) NSMutableDictionary<NSNumber *, IchorTask *> *tasks;
@end

@implementation IchorSession
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task willPerformHTTPRedirection:(NSHTTPURLResponse *)response
        newRequest:(NSURLRequest *)request completionHandler:(void (^)(NSURLRequest *))done {
    (void)session; (void)response; (void)request;
    _tasks[@(task.taskIdentifier)].moved = YES;
    done(nil);
}

- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task didReceiveData:(NSData *)data {
    (void)session;
    IchorTask *t = _tasks[@(task.taskIdentifier)];
    if (!t || t.full) return;
    IchorAnswer *a = t.answer;
    __block BOOL ok = YES;
    [data enumerateByteRangesUsingBlock:^(const void *bytes, NSRange range, BOOL *stop) {
        if (!ichor_add(&a->body, bytes, range.length)) { ok = NO; *stop = YES; }
    }];
    if (!ok) { t.full = YES; [task cancel]; }
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    (void)session;
    NSNumber *key = @(task.taskIdentifier);
    IchorTask *t = _tasks[key];
    [_tasks removeObjectForKey:key];
    if (!t) return;
    IchorAnswer *a = t.answer;
    NSHTTPURLResponse *r = [task.response isKindOfClass:NSHTTPURLResponse.class] ? (NSHTTPURLResponse *)task.response : nil;
    if (t.full) ichor_fail(a, ICHOR_TOO_LARGE);
    else if (t.moved) ichor_fail(a, ICHOR_MOVED);
    else if (error) ichor_fail(a, error.localizedDescription.UTF8String ?: "the request failed");
    else if (!r) ichor_fail(a, "the server did not answer in HTTP");
    else {
        a->status = (uint32_t)r.statusCode;
        [r.allHeaderFields enumerateKeysAndObjectsUsingBlock:^(id name, id value, BOOL *stop) {
            (void)stop;
            NSData *line = [[NSString stringWithFormat:@"%@: %@\n", name, value] dataUsingEncoding:NSUTF8StringEncoding];
            (void)ichor_add(&a->headers, line.bytes, line.length);
        }];
    }
    ichor_answer(a);
}
@end

static NSString *text(const uint8_t *at, size_t len) {
    return len ? [[NSString alloc] initWithBytes:at length:len encoding:NSUTF8StringEncoding] : @"";
}

ICHOR_EXPORT void ichor_net_start(uint64_t owner, uint64_t id, const uint8_t *method, size_t method_len, const uint8_t *url, size_t url_len,
                                  const uint8_t *headers, size_t headers_len, const uint8_t *body, size_t body_len) {
    static NSURLSession *session;
    static IchorSession *delegate;
    static NSOperationQueue *queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        // Keeps no cookies and nothing on the disk.
        NSURLSessionConfiguration *c = NSURLSessionConfiguration.ephemeralSessionConfiguration;
        c.HTTPShouldSetCookies = NO;
        c.HTTPCookieAcceptPolicy = NSHTTPCookieAcceptPolicyNever;
        c.URLCache = nil;
        c.timeoutIntervalForRequest = ICHOR_SECONDS;
        c.timeoutIntervalForResource = ICHOR_SECONDS * 10;
        queue = [NSOperationQueue new];
        queue.maxConcurrentOperationCount = 1;
        delegate = [IchorSession new];
        delegate.tasks = [NSMutableDictionary dictionary];
        session = [NSURLSession sessionWithConfiguration:c delegate:delegate delegateQueue:queue];
    });
    IchorAnswer *a = ichor_new_answer(owner, id);
    if (!a) return;
    @autoreleasepool {
        NSString *address = text(url, url_len);
        NSURL *where = address ? [NSURL URLWithString:address] : nil;
        if (!where.host.length) { ichor_fail(a, "the address is not valid"); ichor_answer(a); return; }
        NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:where];
        r.HTTPMethod = text(method, method_len) ?: @"GET";
        [r setValue:@ICHOR_AGENT forHTTPHeaderField:@"User-Agent"];
        const char *at = (const char *)headers, *end = at + headers_len, *name, *value;
        size_t name_len, value_len;
        while (headers_len && ichor_line(&at, end, &name, &name_len, &value, &value_len)) {
            NSString *n = text((const uint8_t *)name, name_len), *v = text((const uint8_t *)value, value_len);
            if (n && v) [r setValue:v forHTTPHeaderField:n];
        }
        if (body_len) r.HTTPBody = [NSData dataWithBytes:body length:body_len];
        IchorTask *t = [IchorTask new];
        t.answer = a;
        [queue addOperationWithBlock:^{
            NSURLSessionDataTask *task = [session dataTaskWithRequest:r];
            delegate.tasks[@(task.taskIdentifier)] = t;
            [task resume];
        }];
    }
}

// In the app's bundle, or in the folder that a program without one runs in.
static NSString *asset(const uint8_t *file, size_t len) {
    NSString *name = text(file, len);
    if (!name.length) return nil;
    NSString *path = [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:name];
    if (path && [NSFileManager.defaultManager fileExistsAtPath:path]) return path;
    return [NSFileManager.defaultManager.currentDirectoryPath stringByAppendingPathComponent:name];
}

ICHOR_EXPORT uint64_t ichor_asset_path(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    @autoreleasepool { return ichor_give(asset(file, len).fileSystemRepresentation ?: "", out, cap); }
}

ICHOR_EXPORT uint64_t ichor_asset_read(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    @autoreleasepool {
        NSString *path = asset(file, len);
        NSData *data = path ? [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil] : nil;
        if (!data.length || data.length > ICHOR_MOST_BYTES) return 0;
        if (data.length <= cap) memcpy(out, data.bytes, data.length);
        return data.length;
    }
}
