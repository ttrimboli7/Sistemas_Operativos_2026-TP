#include "mainCore.h"
#include <signal.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
  if (argc < 3) {
    printf("Uso: %s <config> <id_core>\n", argv[0]);
    return EXIT_FAILURE;
  }

  // Escribir en un socket cerrado no debe matar al proceso: se maneja por el valor de retorno
  signal(SIGPIPE, SIG_IGN);

  id_core = (uint32_t)atoi(argv[2]);
  sem_init(&sem_respuesta_planificador, 0, 0);

  if (!cargar_configuracion(argv[1])) {
    printf("Error: No se pudo abrir la configuracion\n");
    finalizar_core();
    return EXIT_FAILURE;
  }

  if (!inicializar_logger()) {
    printf("Error: No se pudo crear el archivo de log\n");
    finalizar_core();
    return EXIT_FAILURE;
  }

  log_debug(logger, "Core-%u iniciado", id_core);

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

  log_debug(logger, "Core-%u conectado a Planificador y Placa", id_core);

  // Hilo exclusivo para atender el Planificador: despachos, interrupciones y respuestas a syscalls
  pthread_t th_planificador;
  pthread_create(&th_planificador, NULL, atender_planificador, NULL);

  // El Core vive mientras viva el Planificador
  pthread_join(th_planificador, NULL);

  // Se espera a que el hilo de ejecución (si había un Job corriendo) termine de usar el logger
  bool corriendo = true;
  while (corriendo) {
    pthread_mutex_lock(&mutex_estado);
    corriendo = ejecutando_job;
    pthread_mutex_unlock(&mutex_estado);
    if (corriendo) usleep(1000);
  }

  liberar_conexion(fd_placa, logger);
  finalizar_core();
  return EXIT_SUCCESS;
}
