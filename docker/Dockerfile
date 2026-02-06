FROM nvidia/cuda:12.2.0-runtime-ubuntu22.04

# Installer les dépendances
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    python3 \
    python3-pip \
    libssl-dev \
    libcurl4-openssl-dev \
    libzmq3-dev \
    net-tools \
    iproute2 \
    && rm -rf /var/lib/apt/lists/*

# Installer les dépendances Python pour l'IA
RUN pip3 install --no-cache-dir \
    numpy \
    torch \
    transformers \
    diffusers \
    opencv-python \
    scikit-learn

# Créer l'utilisateur et répertoire de travail
RUN useradd -m -s /bin/bash relayuser
USER relayuser
WORKDIR /home/relayuser/app

# Copier les fichiers source
COPY --chown=relayuser:relayuser relay-node/ ./relay-node/

# Compiler le serveur
RUN cd relay-node && \
    mkdir -p build && \
    cd build && \
    cmake .. && \
    make -j$(nproc)

# Exposer les ports
EXPOSE 8765 8766

# Scripts d'entrée
COPY --chown=relayuser:relayuser docker/entrypoint.sh /home/relayuser/
COPY --chown=relayuser:relayuser docker/gpu-check.sh /home/relayuser/

RUN chmod +x /home/relayuser/entrypoint.sh /home/relayuser/gpu-check.sh

ENTRYPOINT ["/home/relayuser/entrypoint.sh"]