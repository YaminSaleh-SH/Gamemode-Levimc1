#include <jni.h>
#include <dlfcn.h>
#include <unistd.h>
#include <android/log.h>
#include <atomic>
#include <thread>
#include "dobby.h"

#define TAG "GMToggle"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

extern "C" {
extern const unsigned char icon_png[];
extern const unsigned int icon_png_len;
extern unsigned char classes_dex[];
extern unsigned int classes_dex_len;
}

// ---- Game side -------------------------------------------------------------
// NOTE: symbol names can change between Minecraft versions.
static const char* TICK_SYMS[] = {
    "_ZN11LocalPlayer9normalTickEv",
    "_ZN6Player10normalTickEv",
};
static const char* SETGM_SYMS[] = {
    "_ZN6Player17setPlayerGameTypeE8GameType",
    "_ZN11LocalPlayer17setPlayerGameTypeE8GameType",
};

using TickFn = void (*)(void*);
using SetGMFn = void (*)(void*, int);

static TickFn g_origTick = nullptr;
static SetGMFn g_setGM = nullptr;
static std::atomic<bool> g_pending{false};
static int g_mode = 0;  // 0 = survival, 1 = creative

static void hookTick(void* self) {
    if (g_pending.exchange(false) && g_setGM && self) {
        int next = g_mode == 1 ? 0 : 1;
        g_setGM(self, next);
        g_mode = next;
        LOGI("Game mode -> %s", next ? "Creative" : "Survival");
    }
    g_origTick(self);
}

static void* findSym(void* lib, const char* sym) {
    void* p = dlsym(lib, sym);
    if (!p) p = dlsym(RTLD_DEFAULT, sym);
    return p;
}

static bool installHooks() {
    void* lib = dlopen("libminecraftpe.so", RTLD_NOW | RTLD_NOLOAD);
    if (!lib) lib = RTLD_DEFAULT;

    for (auto s : SETGM_SYMS)
        if ((g_setGM = (SetGMFn)findSym(lib, s))) { LOGI("setPlayerGameType: %s", s); break; }
    if (!g_setGM) { LOGE("setPlayerGameType not found"); return false; }

    for (auto s : TICK_SYMS) {
        void* p = findSym(lib, s);
        if (!p) continue;
        if (DobbyHook(p, (void*)hookTick, (void**)&g_origTick) == 0) {
            LOGI("tick hooked: %s", s);
            return true;
        }
    }
    LOGE("tick hook failed");
    return false;
}

// ---- JNI / overlay ---------------------------------------------------------
static void JNICALL nativeToggle(JNIEnv*, jclass) { g_pending = true; }

typedef jint (*GetVMs)(JavaVM**, jsize, jsize*);

static JavaVM* findVM() {
    GetVMs fn = (GetVMs)dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs");
    if (!fn) {
        void* h = dlopen("libart.so", RTLD_NOW);
        if (h) fn = (GetVMs)dlsym(h, "JNI_GetCreatedJavaVMs");
    }
    if (!fn) return nullptr;
    JavaVM* vm = nullptr; jsize n = 0;
    return (fn(&vm, 1, &n) == JNI_OK && n > 0) ? vm : nullptr;
}

static void setupOverlay() {
    JavaVM* vm = findVM();
    if (!vm) { LOGE("no JavaVM"); return; }
    JNIEnv* env = nullptr;
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) { LOGE("attach failed"); return; }

    jclass clCls = env->FindClass("java/lang/ClassLoader");
    jmethodID getSys = env->GetStaticMethodID(clCls, "getSystemClassLoader", "()Ljava/lang/ClassLoader;");
    jobject parent = env->CallStaticObjectMethod(clCls, getSys);

    jobject buf = env->NewDirectByteBuffer(classes_dex, classes_dex_len);
    jclass imCls = env->FindClass("dalvik/system/InMemoryDexClassLoader");
    jmethodID ctor = env->GetMethodID(imCls, "<init>", "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V");
    jobject loader = env->NewObject(imCls, ctor, buf, parent);
    if (env->ExceptionCheck() || !loader) { env->ExceptionDescribe(); env->ExceptionClear(); LOGE("dex loader failed"); return; }

    jmethodID loadClass = env->GetMethodID(clCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = env->NewStringUTF("com.levimod.Overlay");
    jclass ov = (jclass)env->CallObjectMethod(loader, loadClass, name);
    if (env->ExceptionCheck() || !ov) { env->ExceptionDescribe(); env->ExceptionClear(); LOGE("class load failed"); return; }

    JNINativeMethod nm[] = {{"nativeToggle", "()V", (void*)nativeToggle}};
    env->RegisterNatives(ov, nm, 1);

    jbyteArray arr = env->NewByteArray(icon_png_len);
    env->SetByteArrayRegion(arr, 0, icon_png_len, (const jbyte*)icon_png);
    jmethodID start = env->GetStaticMethodID(ov, "start", "([B)V");
    env->CallStaticVoidMethod(ov, start, arr);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    LOGI("overlay started");
    vm->DetachCurrentThread();
}

static void worker() {
    sleep(6);  // wait for the game window
    installHooks();
    setupOverlay();
}

__attribute__((constructor)) static void onLoad() {
    std::thread(worker).detach();
}
