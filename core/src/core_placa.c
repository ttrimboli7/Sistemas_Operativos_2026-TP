#include "core_placa.h"

int conectar_y_handshake_placa(void) {
  int socket =
      crear_conexion(config_core->ip_placa, config_core->puerto_placa, logger);

  if (socket < 0) {
    log_error(logger, "No se pudo conectar con la Placa");
    return -1;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "CORE", strlen("CORE") + 1);
  agregar_a_paquete(paquete, &id_core, sizeof(uint32_t));
  enviar_paquete(paquete, socket);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(socket);
  if (!respuesta || respuesta->operacion != HANDSHAKE_OK) {
    log_error(logger, "Handshake rechazado por la Placa");
    liberar_conexion(socket, logger);
    if (respuesta)
      eliminar_paquete(respuesta);
    return -1;
  }

  log_info(logger, "## Conectado a Placa exitosamente");
  eliminar_paquete(respuesta);
  return socket;
}

void *atender_placa(void *arg) {
  while (1) {
    t_paquete *p = recibir_paquete(fd_placa);
    if (!p) {
      log_info(logger, "Placa desconectada");
      liberar_conexion(fd_placa, logger);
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