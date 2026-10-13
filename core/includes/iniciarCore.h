#ifndef INICIAR_CORE_H_
#define INICIAR_CORE_H_

#include "globalCore.h"
#include <commons/string.h>

bool cargar_configuracion(char* path_config);
bool inicializar_logger(void);
void finalizar_core(void);

#endif 