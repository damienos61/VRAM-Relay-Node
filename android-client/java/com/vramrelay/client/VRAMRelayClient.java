package com.vramrelay.client;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import java.util.Arrays;
import java.util.List;

public class VRAMRelayClient {
    private static final String TAG = "VRAMRelayClient";
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    
    static {
        // Charge la bibliothèque générée par le NDK
        System.loadLibrary("relayclient");
    }
    
    // --- Modèles de données ---
    public static class ServerInfo {
        public String ipAddress;
        public String hostname;
        public int port;
        public int capabilities; // Utilise int pour correspondre au uint8_t/uint32_t du C
    }

    public static class Capabilities {
        public long totalVRAM;
        public long freeVRAM;
        public int gpuCount;
        public boolean supportsCUDA;
        public String gpuName;
    }

    public interface DiscoveryCallback {
        void onServersDiscovered(List<ServerInfo> servers);
        void onDiscoveryError(String error);
    }

    private boolean initialized = false;
    private ServerInfo connectedServer = null;

    // --- API Native (JNI) ---
    private native boolean nativeInit();
    private native void nativeCleanup();
    private native int nativeDiscoverServers(int timeoutMs);
    private native ServerInfo[] nativeGetDiscoveredServers();
    private native boolean nativeConnect(String ip, int port);
    private native void nativeDisconnect();
    private native Capabilities nativeGetCapabilities();
    private native boolean nativeLoadModel(String modelName, boolean useGPU);

    public VRAMRelayClient() { }

    public boolean initialize() {
        if (!initialized) {
            initialized = nativeInit();
        }
        return initialized;
    }

    /**
     * Découverte asynchrone avec retour sur le thread UI
     */
    public void discoverServers(int timeoutMs, DiscoveryCallback callback) {
        new Thread(() -> {
            int count = nativeDiscoverServers(timeoutMs);
            if (count > 0) {
                ServerInfo[] results = nativeGetDiscoveredServers();
                List<ServerInfo> list = Arrays.asList(results);
                // On repasse sur le thread principal pour le callback
                mainHandler.post(() -> callback.onServersDiscovered(list));
            } else {
                mainHandler.post(() -> callback.onDiscoveryError("Aucun node trouvé"));
            }
        }).start();
    }

    public boolean connect(ServerInfo server) {
        if (nativeConnect(server.ipAddress, server.port)) {
            this.connectedServer = server;
            return true;
        }
        return false;
    }

    public void disconnect() {
        nativeDisconnect();
        this.connectedServer = null;
    }

    public void cleanup() {
        nativeCleanup();
        initialized = false;
    }
}