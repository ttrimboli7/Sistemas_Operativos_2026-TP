#include "planificador_core.h"

void *atender_core(void *arg) {
  t_core *core = (t_core *)arg;

  log_info(logger, "Hilo Core-%u iniciado", core->id_core);

  while (1) {
    t_paquete *p = recibir_paquete(core->socket);
    if (!p) {
      log_info(logger, "Core-%u desconectado", core->id_core);
      liberar_conexion(core->socket, logger);
      free(core);
      return NULL;
    }

    switch (p->operacion) {
    case HANDSHAKE: {
      uint32_t size_dato;
      void *dato = extraer_dato(p, &size_dato);
      uint32_t id_core = 0;
      if (dato) {
        id_core = *(uint32_t *)dato;
        free(dato);
      }

      t_paquete *respuesta = crear_paquete(HANDSHAKE_OK);
      enviar_paquete(respuesta, core->socket);
      eliminar_paquete(respuesta);
      break;
    }
    default:
      log_warning(logger, "Operación desconocida de Core-%u: %d", core->id_core,
                  p->operacion);
      break;
    }

    eliminar_paquete(p);
  }

  return NULL;
}