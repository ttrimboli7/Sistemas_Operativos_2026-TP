#ifndef MAINPLACA_H_
#define MAINPLACA_H_

#include "globalPlaca.h"
#include "iniciarPlaca.h"
#include "placa_core.h"
#include "placa_planificador.h"
#include "placa_jobs.h"

extern int puerto_escucha_fd;
extern char *archivo_config;

// Función del hilo de conexiones
void *gestionar_conexiones(void *_);

#endif