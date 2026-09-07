#include "core_planificador.h"

int conectar_y_handshake_planificador(void) {
  int socket = crear_conexion(config_core->ip_planificador,
                              config_core->puerto_planificador, logger);

  if (socket < 0) {
    log_error(logger, "No se pudo conectar con el Planificador");
    return -1;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "CORE", strlen("CORE") + 1);
  enviar_paquete(paquete, socket);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(socket);
  if (!respuesta || respuesta->operacion != HANDSHAKE_OK) {
    log_error(logger, "Handshake rechazado por el Planificador");
    liberar_conexion(socket, logger);
    if (respuesta)
      eliminar_paquete(respuesta);
    return -1;
  }

  log_info(logger, "## Conectado a Planificador exitosamente");
  eliminar_paquete(respuesta);
  return socket;
}

void *atender_planificador(void *arg) {
  while (1) {
    t_paquete *p = recibir_paquete(fd_planificador);
    if (!p) {
      log_info(logger, "Planificador desconectado");
      liberar_conexion(fd_planificador, logger);
      return NULL;
    }

    switch (p->operacion) {

    default:
      log_warning(logger, "Operación desconocida: %d", p->operacion);
      break;
    }

    eliminar_paquete(p);
  }
  return NULL;
}