#ifndef TENSOR_CACHE_H
#define TENSOR_CACHE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Initialise le cache de tenseurs.
 * @param max_size Taille maximale cumulée autorisée en VRAM (en octets).
 */
void tensor_cache_init(size_t max_size);

/**
 * @brief Insère un tenseur dans le cache.
 * Effectue automatiquement une éviction LRU si l'espace est insuffisant.
 * * @param key Identifiant unique du tenseur.
 * @param host_data Pointeur vers les données sur le CPU à uploader.
 * @param size Taille des données en octets.
 * @return true si l'insertion a réussi, false en cas d'erreur CUDA ou mémoire.
 */
bool tensor_cache_put(const char* key, void* host_data, size_t size);

/**
 * @brief Récupère un tenseur du cache et le rapatrie sur le CPU.
 * @param key Identifiant du tenseur.
 * @param out_size Pointeur vers une variable pour recevoir la taille du tenseur.
 * @return Un nouveau pointeur CPU (malloc) contenant les données, ou NULL si miss.
 * @note L'appelant est responsable de libérer (free) le pointeur retourné.
 */
void* tensor_cache_get(const char* key, size_t* out_size);

/**
 * @brief Supprime l'élément le moins récemment utilisé (LRU).
 * Généralement appelée en interne par tensor_cache_put.
 */
void tensor_cache_evict_lru(void);

/**
 * @brief Vide intégralement le cache et libère la VRAM associée.
 */
void tensor_cache_clear(void);

/**
 * @brief Récupère les métriques d'utilisation du cache.
 * @param size Pointeur vers la taille actuelle occupée en octets.
 * @param entries Pointeur vers le nombre total de tenseurs stockés.
 */
void tensor_cache_stats(size_t* size, size_t* entries);

/**
 * @brief Vérifie si une clé existe dans le cache sans transférer de données.
 */
bool tensor_cache_exists(const char* key);

#endif // TENSOR_CACHE_H