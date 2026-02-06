#include "relay_client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <errno.h>

#define CONNECT_TIMEOUT_SEC 5

static RelayConnection connection = { .socket_fd = -1, .connected = false };
static pthread_mutex_t socket_mutex = PTHREAD_MUTEX_INITIALIZER;

// --- Aide à la réception robuste ---
// Garantit que l'on lit exactement 'len' octets, même si le réseau fragmente
static int recv_all(int sock, void* buf, size_t len) {
    size_t total = 0;
    char* p = (char*)buf;
    while (total < len) {
        ssize_t n = recv(sock, p + total, len - total, 0);
        if (n <= 0) return -1;
        total += n;
    }
    return 0;
}

bool connect_to_server(const char* ip_address, uint16_t port) {
    pthread_mutex_lock(&socket_mutex);
    
    if (connection.connected) {
        close(connection.socket_fd);
    }

    connection.socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connection.socket_fd < 0) {
        pthread_mutex_unlock(&socket_mutex);
        return false;
    }

    // Timeout de connexion et d'opérations
    struct timeval tv = { .tv_sec = CONNECT_TIMEOUT_SEC, .tv_usec = 0 };
    setsockopt(connection.socket_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(connection.socket_fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port)
    };
    inet_pton(AF_INET, ip_address, &addr.sin_addr);

    if (connect(connection.socket_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        close(connection.socket_fd);
        connection.socket_fd = -1;
        pthread_mutex_unlock(&socket_mutex);
        return false;
    }

    connection.connected = true;
    pthread_mutex_unlock(&socket_mutex);
    return true;
}

Packet* receive_packet(int timeout_ms) {
    if (!connection.connected) return NULL;

    pthread_mutex_lock(&socket_mutex);

    // Ajustement dynamique du timeout si besoin
    struct timeval tv = { .tv_sec = timeout_ms / 1000, .tv_usec = (timeout_ms % 1000) * 1000 };
    setsockopt(connection.socket_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    PacketHeader header;
    if (recv_all(connection.socket_fd, &header, sizeof(header)) < 0) {
        pthread_mutex_unlock(&socket_mutex);
        return NULL; 
    }

    if (header.magic != PACKET_MAGIC) {
        pthread_mutex_unlock(&socket_mutex);
        return NULL;
    }

    // Allocation du paquet complet (Header + Data)
    Packet* pkt = malloc(sizeof(PacketHeader) + header.data_size);
    if (!pkt) {
        pthread_mutex_unlock(&socket_mutex);
        return NULL;
    }

    pkt->header = header;
    if (header.data_size > 0) {
        if (recv_all(connection.socket_fd, pkt->data, header.data_size) < 0) {
            free(pkt);
            pthread_mutex_unlock(&socket_mutex);
            return NULL;
        }
    }

    pthread_mutex_unlock(&socket_mutex);
    return pkt;
}

void relay_client_cleanup() {
    pthread_mutex_lock(&socket_mutex);
    if (connection.socket_fd >= 0) {
        close(connection.socket_fd);
        connection.socket_fd = -1;
    }
    connection.connected = false;
    pthread_mutex_unlock(&socket_mutex);
}