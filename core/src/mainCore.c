#include "mainCore.h"

int main(int argc, char *argv[]) {
  if (argc < 3) {
    printf("Uso: %s <config> <id_core>\n", argv[0]);
    return EXIT_FAILURE;
  }

  id_core = (uint32_t)atoi(argv[2]);

  if (!cargar_configuracion(argv[1])) {
    printf("Error: No se pudo abrir la configuracion\n");
    return EXIT_FAILURE;
  }

  if (!inicializar_logger()) {
    printf("Error: No se pudo crear el archivo de log\n");
    finalizar_core();
    return EXIT_FAILURE;
  }

  sem_init(&sem_respuesta_planificador, 0, 0);

  log_info(logger, "Core-%u iniciado", id_core);

  // Conectar a Planificador
  fd_planificador = conectar_y_handshake_planificador();
  if (fd_planificador < 0) {
    finalizar_core();
    return EXIT_FAILURE;
  }

  // Conectar a Placa
  fd_placa = conectar_y_handshake_placa();
  if (fd_placa < 0) {
    liberar_conexion(fd_planificador, logger);
    finalizar_core();
    return EXIT_FAILURE;
  }

  log_info(logger, "Core-%u conectado a Planificador y Placa", id_core);

  pthread_t th_planificador;
  pthread_create(&th_planificador, NULL, atender_planificador, NULL);
  pthread_detach(th_planificador);

  // ver que no hay hilo leyendo fd_placa. La Placa responde de forma sincrónica a cada pedido del Core (fetch), y dos hilos haciendo recv() sobre el mismo socket se roban paquetes.

  while (1) {
    pause();
  }
  return 0;
}