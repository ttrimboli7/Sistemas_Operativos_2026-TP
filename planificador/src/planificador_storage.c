#include "planificador_storage.h"

void conectar_storage() {
  fd_storage = crear_conexion(config_planificador->ip_storage,
                              config_planificador->puerto_storage, logger);

  if (fd_storage < 0) {
    log_error(logger, "No se pudo conectar con Storage");
    return;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "PLANIFICADOR", strlen("PLANIFICADOR") + 1);
  enviar_paquete(paquete, fd_storage);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(fd_storage);
  if (respuesta && respuesta->operacion == HANDSHAKE_OK) {
    log_info(logger, "Conectado a Storage");
  } else {
    log_error(logger, "Handshake rechazado por Storage");
    liberar_conexion(fd_storage, logger);
    fd_storage = -1;
  }
  if (respuesta)
    eliminar_paquete(respuesta);
}