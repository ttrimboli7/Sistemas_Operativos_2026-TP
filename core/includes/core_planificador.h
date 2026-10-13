#ifndef CORE_PLANIFICADOR_H_
#define CORE_PLANIFICADOR_H_

#include "globalCore.h"
#include "utils.h"

int conectar_y_handshake_planificador(void);
void *atender_planificador(void *arg);

#endif
