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
  // HRRN
  int estimacion_inicial;  // ms: estimación de la primera ráfaga de cada Job
  double hrrn_alfa;        // peso de la ráfaga real en la estimación de la próxima
  // Agregados para Check 3
  char *path_datos;      // Directorio de los archivos que lee el Loader
  int retardo_loader;    // ms que demora el Loader en atender una petición
  char *path_reportes;   // Archivo donde el Logger escribe los reportes
} t_planificador_config;

// Estados
typedef enum { NEW, READY, EXEC, BLOCK, EXIT } t_estado_job;

// Un ALLOC vigente de un Job (para calcular la memoria dinámica ocupada y validar los FREE)
typedef struct {
  uint32_t dir_logica;
  uint32_t tam;
} t_asignacion;

// Un par [DireccionFisica; Tamaño]: el Core manda uno por cada página involucrada en una syscall
typedef struct {
  uint32_t dir_fisica;
  uint32_t tam;
} t_segmento;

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
  int max_memoria;       // Máximo de memoria dinámica ocupada en un momento dado (bytes)

  // HRRN
  double estimacion_rafaga;  // ms: estimación de la próxima ráfaga de CPU
  int64_t inicio_rafaga;     // marca (reloj del Job) en la que empezó a ejecutar la ráfaga actual

  // Agregados para Check 3
  uint32_t memoria_actual; // Memoria dinámica ocupada ahora (bytes)
  t_list *asignaciones;    // t_asignacion de cada ALLOC vigente
  const char *motivo_fin;  // NULL = finalización normal (SUCCESS). si no, motivo de error
} t_job;

// Servicios del Planificador: cada uno tiene su cola FIFO y atiende una petición por vez
typedef enum { SRV_LOADER, SRV_LABELER, SRV_LOGGER, SRV_CANT } t_servicio;

typedef struct {
  t_job *job;
  char *nombre_archivo;       // Solo Loader (LOAD_BATCH)
  t_segmento *segmentos;      // Rango de memoria del Job, ya traducido a direcciones físicas
  uint32_t cant_segmentos;
  uint32_t tam_total;
} t_pedido_servicio;

// Core
typedef struct {
  int socket;
  uint32_t id_core;
  bool libre;
  t_job *job_asignado;
  uint64_t dispatch_id; // Se incrementa en cada EJECUTAR_JOB: evita que un timer viejo interrumpa un despacho nuevo
} t_core;

// Cola FIFO + hilo de cada Servicio (Loader, Labeler, Logger)
typedef struct {
  const char *nombre;
  t_list *cola;
  pthread_mutex_t mutex;
  sem_t pedidos;
} t_cola_servicio;

// Argumentos del hilo que cuenta el quantum de un despacho (RR)
typedef struct {
  t_core* core;
  uint64_t dispatch_id;
} t_args_quantum;

// Argumentos del hilo que atiende un Page Fault
typedef struct {
  t_job *job;
  uint32_t nro_pagina;
} t_args_page_fault;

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
extern pthread_mutex_t mutex_creacion;

extern sem_t sem_jobs_en_new;
extern sem_t sem_jobs_en_ready;
extern sem_t sem_grado_multiprogramacion;
extern sem_t sem_core_libre;

extern t_cola_servicio servicios[SRV_CANT];

// Firmas de Planificación
void* planificador_largo_plazo(void* arg);
void* planificador_corto_plazo(void* arg);
void* temporizador_quantum(void* arg);
void crear_job_y_encolar(char* path_script);
t_core* obtener_core_libre();
void servicios_iniciar(void);                                   // Crea cola FIFO + hilo de Loader, Labeler y Logger
void servicio_encolar(t_servicio servicio, t_pedido_servicio *pedido); // El Job ya debe estar en BLOCK

#endif