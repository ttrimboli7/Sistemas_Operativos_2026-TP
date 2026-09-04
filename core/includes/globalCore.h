#ifndef GLOBAL_CORE_H_
#define GLOBAL_CORE_H_

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>

typedef struct {
    char* log_level;
    char* ip_planificador;
    char* puerto_planificador;
    char* ip_placa;
    char* puerto_placa;
} t_config_core;

extern t_log* logger;
extern t_config_core* config_core;
extern uint32_t id_core;

#endif 