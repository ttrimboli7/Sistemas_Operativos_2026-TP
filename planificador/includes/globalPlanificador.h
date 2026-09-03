#ifndef GLOBALPLANIFICADOR_H_
#define GLOBALPLANIFICADOR_H_

#include "../../utils/includes/utils.h"

typedef struct{
    int socket;
    char* id_core;
} t_core;


extern char* PUERTO_ESCUCHA;

extern char* IP_PLACA;
extern char* PUERTO_PLACA;

extern char* IP_STORAGE;
extern char* PUERTO_STORAGE;

extern char* LOG_LEVEL;

extern int servidor_fd;
extern int fd_placa;
extern int fd_storage;

extern t_log* logger_planificador;

extern t_config* config_planificador;

#endif