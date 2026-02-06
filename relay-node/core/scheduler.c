#include "scheduler.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <stdbool.h>

typedef struct Task {
    TaskType type;
    void* input_data;
    size_t input_size;
    void* output_data;
    size_t output_size;
    int priority;       // Plus c'est haut, plus c'est prioritaire
    int client_id;
    TaskCallback callback;
    void* user_data;
    struct Task* next;
} Task;

typedef struct WorkerThread {
    pthread_t thread;
    int id;
    volatile bool running; // volatile pour éviter les optimisations de registre
    Task* current_task;
} WorkerThread;

static Task* task_queue = NULL;
static pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t queue_cond = PTHREAD_COND_INITIALIZER;
static WorkerThread* workers = NULL;
static int num_workers = 0;
static bool scheduler_running = false;

// --- Worker Loop ---
static void* worker_function(void* arg) {
    WorkerThread* self = (WorkerThread*)arg;
    
    while (self->running) {
        pthread_mutex_lock(&queue_mutex);
        
        while (task_queue == NULL && self->running) {
            pthread_cond_wait(&queue_cond, &queue_mutex);
        }
        
        if (!self->running) {
            pthread_mutex_unlock(&queue_mutex);
            break;
        }
        
        // Extraction O(1) : La liste est triée à l'insertion
        Task* task = task_queue;
        if (task) {
            task_queue = task->next;
        }
        
        self->current_task = task;
        pthread_mutex_unlock(&queue_mutex);
        
        if (task) {
            // Exécution de l'IA (LLM, Vision, etc.)
            if (task->callback) {
                task->callback(task->type, 
                               task->input_data, task->input_size,
                               &task->output_data, &task->output_size,
                               task->user_data);
            }
            
            // Nettoyage systématique
            if (task->input_data) free(task->input_data);
            // Note: l'output_data est généralement géré par le protocole net
            free(task);
            self->current_task = NULL;
        }
    }
    return NULL;
}

// --- API ---

bool scheduler_init(int worker_count) {
    if (worker_count <= 0) return false;
    
    workers = calloc(worker_count, sizeof(WorkerThread));
    if (!workers) return false;
    
    num_workers = worker_count;
    scheduler_running = true;
    
    for (int i = 0; i < worker_count; i++) {
        workers[i].id = i;
        workers[i].running = true;
        if (pthread_create(&workers[i].thread, NULL, worker_function, &workers[i]) != 0) {
            scheduler_shutdown();
            return false;
        }
    }
    return true;
}

TaskHandle scheduler_submit_task(TaskType type, void* input_data, 
                                 size_t input_size, int priority,
                                 int client_id, TaskCallback callback,
                                 void* user_data) {
    if (!scheduler_running) return NULL;
    
    Task* new_task = malloc(sizeof(Task));
    if (!new_task) return NULL;
    
    // Copie profonde des données d'entrée pour isolation
    new_task->input_data = malloc(input_size);
    if (!new_task->input_data) { free(new_task); return NULL; }
    memcpy(new_task->input_data, input_data, input_size);

    new_task->type = type;
    new_task->input_size = input_size;
    new_task->priority = priority;
    new_task->client_id = client_id;
    new_task->callback = callback;
    new_task->user_data = user_data;
    new_task->next = NULL;
    
    pthread_mutex_lock(&queue_mutex);
    
    // Insertion triée O(N) à l'arrivée (mieux que O(N) au départ du worker)
    // Les workers restent ainsi toujours à 100% d'efficacité
    Task** pp = &task_queue;
    while (*pp != NULL && (*pp)->priority >= priority) {
        pp = &((*pp)->next);
    }
    new_task->next = *pp;
    *pp = new_task;
    
    pthread_cond_signal(&queue_cond);
    pthread_mutex_unlock(&queue_mutex);
    
    return (TaskHandle)new_task;
}

void scheduler_shutdown() {
    scheduler_running = false;
    
    pthread_mutex_lock(&queue_mutex);
    for (int i = 0; i < num_workers; i++) {
        workers[i].running = false;
    }
    pthread_cond_broadcast(&queue_cond);
    pthread_mutex_unlock(&queue_mutex);
    
    for (int i = 0; i < num_workers; i++) {
        pthread_join(workers[i].thread, NULL);
    }
    
    free(workers);
    workers = NULL;
}