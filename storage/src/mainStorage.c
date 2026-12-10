#include "mainStorage.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <config>\n", argv[0]);
    return 1;
  }

  t_storage_config *config = crear_config(argv[1]);
  if (config == NULL) {
    fprintf(stderr, "Error: No se pudo cargar el archivo de configuración.\n");
    return 1;
  }

  logger = log_create("storage.log", "STORAGE", true,
                      log_level_from_string(config->log_level));

  iniciar_filesystem(config);

  char *puerto_str = string_itoa(config->puerto_escucha);
  int fd_servidor = iniciar_servidor(puerto_str, logger);
  free(puerto_str);

  if (fd_servidor == -1) {
    log_debug_seguro(logger, "Fallo al inicar el servidor. Saliendo...");
    destruir_config(config);
    log_destroy(logger);
    exit(EXIT_FAILURE);
  }

  log_debug_seguro(logger, "Storage listo para recibir conexiones...");

  pthread_t th_consola;
  pthread_create(&th_consola, NULL, consola, NULL);
  pthread_detach(th_consola);

  while (1) {
    int fd_cliente = esperar_cliente(fd_servidor, logger);
    if (fd_cliente == -1) {
      continue;
    }

    t_hilo_args *args = malloc(sizeof(t_hilo_args));
    args->fd = fd_cliente;
    args->logger = logger;

    pthread_t th;
    pthread_create(&th, NULL, atender_cliente_storage, args);
    pthread_detach(th);
  }

  // (Opcional por si el while se rompe en el futuro)
  destruir_config(config);
  log_destroy(logger);
  return 0;
}
