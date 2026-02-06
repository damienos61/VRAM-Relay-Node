# VRAM-Relay Binary Protocol Specification

This document defines the **VRAM-Relay** binary protocol used for network communication between client and server via **TCP** (data exchange) and **UDP** (service discovery).

All multi-byte fields use **Little-Endian** byte order.

---

## 1. TCP Packet Format

All TCP exchanges begin with a fixed **16-byte header**, followed by optional payload data.

### Packet Header (16 bytes)

| Offset | Size | Field         | Description                                         |
| -----: | ---: | ------------- | --------------------------------------------------- |
|      0 |    4 | `magic`       | Protocol identifier: `0x524C5921` (ASCII: "RLY!")   |
|      4 |    4 | `type`        | Packet type (see Section 2)                         |
|      8 |    4 | `data_size`   | Size of the payload following the header (in bytes) |
|     12 |    2 | `sequence_id` | Packet ordering counter (used for streaming)        |
|     14 |    2 | `checksum`    | CRC16 checksum of the payload data                  |

---

## 2. Packet Types (`PacketType`)

|   ID | Name                   | Direction | Description                                            |
| ---: | ---------------------- | --------- | ------------------------------------------------------ |
| 0x00 | `PACKET_PING`          | Bi-dir    | Latency and liveness test. Expected response: `PONG`.  |
| 0x01 | `PACKET_CAPABILITIES`  | C → S     | Request GPU and system capabilities from the server.   |
| 0x02 | `PACKET_MODEL_LOAD`    | C → S     | Request loading of a model into VRAM or system RAM.    |
| 0x03 | `PACKET_INFERENCE_REQ` | C → S     | Send a prompt or inference request for AI computation. |
| 0x04 | `PACKET_TENSOR_DATA`   | S → C     | Send model weights or inference results (compressed).  |
| 0x05 | `PACKET_ERROR`         | S → C     | Indicates a server-side error or VRAM exhaustion.      |

---

## 3. Data Structures

### 3.1 `CapabilitiesResponse` (0x01)

Returned by the server to describe its available hardware resources.

```c
struct CapabilitiesResponse {
    uint64_t total_vram;     // Total VRAM in bytes
    uint64_t free_vram;      // Currently available VRAM in bytes
    uint16_t gpu_count;      // Number of available GPUs
    uint8_t  supports_cuda;  // 1 if CUDA is supported, 0 otherwise
    char     gpu_name[128];  // Commercial GPU name (e.g. "NVIDIA RTX 4090")
};
```

---

### 3.2 `ModelLoadRequest` (0x02)

Sent by the client to request loading a model on the server.

```c
struct ModelLoadRequest {
    char     model_name[256]; // Model path or identifier (e.g. "llama-7b-q4.gguf")
    uint8_t  use_gpu;         // Force VRAM loading (1) or system RAM (0)
};
```

---

## 4. Service Discovery (UDP)

The server broadcasts a UDP discovery packet on port **8766** every second.

### `DiscoveryPacket`

```c
struct DiscoveryPacket {
    uint32_t magic;         // 0x4456524D ("DVRM")
    uint16_t port;          // Server TCP listening port
    uint8_t  capabilities;  // Capability flags (0x01: GPU, 0x02: LLM, 0x04: ImageGen)
    char     hostname[64];  // Server name for Android UI display
};
```

---

## 5. Workflow

1. **Handshake**
   The client discovers the server via UDP broadcast, then opens a TCP connection to the advertised port.

2. **Validation**
   The client sends a `PACKET_PING` to verify connectivity and stability.

3. **Allocation**
   The client requests server capabilities (`PACKET_CAPABILITIES`). If sufficient VRAM is available, it sends a `PACKET_MODEL_LOAD` request.

4. **Inference**
   The client sends a `PACKET_INFERENCE_REQ`. The server processes the request and streams results back in chunks using `PACKET_TENSOR_DATA` or a textual response.

5. **Cleanup**
   Upon client disconnection, the server releases all resources associated with the client session ID.

---

**VRAM-Relay** is designed to be lightweight, deterministic, and optimized for low-latency AI offloading from mobile or constrained devices to high-VRAM servers.
