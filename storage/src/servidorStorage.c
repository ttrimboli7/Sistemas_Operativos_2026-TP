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

    // Request: [nombre][contenido] -> OK | ERROR
    case SAVE_CHECKPOINT: {
      uint32_t name_size;
      void *name_raw = extraer_dato(p, &name_size);
      uint32_t data_size;
      void *data = extraer_dato(p, &data_size);

      if (name_raw == NULL || data == NULL) {
        if (name_raw)
          free(name_raw);
        if (data)
          free(data);
        t_paquete *respuesta = crear_paquete(ERROR);
        enviar_paquete(respuesta, fd);
        eliminar_paquete(respuesta);
        break;
      }

      pthread_mutex_lock(&mutex_fs);
      int resultado = guardar_checkpoint((char *)name_raw, data, data_size);
      pthread_mutex_unlock(&mutex_fs);

      t_paquete *respuesta = crear_paquete(resultado == 0 ? OK : ERROR);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      free(name_raw);
      free(data);
      break;
    }

    // Request: [nombre] -> STORAGE_OK [contenido] | ERROR
    case LOAD_CHECKPOINT: {
      uint32_t name_size;
      void *name_raw = extraer_dato(p, &name_size);

      if (name_raw == NULL) {
        t_paquete *respuesta = crear_paquete(ERROR);
        enviar_paquete(respuesta, fd);
        eliminar_paquete(respuesta);
        break;
      }

      pthread_mutex_lock(&mutex_fs);
      int data_size = 0;
      void *data = leer_checkpoint((char *)name_raw, &data_size);
      pthread_mutex_unlock(&mutex_fs);

      t_paquete *respuesta;
      if (data != NULL) {
        respuesta = crear_paquete(STORAGE_OK);
        agregar_a_paquete(respuesta, data, data_size);
        free(data);
      } else {
        respuesta = crear_paquete(ERROR);
      }
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      free(name_raw);
      break;
    }

    // Request: [nombre] -> OK | ERROR
    case DELETE_CHECKPOINT: {
      uint32_t name_size;
      void *name_raw = extraer_dato(p, &name_size);

      if (name_raw == NULL) {
        t_paquete *respuesta = crear_paquete(ERROR);
        enviar_paquete(respuesta, fd);
        eliminar_paquete(respuesta);
        break;
      }

      pthread_mutex_lock(&mutex_fs);
      int resultado = eliminar_checkpoint((char *)name_raw);
      pthread_mutex_unlock(&mutex_fs);

      t_paquete *respuesta = crear_paquete(resultado == 0 ? OK : ERROR);
      enviar_paquete(respuesta, fd);
      eliminar_paquete(respuesta);

      free(name_raw);
      break;
    }

    default:
      break;
    }
    eliminar_paquete(p);
  }

  return 0;
}
