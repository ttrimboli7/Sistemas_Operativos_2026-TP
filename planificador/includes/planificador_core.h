#ifndef PLANIFICADOR_CORE_H_
#define PLANIFICADOR_CORE_H_

#include "globalPlanificador.h"

void* atender_core(void* arg);

// Transiciones de Jobs bloqueados (las usan los Servicios y los Page Faults)
void desbloquear_job(t_job *job);                             // BLOCK -> READY
void finalizar_job_bloqueado(t_job *job, const char *motivo); // BLOCK -> EXIT

#endif