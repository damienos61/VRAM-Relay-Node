#include <jni.h>
#include <string.h>
#include <stdlib.h>
#include "relay_client.h"

// --- Helpers pour manipuler les objets Java ---

jobject create_server_info(JNIEnv* env, ServerInfo* info) {
    jclass cls = (*env)->FindClass(env, "com/vramrelay/client/VRAMRelayClient$ServerInfo");
    jmethodID constructor = (*env)->GetMethodID(env, cls, "<init>", "()V");
    jobject obj = (*env)->NewObject(env, cls, constructor);

    jfieldID f_ip = (*env)->GetFieldID(env, cls, "ipAddress", "Ljava/lang/String;");
    jfieldID f_host = (*env)->GetFieldID(env, cls, "hostname", "Ljava/lang/String;");
    jfieldID f_port = (*env)->GetFieldID(env, cls, "port", "I");
    jfieldID f_caps = (*env)->GetFieldID(env, cls, "capabilities", "I");

    (*env)->SetObjectField(env, obj, f_ip, (*env)->NewStringUTF(env, info->ip_string));
    (*env)->SetObjectField(env, obj, f_host, (*env)->NewStringUTF(env, info->hostname));
    (*env)->SetIntField(env, obj, f_port, info->port);
    (*env)->SetIntField(env, obj, f_caps, info->capabilities);

    return obj;
}

// --- Implémentations des méthodes natives ---

JNIEXPORT jboolean JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeInit(JNIEnv *env, jobject thiz) {
    return relay_client_init();
}

JNIEXPORT void JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeCleanup(JNIEnv *env, jobject thiz) {
    relay_client_cleanup();
}

JNIEXPORT jint JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeDiscoverServers(JNIEnv *env, jobject thiz, jint timeout_ms) {
    return discover_relay_servers(timeout_ms);
}

JNIEXPORT jobjectArray JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeGetDiscoveredServers(JNIEnv *env, jobject thiz) {
    int count = 0;
    const ServerInfo* servers = get_discovered_servers(&count);

    jclass cls = (*env)->FindClass(env, "com/vramrelay/client/VRAMRelayClient$ServerInfo");
    jobjectArray array = (*env)->NewObjectArray(env, count, cls, NULL);

    for (int i = 0; i < count; i++) {
        jobject obj = create_server_info(env, (ServerInfo*)&servers[i]);
        (*env)->SetObjectArrayElement(env, array, i, obj);
        (*env)->DeleteLocalRef(env, obj);
    }
    return array;
}

JNIEXPORT jboolean JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeConnect(JNIEnv *env, jobject thiz, jstring ip, jint port) {
    const char* native_ip = (*env)->GetStringUTFChars(env, ip, NULL);
    bool result = connect_to_server(native_ip, (uint16_t)port);
    (*env)->ReleaseStringUTFChars(env, ip, native_ip);
    return result;
}

JNIEXPORT void JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeDisconnect(JNIEnv *env, jobject thiz) {
    disconnect_from_server();
}

JNIEXPORT jobject JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeGetCapabilities(JNIEnv *env, jobject thiz) {
    CapabilitiesResponse caps;
    if (!get_server_capabilities(&caps)) return NULL;

    jclass cls = (*env)->FindClass(env, "com/vramrelay/client/VRAMRelayClient$Capabilities");
    jmethodID constructor = (*env)->GetMethodID(env, cls, "<init>", "()V");
    jobject obj = (*env)->NewObject(env, cls, constructor);

    (*env)->SetLongField(env, obj, (*env)->GetFieldID(env, cls, "totalVRAM", "J"), caps.total_vram);
    (*env)->SetLongField(env, obj, (*env)->GetFieldID(env, cls, "freeVRAM", "J"), caps.free_vram);
    (*env)->SetIntField(env, obj, (*env)->GetFieldID(env, cls, "gpuCount", "I"), caps.gpu_count);
    (*env)->SetBooleanField(env, obj, (*env)->GetFieldID(env, cls, "supportsCUDA", "Z"), caps.supports_cuda);
    (*env)->SetObjectField(env, obj, (*env)->GetFieldID(env, cls, "gpuName", "Ljava/lang/String;"), (*env)->NewStringUTF(env, caps.gpu_name));

    return obj;
}

JNIEXPORT jboolean JNICALL
Java_com_vramrelay_client_VRAMRelayClient_nativeLoadModel(JNIEnv *env, jobject thiz, jstring name, jboolean gpu) {
    const char* native_name = (*env)->GetStringUTFChars(env, name, NULL);
    int model_id = 0;
    bool result = load_remote_model(native_name, gpu, &model_id);
    (*env)->ReleaseStringUTFChars(env, name, native_name);
    return result;
}