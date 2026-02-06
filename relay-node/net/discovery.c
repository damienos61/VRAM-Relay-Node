#include "discovery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>

#define DISCOVERY_PORT 8766
#define DISCOVERY_MAGIC 0x4456524D  // 'DVRM'
#define BROADCAST_INTERVAL 5 

static DiscoveryServer discovery_server;

// --- Thread de Broadcast (Serveur) ---
static void* broadcast_presence(void* arg) {
    (void)arg;
    
    DiscoveryPacket packet = {0};
    packet.magic = DISCOVERY_MAGIC;
    packet.port = discovery_server.service_port;
    // On expose les capacités dynamiquement ici
    packet.capabilities = 0x07; // GPU | LLM | VISION
    gethostname(packet.hostname, sizeof(packet.hostname));
    
    printf("[Discovery] Diffusion active sur le port %d...\n", DISCOVERY_PORT);

    while (discovery_server.running) {
        ssize_t sent = sendto(discovery_server.socket, &packet, sizeof(packet), 0,
                             (struct sockaddr*)&discovery_server.broadcast_addr,
                             sizeof(discovery_server.broadcast_addr));
        
        if (sent < 0) perror("[Discovery] Sendto error");
        
        // Sommeil interruptible plus fin que sleep()
        for (int i = 0; i < BROADCAST_INTERVAL && discovery_server.running; i++) {
            sleep(1);
        }
    }
    return NULL;
}

bool discovery_start(uint16_t service_port) {
    discovery_server.socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (discovery_server.socket < 0) return false;

    // 1. Autoriser le Broadcast
    int broadcast_enable = 1;
    setsockopt(discovery_server.socket, SOL_SOCKET, SO_BROADCAST, &broadcast_enable, sizeof(broadcast_enable));

    // 2. Optionnel : Autoriser la réutilisation pour lancer plusieurs instances sur la même machine
    int reuse = 1;
    setsockopt(discovery_server.socket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    memset(&discovery_server.broadcast_addr, 0, sizeof(discovery_server.broadcast_addr));
    discovery_server.broadcast_addr.sin_family = AF_INET;
    discovery_server.broadcast_addr.sin_port = htons(DISCOVERY_PORT);
    discovery_server.broadcast_addr.sin_addr.s_addr = htonl(INADDR_BROADCAST); // 255.255.255.255

    discovery_server.service_port = service_port;
    discovery_server.running = true;

    if (pthread_create(&discovery_server.broadcast_thread, NULL, broadcast_presence, NULL) != 0) {
        close(discovery_server.socket);
        return false;
    }

    return true;
}

void discovery_stop() {
    discovery_server.running = false;
    pthread_join(discovery_server.broadcast_thread, NULL);
    close(discovery_server.socket);
}