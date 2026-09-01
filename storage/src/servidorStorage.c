#include <../include/servidorStorage.h>

void *atender_cliente_storage(void *arg) {
  t_hilo_args *args = (t_hilo_args *)arg;
  int fd = args->fd;
  logger = args->logger;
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

    case SAVE_CHECKPOINT:
      void *stream = p->buffer->stream;
      int offset = 0;

      int name_length;
      memcpy(&name_length, stream + offset, sizeof(int));
      offset += sizeof(int);

      char *name = malloc(name_length);
      memcpy(name, stream + offset, name_length);
      offset += name_length;

      int data_size = p->buffer->size - offset;
      void *data = stream + offset;
      /*
      int resultado = guardar_checkpoint(name, data, data_size);

      t_paquete *respuesta = crear_paquete(resultado == 0 ? OK : ERROR);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);
      */

      free(name);
      break;

    default:
      break;
    }
    eliminar_paquete(p);
  }

  return 0;
}