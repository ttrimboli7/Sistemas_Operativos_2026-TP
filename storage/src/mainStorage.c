#include "mainStorage.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <config>\n", argv[0]);
    return 1;
  }

  saludar("storage");

  t_storage_config *config = crear_config(argv[1]);

  logger = log_create("storage.log", "STORAGE", true, LOG_LEVEL_INFO);

  iniciar_filesystem(config);

  int fd_servidor =
      iniciar_servidor(string_itoa(config->puerto_escucha), logger);

  while (1) {
    int fd_cliente = esperar_cliente(fd_servidor, logger);

    t_hilo_args *args = malloc(sizeof(t_hilo_args));
    args->fd = fd_cliente;
    args->logger = logger;

    pthread_t th;
    pthread_create(&th, NULL, atender_cliente_storage, args);
    pthread_detach(th);
  }

  fclose(fs.volumen);
  free(fs.superbloque);
  free(fs.fat);
  free(fs.directorios);
  free(fs.ruta_volumen);
  destruir_config(config);
  log_destroy(logger);
  return 0;
}
