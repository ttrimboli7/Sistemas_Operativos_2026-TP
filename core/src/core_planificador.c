#include "core_planificador.h"

int conectar_y_handshake_planificador(void) {
  int socket_planificador = crear_conexion(
      config_core->ip_planificador, config_core->puerto_planificador, logger);

  if (socket_planificador < 0) {
    log_error(logger, "No se pudo conectar con el Planificador (%s:%s)",
              config_core->ip_planificador, config_core->puerto_planificador);
    return -1;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "CORE", strlen("CORE") + 1);
  enviar_paquete(paquete, socket_planificador);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(socket_planificador);
  if (!respuesta || respuesta->operacion != HANDSHAKE_OK) {
    log_error(logger, "Handshake rechazado por el Planificador");
    liberar_conexion(socket_planificador, logger);
    if (respuesta)
      eliminar_paquete(respuesta);
    return -1;
  }

  log_info(logger, "## Conectado a Planificador exitosamente");
  eliminar_paquete(respuesta);
  return socket_planificador;
}
