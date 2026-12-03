#include <jni.h>
#include <string.h>
#include <pthread.h>
#include <android/log.h>
#include "ncbp/protocol.h"
#include "ncbp/message.h"
#include "ncbp/client.h"
#include "ncbp/log.h"

#define TAG "NCBP-JNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

static ncbp_client_t g_client;
static pthread_t    g_client_thread;
static volatile int g_thread_active;
static JavaVM      *g_jvm;
static jobject      g_callback_obj;
static jmethodID    g_on_clip_method;
static jmethodID    g_on_peer_method;

static void clip_callback(const char *text, size_t len,
                           const uint8_t source_id[NCBP_DEVICE_ID_LEN],
                           void *user_data)
{
    (void)user_data;
    JNIEnv *env;
    int attached = 0;

    if ((*g_jvm)->GetEnv(g_jvm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
        (*g_jvm)->AttachCurrentThread(g_jvm, &env, NULL);
        attached = 1;
    }

    char source_name[NCBP_MAX_DEVICE_NAME + 1] = "unknown";
    pthread_mutex_lock(&g_client.peers_lock);
    for (int i = 0; i < g_client.peer_count; i++) {
        if (memcmp(g_client.peers[i].device_id, source_id, NCBP_DEVICE_ID_LEN) == 0) {
            strncpy(source_name, g_client.peers[i].name, NCBP_MAX_DEVICE_NAME);
            break;
        }
    }
    pthread_mutex_unlock(&g_client.peers_lock);

    char *safe_text = malloc(len + 1);
    if (safe_text) {
        memcpy(safe_text, text, len);
        safe_text[len] = '\0';
        jstring jtext = (*env)->NewStringUTF(env, safe_text);
        jstring jsource = (*env)->NewStringUTF(env, source_name);
        if (g_callback_obj && g_on_clip_method)
            (*env)->CallVoidMethod(env, g_callback_obj, g_on_clip_method, jtext, jsource);
        (*env)->DeleteLocalRef(env, jtext);
        (*env)->DeleteLocalRef(env, jsource);
        free(safe_text);
    }

    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
}

static void peer_callback(const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                           const char *name, int joined,
                           void *user_data)
{
    (void)user_data; (void)peer_id;
    JNIEnv *env;
    int attached = 0;

    if ((*g_jvm)->GetEnv(g_jvm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
        (*g_jvm)->AttachCurrentThread(g_jvm, &env, NULL);
        attached = 1;
    }

    jstring jname = (*env)->NewStringUTF(env, name);
    if (g_callback_obj && g_on_peer_method)
        (*env)->CallVoidMethod(env, g_callback_obj, g_on_peer_method, jname, (jboolean)joined);
    (*env)->DeleteLocalRef(env, jname);

    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
}

static void *client_thread(void *arg)
{
    (void)arg;
    LOGI("Client thread started");
    if (ncbp_client_connect(&g_client) != 0) {
        LOGE("Connection failed");
        g_thread_active = 0;
        return NULL;
    }
    LOGI("Connected, session #%u", g_client.session_id);
    ncbp_client_run(&g_client);
    LOGI("Client thread exiting");
    g_thread_active = 0;
    return NULL;
}

JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved)
{
    (void)reserved;
    g_jvm = vm;
    ncbp_log_set_level(NCBP_LOG_DEBUG);
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeInit(JNIEnv *env, jobject thiz,
                                          jstring host, jint port,
                                          jstring passphrase, jstring deviceName,
                                          jboolean useTls)
{
    const char *c_host = (*env)->GetStringUTFChars(env, host, NULL);
    const char *c_pass = (*env)->GetStringUTFChars(env, passphrase, NULL);
    const char *c_name = (*env)->GetStringUTFChars(env, deviceName, NULL);

    memset(&g_client, 0, sizeof(g_client));
    ncbp_client_init(&g_client, c_host, (int)port, c_pass, c_name, (int)useTls);
    g_client.interactive = 0;
    g_client.on_clip = clip_callback;
    g_client.on_peer = peer_callback;

    if (g_callback_obj) {
        (*env)->DeleteGlobalRef(env, g_callback_obj);
        g_callback_obj = NULL;
    }
    g_callback_obj = (*env)->NewGlobalRef(env, thiz);

    jclass cls = (*env)->GetObjectClass(env, thiz);
    g_on_clip_method = (*env)->GetMethodID(env, cls, "onClipReceived",
                                            "(Ljava/lang/String;Ljava/lang/String;)V");
    g_on_peer_method = (*env)->GetMethodID(env, cls, "onPeerChanged",
                                            "(Ljava/lang/String;Z)V");

    (*env)->ReleaseStringUTFChars(env, host, c_host);
    (*env)->ReleaseStringUTFChars(env, passphrase, c_pass);
    (*env)->ReleaseStringUTFChars(env, deviceName, c_name);
    LOGI("NCBP client initialized");
}

JNIEXPORT jboolean JNICALL
Java_com_ncbp_client_NcbpBridge_nativeConnect(JNIEnv *env, jobject thiz)
{
    (void)env; (void)thiz;
    if (g_thread_active) return JNI_FALSE;
    g_thread_active = 1;
    if (pthread_create(&g_client_thread, NULL, client_thread, NULL) != 0) {
        g_thread_active = 0;
        return JNI_FALSE;
    }
    return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeDisconnect(JNIEnv *env, jobject thiz)
{
    (void)env; (void)thiz;
    ncbp_client_disconnect(&g_client);
    if (g_thread_active) {
        pthread_join(g_client_thread, NULL);
        g_thread_active = 0;
    }
    LOGI("Disconnected");
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeSendClip(JNIEnv *env, jobject thiz, jstring text)
{
    (void)thiz;
    const char *c_text = (*env)->GetStringUTFChars(env, text, NULL);
    ncbp_client_send_clip(&g_client, c_text, strlen(c_text));
    (*env)->ReleaseStringUTFChars(env, text, c_text);
}

JNIEXPORT jobjectArray JNICALL
Java_com_ncbp_client_NcbpBridge_nativeGetPeers(JNIEnv *env, jobject thiz)
{
    (void)thiz;
    pthread_mutex_lock(&g_client.peers_lock);
    int count = g_client.peer_count;
    jclass strClass = (*env)->FindClass(env, "java/lang/String");
    jobjectArray arr = (*env)->NewObjectArray(env, count, strClass, NULL);
    for (int i = 0; i < count; i++) {
        jstring name = (*env)->NewStringUTF(env, g_client.peers[i].name);
        (*env)->SetObjectArrayElement(env, arr, i, name);
        (*env)->DeleteLocalRef(env, name);
    }
    pthread_mutex_unlock(&g_client.peers_lock);
    return arr;
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeSetMode(JNIEnv *env, jobject thiz, jint mode)
{
    (void)env; (void)thiz;
    g_client.mode = (ncbp_client_mode_t)mode;
}

JNIEXPORT jboolean JNICALL
Java_com_ncbp_client_NcbpBridge_nativeIsConnected(JNIEnv *env, jobject thiz)
{
    (void)env; (void)thiz;
    return g_client.running && g_client.conn.fd >= 0 ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeSetSendTo(JNIEnv *env, jobject thiz,
                                               jobjectArray names)
{
    (void)thiz;
    g_client.send_to_count = 0;
    if (!names) return;
    int len = (*env)->GetArrayLength(env, names);
    for (int i = 0; i < len && i < NCBP_MAX_CLIENTS; i++) {
        jstring name = (jstring)(*env)->GetObjectArrayElement(env, names, i);
        const char *c_name = (*env)->GetStringUTFChars(env, name, NULL);
        strncpy(g_client.send_to[g_client.send_to_count++], c_name, NCBP_MAX_DEVICE_NAME);
        (*env)->ReleaseStringUTFChars(env, name, c_name);
        (*env)->DeleteLocalRef(env, name);
    }
}

JNIEXPORT void JNICALL
Java_com_ncbp_client_NcbpBridge_nativeSetRecvFrom(JNIEnv *env, jobject thiz,
                                                 jobjectArray names)
{
    (void)thiz;
    g_client.recv_from_count = 0;
    if (!names) return;
    int len = (*env)->GetArrayLength(env, names);
    for (int i = 0; i < len && i < NCBP_MAX_CLIENTS; i++) {
        jstring name = (jstring)(*env)->GetObjectArrayElement(env, names, i);
        const char *c_name = (*env)->GetStringUTFChars(env, name, NULL);
        strncpy(g_client.recv_from[g_client.recv_from_count++], c_name, NCBP_MAX_DEVICE_NAME);
        (*env)->ReleaseStringUTFChars(env, name, c_name);
        (*env)->DeleteLocalRef(env, name);
    }
}
