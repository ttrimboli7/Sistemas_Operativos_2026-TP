#ifndef MAINPLACA_H_
#define MAINPLACA_H_

#include "globalPlaca.h"
#include "iniciarPlaca.h"
#include "placa_core.h"
#include "placa_planificador.h"

char* PUERTO_ESCUCHA;
char* LOG_LEVEL;
int TAM_MEMORIA;
int TAM_PAGINA;
int RETARDO_MEMORIA;
char* ALGORITMO_REEMPLAZO;
char* PATH_INSTRUCCIONES;
char* PATH_OFFLOAD;
int TAM_OFFLOAD;
int RETARDO_OFFLOAD;

int puerto_escucha_fd;
char* archivo_config;

t_log* placa_logger;
t_config* placa_config;

void* gestionar_conexiones(void* _);

#endif