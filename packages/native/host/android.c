// Android: java.net.HttpURLConnection, which has the system's certificates, and IchorActivity.java
// for the system's file dialogs.
#include <android/asset_manager.h>
#include <android/native_activity.h>
#include <jni.h>
#include "ichor_files.h"

static JavaVM *vm;
static AAssetManager *assets;
static jobject assets_ref, the_activity;
static char data_folder[ICHOR_PATH];
static void JNICALL dialog_done(JNIEnv *e, jclass c, jlong answer, jint status, jbyteArray name, jbyteArray body, jbyteArray error);

// native_activity.c calls it when an activity starts.
void ichor_android_activity(ANativeActivity *activity) {
    vm = activity->vm;
    // The native manager lives as long as the Java one.
    jclass c = (*activity->env)->GetObjectClass(activity->env, activity->clazz);
    jmethodID get = (*activity->env)->GetMethodID(activity->env, c, "getAssets", "()Landroid/content/res/AssetManager;");
    jobject manager = (*activity->env)->CallObjectMethod(activity->env, activity->clazz, get);
    if (assets_ref) (*activity->env)->DeleteGlobalRef(activity->env, assets_ref);
    assets_ref = (*activity->env)->NewGlobalRef(activity->env, manager);
    assets = activity->assetManager;
    (*activity->env)->DeleteLocalRef(activity->env, manager);
    if (activity->internalDataPath) snprintf(data_folder, sizeof data_folder, "%s", activity->internalDataPath);
    if (the_activity) (*activity->env)->DeleteGlobalRef(activity->env, the_activity);
    the_activity = NULL;
    JNINativeMethod done = {"done", "(JI[B[B[B)V", (void *)dialog_done};
    if ((*activity->env)->RegisterNatives(activity->env, c, &done, 1) == JNI_OK) the_activity = (*activity->env)->NewGlobalRef(activity->env, activity->clazz);
    (*activity->env)->ExceptionClear(activity->env);
    (*activity->env)->DeleteLocalRef(activity->env, c);
}

typedef struct Job {
    IchorAnswer *answer;
    char *method, *url, *headers;
    size_t headers_len;
    uint8_t *body;
    size_t body_len;
} Job;

// Java's own strings are not quite UTF-8, so text goes through bytes.
static jstring to_java(JNIEnv *e, const char *s, size_t len) {
    jbyteArray raw = (*e)->NewByteArray(e, (jsize)len);
    if (!raw) return NULL;
    (*e)->SetByteArrayRegion(e, raw, 0, (jsize)len, (const jbyte *)s);
    jclass c = (*e)->FindClass(e, "java/lang/String");
    return (*e)->NewObject(e, c, (*e)->GetMethodID(e, c, "<init>", "([BLjava/lang/String;)V"), raw, (*e)->NewStringUTF(e, "UTF-8"));
}

static bool add_java(JNIEnv *e, IchorBytes *b, jstring s) {
    jclass c = (*e)->FindClass(e, "java/lang/String");
    jbyteArray raw = (*e)->CallObjectMethod(e, s, (*e)->GetMethodID(e, c, "getBytes", "(Ljava/lang/String;)[B"), (*e)->NewStringUTF(e, "UTF-8"));
    if (!raw || (*e)->ExceptionCheck(e)) return false;
    jsize n = (*e)->GetArrayLength(e, raw);
    jbyte *at = (*e)->GetByteArrayElements(e, raw, NULL);
    bool ok = at && ichor_add(b, at, (size_t)n);
    if (at) (*e)->ReleaseByteArrayElements(e, raw, at, JNI_ABORT);
    return ok;
}

// True when Java threw something, whose text becomes the error.
static bool threw(JNIEnv *e, IchorAnswer *a) {
    jthrowable t = (*e)->ExceptionOccurred(e);
    if (!t) return false;
    (*e)->ExceptionClear(e);
    jclass c = (*e)->FindClass(e, "java/lang/Object");
    jstring s = (*e)->CallObjectMethod(e, t, (*e)->GetMethodID(e, c, "toString", "()Ljava/lang/String;"));
    IchorBytes text = {0};
    bool ok = !(*e)->ExceptionCheck(e) && s && add_java(e, &text, s) && ichor_add(&text, "", 1);
    (*e)->ExceptionClear(e);
    ichor_fail(a, ok ? (const char *)text.at : "the request failed");
    free(text.at);
    return true;
}

