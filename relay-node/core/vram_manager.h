#ifndef VRAM_MANAGER_H
#define VRAM_MANAGER_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>
#include <stdint.h>

/**
 * @brief Structure principale de gestion de la VRAM globale du noeud.
 */
typedef struct {
    int gpu_count;          // Nombre de GPUs NVIDIA détectés et utilisables
    size_t total_memory;    // Mémoire totale combinée (octets)
    size_t free_memory;     // Mémoire libre estimée au démarrage (octets)
    
    // Statistiques atomiques (pourraient être incrémentées via mutex)
    uint64_t cache_hits;
    uint64_t cache_misses;
    size_t current_usage;   // Utilisation actuelle du cache en octets
} VRAMManager;

// --- Cycle de vie ---

/**
 * @brief Initialise le contexte CUDA et les structures de gestion.
 * @param gpu_count Nombre de GPUs à piloter (0 pour auto-détection).
 * @return Un pointeur vers le manager alloué, ou NULL en cas d'échec CUDA.
 */
VRAMManager* vram_manager_init(int gpu_count);

/**
 * @brief Libère toutes les ressources allouées par le manager.
 */
void vram_manager_destroy(VRAMManager* manager);

// --- Gestion Mémoire Bas Niveau ---

void* vram_allocate(size_t size, int device_id);
void   vram_free(void* ptr, int device_id);
size_t get_available_vram(int device_id);

// --- Système de Cache de Tenseurs ---

/**
 * @brief Stocke un tenseur CPU vers le GPU avec une politique d'éviction LRU interne.
 * @param tensor_id Identifiant unique (ex: hash du modèle + nom du layer).
 * @param data Pointeur vers les données sur le Host (CPU).
 * @param size Taille en octets.
 * @param device_id Index du GPU cible.
 * @return true si le cache a réussi, false si la mémoire est saturée et verrouillée.
 */
bool cache_tensor(const char* tensor_id, const void* data, size_t size, int device_id);

/**
 * @brief Récupère un pointeur vers un tenseur déjà présent en VRAM.
 * @param out_size Pointeur pour récupérer la taille du tenseur trouvé.
 * @return Pointeur vers la VRAM (ne pas libérer manuellement), ou NULL si miss.
 */
void* get_cached_tensor(const char* tensor_id, size_t* out_size);

/**
 * @brief Marque un tenseur comme "utilisé" pour empêcher son éviction immédiate.
 */
void vram_lock_tensor(const char* tensor_id);
void vram_unlock_tensor(const char* tensor_id);

// --- Maintenance & Stats ---

/**
 * @brief Supprime les tenseurs non utilisés depuis N secondes.
 */
void cleanup_cache_expiry(int timeout_seconds);

/**
 * @brief Vide intégralement le cache VRAM.
 */
void clear_cache(void);

void get_cache_stats(uint64_t* hits, uint64_t* misses, size_t* used_memory);

#endif // VRAM_MANAGER_H