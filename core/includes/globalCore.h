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
  uint32_t tam_pagina; // Parámetro para cálculo de la MMU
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

// Par [DireccionFisica;Tamaño]: un segmento por cada página involucrada en un acceso
typedef struct {
  uint32_t dir_fisica;
  uint32_t tam;
} t_segmento;

// Variables y sincronización del estado de ejecución del Core
extern pthread_mutex_t mutex_estado;      // protege todo lo que sigue
extern sem_t sem_respuesta_planificador;  // el hilo de ejecución espera acá la respuesta a una syscall no bloqueante
extern uint32_t jid_actual;
extern t_registros registros_actuales;
extern bool ejecutando_job;
extern bool hay_interrupcion;
extern bool esperando_respuesta;          // true mientras el hilo de ejecución espera una respuesta del Planificador
extern int respuesta_operacion;           // OK / ERROR / RESERVAR_MEMORIA_OK, o DESCONEXION (-1) si se cayó el Planificador
extern uint32_t respuesta_dato;           // dirección lógica devuelta por ALLOC

#endif
