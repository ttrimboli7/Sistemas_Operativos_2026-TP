#ifndef GLOBALPLACA_H_
#define GLOBALPLACA_H_

#include "utils.h"

typedef struct {
  char *puerto_escucha;
  char *log_level;
  int tam_memoria;
  int tam_pagina;
  int retardo_memoria;
  char *algoritmo_reemplazo;
  char *path_instrucciones;
  char *path_offload;
  int tam_offload;
  int retardo_offload;
} t_placa_config;

typedef struct {
  int socket_core;
  uint32_t id_core;
} t_core;

typedef struct {
  int socket_planificador;
} t_planificador;

typedef struct {
    uint32_t jid; // ID del Job
    char *archivo_instrucciones; // Path al pseudocódigo con las instrucciones
    char **instrucciones; // Una entrada por línea del pseudocódigo
    uint32_t cant_instrucciones;
} t_job;

extern t_placa_config *config_placa;
extern t_log *logger;
extern int puerto_escucha_fd;
extern t_list *lista_jobs;

#endif