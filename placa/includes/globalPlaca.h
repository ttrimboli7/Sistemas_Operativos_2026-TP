#ifndef GLOBALPLACA_H_
#define GLOBALPLACA_H_

#include "../../utils/includes/utils.h"

extern char* PUERTO_ESCUCHA;
extern char* LOG_LEVEL;
extern int TAM_MEMORIA;
extern int TAM_PAGINA;
extern int RETARDO_MEMORIA;
extern char* ALGORITMO_REEMPLAZO;
extern char* PATH_INSTRUCCIONES;
extern char* PATH_OFFLOAD;
extern int TAM_OFFLOAD;
extern int RETARDO_OFFLOAD;

extern t_log* placa_logger;
extern t_config* placa_config;

typedef struct {
    int socket;
    char* mensaje;
} t_core;


#endif