#include "mainPlanificador.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <config>\n", argv[0]);
    return 1;
  }

  iniciar_planificador(argv[1]);

  log_info(logger, "Planificador iniciado");

  conectar_placa();
  conectar_storage();

  fd_servidor = iniciar_servidor(config_planificador->puerto_escucha, logger);
  if (fd_servidor < 0) {
    log_error(logger, "No se pudo levantar el servidor");
    return 1;
  }

  log_info(logger, "Planificador escuchando en puerto %s",
           config_planificador->puerto_escucha);

  pthread_t hilo_conexiones;
  pthread_create(&hilo_conexiones, NULL, gestionar_conexiones, NULL);
  pthread_detach(hilo_conexiones);

  log_destroy(logger);

  return 0;
}

void *gestionar_conexiones(void *_) {
  while (1) {
    int cliente_fd = esperar_cliente(fd_servidor, logger);
    if (cliente_fd < 0) {
      log_error_seguro(logger, "Error al aceptar un cliente");
      continue;
    }

    t_paquete *p = recibir_paquete(cliente_fd);
    if (!p) {
      close(cliente_fd);
      continue;
    }

    switch (p->operacion) {

    case HANDSHAKE: {
      char *nombre = (char *)p->buffer->stream;
      log_info(logger, "## Módulo: %s", nombre);

      if (strcmp(nombre, "CORE") == 0) {
        uint32_t size_dato;
        void *dato = extraer_dato(p, &size_dato);
        uint32_t id_core = 0;
        if (dato) {
          id_core = *(uint32_t *)dato;
          free(dato);
        }

        t_core *nuevo_core = malloc(sizeof(t_core));
        nuevo_core->socket = cliente_fd;
        nuevo_core->id_core = id_core;

        pthread_t hilo_core;
        pthread_create(&hilo_core, NULL, atender_core, nuevo_core);
        pthread_detach(hilo_core);
      }

      t_paquete *respuesta = crear_paquete(HANDSHAKE_OK);
      enviar_paquete(respuesta, cliente_fd);
      eliminar_paquete(respuesta);

      break;
    }

    default:
      log_warning(logger, "Operación desconocida: %d", p->operacion);
      break;
    }

    eliminar_paquete(p);
  }

  return NULL;
}