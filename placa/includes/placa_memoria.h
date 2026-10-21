#ifndef PLACA_MEMORIA_H_
#define PLACA_MEMORIA_H_

#include "globalPlaca.h"

bool inicializar_memoria(void);
void finalizar_memoria(void);
bool memoria_crear_job(uint32_t jid);
void memoria_finalizar_job(uint32_t jid);
bool memoria_reservar_paginas(uint32_t jid, uint32_t cantidad);
bool memoria_leer(uint32_t jid, uint32_t direccion, void *destino, uint32_t tamanio);
bool memoria_escribir(uint32_t jid, uint32_t direccion, const void *origen,
                      uint32_t tamanio);

#endif