#include <jni.h>
#include <android/log.h>

#define LOG_TAG "UnrealEngineMobile"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

extern "C" JNIEXPORT jstring JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeVersion(JNIEnv* env, jobject /*thiz*/) {
    LOGI("Biblioteca nativa carregada");
    return env->NewStringUTF("0.1.0 (base C++/NDK)");
}
