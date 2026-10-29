#ifndef PLANIFICADOR_PLACA_H_
#define PLANIFICADOR_PLACA_H_

#include "globalPlanificador.h"

void conectar_placa();

// Envía un pedido a la Placa y espera su respuesta (OK / ERROR). Serializa el uso de fd_placa.
bool placa_solicitar(t_paquete *paquete);

// Igual que placa_solicitar pero devuelve la respuesta completa (el que llama la libera con eliminar_paquete). NULL si falló la comunicación.
t_paquete *placa_pedir(t_paquete *paquete);

// Operaciones contra la Placa (todas serializadas por mutex_placa)
bool placa_asignar(uint32_t jid, uint32_t tam, uint32_t *dir_logica);
bool placa_liberar(uint32_t jid, uint32_t dir_logica);
bool placa_cargar_pagina(uint32_t jid, uint32_t nro_pagina);
bool placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tam, void *destino);
bool placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tam, const void *datos);
void placa_deslockear(uint32_t jid);

// Lectura/escritura de un rango repartido en varios segmentos (se recorren en orden)
uint32_t total_segmentos(const t_segmento *segmentos, uint32_t cant);
bool leer_segmentos(uint32_t jid, const t_segmento *segmentos, uint32_t cant, void *destino);
bool escribir_segmentos(uint32_t jid, const t_segmento *segmentos, uint32_t cant, const void *datos);

#endif