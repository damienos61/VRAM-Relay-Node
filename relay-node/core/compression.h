#ifndef COMPRESSION_H
#define COMPRESSION_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Algorithmes de compression supportés.
 */
typedef enum {
    COMPRESS_NONE = 0,
    COMPRESS_ZLIB = 1,
    COMPRESS_LZ4  = 2,
    COMPRESS_ZSTD = 3  // Optionnel pour évolutions futures
} CompressionAlgo;

/**
 * @brief Structure de transport pour les données compressées.
 * Cette structure est conçue pour être "binary-safe" lors du transfert réseau.
 */
typedef struct {
    uint32_t algorithm;       // Algorithme utilisé (CompressionAlgo)
    uint64_t original_size;   // Taille avant compression
    uint64_t compressed_size; // Taille actuelle dans le champ data
    uint8_t  data[];          // Flexible Array Member (C99) : les données suivent ici
} CompressedData;

// --- Fonctions de Compression ---

/**
 * @brief Compresse des données avec ZLIB.
 * Idéal pour les gros transferts de modèles ou si la bande passante est très limitée.
 */
CompressedData* compress_zlib(const void* data, size_t size, int level);

/**
 * @brief Compresse des données avec LZ4.
 * Idéal pour le streaming temps-réel (LLM, Vidéo) grâce à sa vitesse extrême.
 */
CompressedData* compress_lz4(const void* data, size_t size);

/**
 * @brief Choisit automatiquement le meilleur algorithme selon la taille et le contexte.
 */
CompressedData* compress_adaptive(const void* data, size_t size);

// --- Fonctions de Décompression ---

/**
 * @brief Décompresse selon l'algorithme spécifié dans la structure.
 * @param out_size Reçoit la taille des données décompressées.
 * @return Pointeur vers les données CPU décompressées (doit être libéré avec free).
 */
void* decompress_adaptive(const CompressedData* comp_data, size_t* out_size);

void* decompress_zlib(const CompressedData* comp_data, size_t* out_size);
void* decompress_lz4(const CompressedData* comp_data, size_t* out_size);

// --- Utilitaires ---

/**
 * @brief Retourne le ratio (0.0 à 1.0). Plus il est bas, meilleure est la compression.
 */
float get_compression_ratio(const CompressedData* comp_data);

#endif // COMPRESSION_H