#include "mainPlaca.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <config>\n", argv[0]);
    return 1;
  }

  iniciar_placa(argv[1]);

  puerto_escucha_fd = iniciar_servidor(config_placa->puerto_escucha, logger);
  if (puerto_escucha_fd < 0) {
    log_error(logger, "No se pudo levantar el servidor");
    return 1;
  }

  log_info(logger, "Placa escuchando en puerto %s",
           config_placa->puerto_escucha);

  while (1) {
    int cliente_fd = esperar_cliente(puerto_escucha_fd, logger);
    if (cliente_fd < 0) {
      log_error(logger, "Error al aceptar cliente");
      continue;
    }

    pthread_t hilo;
    pthread_create(&hilo, NULL, gestionar_conexiones, &cliente_fd);
    pthread_detach(hilo);
  }

  return 0;
}

void *gestionar_conexiones(void *arg) {
  int cliente_fd = *(int *)arg;

  t_paquete *p = recibir_paquete(cliente_fd);
  if (!p) {
    close(cliente_fd);
    return NULL;
  }

  switch (p->operacion) {

  case HANDSHAKE: {
    uint32_t size_dato;
    void *dato = extraer_dato(p, &size_dato);
    char *nombre = (char *)dato;
    log_info(logger, "## Módulo: %s", nombre);

    if (strcmp(nombre, "CORE") == 0) {
      t_core *nuevo_core = malloc(sizeof(t_core));
      nuevo_core->socket = cliente_fd;
      nuevo_core->id_core = 0;

      pthread_t hilo_core;
      pthread_create(&hilo_core, NULL, gestionar_core, nuevo_core);
      pthread_detach(hilo_core);
    }
    free(dato);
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
  return NULL;
}