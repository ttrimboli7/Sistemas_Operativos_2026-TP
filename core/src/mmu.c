#include "mmu.h"
#include "core_placa.h"

void mmu_iniciar(t_mmu_ctx *ctx, uint32_t jid) {
  ctx->jid = jid;
  ctx->hay_locks = false;
  ctx->cache_n = 0;
}

// Pide a la Placa el marco de una página (que la deja lockeada si está residente)
static t_mmu_res obtener_marco(t_mmu_ctx *ctx, uint32_t pagina, uint32_t *marco) {
  for (int i = 0; i < ctx->cache_n; i++) {
    if (ctx->cache_pagina[i] == pagina) {
      *marco = ctx->cache_marco[i];
      return MMU_OK;
    }
  }

  t_paquete *p = crear_paquete(OBTENER_MARCO);
  agregar_a_paquete(p, &ctx->jid, sizeof(uint32_t));
  agregar_a_paquete(p, &pagina, sizeof(uint32_t));
  t_paquete *resp = placa_pedir(p);
  eliminar_paquete(p);

  if (resp->operacion == PAGE_FAULT) {
    log_info_seguro(logger, "## JID: %u - Page Fault - Página: %u", ctx->jid, pagina);
    eliminar_paquete(resp);
    return MMU_PAGE_FAULT;
  }

  if (resp->operacion != OBTENER_MARCO_OK) {
    log_error_seguro(logger, "## JID: %u - La Placa rechazó OBTENER_MARCO de la página %u (op %d)",
                     ctx->jid, pagina, resp->operacion);
    eliminar_paquete(resp);
    return MMU_ERROR;
  }

  uint32_t size = 0;
  uint32_t *marco_ptr = (uint32_t *)extraer_dato(resp, &size);
  eliminar_paquete(resp);
  if (marco_ptr == NULL || size != sizeof(uint32_t)) {
    free(marco_ptr);
    log_error_seguro(logger, "## JID: %u - OBTENER_MARCO_OK sin número de marco", ctx->jid);
    return MMU_ERROR;
  }
  *marco = *marco_ptr;
  free(marco_ptr);

  ctx->hay_locks = true;
  if (ctx->cache_n < MMU_CACHE_MAX) {
    ctx->cache_pagina[ctx->cache_n] = pagina;
    ctx->cache_marco[ctx->cache_n] = *marco;
    ctx->cache_n++;
  }
  return MMU_OK;
}

t_mmu_res mmu_traducir_rango(t_mmu_ctx *ctx, uint32_t dir_logica, uint32_t tam,
                             t_segmento **segs, uint32_t *cant,
                             uint32_t *pagina_fallida) {
  *segs = NULL;
  *cant = 0;
  if (tam == 0) {
    return MMU_OK;
  }

  uint32_t tam_pag = config_core->tam_pagina;
  if (tam_pag == 0 || (uint64_t)dir_logica + tam > UINT32_MAX) {
    log_error_seguro(logger, "## JID: %u - Rango lógico inválido: dir %u tam %u", ctx->jid, dir_logica, tam);
    return MMU_ERROR;
  }

  // Cantidad de páginas que toca el rango
  uint32_t desplazamiento_inicial = dir_logica % tam_pag;
  uint32_t n = (uint32_t)(((uint64_t)desplazamiento_inicial + tam + tam_pag - 1) / tam_pag);
  t_segmento *resultado = calloc(n, sizeof(t_segmento));

  uint32_t dir = dir_logica;
  uint32_t restante = tam;
  for (uint32_t i = 0; i < n; i++) {
    uint32_t nro_pagina = dir / tam_pag;           // floor(dir_logica / tamaño_pagina)
    uint32_t desplazamiento = dir % tam_pag;       // dir_logica % tamaño_pagina
    uint32_t en_pagina = tam_pag - desplazamiento; // lo que queda de esta página
    uint32_t chunk = restante < en_pagina ? restante : en_pagina;

    uint32_t marco = 0;
    t_mmu_res r = obtener_marco(ctx, nro_pagina, &marco);
    if (r != MMU_OK) {
      if (r == MMU_PAGE_FAULT) *pagina_fallida = nro_pagina;
      free(resultado);
      return r;
    }

    resultado[i].dir_fisica = marco * tam_pag + desplazamiento;
    resultado[i].tam = chunk;
    log_debug_seguro(logger, "## JID: %u - MMU: Dir Lógica %u -> Dir Física %u (Página %u, Marco %u, Desplazamiento %u)",
                     ctx->jid, dir, resultado[i].dir_fisica, nro_pagina, marco, desplazamiento);

    dir += chunk;
    restante -= chunk;
  }

  *segs = resultado;
  *cant = n;
  return MMU_OK;
}

void mmu_deslockear(t_mmu_ctx *ctx) {
  if (!ctx->hay_locks) {
    return;
  }
  t_paquete *p = crear_paquete(DESBLOQUEAR_PAGINAS);
  agregar_a_paquete(p, &ctx->jid, sizeof(uint32_t));
  t_paquete *resp = placa_pedir(p);
  eliminar_paquete(p);
  eliminar_paquete(resp);

  ctx->hay_locks = false;
  ctx->cache_n = 0; // ya no están lockeadas: los marcos cacheados dejaron de ser seguros
}

bool mem_leer(uint32_t jid, const t_segmento *segs, uint32_t cant, void *destino) {
  uint32_t offset = 0;
  for (uint32_t i = 0; i < cant; i++) {
    log_info_seguro(logger, "## JID: %u - Acción: Lectura - Dirección Física: %u - Tamaño: %u",
                    jid, segs[i].dir_fisica, segs[i].tam);

    t_paquete *p = crear_paquete(LEER_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, (void *)&segs[i].dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, (void *)&segs[i].tam, sizeof(uint32_t));
    t_paquete *resp = placa_pedir(p);
    eliminar_paquete(p);

    bool ok = false;
    if (resp->operacion == LEER_MEMORIA_OK) {
      uint32_t size = 0;
      void *datos = extraer_dato(resp, &size);
      if (datos != NULL && size == segs[i].tam) {
        memcpy((char *)destino + offset, datos, size);
        ok = true;
      }
      free(datos);
    }
    eliminar_paquete(resp);

    if (!ok) {
      log_error_seguro(logger, "## JID: %u - Error al leer %u bytes de la dirección física %u",
                       jid, segs[i].tam, segs[i].dir_fisica);
      return false;
    }
    offset += segs[i].tam;
  }
  return true;
}

bool mem_escribir(uint32_t jid, const t_segmento *segs, uint32_t cant, const void *datos) {
  uint32_t offset = 0;
  for (uint32_t i = 0; i < cant; i++) {
    log_info_seguro(logger, "## JID: %u - Acción: Escritura - Dirección Física: %u - Tamaño: %u",
                    jid, segs[i].dir_fisica, segs[i].tam);

    t_paquete *p = crear_paquete(ESCRIBIR_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, (void *)&segs[i].dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, (void *)&segs[i].tam, sizeof(uint32_t));
    agregar_a_paquete(p, (char *)datos + offset, segs[i].tam);
    t_paquete *resp = placa_pedir(p);
    eliminar_paquete(p);

    bool ok = (resp->operacion == OK);
    eliminar_paquete(resp);

    if (!ok) {
      log_error_seguro(logger, "## JID: %u - Error al escribir %u bytes en la dirección física %u",
                       jid, segs[i].tam, segs[i].dir_fisica);
      return false;
    }
    offset += segs[i].tam;
  }
  return true;
}
