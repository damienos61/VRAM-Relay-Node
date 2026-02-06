#include "vram_manager.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <cuda_runtime.h>
#include <time.h>

#define MAX_TENSORS 1024
#define CACHE_MEM_LIMIT (2ULL * 1024 * 1024 * 1024) // Limite de 2GB pour le cache

// Macro pour la gestion propre des erreurs CUDA
#define CUDA_CHECK(ans) { gpuAssert((ans), __FILE__, __LINE__); }
inline void gpuAssert(cudaError_t code, const char *file, int line) {
    if (code != cudaSuccess) {
        fprintf(stderr, "GPUerror: %s %s %d\n", cudaGetErrorString(code), file, line);
    }
}

typedef struct {
    char tensor_id[64];
    void* data;          // Pointeur vers la mémoire GPU
    size_t size;
    int device_id;
    time_t last_access;
    bool is_locked;      // Empêche l'éviction si le tenseur est en cours d'utilisation
} TensorEntry;

static TensorEntry tensor_cache[MAX_TENSORS];
static size_t current_cache_usage = 0;
static pthread_mutex_t cache_mutex = PTHREAD_MUTEX_INITIALIZER;

// --- Initialisation ---
VRAMManager* vram_manager_init(int requested_gpu_count) {
    VRAMManager* manager = (VRAMManager*)calloc(1, sizeof(VRAMManager));
    if (!manager) return NULL;

    int actual_gpu_count;
    cudaError_t status = cudaGetDeviceCount(&actual_gpu_count);
    
    if (status != cudaSuccess || actual_gpu_count == 0) {
        fprintf(stderr, "[VRAM] Aucun GPU compatible détecté.\n");
        free(manager);
        return NULL;
    }

    manager->gpu_count = (actual_gpu_count < requested_gpu_count) ? actual_gpu_count : requested_gpu_count;
    
    for (int i = 0; i < manager->gpu_count; i++) {
        cudaSetDevice(i);
        size_t free_m, total_m;
        CUDA_CHECK(cudaMemGetInfo(&free_m, &total_m));
        manager->total_memory += total_m;
        manager->free_memory += free_m;
        printf("[VRAM] GPU %d initialisé: %zu MB libres\n", i, free_m / (1024 * 1024));
    }

    memset(tensor_cache, 0, sizeof(tensor_cache));
    return manager;
}

// --- Allocation Directe ---
void* vram_allocate(size_t size, int device_id) {
    void* ptr = NULL;
    CUDA_CHECK(cudaSetDevice(device_id));
    cudaError_t err = cudaMalloc(&ptr, size);
    if (err != cudaSuccess) return NULL;
    return ptr;
}

void vram_free(void* ptr, int device_id) {
    if (ptr) {
        cudaSetDevice(device_id);
        cudaFree(ptr);
    }
}

// --- Gestion du Cache (LRU) ---
bool cache_tensor(const char* tensor_id, void* host_data, size_t size, int device_id) {
    pthread_mutex_lock(&cache_mutex);

    // 1. Vérifier si le cache est plein ou si la taille dépasse la limite
    while (current_cache_usage + size > CACHE_MEM_LIMIT) {
        int lru_idx = -1;
        time_t oldest = time(NULL);

        for (int i = 0; i < MAX_TENSORS; i++) {
            if (tensor_cache[i].data != NULL && !tensor_cache[i].is_locked) {
                if (tensor_cache[i].last_access <= oldest) {
                    oldest = tensor_cache[i].last_access;
                    lru_idx = i;
                }
            }
        }

        if (lru_idx != -1) {
            vram_free(tensor_cache[lru_idx].data, tensor_cache[lru_idx].device_id);
            current_cache_usage -= tensor_cache[lru_idx].size;
            tensor_cache[lru_idx].data = NULL;
        } else {
            // Impossible de libérer de l'espace (tout est locké)
            pthread_mutex_unlock(&cache_mutex);
            return false;
        }
    }

    // 2. Trouver un slot vide
    int slot = -1;
    for (int i = 0; i < MAX_TENSORS; i++) {
        if (tensor_cache[i].data == NULL) {
            slot = i;
            break;
        }
    }

    if (slot == -1) {
        pthread_mutex_unlock(&cache_mutex);
        return false;
    }

    // 3. Allocation et Transfert
    void* gpu_ptr = vram_allocate(size, device_id);
    if (!gpu_ptr) {
        pthread_mutex_unlock(&cache_mutex);
        return false;
    }

    CUDA_CHECK(cudaMemcpy(gpu_ptr, host_data, size, cudaMemcpyHostToDevice));

    // 4. Enregistrement
    strncpy(tensor_cache[slot].tensor_id, tensor_id, 63);
    tensor_cache[slot].data = gpu_ptr;
    tensor_cache[slot].size = size;
    tensor_cache[slot].device_id = device_id;
    tensor_cache[slot].last_access = time(NULL);
    tensor_cache[slot].is_locked = false;
    
    current_cache_usage += size;

    pthread_mutex_unlock(&cache_mutex);
    return true;
}