#ifndef PLANIFICADOR_PLACA_H_
#define PLANIFICADOR_PLACA_H_

#include "globalPlanificador.h"

void conectar_placa();

// Envía un pedido a la Placa y espera su respuesta (OK / ERROR). Serializa el uso de fd_placa.
bool placa_solicitar(t_paquete *paquete);

#endif