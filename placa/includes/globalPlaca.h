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
  int socket;
  uint32_t id_core;
} t_core;

extern t_placa_config *config_placa;
extern t_log *logger;
extern int puerto_escucha_fd;

#endif