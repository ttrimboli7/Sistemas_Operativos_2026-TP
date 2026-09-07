#include "core_placa.h"

int conectar_y_handshake_placa(void) {
  int socket_placa =
      crear_conexion(config_core->ip_placa, config_core->puerto_placa, logger);

  if (socket_placa < 0) {
    log_error(logger, "No se pudo conectar con la Placa (%s:%s)",
              config_core->ip_placa, config_core->puerto_placa);
    return -1;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "CORE", strlen("CORE") + 1);
  enviar_paquete(paquete, socket_placa);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(socket_placa);
  if (!respuesta || respuesta->operacion != HANDSHAKE_OK) {
    log_error(logger, "Handshake rechazado por la Placa");
    liberar_conexion(socket_placa, logger);
    if (respuesta)
      eliminar_paquete(respuesta);
    return -1;
  }

  log_info(logger, "## Conectado a Placa exitosamente");
  eliminar_paquete(respuesta);
  return socket_placa;
}