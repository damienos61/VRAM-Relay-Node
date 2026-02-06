#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define PACKET_MAGIC 0x52454C41  // 'RELA'

// --- Types de paquets ---
typedef enum {
    PACKET_PING              = 0x01,
    PACKET_PONG              = 0x02,
    PACKET_CAPABILITIES      = 0x04,
    
    PACKET_TENSOR_REQUEST    = 0x10,
    PACKET_TENSOR_RESPONSE   = 0x11,
    PACKET_MODEL_LOAD        = 0x12,
    PACKET_INFERENCE_REQUEST = 0x14,
    PACKET_INFERENCE_RESPONSE = 0x15,
    
    PACKET_CACHE_PUT         = 0x20,
    PACKET_CACHE_GET         = 0x21,
    
    PACKET_ERROR             = 0xFF
} PacketType;

// --- Codes d'erreur ---
typedef enum {
    ERROR_NONE               = 0,
    ERROR_INVALID_PACKET     = 1,
    ERROR_OUT_OF_MEMORY      = 2,
    ERROR_MODEL_NOT_FOUND    = 3,
    ERROR_INFERENCE_FAILED   = 4,
    ERROR_CACHE_FULL         = 5
} ErrorCode;

// --- Structures Fixes ---

#pragma pack(push, 1)

typedef struct {
    uint32_t magic;
    uint8_t  type;
    uint32_t data_size;
    uint32_t sequence_id; // Pour réordonner les paquets si nécessaire
    uint32_t checksum;
} PacketHeader;

typedef struct {
    char     model_name[128];
    uint32_t model_size;
    uint8_t  precision;  // 0: FP32, 1: FP16, 2: INT8
    int32_t  target_gpu; // -1 pour auto
} ModelLoadRequest;

typedef struct {
    char     tensor_id[64];
    uint32_t tensor_size;
    uint8_t  data_type;  // 0: FLOAT32, 1: FLOAT16
    uint8_t  dimensions;
    uint32_t shape[8];
} TensorMetadata;

typedef struct {
    uint64_t total_vram;
    uint64_t free_vram;
    uint32_t gpu_count;
    char     gpu_name[128];
} CapabilitiesResponse;

#pragma pack(pop)

// --- Fonctions utilitaires (Checksum FNV-1a pour la rapidité) ---

static inline uint32_t calculate_checksum(const void* data, size_t size) {
    if (!data) return 0;
    uint32_t hash = 2166136261u;
    const uint8_t* bytes = (const uint8_t*)data;
    for (size_t i = 0; i < size; i++) {
        hash ^= bytes[i];
        hash *= 16777619u;
    }
    return hash;
}

static inline bool validate_packet(const PacketHeader* header, const void* data) {
    if (header->magic != PACKET_MAGIC) return false;
    if (header->data_size > 0 && data == NULL) return false;
    return (header->data_size == 0) || (calculate_checksum(data, header->data_size) == header->checksum);
}

#endif // PROTOCOL_H