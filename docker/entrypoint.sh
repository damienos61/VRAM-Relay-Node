#!/bin/bash

# Arrête le script en cas d'erreur
set -e

# Couleurs pour une meilleure lisibilité des logs
GREEN='\033[0;32m'
BLUE='\033[0;34m'
RED='\033[0;31m'
NC='\033[0m'

echo -e "${BLUE}=== VRAM Relay Node ===${NC}"

# 1. Vérification du GPU
echo -e "${GREEN}[1/3] Vérification du hardware GPU...${NC}"
if [ -f "./gpu-check.sh" ]; then
    bash ./gpu-check.sh
else
    echo -e "${RED}[!] Avertissement : gpu-check.sh non trouvé.${NC}"
fi

# 2. Préparation de l'environnement
cd /home/relayuser/app/relay-node/build

# Vérifier si les binaires existent
if [[ ! -f "./discovery_server" || ! -f "./vram_relay_server" ]]; then
    echo -e "${RED}[ERROR] Binaires manquants. Vérifiez l'étape de compilation.${NC}"
    exit 1
fi

# 3. Démarrage du service de découverte en arrière-plan
echo -e "${GREEN}[2/3] Démarrage du service de découverte...${NC}"
# On utilise '&' pour l'arrière-plan, mais on capture son PID pour gestion future
./discovery_server &
DISCOVERY_PID=$!

# 4. Démarrage du serveur principal
echo -e "${GREEN}[3/3] Démarrage du serveur principal...${NC}"
echo -e "${BLUE}---------------------------------------${NC}"

# 'exec' est crucial ici : il remplace le script shell par le processus C.
# Cela permet au serveur de recevoir directement les signaux (SIGTERM) de Docker.
# Si le serveur principal s'arrête, le conteneur s'arrête proprement.
exec ./vram_relay_server