#include <../include/servidorStorage.h>

void *atender_cliente_storage(void *arg) {
  t_hilo_args *args = (t_hilo_args *)arg;
  int fd = args->fd;
  t_log *logger = args->logger;
  free(args);

  while (1) {

    t_paquete *p = recibir_paquete(fd);
    if (!p) {
      break;
    }
    int operacion = p->operacion;

    switch (operacion) {

    case HANDSHAKE:
      char *nombre = (char *)p->buffer->stream;
      log_info(logger, "## Módulo: %s", nombre);

      t_paquete *respuesta = crear_paquete(STORAGE_OK);
      cargar_buffer(respuesta, "STORAGE_OK", strlen("STORAGE_OK") + 1);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      break;

    default:
      break;
    }
    eliminar_paquete(p);
  }
  return 0;
}