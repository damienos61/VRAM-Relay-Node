#ifndef PACKET_FORMAT_H
#define PACKET_FORMAT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// --- Macro pour la portabilité du Packing ---
#if defined(_MSC_VER)
    #define PACKED_STRUCT_START __pragma(pack(push, 1))
    #define PACKED_STRUCT_END   __pragma(pack(pop))
    #define PACKED
#else
    #define PACKED_STRUCT_START
    #define PACKED_STRUCT_END
    #define PACKED __attribute__((packed))
#endif

// Magic numbers
#define PACKET_MAGIC 0x52454C41  
#define DISCOVERY_MAGIC 0x4456524M 

// ... (Gardez vos enums PacketType, ErrorCode et CapabilityFlags ici) ...

// --- Définitions des structures avec portabilité ---

PACKED_STRUCT_START
typedef struct PACKED {
    uint32_t magic;
    uint8_t type;
    uint32_t data_size : 24;
    uint32_t sequence_id;
    uint32_t checksum;
} PacketHeader;

typedef struct PACKED {
    uint32_t magic;
    uint16_t port;
    uint16_t capabilities;
    uint32_t reserved;
    char hostname[64];
} DiscoveryPacket;

typedef struct PACKED {
    char model_name[256];
    uint32_t model_size;
    uint8_t precision;
    uint8_t use_gpu;
    uint16_t reserved;
} ModelLoadRequest;

typedef struct PACKED {
    uint64_t total_vram;
    uint64_t free_vram;
    uint32_t gpu_count;
    uint8_t supports_cuda;
    uint8_t supports_tensorrt;
    uint8_t supports_opencl;
    uint8_t reserved;
    char gpu_name[128];
} CapabilitiesResponse;
PACKED_STRUCT_END

// --- Fonctions utilitaires ---

static inline uint32_t calculate_checksum(const void* data, size_t size) {
    if (!data || size == 0) return 0;
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t sum = 0;
    for (size_t i = 0; i < size; i++) {
        sum += bytes[i];
    }
    return sum;
}

static inline bool validate_packet(const PacketHeader* header, const void* data) {
    if (!header || header->magic != PACKET_MAGIC) return false;
    if (header->data_size > 16 * 1024 * 1024) return false;
    
    uint32_t calculated = calculate_checksum(data, (size_t)header->data_size);
    return header->checksum == calculated;
}

#endif // PACKET_FORMAT_H