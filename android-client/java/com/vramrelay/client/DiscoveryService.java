package com.vramrelay.client;

import android.app.Service;
import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;
import android.util.Log;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

/**
 * Service gérant la découverte automatique des Relay Nodes sur le réseau Wi-Fi.
 */
public class DiscoveryService extends Service {
    private static final String TAG = "VRAMDiscoveryService";
    private static final int SCAN_INTERVAL_SEC = 20; // Plus fréquent pour la réactivité
    private static final int SCAN_TIMEOUT_MS = 3000;

    private final IBinder binder = new LocalBinder();
    private VRAMRelayClient relayClient;
    private ScheduledExecutorService scheduler;
    
    private List<VRAMRelayClient.ServerInfo> discoveredServers = new ArrayList<>();
    private DiscoveryListener listener;

    public interface DiscoveryListener {
        void onServersUpdated(List<VRAMRelayClient.ServerInfo> servers);
        void onServerConnected(VRAMRelayClient.ServerInfo server);
        void onServerDisconnected();
    }

    public class LocalBinder extends Binder {
        public DiscoveryService getService() {
            return DiscoveryService.this;
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        Log.d(TAG, "Service initialisé");
        relayClient = new VRAMRelayClient();
        relayClient.initialize();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        startAutomaticDiscovery();
        return START_STICKY;
    }

    /**
     * Utilise un ScheduledExecutorService plutôt qu'un Timer pour une 
     * meilleure gestion des threads Android et éviter les crashs.
     */
    private void startAutomaticDiscovery() {
        if (scheduler != null && !scheduler.isShutdown()) return;

        scheduler = Executors.newSingleThreadScheduledExecutor();
        scheduler.scheduleAtFixedRate(this::performDiscovery, 0, SCAN_INTERVAL_SEC, TimeUnit.SECONDS);
    }

    private void performDiscovery() {
        relayClient.discoverServers(SCAN_TIMEOUT_MS, new VRAMRelayClient.DiscoveryCallback() {
            @Override
            public void onServersDiscovered(List<VRAMRelayClient.ServerInfo> servers) {
                discoveredServers = servers;
                if (listener != null) {
                    listener.onServersUpdated(new ArrayList<>(servers));
                }
            }

            @Override
            public void onDiscoveryError(String error) {
                Log.e(TAG, "Scan échoué: " + error);
            }
        });
    }

    public void setDiscoveryListener(DiscoveryListener listener) {
        this.listener = listener;
        // Notifier immédiatement le nouveau listener de la liste actuelle
        if (listener != null && !discoveredServers.isEmpty()) {
            listener.onServersUpdated(new ArrayList<>(discoveredServers));
        }
    }

    public boolean connectToServer(VRAMRelayClient.ServerInfo server) {
        // Exécution sur un thread séparé car le réseau est bloquant
        new Thread(() -> {
            if (relayClient.connect(server)) {
                if (listener != null) listener.onServerConnected(server);
            }
        }).start();
        return true; // Retourne vrai pour indiquer que la tentative est lancée
    }

    public void disconnect() {
        relayClient.disconnect();
        if (listener != null) listener.onServerDisconnected();
    }

    @Override
    public void onDestroy() {
        stopDiscovery();
        relayClient.cleanup();
        super.onDestroy();
    }

    private void stopDiscovery() {
        if (scheduler != null) {
            scheduler.shutdownNow();
            scheduler = null;
        }
    }

    @Override
    public IBinder onBind(Intent intent) {
        return binder;
    }
    
    public VRAMRelayClient getRelayClient() {
        return relayClient;
    }
}