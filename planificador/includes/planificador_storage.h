#ifndef PLANIFICADOR_STORAGE_H_
#define PLANIFICADOR_STORAGE_H_

#include "globalPlanificador.h"

void conectar_storage();

// Operaciones contra el Storage (serializadas con un mutex sobre fd_storage)
bool storage_guardar(const char *nombre, const void *datos, uint32_t tam);   // SAVE_CHECKPOINT: false si falta espacio / error
bool storage_cargar(const char *nombre, void *destino, uint32_t tam);        // LOAD_CHECKPOINT: false si no existe / error. Completa con ceros si el checkpoint es más corto
bool storage_eliminar(const char *nombre);                                   // DELETE_CHECKPOINT: false si no existe / error

#endif
