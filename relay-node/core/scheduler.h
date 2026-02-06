#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Types de tâches supportées par le noeud de relais.
 */
typedef enum {
    TASK_TYPE_LLM_INFERENCE,     // Texte (Llama, GPT, etc.)
    TASK_TYPE_VISION_ANALYZE,    // Analyse d'image
    TASK_TYPE_DIFFUSION_GEN,     // Génération d'image (Stable Diffusion)
    TASK_TYPE_VRAM_MIGRATION,    // Transfert de tenseurs entre GPUs
    TASK_TYPE_COMPRESSION_JOB    // Tâche lourde de compression
} TaskType;

/**
 * @brief Signature de la fonction de rappel exécutée par un worker.
 * * @param type Le type de tâche.
 * @param input Données d'entrée (CPU).
 * @param input_size Taille des données d'entrée.
 * @param output Pointeur vers le buffer de sortie (alloué par le callback).
 * @param output_size Taille des données de sortie générées.
 * @param user_data Contexte utilisateur passé lors de la soumission.
 */
typedef void (*TaskCallback)(TaskType type, 
                             void* input, size_t input_size, 
                             void** output, size_t* output_size, 
                             void* user_data);

/**
 * @brief Handle opaque pour suivre une tâche soumise.
 */
typedef void* TaskHandle;

/**
 * @brief Statistiques de performance du scheduler.
 */
typedef struct {
    int total_workers;
    int running_tasks;
    int queued_tasks;
    uint64_t completed_tasks;
} SchedulerStats;

// --- Cycle de vie ---

/**
 * @brief Initialise le pool de threads workers.
 * @param worker_count Nombre de threads (typiquement égal au nombre de coeurs CPU ou GPUs).
 */
bool scheduler_init(int worker_count);

/**
 * @brief Arrête proprement tous les workers et vide la file d'attente.
 */
void scheduler_shutdown(void);

// --- Gestion des tâches ---

/**
 * @brief Soumet une nouvelle tâche au scheduler.
 * * @param priority Priorité (0 = basse, 100 = haute).
 * @param client_id Identifiant unique du client Android.
 * @param callback Fonction à exécuter pour cette tâche.
 * @return TaskHandle ou NULL en cas d'échec d'allocation.
 */
TaskHandle scheduler_submit_task(TaskType type, 
                                 void* input_data, size_t input_size, 
                                 int priority, int client_id, 
                                 TaskCallback callback, void* user_data);

/**
 * @brief Récupère les statistiques actuelles du scheduler.
 */
void scheduler_get_stats(SchedulerStats* stats);

#endif // SCHEDULER_H