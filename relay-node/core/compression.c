#include "compression.h"
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include <lz4.h>
#include <stdio.h>

// Helper pour allouer la structure avec les données flexibles
static CompressedData* alloc_compressed_struct(size_t buffer_size) {
    CompressedData* result = malloc(sizeof(CompressedData) + buffer_size);
    if (result) {
        result->compressed_size = 0;
        result->original_size = 0;
    }
    return result;
}

// --- ZLIB ---
CompressedData* compress_zlib(const void* data, size_t size, int level) {
    if (!data || size == 0) return NULL;

    uLongf max_comp_size = compressBound(size);
    CompressedData* result = alloc_compressed_struct(max_comp_size);
    if (!result) return NULL;

    result->original_size = size;
    result->algorithm = COMPRESS_ZLIB;

    uLongf actual_size = max_comp_size;
    if (compress((Bytef*)result->data, &actual_size, (const Bytef*)data, size) != Z_OK) {
        free(result);
        return NULL;
    }

    result->compressed_size = (size_t)actual_size;
    return result;
}

void* decompress_zlib(const CompressedData* comp_data, size_t* out_size) {
    if (!comp_data) return NULL;

    void* dest = malloc(comp_data->original_size);
    if (!dest) return NULL;

    uLongf dest_size = comp_data->original_size;
    if (uncompress((Bytef*)dest, &dest_size, (const Bytef*)comp_data->data, comp_data->compressed_size) != Z_OK) {
        free(dest);
        return NULL;
    }

    if (out_size) *out_size = (size_t)dest_size;
    return dest;
}

// --- LZ4 ---
CompressedData* compress_lz4(const void* data, size_t size) {
    if (!data || size == 0) return NULL;

    int max_size = LZ4_compressBound(size);
    CompressedData* result = alloc_compressed_struct(max_size);
    if (!result) return NULL;

    result->original_size = size;
    result->algorithm = COMPRESS_LZ4;

    int actual_size = LZ4_compress_default((const char*)data, (char*)result->data, (int)size, max_size);
    if (actual_size <= 0) {
        free(result);
        return NULL;
    }

    result->compressed_size = (size_t)actual_size;
    return result;
}

void* decompress_lz4(const CompressedData* comp_data, size_t* out_size) {
    void* dest = malloc(comp_data->original_size);
    if (!dest) return NULL;

    int ret = LZ4_decompress_safe((const char*)comp_data->data, (char*)dest, (int)comp_data->compressed_size, (int)comp_data->original_size);
    if (ret < 0) {
        free(dest);
        return NULL;
    }

    if (out_size) *out_size = (size_t)ret;
    return dest;
}

// --- ADAPTATIVE (Logique améliorée) ---
CompressedData* compress_adaptive(const void* data, size_t size) {
    if (!data) return NULL;

    // STRATÉGIE :
    // 1. Si < 8KB : LZ4 (Le gain ZLIB est négligeable face au coût CPU)
    // 2. Si > 8KB : LZ4 par défaut pour privilégier la latence du Relay.
    // 3. On pourrait ajouter une vérification de type (ex: si c'est un Tenseur poids, ZLIB)
    
    if (size < 8192) {
        return compress_lz4(data, size);
    }

    // Pour l'IA, la vitesse de stream est souvent plus critique que la taille brute.
    // On lance LZ4. Si le ratio est mauvais (> 0.9), on pourrait tenter ZLIB, 
    // mais ici on reste sur LZ4 pour garantir un FPS stable sur Android.
    return compress_lz4(data, size);
}

void* decompress_adaptive(const CompressedData* comp_data, size_t* out_size) {
    if (!comp_data) return NULL;
    return (comp_data->algorithm == COMPRESS_LZ4) ? 
            decompress_lz4(comp_data, out_size) : 
            decompress_zlib(comp_data, out_size);
}