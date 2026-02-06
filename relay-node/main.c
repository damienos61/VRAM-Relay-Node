#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>

#include "core/vram_manager.h"
#include "core/scheduler.h"
#include "core/tensor_cache.h"
#include "net/socket_server.h"
#include "net/discovery.h"
#include "net/protocol.h"
#include "ai/llm_backend.h"

static VRAMManager* global_vram = NULL;
static volatile bool running = true;

// --- Interruption Propre ---
void signal_handler(int sig) {
    printf("\n[System] Signal %d reçu. Fermeture sécurisée...\n", sig);
    running = false;
}

// --- Dispatcher de Requêtes (Le Coeur Logique) ---
void handle_client_packet(uint32_t type, const void* data, size_t size,
                         void** response, size_t* response_size, void* user_data) {
    (void)user_data;
    
    switch (type) {
        case PACKET_PING:
            printf("[Net] Ping reçu.\n");
            *response = strdup("PONG");
            *response_size = 5;
            break;

        case PACKET_CAPABILITIES: {
            CapabilitiesResponse caps = {0};
            caps.total_vram = global_vram ? global_vram->total_memory : 0;
            caps.free_vram = global_vram ? global_vram->free_memory : 0;
            caps.gpu_count = global_vram ? global_vram->gpu_count : 0;
            caps.supports_cuda = 1; 
            gethostname(caps.gpu_name, 128);

            *response = malloc(sizeof(CapabilitiesResponse));
            memcpy(*response, &caps, sizeof(caps));
            *response_size = sizeof(CapabilitiesResponse);
            break;
        }

        case PACKET_INFERENCE_REQUEST: {
            // Ici, on délègue au scheduler pour ne pas bloquer le thread réseau
            printf("[AI] Requête d'inférence reçue (%zu bytes)\n", size);
            char* output = malloc(1024);
            if (llm_generate(NULL, (const char*)data, output, 1024, NULL)) {
                *response = output;
                *response_size = strlen(output) + 1;
            }
            break;
        }

        default:
            printf("[Net] Paquet type 0x%X ignoré.\n", type);
            break;
    }
}

// --- Thread de Monitoring ---
void* monitor_thread(void* arg) {
    while (running) {
        sleep(5);
        if (global_vram) {
            printf("[Stats] VRAM Libre: %zu MB | Cache: %zu items\n", 
                   global_vram->free_memory / (1024*1024), 
                   get_cache_count());
        }
    }
    return NULL;
}

// --- Point d'Entrée ---
int main(int argc, char** argv) {
    printf("==========================================\n");
    printf("   VRAM RELAY NODE v1.0 - Alpha Release   \n");
    printf("==========================================\n");

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // 1. Initialisation Core
    global_vram = vram_manager_init(1); // Utilise GPU 0
    if (!global_vram) return 1;

    init_tensor_cache(512 * 1024 * 1024); // 512MB de cache
    scheduler_init(4); // 4 threads de calcul

    // 2. Initialisation Backend IA
    llm_backend_init(0);

    // 3. Lancement des Services Réseau
    if (!discovery_start(8765)) {
        fprintf(stderr, "[Err] Échec du service Discovery\n");
    }

    if (!socket_server_start(8765, handle_client_packet, NULL)) {
        fprintf(stderr, "[Err] Échec du Socket Server\n");
        return 1;
    }

    // 4. Monitoring
    pthread_t mon_tid;
    pthread_create(&mon_tid, NULL, monitor_thread, NULL);

    printf("\n[System] Node prêt et visible sur le réseau.\n");
    
    while (running) {
        pause(); // Attend un signal pour ne pas consommer de CPU inutilement
    }

    // --- Shutdown ---
    printf("[System] Nettoyage des ressources...\n");
    discovery_stop();
    socket_server_stop();
    scheduler_shutdown();
    vram_manager_free(global_vram);

    printf("[System] Node arrêté proprement.\n");
    return 0;
}