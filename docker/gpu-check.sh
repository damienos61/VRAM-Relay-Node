#!/bin/bash

# Couleurs pour le diagnostic
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

echo -e "${YELLOW}[Diagnostic GPU]${NC} Analyse de l'environnement..."

# 1. Vérification de nvidia-smi (Hardware + Driver)
if ! command -v nvidia-smi &> /dev/null; then
    echo -e "${RED}[!] nvidia-smi introuvable.${NC}"
    echo -e "${YELLOW}[INFO] Cause probable : Drivers NVIDIA non installés ou container lancé sans --gpus all.${NC}"
    echo "Transition vers le mode CPU..."
    exit 0 # On ne crash pas, mais on informe
fi

# 2. Extraction des données de mémoire (en MiB)
GPU_INFO=$(nvidia-smi --query-gpu=name,memory.total,memory.free --format=csv,noheader,nounits)
GPU_NAME=$(echo $GPU_INFO | cut -d',' -f1)
MEM_TOTAL=$(echo $GPU_INFO | cut -d',' -f2 | xargs)
MEM_FREE=$(echo $GPU_INFO | cut -d',' -f3 | xargs)

# 3. Validation de la capacité minimale (Ex: Requis 2GB pour LLM)
MIN_REQ=2048
echo -e "${GREEN}[OK]${NC} GPU détecté : ${GPU_NAME}"
echo -e "     Mémoire Totale : ${MEM_TOTAL} MiB"
echo -e "     Mémoire Libre  : ${MEM_FREE} MiB"

if [ "$MEM_FREE" -lt "$MIN_REQ" ]; then
    echo -e "${RED}[ATTENTION]${NC} Mémoire VRAM libre inférieure à ${MIN_REQ} MiB."
    echo "Des erreurs d'allocation (OOM) sont à prévoir dans relay-node."
else
    echo -e "${GREEN}[OK]${NC} Ressources suffisantes pour le Node."
fi

# 4. Vérification de la compatibilité CUDA (via ldconfig)
if ldconfig -p | grep -q "libcuda.so"; then
    echo -e "${GREEN}[OK]${NC} Bibliothèques CUDA accessibles."
else
    echo -e "${RED}[ERREUR]${NC} Libcuda.so manquante. Le binaire C ne pourra pas s'initialiser."
    exit 1
fi

echo -e "${GREEN}--- Diagnostic terminé ---${NC}"