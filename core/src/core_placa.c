#include "core_placa.h"
#include <unistd.h>

int conectar_y_handshake_placa(void) {
  // Se reintenta unos segundos por si el Placa todavía está levantando
  int socket = -1;
  for (int intento = 1; intento <= 20 && socket < 0; intento++) {
    socket = crear_conexion(config_core->ip_placa, config_core->puerto_placa, logger);
    if (socket < 0) {
      log_warning(logger, "No se pudo conectar con la Placa (intento %d/20), reintentando...", intento);
      sleep(1);
    }
  }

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

  // Opcional: si la Placa informa su tamaño de página en el HANDSHAKE_OK
  // ([tam_pagina], uint32_t), tiene prioridad sobre el TAM_PAGINA del config.
  uint32_t size = 0;
  uint32_t *tam_pag = (uint32_t *)extraer_dato(respuesta, &size);
  if (tam_pag != NULL && size == sizeof(uint32_t) && *tam_pag > 0) {
    config_core->tam_pagina = *tam_pag;
    log_debug(logger, "Tamaño de página informado por la Placa: %u", *tam_pag);
  }
  free(tam_pag);

  log_info(logger, "## Conectado a Placa exitosamente");
  eliminar_paquete(respuesta);
  return socket;
}

static void placa_perdida(void) __attribute__((noreturn));
static void placa_perdida(void) {
  log_error(logger, "Se perdió la comunicación con la Placa: el Core finaliza");
  exit(EXIT_FAILURE);
}

t_paquete *placa_pedir(t_paquete *paquete) {
  if (enviar_paquete(paquete, fd_placa) != 0) {
    placa_perdida();
  }
  t_paquete *respuesta = recibir_paquete(fd_placa);
  if (respuesta == NULL) {
    placa_perdida();
  }
  return respuesta;
}
