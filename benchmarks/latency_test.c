#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "../protocol/packet_format.h"

#define TEST_ITERATIONS 100
#define DATA_SIZE 1024

// Fonction utilitaire pour lire exactement N octets
static int read_exact(int fd, void *buf, size_t len) {
    size_t total = 0;
    char *ptr = (char *)buf;
    while (total < len) {
        ssize_t n = recv(fd, ptr + total, len - total, 0);
        if (n <= 0) return -1;
        total += n;
    }
    return 0;
}

void latency_test(const char* server_ip, int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, server_ip, &addr.sin_addr);

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        return;
    }

    printf("=== Benchmark VRAM-Relay ===\n");
    printf("Serveur: %s:%d | Itérations: %d\n\n", server_ip, port, TEST_ITERATIONS);

    char* test_data = malloc(DATA_SIZE);
    char* response_data = malloc(DATA_SIZE);
    memset(test_data, 'A', DATA_SIZE);

    double total_latency = 0, min_latency = 999999, max_latency = 0;

    

    for (int i = 0; i < TEST_ITERATIONS; i++) {
        struct timespec start, end;
        clock_gettime(CLOCK_MONOTONIC, &start);

        // Construction du header conforme
        PacketHeader header = {0};
        header.magic = PACKET_MAGIC;
        header.type = PACKET_PING;
        header.data_size = (DATA_SIZE & 0xFFFFFF); // Respecte le champ 24 bits
        header.sequence_id = i;
        header.checksum = calculate_checksum(test_data, DATA_SIZE);

        // Envoi Header + Data
        send(sock, &header, sizeof(header), 0);
        send(sock, test_data, DATA_SIZE, 0);

        // Réception Header
        PacketHeader resp_header;
        if (read_exact(sock, &resp_header, sizeof(resp_header)) < 0) break;

        // Réception Data
        if (resp_header.data_size > 0) {
            read_exact(sock, response_data, resp_header.data_size);
        }

        clock_gettime(CLOCK_MONOTONIC, &end);

        double latency = (end.tv_sec - start.tv_sec) * 1000.0 +
                        (end.tv_nsec - start.tv_nsec) / 1000000.0;

        total_latency += latency;
        if (latency < min_latency) min_latency = latency;
        if (latency > max_latency) max_latency = latency;

        if (i % 10 == 0) printf("Progression: %d/%d (%.2f ms)\r", i, TEST_ITERATIONS, latency);
        fflush(stdout);
        
        usleep(10000); 
    }

    printf("\n\n=== Statistiques de Performance ===\n");
    printf("Moyenne: %.3f ms\n", total_latency / TEST_ITERATIONS);
    printf("Min/Max: %.3f / %.3f ms\n", min_latency, max_latency);
    
    // Calcul du débit réel (Total data envoyé + reçu / temps total)
    double total_seconds = total_latency / 1000.0;
    double mb_total = (double)(TEST_ITERATIONS * DATA_SIZE * 2) / (1024.0 * 1024.0);
    printf("Débit estimé: %.2f MB/s\n", mb_total / total_seconds);

    free(test_data);
    free(response_data);
    close(sock);
}