#ifndef SOCKET_SERVER_H
#define SOCKET_SERVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PACKET_MAGIC 0x52454C59 // "RELY" en hexadécimal
#define DEFAULT_PORT 8080

/**
 * @brief Types de paquets circulant sur le réseau.
 */
typedef enum {
    PACKET_TYPE_AUTH = 1,       // Authentification du client Android
    PACKET_TYPE_TENSOR_DATA,    // Envoi/Réception de tenseurs
    PACKET_TYPE_INFERENCE_REQ,  // Requête d'exécution d'inférence
    PACKET_TYPE_STATUS,         // État du GPU / VRAM
    PACKET_TYPE_ERROR,          // Notification d'erreur
    PACKET_TYPE_PING_PONG       // Keep-alive
} PacketType;

/**
 * @brief En-tête de paquet binaire (Fixe : 12 octets).
 * Utilise l'attribut packed pour éviter le padding du compilateur.
 */
#pragma pack(push, 1)
typedef struct {
    uint32_t magic;      // Doit être égal à PACKET_MAGIC
    uint32_t type;       // PacketType
    uint32_t data_size;  // Taille des données qui suivent l'en-tête
} PacketHeader;
#pragma pack(pop)

/**
 * @brief Signature de la fonction de traitement des requêtes.
 */
typedef void (*ClientHandler)(uint32_t type, const void* input, size_t input_size,
                              void** output, size_t* output_size, void* user_data);

/**
 * @brief Statistiques d'état du serveur.
 */
typedef struct {
    int client_count;
    bool is_running;
    uint64_t total_bytes_received;
} ServerStats;

// --- API de contrôle ---

/**
 * @brief Démarre le serveur sur le port spécifié.
 * @param port Port TCP (ex: 8080).
 * @param handler Fonction de rappel pour traiter chaque paquet reçu.
 * @param user_data Pointeur optionnel vers un contexte global.
 */
bool socket_server_start(int port, ClientHandler handler, void* user_data);

/**
 * @brief Arrête proprement le serveur et ferme les sockets.
 */
void socket_server_stop(void);

/**
 * @brief Envoie un paquet à un client spécifique.
 */
bool socket_server_send_to(int client_id, uint32_t type, const void* data, size_t size);

/**
 * @brief Diffuse un message à tous les clients connectés.
 */
void socket_server_broadcast(uint32_t type, const void* data, size_t size);

/**
 * @brief Récupère les statistiques actuelles du serveur.
 */
void socket_server_get_stats(ServerStats* stats);

#endif // SOCKET_SERVER_H