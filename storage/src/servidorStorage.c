#include "servidorStorage.h"

/**
 * Función del hilo que atiende al Planificador.
 * Recibe paquetes en un loop y procesa códigos de operación.
 *
 * @param arg  Puntero a t_hilo_args (fd + logger).
 * @return     NULL al terminar.
 */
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

    case HANDSHAKE: {
      uint32_t size_dato;
      void *dato = extraer_dato(p, &size_dato);
      char *nombre = (char *)dato;
      log_info(logger, "## Módulo: %s", nombre);
      free(dato);

      t_paquete *respuesta = crear_paquete(HANDSHAKE_OK);
      char *mensaje = "Recibí el HANDSHAKE";
      agregar_a_paquete(respuesta, mensaje, strlen(mensaje) + 1);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      break;
    }
    case SAVE_CHECKPOINT: {
      void *stream = p->buffer->stream;
      int offset = 0;

      uint32_t name_length;
      memcpy(&name_length, stream + offset, sizeof(uint32_t));
      offset += sizeof(uint32_t);

      char *name = malloc(name_length);
      memcpy(name, stream + offset, name_length);
      offset += name_length;

      int data_size = p->buffer->size - offset;
      void *data = stream + offset;

      pthread_mutex_lock(&mutex_fs);
      int resultado = guardar_checkpoint(name, data, data_size);
      pthread_mutex_unlock(&mutex_fs);

      t_paquete *respuesta = crear_paquete(resultado == 0 ? OK : ERROR);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      free(name);
      break;
    }
    default:
      break;
    }
    eliminar_paquete(p);
  }

  return 0;
}