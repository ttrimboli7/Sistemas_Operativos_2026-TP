#ifndef JOB_INTERPRETER_H_
#define JOB_INTERPRETER_H_

#include "globalCore.h"
#include "utils.h"

void iniciar_ciclo_instruccion(uint32_t jid, t_registros registros);
uint32_t* obtener_puntero_registro(t_registros* reg, char* nombre);
uint32_t obtener_valor_operando(t_registros* reg, char* operando);

#endif
