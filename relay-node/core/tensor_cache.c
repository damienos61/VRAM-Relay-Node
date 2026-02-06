#include "tensor_cache.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <cuda_runtime.h>
#include <time.h>

#define HASH_TABLE_SIZE 1024

typedef struct CacheNode {
    char key[256];
    void* gpu_ptr;
    size_t size;
    time_t last_access;
    
    // Pour la gestion des collisions dans la Hash Table
    struct CacheNode* hash_next;
    
    // Pour la liste LRU (Doublement chaînée)
    struct CacheNode* lru_prev;
    struct CacheNode* lru_next;
} CacheNode;

static CacheNode* hash_table[HASH_TABLE_SIZE];
static CacheNode *lru_head = NULL, *lru_tail = NULL; // Head = MRU, Tail = LRU

static pthread_mutex_t cache_mutex = PTHREAD_MUTEX_INITIALIZER;
static size_t total_cache_size = 0;
static size_t max_cache_size = 1024 * 1024 * 1024;

// --- Utilitaires Internes ---

static unsigned int hash_key(const char* key) {
    unsigned int hash = 5381;
    int c;
    while ((c = *key++)) hash = ((hash << 5) + hash) + c;
    return hash % HASH_TABLE_SIZE;
}

// Déplace un noeud au sommet de la liste LRU (Most Recently Used)
static void move_to_mru(CacheNode* node) {
    if (node == lru_head) return;
    
    // Détacher
    if (node->lru_prev) node->lru_prev->lru_next = node->lru_next;
    if (node->lru_next) node->lru_next->lru_prev = node->lru_prev;
    if (node == lru_tail) lru_tail = node->lru_prev;

    // Placer en tête
    node->lru_next = lru_head;
    node->lru_prev = NULL;
    if (lru_head) lru_head->lru_prev = node;
    lru_head = node;
    if (!lru_tail) lru_tail = node;
}

// --- API ---

void tensor_cache_init(size_t max_size) {
    pthread_mutex_lock(&cache_mutex);
    memset(hash_table, 0, sizeof(hash_table));
    lru_head = lru_tail = NULL;
    max_cache_size = max_size;
    total_cache_size = 0;
    pthread_mutex_unlock(&cache_mutex);
}

bool tensor_cache_put(const char* key, void* host_data, size_t size) {
    if (size > max_cache_size) return false;

    pthread_mutex_lock(&cache_mutex);

    // 1. Éviction agressive si nécessaire
    while (total_cache_size + size > max_cache_size && lru_tail != NULL) {
        CacheNode* victim = lru_tail;
        
        // Retirer de la table de hachage
        unsigned int v_idx = hash_key(victim->key);
        CacheNode **curr = &hash_table[v_idx];
        while (*curr && *curr != victim) curr = &((*curr)->hash_next);
        if (*curr) *curr = victim->hash_next;

        // Retirer de la liste LRU
        lru_tail = victim->lru_prev;
        if (lru_tail) lru_tail->lru_next = NULL;
        else lru_head = NULL;

        cudaFree(victim->gpu_ptr);
        total_cache_size -= victim->size;
        free(victim);
    }

    // 2. Création du nouveau noeud
    unsigned int index = hash_key(key);
    CacheNode* node = calloc(1, sizeof(CacheNode));
    if (!node) { pthread_mutex_unlock(&cache_mutex); return false; }

    if (cudaMalloc(&node->gpu_ptr, size) != cudaSuccess) {
        free(node);
        pthread_mutex_unlock(&cache_mutex);
        return false;
    }

    cudaMemcpy(node->gpu_ptr, host_data, size, cudaMemcpyHostToDevice);
    strncpy(node->key, key, 255);
    node->size = size;
    node->last_access = time(NULL);

    // 3. Insertion (Hash + LRU)
    node->hash_next = hash_table[index];
    hash_table[index] = node;
    
    node->lru_next = lru_head;
    if (lru_head) lru_head->lru_prev = node;
    lru_head = node;
    if (!lru_tail) lru_tail = node;

    total_cache_size += size;
    pthread_mutex_unlock(&cache_mutex);
    return true;
}

void* tensor_cache_get(const char* key, size_t* out_size) {
    pthread_mutex_lock(&cache_mutex);

    unsigned int index = hash_key(key);
    CacheNode* node = hash_table[index];

    while (node) {
        if (strcmp(node->key, key) == 0) {
            node->last_access = time(NULL);
            move_to_mru(node);

            // Allocation CPU pour le retour (Note: l'appelant doit free ce pointeur)
            void* host_ptr = malloc(node->size);
            if (host_ptr) {
                cudaMemcpy(host_ptr, node->gpu_ptr, node->size, cudaMemcpyDeviceToHost);
                if (out_size) *out_size = node->size;
            }
            pthread_mutex_unlock(&cache_mutex);
            return host_ptr;
        }
        node = node->hash_next;
    }

    pthread_mutex_unlock(&cache_mutex);
    return NULL;
}