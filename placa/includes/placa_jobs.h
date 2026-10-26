#ifndef PLACA_JOBS_H
#define PLACA_JOBS_H

#include "globalPlaca.h"
#include "placa_memoria.h"

void inicializar_jobs();
t_job *crear_job(uint32_t jid, char *path);
void finalizar_job(uint32_t jid);
char *obtener_instruccion(uint32_t jid, uint32_t pc);

#endif