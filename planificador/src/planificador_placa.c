#include "planificador_placa.h"

void conectar_placa() {
  fd_placa = crear_conexion(config_planificador->ip_placa,
                            config_planificador->puerto_placa, logger);

  if (fd_placa < 0) {
    log_error(logger, "No se pudo conectar con la Placa");
    return;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "PLANIFICADOR", strlen("PLANIFICADOR") + 1);
  enviar_paquete(paquete, fd_placa);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(fd_placa);
  if (respuesta && respuesta->operacion == HANDSHAKE_OK) {
    log_info(logger, "Conectado a Placa");
  } else {
    log_error(logger, "Handshake rechazado por la Placa");
    liberar_conexion(fd_placa, logger);
    fd_placa = -1;
  }
  if (respuesta)
    eliminar_paquete(respuesta);
}