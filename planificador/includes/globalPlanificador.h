#ifndef GLOBAL_PLANIFICADOR_H_
#define GLOBAL_PLANIFICADOR_H_

#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdbool.h>
#include "../../utils/includes/utils.h"
#include "../../utils/includes/codigo_operacion.h"
#include <commons/temporal.h>

// Configuración
typedef struct {
  char *puerto_escucha;
  char *ip_placa;
  char *puerto_placa;
  char *ip_storage;
  char *puerto_storage;
  char *log_level;
  // Agregados para Check 2
  char *algoritmo_planificacion;
  int grado_multiprogramacion;
  int rr_quantum;
} t_planificador_config;

// Estados
typedef enum { NEW, READY, EXEC, BLOCK, EXIT } t_estado_job;

// Registros
typedef struct {
  uint32_t PC;
  uint32_t P0, P1, P2, P3, P4, P5;
  uint32_t AX, BX, CX, DX;
  uint32_t E1, E2, E3;
} t_registros;

typedef struct {
  uint32_t jid;
  char *path_script;
  t_estado_job estado;
  t_registros registros;
  pthread_mutex_t mutex_job;

  // Temporizador oficial de las commons
  t_temporal *reloj;

  // Acumuladores de tiempo y estadísticas
  int64_t tiempo_en_new;
  int64_t tiempo_en_ready;
  int64_t ultima_marca; // Para calcular deltas
  int transiciones_ready_exec;
  int cant_syscalls;
  int cant_page_faults;
  int max_memoria;
} t_job;

// Core
typedef struct {
  int socket;
  uint32_t id_core;
  bool libre;
  t_job *job_asignado;
  uint64_t dispatch_id; // Se incrementa en cada EJECUTAR_JOB: evita que un timer viejo interrumpa un despacho nuevo
} t_core;

extern t_planificador_config *config_planificador;
extern t_log *logger;
extern int puerto_escucha_fd;
extern int fd_placa;
extern int fd_storage;

extern uint32_t generador_jid;

// Colas de Planificación
extern t_list *cola_new;
extern t_list *cola_ready;
extern t_list *cola_exec;
extern t_list *cola_block;
extern t_list *cola_exit;
extern t_list *lista_cores;

// Sincronización
extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_block;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_lista_cores;
extern pthread_mutex_t mutex_placa;

extern sem_t sem_jobs_en_new;
extern sem_t sem_jobs_en_ready;
extern sem_t sem_grado_multiprogramacion;
extern sem_t sem_core_libre;

// Firmas de Planificación
void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* temporizador_quantum(void* arg);
void crear_job_y_encolar(char* path_script);
t_core* obtener_core_libre();

#endif