static void request(JNIEnv *e, Job *j) {
    IchorAnswer *a = j->answer;
    jclass url_class = (*e)->FindClass(e, "java/net/URL");
    jobject url = (*e)->NewObject(e, url_class, (*e)->GetMethodID(e, url_class, "<init>", "(Ljava/lang/String;)V"), to_java(e, j->url, strlen(j->url)));
    if (threw(e, a)) return;
    jobject c = (*e)->CallObjectMethod(e, url, (*e)->GetMethodID(e, url_class, "openConnection", "()Ljava/net/URLConnection;"));
    if (threw(e, a)) return;
    jclass http = (*e)->FindClass(e, "java/net/HttpURLConnection");
    if (!(*e)->IsInstanceOf(e, c, http)) { ichor_fail(a, "the address is not valid"); return; }
#define METHOD(name, sig) (*e)->GetMethodID(e, http, name, sig)
    (*e)->CallVoidMethod(e, c, METHOD("setInstanceFollowRedirects", "(Z)V"), JNI_FALSE);
    (*e)->CallVoidMethod(e, c, METHOD("setUseCaches", "(Z)V"), JNI_FALSE);
    (*e)->CallVoidMethod(e, c, METHOD("setConnectTimeout", "(I)V"), (jint)(ICHOR_SECONDS * 1000));
    (*e)->CallVoidMethod(e, c, METHOD("setReadTimeout", "(I)V"), (jint)(ICHOR_SECONDS * 1000));
    if (threw(e, a)) return;
    jmethodID set = METHOD("setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    (*e)->CallVoidMethod(e, c, set, (*e)->NewStringUTF(e, "User-Agent"), (*e)->NewStringUTF(e, ICHOR_AGENT));
    const char *at = j->headers, *end = at + j->headers_len, *name, *value;
    size_t name_len, value_len;
    while (ichor_line(&at, end, &name, &name_len, &value, &value_len)) {
        (*e)->PushLocalFrame(e, 16);
        (*e)->CallVoidMethod(e, c, set, to_java(e, name, name_len), to_java(e, value, value_len));
        bool bad = threw(e, a);
        (*e)->PopLocalFrame(e, NULL);
        if (bad) return;
    }
    if (j->body_len) {
        (*e)->CallVoidMethod(e, c, METHOD("setDoOutput", "(Z)V"), JNI_TRUE);
        (*e)->CallVoidMethod(e, c, METHOD("setFixedLengthStreamingMode", "(I)V"), (jint)j->body_len);
    }
    // After setDoOutput, which would turn a GET into a POST.
    (*e)->CallVoidMethod(e, c, METHOD("setRequestMethod", "(Ljava/lang/String;)V"), to_java(e, j->method, strlen(j->method)));
    if (threw(e, a)) return;
    if (j->body_len) {
        jobject out = (*e)->CallObjectMethod(e, c, METHOD("getOutputStream", "()Ljava/io/OutputStream;"));
        if (threw(e, a)) return;
        jclass stream = (*e)->FindClass(e, "java/io/OutputStream");
        jbyteArray raw = (*e)->NewByteArray(e, (jsize)j->body_len);
        if (threw(e, a)) return;
        (*e)->SetByteArrayRegion(e, raw, 0, (jsize)j->body_len, (const jbyte *)j->body);
        (*e)->CallVoidMethod(e, out, (*e)->GetMethodID(e, stream, "write", "([B)V"), raw);
        if (threw(e, a)) return;
        (*e)->CallVoidMethod(e, out, (*e)->GetMethodID(e, stream, "close", "()V"));
        if (threw(e, a)) return;
    }
    jint status = (*e)->CallIntMethod(e, c, METHOD("getResponseCode", "()I"));
    if (threw(e, a)) return;
    if (status < 100) { ichor_fail(a, "the server did not answer in HTTP"); return; }
    a->status = (uint32_t)status;
    jmethodID key = METHOD("getHeaderFieldKey", "(I)Ljava/lang/String;"), field = METHOD("getHeaderField", "(I)Ljava/lang/String;");
    // The first one can be the status line, which has no name.
    for (jint i = 0;; i++) {
        (*e)->PushLocalFrame(e, 16);
        jstring k = (*e)->CallObjectMethod(e, c, key, i), v = (*e)->CallObjectMethod(e, c, field, i);
        bool last = threw(e, a) || !v;
        if (!last && k) (void)(add_java(e, &a->headers, k) && ichor_add(&a->headers, ": ", 2) && add_java(e, &a->headers, v) && ichor_add(&a->headers, "\n", 1));
        (*e)->PopLocalFrame(e, NULL);
        if (last) break;
    }
    jobject in = status >= 400 ? (*e)->CallObjectMethod(e, c, METHOD("getErrorStream", "()Ljava/io/InputStream;"))
                               : (*e)->CallObjectMethod(e, c, METHOD("getInputStream", "()Ljava/io/InputStream;"));
    if (threw(e, a)) return;
    if (in) {
        jclass stream = (*e)->FindClass(e, "java/io/InputStream");
        jmethodID read = (*e)->GetMethodID(e, stream, "read", "([B)I");
        enum { PART = 16384 };
        jbyteArray raw = (*e)->NewByteArray(e, PART);
        jbyte *part = malloc(PART);
        while (raw && part) {
            jint n = (*e)->CallIntMethod(e, in, read, raw);
            if (threw(e, a) || n < 0) break;
            (*e)->GetByteArrayRegion(e, raw, 0, n, part);
            if (!ichor_add(&a->body, part, (size_t)n)) { ichor_fail(a, ICHOR_TOO_LARGE); break; }
        }
        free(part);
    }
    (*e)->CallVoidMethod(e, c, METHOD("disconnect", "()V"));
    (*e)->ExceptionClear(e);
#undef METHOD
}

static void drop(Job *j) {
    free(j->method);
    free(j->url);
    free(j->headers);
    free(j->body);
    free(j);
}

static void *work(void *arg) {
    Job *j = arg;
    IchorAnswer *a = j->answer;
    JNIEnv *e = NULL;
    if (!vm || (*vm)->AttachCurrentThread(vm, &e, NULL) != JNI_OK) ichor_fail(a, "Java is not there");
    else {
        if ((*e)->PushLocalFrame(e, 64) == 0) {
            request(e, j);
            (*e)->PopLocalFrame(e, NULL);
        } else {
            (*e)->ExceptionClear(e);
            ichor_fail(a, "no memory");
        }
        (*vm)->DetachCurrentThread(vm);
    }
    drop(j);
    ichor_answer(a);
    return NULL;
}

ICHOR_EXPORT void ichor_net_start(uint64_t owner, uint64_t id, const uint8_t *method, size_t method_len, const uint8_t *url, size_t url_len,
                                  const uint8_t *headers, size_t headers_len, const uint8_t *body, size_t body_len) {
    IchorAnswer *a = ichor_new_answer(owner, id);
    if (!a) return;
    Job *j = calloc(1, sizeof *j);
    if (!j) { ichor_fail(a, "no memory"); ichor_answer(a); return; }
    j->answer = a;
    j->method = ichor_text(method, method_len);
    j->url = ichor_text(url, url_len);
    j->headers = ichor_text(headers, headers_len);
    j->headers_len = headers_len;
    j->body = body_len ? (uint8_t *)ichor_text(body, body_len) : NULL;
    j->body_len = body_len;
    pthread_t thread;
    if (j->method && j->url && j->headers && (j->body || !body_len) && body_len <= ICHOR_MOST_BYTES && pthread_create(&thread, NULL, work, j) == 0) {
        pthread_detach(thread);
        return;
    }
    drop(j);
    ichor_fail(a, "the request could not be started");
    ichor_answer(a);
}

static AAsset *open_asset(const uint8_t *file, size_t len, int mode) {
    // The APK keeps them in a folder that is itself called assets.
    if (!assets || len < 8 || memcmp(file, "assets/", 7)) return NULL;
    char *name = ichor_text(file + 7, len - 7);
    AAsset *a = name ? AAssetManager_open(assets, name, mode) : NULL;
    free(name);
    return a;
}

// The name in the APK, which is what Blood's Android host takes for a font.
ICHOR_EXPORT uint64_t ichor_asset_path(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    AAsset *a = open_asset(file, len, AASSET_MODE_UNKNOWN);
    if (!a) return 0;
    AAsset_close(a);
    if (len - 7 <= cap) memcpy(out, file + 7, len - 7);
    return len - 7;
}

ICHOR_EXPORT uint64_t ichor_asset_read(const uint8_t *file, size_t len, uint8_t *out, size_t cap) {
    AAsset *a = open_asset(file, len, AASSET_MODE_BUFFER);
    if (!a) return 0;
    off64_t size = AAsset_getLength64(a);
    const void *data = size > 0 && size <= ICHOR_MOST_BYTES ? AAsset_getBuffer(a) : NULL;
    if (data && (uint64_t)size <= cap) memcpy(out, data, (size_t)size);
    AAsset_close(a);
    return data ? (uint64_t)size : 0;
}

static bool ichor_data_folder(const char *app, char out[ICHOR_PATH]) {
    // The system gives every app its own.
    (void)app;
    int n = snprintf(out, ICHOR_PATH, "%s/ichor", data_folder);
    return data_folder[0] && n < ICHOR_PATH;
}

static void add_bytes(JNIEnv *e, IchorAnswer *a, IchorBytes *to, jbyteArray from) {
    jsize n = from ? (*e)->GetArrayLength(e, from) : 0;
    jbyte *at = n ? (*e)->GetByteArrayElements(e, from, NULL) : NULL;
    if (n && (!at || !ichor_add(to, at, (size_t)n))) ichor_fail(a, ICHOR_FILE_TOO_LARGE);
    if (at) (*e)->ReleaseByteArrayElements(e, from, at, JNI_ABORT);
}

static void JNICALL dialog_done(JNIEnv *e, jclass c, jlong answer, jint status, jbyteArray name, jbyteArray body, jbyteArray error) {
    (void)c;
    IchorAnswer *a = (IchorAnswer *)(intptr_t)answer;
    add_bytes(e, a, &a->headers, name);
    add_bytes(e, a, &a->body, body);
    if (status == ICHOR_DONE || status == ICHOR_CANCELLED) { ichor_done(a, (uint32_t)status); return; }
    IchorBytes why = {0};
    add_bytes(e, a, &why, error);
    (void)ichor_add(&why, "", 1);
    ichor_failed(a, (const char *)why.at);
    free(why.at);
}

static void ichor_dialog(IchorAnswer *a, int op, const char *name, const uint8_t *body, size_t len) {
    JNIEnv *e = NULL;
    bool attached = false;
    if (vm && (*vm)->GetEnv(vm, (void **)&e, JNI_VERSION_1_6) == JNI_EDETACHED) attached = (*vm)->AttachCurrentThread(vm, &e, NULL) == JNI_OK;
    bool asked = false;
    if (e && the_activity && (*e)->PushLocalFrame(e, 16) == 0) {
        jmethodID ask = (*e)->GetMethodID(e, (*e)->GetObjectClass(e, the_activity), "ask", "(JZ[B[B)V");
        jbyteArray n = ask ? (*e)->NewByteArray(e, (jsize)strlen(name)) : NULL, b = n ? (*e)->NewByteArray(e, (jsize)len) : NULL;
        if (b) {
            (*e)->SetByteArrayRegion(e, n, 0, (jsize)strlen(name), (const jbyte *)name);
            if (len) (*e)->SetByteArrayRegion(e, b, 0, (jsize)len, (const jbyte *)body);
            (*e)->CallVoidMethod(e, the_activity, ask, (jlong)(intptr_t)a, op == ICHOR_SAVE ? JNI_TRUE : JNI_FALSE, n, b);
            asked = !(*e)->ExceptionCheck(e);
        }
        (*e)->ExceptionClear(e);
        (*e)->PopLocalFrame(e, NULL);
    }
    if (attached) (*vm)->DetachCurrentThread(vm);
    if (!asked) ichor_failed(a, "the dialog could not be opened");
}
