#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <stdint.h>
#include <stdbool.h>
#include <arpa/inet.h>

/**
 * @brief Masques de capacités pour le serveur.
 * Permet au client de filtrer les serveurs par fonctionnalités.
 */
#define CAPABILITY_GPU    (1 << 0)
#define CAPABILITY_LLM    (1 << 1)
#define CAPABILITY_VISION (1 << 2)
#define CAPABILITY_VRAM_8G (1 << 3)

/**
 * @brief Paquet de découverte UDP (envoyé en broadcast).
 * Utilise packed pour garantir l'alignement binaire avec Android.
 */
#pragma pack(push, 1)
typedef struct {
    uint32_t magic;         // DISCOVERY_MAGIC (0x4456524D)
    uint16_t port;          // Port TCP du service SocketServer
    uint8_t  capabilities;  // Masque de bits des fonctionnalités
    char     hostname[64];  // Nom lisible du serveur (ex: "Workstation-RTX4090")
} DiscoveryPacket;
#pragma pack(pop)

/**
 * @brief Structure pour stocker les informations des serveurs trouvés.
 */
typedef struct {
    uint32_t ip_address;
    char     ip_string[16];
    uint16_t port;
    uint8_t  capabilities;
    char     hostname[64];
} ServerInfo;

// --- API de découverte ---

/**
 * @brief Démarre le broadcast UDP pour annoncer la présence du serveur.
 * @param service_port Le port TCP sur lequel le serveur principal écoute.
 */
bool discovery_start(uint16_t service_port);

/**
 * @brief Arrête le thread de broadcast.
 */
void discovery_stop(void);

/**
 * @brief (Côté Client/Debug) Scanne le réseau pour trouver des serveurs actifs.
 * @param servers Tableau de structures à remplir.
 * @param max_servers Taille maximale du tableau.
 * @param timeout_ms Temps d'écoute en millisecondes.
 * @return Nombre de serveurs trouvés, ou -1 en cas d'erreur.
 */
int discover_servers(ServerInfo* servers, int max_servers, int timeout_ms);

#endif // DISCOVERY_H