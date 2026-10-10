#ifndef GLOBAL_CORE_H_
#define GLOBAL_CORE_H_

#include <commons/config.h>
#include <commons/log.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>

typedef struct {
  char *log_level;
  char *ip_planificador;
  char *puerto_planificador;
  char *ip_placa;
  char *puerto_placa;
} t_config_core;

extern t_log *logger;
extern t_config_core *config_core;
extern uint32_t id_core;
extern int fd_planificador;
extern int fd_placa;

typedef struct {
  uint32_t PC;
  uint32_t P0, P1, P2, P3, P4, P5;
  uint32_t AX, BX, CX, DX;
  uint32_t E1, E2, E3;
} t_registros;

// Variables y sincronización del estado de ejecución del Core
extern pthread_mutex_t mutex_estado;
extern sem_t sem_respuesta_planificador; // El hilo lector la postea cuando llega un OK (respuesta de INIT_JOB)
extern uint32_t jid_actual;
extern t_registros registros_actuales;
extern bool ejecutando_job;
extern bool hay_interrupcion;

#endif