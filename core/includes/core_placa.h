#ifndef CORE_PLACA_H_
#define CORE_PLACA_H_

#include "globalCore.h"
#include "utils.h"

int conectar_y_handshake_placa(void);

// Envía un pedido a la Placa y espera su respuesta (el socket lo usa un solo hilo: el de ejecución).
// Si la Placa se cae, el Core no puede seguir: se loguea y se termina el proceso
// (el Planificador detecta la desconexión y devuelve el Job a READY).
t_paquete *placa_pedir(t_paquete *paquete);

#endif
