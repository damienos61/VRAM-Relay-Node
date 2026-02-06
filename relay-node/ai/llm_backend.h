#ifndef LLM_BACKEND_H
#define LLM_BACKEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_MODELS 8

/**
 * @brief Configuration des paramètres de génération.
 * Ces paramètres influent sur la créativité et la cohérence de l'IA.
 */
typedef struct {
    uint32_t max_new_tokens;     // Nombre maximum de mots/tokens à générer
    float    temperature;        // Créativité (0.0 = factuel, 1.0+ = créatif)
    float    top_p;              // Nucleus sampling
    float    repetition_penalty; // Évite les boucles de texte
    bool     do_sample;          // Utiliser l'échantillonnage aléatoire
} GenerationConfig;

/**
 * @brief Informations descriptives d'un modèle chargé.
 */
typedef struct {
    char     model_name[256];
    size_t   model_size;
    int      max_seq_length;
    int      vocab_size;
    bool     uses_gpu;
} ModelInfo;

// Handle opaque pour le modèle (défini dans le .c)
typedef struct LLMModel LLMModel;

// --- API de contrôle du Backend ---

/**
 * @brief Initialise le moteur LLM et prépare les ressources CUDA.
 */
bool llm_backend_init(int gpu_device);

/**
 * @brief Charge un modèle LLM en mémoire (RAM ou VRAM).
 * @param model_path Chemin vers le fichier du modèle (ex: .gguf ou .bin).
 * @param use_gpu Si true, tente de charger les poids sur la carte graphique.
 */
LLMModel* llm_load_model(const char* model_path, bool use_gpu);

/**
 * @brief Exécute l'inférence pour générer une réponse.
 * @param model Instance du modèle chargé.
 * @param prompt Texte d'entrée.
 * @param output Buffer pour recevoir la réponse générée.
 * @param max_output_length Taille du buffer de sortie.
 * @param config Paramètres de génération (optionnel, NULL pour défaut).
 */
bool llm_generate(LLMModel* model, const char* prompt, 
                  char* output, int max_output_length,
                  GenerationConfig* config);

/**
 * @brief Libère proprement les ressources d'un modèle.
 */
void llm_unload_model(LLMModel* model);

/**
 * @brief Récupère les métadonnées d'un modèle.
 */
ModelInfo llm_get_model_info(LLMModel* model);

/**
 * @brief Liste les noms des modèles actuellement en mémoire.
 */
int llm_list_loaded_models(char* model_names[], int max_names);

#endif // LLM_BACKEND_H