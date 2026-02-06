#include "llm_backend.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <cuda_runtime.h>
#include <unistd.h>

#define MAX_MODELS 8

typedef struct {
    char model_name[256];
    void* model_data; // Pointeur vers la mémoire (Host ou Device)
    size_t model_size;
    bool is_loaded;
    bool use_gpu;
} LLMModel;

static LLMModel loaded_models[MAX_MODELS];
static pthread_mutex_t models_mutex = PTHREAD_MUTEX_INITIALIZER;

// --- Initialisation ---
bool llm_backend_init(int gpu_device) {
    pthread_mutex_lock(&models_mutex);
    memset(loaded_models, 0, sizeof(loaded_models));
    
    if (gpu_device >= 0) {
        if (cudaSetDevice(gpu_device) != cudaSuccess) {
            pthread_mutex_unlock(&models_mutex);
            return false;
        }
    }
    pthread_mutex_unlock(&models_mutex);
    return true;
}

// --- Chargement Intelligent ---
LLMModel* llm_load_model(const char* model_path, bool use_gpu) {
    pthread_mutex_lock(&models_mutex);
    
    int slot = -1;
    for (int i = 0; i < MAX_MODELS; i++) {
        if (!loaded_models[i].is_loaded) { slot = i; break; }
    }

    if (slot == -1) {
        pthread_mutex_unlock(&models_mutex);
        return NULL;
    }

    FILE* file = fopen(model_path, "rb");
    if (!file) { pthread_mutex_unlock(&models_mutex); return NULL; }

    fseek(file, 0, SEEK_END);
    size_t f_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    void* final_ptr = NULL;

    if (use_gpu) {
        // Optimisation : Utilisation de "Pinned Memory" pour un transfert vers GPU ultra-rapide
        void* host_buffer;
        cudaMallocHost(&host_buffer, f_size); 
        fread(host_buffer, 1, f_size, file);
        
        cudaMalloc(&final_ptr, f_size);
        cudaMemcpy(final_ptr, host_buffer, f_size, cudaMemcpyHostToDevice);
        
        cudaFreeHost(host_buffer); // Libère la mémoire tampon CPU
    } else {
        final_ptr = malloc(f_size);
        fread(final_ptr, 1, f_size, file);
    }

    fclose(file);

    LLMModel* m = &loaded_models[slot];
    strncpy(m->model_name, model_path, 255);
    m->model_data = final_ptr;
    m->model_size = f_size;
    m->use_gpu = use_gpu;
    m->is_loaded = true;

    pthread_mutex_unlock(&models_mutex);
    return m;
}

// --- Inférence ---
bool llm_generate(LLMModel* m, const char* prompt, char* output, int max_len, GenerationConfig* cfg) {
    if (!m || !m->is_loaded) return false;

    // Simulation d'une latence d'inférence réelle
    // 
    
    // Logique de simulation basée sur ton code
    const char* responses[] = {
        "Réponse du Relay-Node: Inférence terminée sur GPU.",
        "Capacité VRAM disponible: OK. Tenseurs synchronisés.",
        "Le client Android reçoit actuellement ce stream via LZ4."
    };
    
    int idx = (prompt[0] + strlen(prompt)) % 3;
    strncpy(output, responses[idx], max_len - 1);
    
    // Simule le temps de calcul (Tokens par seconde)
    usleep(200000); 

    return true;
}

void llm_unload_model(LLMModel* m) {
    if (!m) return;
    pthread_mutex_lock(&models_mutex);
    if (m->is_loaded) {
        if (m->use_gpu) cudaFree(m->model_data);
        else free(m->model_data);
        m->is_loaded = false;
    }
    pthread_mutex_unlock(&models_mutex);
}