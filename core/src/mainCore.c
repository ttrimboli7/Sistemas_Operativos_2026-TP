#include "mainCore.h"

int main(int argc, char *argv[]) {
  if (argc < 3) {
    printf("Uso: %s <config> <id_core>\n", argv[0]);
    return EXIT_FAILURE;
  }

  char *path_config = argv[1];
  id_core = (uint32_t)atoi(argv[2]);

  if (!cargar_configuracion(path_config)) {
    printf("Error: No se pudo abrir la configuracion en %s\n", path_config);
    return EXIT_FAILURE;
  }

  if (!inicializar_logger()) {
    printf("Error: No se pudo crear el archivo de log.\n");
    finalizar_core();
    return EXIT_FAILURE;
  }

  log_info(logger, "Core-%u iniciado", id_core);

  int socket_planificador = conectar_y_handshake_planificador();
  if (socket_planificador < 0) {
    finalizar_core();
    return EXIT_FAILURE;
  }

  int socket_placa = conectar_y_handshake_placa();
  if (socket_placa < 0) {
    liberar_conexion(socket_planificador, logger);
    finalizar_core();
    return EXIT_FAILURE;
  }

  log_info(logger, "Core-%u conectado a Planificador y Placa", id_core);

  liberar_conexion(socket_placa, logger);
  liberar_conexion(socket_planificador, logger);
  finalizar_core();

  return EXIT_SUCCESS;
}