#ifndef GLOBALPLANIFICADOR_H_
#define GLOBALPLANIFICADOR_H_

#include "utils.h"

typedef struct {
  char *puerto_escucha;
  char *ip_placa;
  char *puerto_placa;
  char *ip_storage;
  char *puerto_storage;
  char *log_level;
} t_planificador_config;

typedef struct {
  int socket;
  uint32_t id_core;
} t_core;

extern t_planificador_config *config_planificador;
extern t_log *logger;
extern int puerto_escucha_fd;
extern int fd_placa;
extern int fd_storage;

#endif