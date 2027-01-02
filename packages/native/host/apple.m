// macOS and iOS: NSURLSession, and the system's panels for files.
#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#if TARGET_OS_IOS
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#include "ichor_files.h"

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

static bool ichor_data_folder(const char *app, char out[ICHOR_PATH]) {
    @autoreleasepool {
        NSString *base = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
        const char *path = [base stringByAppendingPathComponent:@(app)].fileSystemRepresentation;
        int n = path ? snprintf(out, ICHOR_PATH, "%s", path) : -1;
        return n > 0 && n < ICHOR_PATH;
    }
}

static NSArray<UTType *> *types(const char *extensions) {
    NSMutableArray<UTType *> *all = [NSMutableArray array];
    for (NSString *e in [@(extensions) componentsSeparatedByString:@"\n"]) {
        UTType *t = e.length ? [UTType typeWithFilenameExtension:e] : nil;
        if (t) [all addObject:t];
    }
    return all;
}

#if TARGET_OS_IOS
// Keeps itself until the picker is gone, which only has a weak delegate.
@interface IchorPicker : NSObject <UIDocumentPickerDelegate>
@property(nonatomic) IchorAnswer *answer;
@property(nonatomic) int op;
@property(nonatomic) NSURL *draft;
@property(nonatomic) IchorPicker *self_;
@end

@implementation IchorPicker
- (void)finish {
    if (_draft) [NSFileManager.defaultManager removeItemAtURL:_draft.URLByDeletingLastPathComponent error:nil];
    _answer = NULL;
    _self_ = nil;
}
- (void)documentPicker:(UIDocumentPickerViewController *)picker didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)picker;
    IchorAnswer *a = _answer;
    if (!a) return;
    NSURL *url = urls.firstObject;
    if (!url) ichor_done(a, ICHOR_CANCELLED);
    else if (_op == ICHOR_OPEN) ichor_picked(a, ICHOR_OPEN, url.fileSystemRepresentation, NULL, 0);
    else {
        // The picker has put the draft there itself.
        const char *name = url.lastPathComponent.UTF8String;
        (void)ichor_add(&a->headers, name, strlen(name));
        ichor_done(a, ICHOR_DONE);
    }
    [self finish];
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)picker {
    (void)picker;
    if (!_answer) return;
    ichor_done(_answer, ICHOR_CANCELLED);
    [self finish];
}
@end

static UIViewController *front(void) {
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class]) continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            UIViewController *c = w.rootViewController;
            if (!c || w.hidden) continue;
            while (c.presentedViewController) c = c.presentedViewController;
            return c;
        }
    }
    return nil;
}

static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len) {
    IchorPicker *p = [IchorPicker new];
    p.answer = a;
    p.op = op;
    NSArray<UTType *> *kinds = nil;
    if (op == ICHOR_OPEN) {
        kinds = types(name);
        if (!kinds.count) kinds = @[UTTypeItem];
    } else {
        NSURL *folder = [NSFileManager.defaultManager.temporaryDirectory URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
        NSError *why = nil;
        p.draft = [folder URLByAppendingPathComponent:@(name) isDirectory:NO];
        if (![NSFileManager.defaultManager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:&why] ||
            ![[NSData dataWithBytes:body length:len] writeToURL:p.draft options:0 error:&why]) {
            ichor_failed(a, why.localizedDescription.UTF8String);
            [p finish];
            return;
        }
    }
    // Later, because a touch is being handled now.
    dispatch_async(dispatch_get_main_queue(), ^{
        UIViewController *on = front();
        if (!on) { ichor_failed(a, "there is no window for the dialog"); [p finish]; return; }
        UIDocumentPickerViewController *picker = op == ICHOR_OPEN
            ? [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:kinds asCopy:YES]
            : [[UIDocumentPickerViewController alloc] initForExportingURLs:@[p.draft] asCopy:YES];
        picker.delegate = p;
        p.self_ = p;
        [on presentViewController:picker animated:YES completion:nil];
    });
}
#else
static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len) {
    NSString *offer = @(name);
    NSArray<UTType *> *kinds = op == ICHOR_OPEN ? types(name) : nil;
    NSData *data = op == ICHOR_SAVE ? [NSData dataWithBytes:body length:len] : nil;
    // Later, because an event is being handled now.
    dispatch_async(dispatch_get_main_queue(), ^{
        NSSavePanel *panel = op == ICHOR_OPEN ? [NSOpenPanel openPanel] : [NSSavePanel savePanel];
        if (!NSApp || !panel) { ichor_failed(a, "there is no window for the dialog"); return; }
        if (op == ICHOR_SAVE) panel.nameFieldStringValue = offer;
        if (kinds.count) panel.allowedContentTypes = kinds;
        void (^ended)(NSModalResponse) = ^(NSModalResponse r) {
            if (r == NSModalResponseOK && panel.URL) ichor_picked(a, op, panel.URL.fileSystemRepresentation, data.bytes, data.length);
            else ichor_done(a, ICHOR_CANCELLED);
        };
        NSWindow *on = NSApp.keyWindow ?: NSApp.mainWindow;
        if (on && !on.attachedSheet) [panel beginSheetModalForWindow:on completionHandler:ended];
        else [panel beginWithCompletionHandler:ended];
    });
}
#endif
