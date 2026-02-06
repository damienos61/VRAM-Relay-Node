# --- Configuration ---
CC = gcc
CFLAGS = -Wall -Wextra -O3 -I./protocol
LDFLAGS = -pthread

# Dossiers
SRV_DIR = relay-node
BNCH_DIR = benchmarks
BUILD_DIR = build

# Cibles
all: prepare server benchmark

# 1. Création du dossier de build
prepare:
	@mkdir -p $(BUILD_DIR)

# 2. Compilation du Serveur Relay
# Note : Ajoute -lcuda -lnvidia-ml si tu compiles avec le support GPU réel
server: prepare
	$(CC) $(CFLAGS) $(SRV_DIR)/*.c -o $(BUILD_DIR)/vram_relay_node $(LDFLAGS)
	@echo "✅ Serveur compilé dans $(BUILD_DIR)/vram_relay_node"

# 3. Compilation des outils de Benchmark
benchmark: prepare
	$(CC) $(CFLAGS) $(BNCH_DIR)/latency_test.c -o $(BUILD_DIR)/latency_test $(LDFLAGS)
	@echo "✅ Benchmark compilé dans $(BUILD_DIR)/latency_test"

# 4. Nettoyage
clean:
	rm -rf $(BUILD_DIR)
	@echo "🧹 Dossier build nettoyé"

# 5. Aide
help:
	@echo "Usage:"
	@echo "  make all        : Compile le serveur et les tests"
	@echo "  make server     : Compile uniquement le serveur"
	@echo "  make benchmark  : Compile l'outil de latence"
	@echo "  make clean      : Supprime les fichiers compilés"