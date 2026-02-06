#include "socket_server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>

#define MAX_CLIENTS 128
#define MAX_PACKET_SIZE (10 * 1024 * 1024) // Limite à 10MB pour éviter les attaques DoS

typedef struct {
    int socket;
    struct sockaddr_in address;
    pthread_t thread;
    volatile bool running;
    ClientHandler handler;
    void* user_data;
} ClientConnection;

typedef struct {
    int server_socket;
    volatile bool running;
    pthread_t accept_thread;
    ClientConnection clients[MAX_CLIENTS];
    pthread_mutex_t clients_mutex;
    ClientHandler default_handler;
    void* user_data;
} SocketServer;

static SocketServer server_instance = { .running = false, .clients_mutex = PTHREAD_MUTEX_INITIALIZER };

// --- Gestion d'un Client ---

static void* handle_client(void* arg) {
    ClientConnection* client = (ClientConnection*)arg;
    
    printf("[Net] Client connecté : %s\n", inet_ntoa(client->address.sin_addr));

    while (client->running) {
        PacketHeader header;
        
        // 1. Lire l'en-tête (Full Read)
        ssize_t n = recv(client->socket, &header, sizeof(header), MSG_WAITALL);
        if (n <= 0) break;

        // 2. Validation de sécurité
        if (header.magic != PACKET_MAGIC) {
            fprintf(stderr, "[Net] Magic number invalide de %s\n", inet_ntoa(client->address.sin_addr));
            break;
        }

        if (header.data_size > MAX_PACKET_SIZE) {
            fprintf(stderr, "[Net] Paquet trop large (%u bytes). Rejet.\n", header.data_size);
            break;
        }

        // 3. Lire les données associées
        void* buffer = NULL;
        if (header.data_size > 0) {
            buffer = malloc(header.data_size);
            if (!buffer) break;

            ssize_t data_read = recv(client->socket, buffer, header.data_size, MSG_WAITALL);
            if (data_read != (ssize_t)header.data_size) {
                free(buffer);
                break;
            }
        }

        // 4. Traitement via le Handler
        if (client->handler) {
            void* response = NULL;
            size_t resp_size = 0;

            client->handler(header.type, buffer, header.data_size, &response, &resp_size, client->user_data);

            // 5. Envoi de la réponse
            if (response && resp_size > 0) {
                PacketHeader resp_h = { .magic = PACKET_MAGIC, .type = header.type, .data_size = (uint32_t)resp_size };
                
                // On envoie l'header puis le body
                if (send(client->socket, &resp_h, sizeof(resp_h), 0) > 0) {
                    send(client->socket, response, resp_size, 0);
                }
                free(response);
            }
        }
        if (buffer) free(buffer);
    }

    printf("[Net] Déconnexion : %s\n", inet_ntoa(client->address.sin_addr));
    close(client->socket);
    
    pthread_mutex_lock(&server_instance.clients_mutex);
    client->running = false;
    pthread_mutex_unlock(&server_instance.clients_mutex);
    
    return NULL;
}

// --- Boucle d'acceptation ---

static void* accept_connections(void* arg) {
    while (server_instance.running) {
        struct sockaddr_in c_addr;
        socklen_t c_len = sizeof(c_addr);
        int c_sock = accept(server_instance.server_socket, (struct sockaddr*)&c_addr, &c_len);

        if (c_sock < 0) {
            if (server_instance.running) perror("Accept error");
            continue;
        }

        pthread_mutex_lock(&server_instance.clients_mutex);
        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!server_instance.clients[i].running) {
                slot = i;
                break;
            }
        }

        if (slot != -1) {
            server_instance.clients[slot].socket = c_sock;
            server_instance.clients[slot].address = c_addr;
            server_instance.clients[slot].running = true;
            server_instance.clients[slot].handler = server_instance.default_handler;
            server_instance.clients[slot].user_data = server_instance.user_data;
            pthread_create(&server_instance.clients[slot].thread, NULL, handle_client, &server_instance.clients[slot]);
            pthread_detach(server_instance.clients[slot].thread); // On détache pour libérer les ressources auto
        } else {
            close(c_sock);
        }
        pthread_mutex_unlock(&server_instance.clients_mutex);
    }
    return NULL;
}

bool socket_server_start(int port, ClientHandler handler, void* user_data) {
    server_instance.server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_instance.server_socket < 0) return false;

    int opt = 1;
    setsockopt(server_instance.server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = INADDR_ANY, .sin_port = htons(port) };

    if (bind(server_instance.server_socket, (struct sockaddr*)&addr, sizeof(addr)) < 0) return false;
    if (listen(server_instance.server_socket, 32) < 0) return false;

    server_instance.default_handler = handler;
    server_instance.user_data = user_data;
    server_instance.running = true;

    return pthread_create(&server_instance.accept_thread, NULL, accept_connections, NULL) == 0;
}