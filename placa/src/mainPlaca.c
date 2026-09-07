#include "mainPlaca.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s [archivo_config] \n", argv[0]);
    return 1;
  }

  iniciar_placa(argv[1]);

  puerto_escucha_fd = iniciar_servidor(config_placa->puerto_escucha, logger);
  if (puerto_escucha_fd < 0) {
    log_error(logger, "No se pudo levantar el servidor");
    return 1;
  }

  log_info(logger, "Placa iniciada, escuchando en puerto %s",
           config_placa->puerto_escucha);

  pthread_t hilo_conexiones;
  pthread_create(&hilo_conexiones, NULL, gestionar_conexiones, NULL);
  pthread_detach(hilo_conexiones);

  log_destroy(logger);
  // Si quieren aca hacen una funcion de destruccion de cfg general o no.
  free(config_placa->puerto_escucha);
  free(config_placa->log_level);
  free(config_placa->algoritmo_reemplazo);
  free(config_placa->path_instrucciones);
  free(config_placa->path_offload);
  free(config_placa);
  close(puerto_escucha_fd);
  return 0;
}

void *gestionar_conexiones(void *_) {
  while (1) {
    int nuevo_cliente_fd = esperar_cliente(puerto_escucha_fd, logger);
    if (nuevo_cliente_fd < 0) {
      log_error_seguro(logger, "Error al aceptar un cliente");
      continue;
    }

    t_paquete *p = recibir_paquete(nuevo_cliente_fd);
    if (!p) {
      close(nuevo_cliente_fd);
      continue;
    }

    switch (p->operacion) {

    case HANDSHAKE: {
      char *nombre = (char *)p->buffer->stream;
      log_info_seguro(logger, "## Módulo: %s", nombre);

      if (strcmp(nombre, "CORE") == 0) {
        uint32_t size_dato;
        void *dato = extraer_dato(p, &size_dato);
        uint32_t id_core = 0;
        if (dato) {
          id_core = *(uint32_t *)dato;
          free(dato);
        }

        t_core *nuevo_core = malloc(sizeof(t_core));
        nuevo_core->socket = nuevo_cliente_fd;
        nuevo_core->id_core = id_core;

        pthread_t hilo_core;
        pthread_create(&hilo_core, NULL, gestionar_core, nuevo_core);
        pthread_detach(hilo_core);

      } else if (strcmp(nombre, "PLANIFICADOR") == 0) {
        // Planificador conectado, queda escuchando en el while, revisar que van
        // a hacer acá!!!
      }

      t_paquete *respuesta = crear_paquete(HANDSHAKE_OK);
      enviar_paquete(respuesta, nuevo_cliente_fd);
      eliminar_paquete(respuesta);

      break;
    }

    default:
      log_warning_seguro(logger, "Operación desconocida: %d", p->operacion);
      break;
    }

    eliminar_paquete(p);
  }

  return NULL;
}