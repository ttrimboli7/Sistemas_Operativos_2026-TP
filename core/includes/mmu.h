#ifndef MMU_H_
#define MMU_H_

#include "globalCore.h"
#include "utils.h"

#define MMU_CACHE_MAX 16

typedef enum { MMU_OK, MMU_PAGE_FAULT, MMU_ERROR } t_mmu_res;

// Contexto de traducción de UNA instrucción. Mientras dura la instrucción las páginas
// obtenidas están lockeadas en la Placa, así que reutilizar el marco ya obtenido es seguro.
typedef struct {
  uint32_t jid;
  bool hay_locks;  // se pidió algún marco: hay páginas lockeadas en la Placa
  int cache_n;
  uint32_t cache_pagina[MMU_CACHE_MAX];
  uint32_t cache_marco[MMU_CACHE_MAX];
} t_mmu_ctx;

void mmu_iniciar(t_mmu_ctx *ctx, uint32_t jid);

// Traduce el rango lógico [dir_logica, dir_logica + tam) a un segmento [dir_fisica; tam] por página.
// Devuelve en *segs un arreglo (malloc, el caller hace free) con *cant segmentos.
// En caso de MMU_PAGE_FAULT, *pagina_fallida indica la página que no está en memoria.
t_mmu_res mmu_traducir_rango(t_mmu_ctx *ctx, uint32_t dir_logica, uint32_t tam,
                             t_segmento **segs, uint32_t *cant,
                             uint32_t *pagina_fallida);

// Informa a la Placa que libere el lockeo de las páginas del Job (si hay alguna lockeada)
void mmu_deslockear(t_mmu_ctx *ctx);

// Lectura / escritura sobre direcciones físicas ya traducidas. Los datos se concatenan en el orden de los segmentos.
bool mem_leer(uint32_t jid, const t_segmento *segs, uint32_t cant, void *destino);
bool mem_escribir(uint32_t jid, const t_segmento *segs, uint32_t cant, const void *datos);

#endif
