#ifndef RELAY_CLIENT_H
#define RELAY_CLIENT_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "../../relay-node/net/protocol.h"

/**
 * @brief Structure d'un paquet complet en mémoire client.
 * Le champ 'data' est un tableau flexible (C99) qui permet d'allouer
 * header et données dans un seul bloc contigu.
 */
typedef struct {
    PacketHeader header;
    uint8_t data[]; 
} Packet;

/**
 * @brief État de la connexion active.
 */
typedef struct {
    int socket_fd;
    bool connected;
} RelayConnection;

// --- Cycle de vie du client ---

/**
 * @brief Initialise les ressources globales du client (mutex, etc.).
 */
bool relay_client_init(void);

/**
 * @brief Tente une connexion TCP vers un Relay Node.
 */
bool connect_to_server(const char* ip_address, uint16_t port);

/**
 * @brief Ferme la connexion proprement.
 */
void disconnect_from_server(void);

/**
 * @brief Libère toutes les ressources avant la fermeture de l'app.
 */
void relay_client_cleanup(void);

// --- Communication ---

/**
 * @brief Envoie une requête et attend une réponse (Bloquant avec timeout).
 * @return Un pointeur vers un Packet (doit être libéré avec free() après usage).
 */
Packet* send_request(PacketType type, const void* data, size_t size, int timeout_ms);

/**
 * @brief Envoie un paquet simple sans attendre de réponse.
 */
bool send_packet(PacketType type, const void* data, size_t size);

/**
 * @brief Écoute le socket pour recevoir le prochain paquet entrant.
 */
Packet* receive_packet(int timeout_ms);

// --- Fonctions de haut niveau (Wrappers) ---

/**
 * @brief Récupère l'état du GPU distant (VRAM, nom, etc.).
 */
bool get_server_capabilities(CapabilitiesResponse* caps);

/**
 * @brief Demande au serveur de charger un modèle spécifique.
 */
bool load_remote_model(const char* model_name, bool use_gpu, int* model_id);

/**
 * @brief Découvre les serveurs sur le réseau Wi-Fi local via UDP.
 */
int discover_relay_servers(int timeout_ms);

#endif // RELAY_CLIENT_H