#include "mainPlaca.h"

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <config>\n", argv[0]);
    return 1;
  }

  iniciar_placa(argv[1]);
  inicializar_jobs();

  pthread_t hilo_consola;
  pthread_create(&hilo_consola, NULL, gestionar_consola, NULL);
  pthread_detach(hilo_consola);

  if (!inicializar_memoria()) {
    return 1;
  }
  
  puerto_escucha_fd = iniciar_servidor(config_placa->puerto_escucha, logger);
  if (puerto_escucha_fd < 0) {
    log_error_seguro(logger, "No se pudo levantar el servidor");
    return 1;
  }

  log_info_seguro(logger, "Placa escuchando en puerto %s",
           config_placa->puerto_escucha);

  while (1) {
    int cliente_fd = esperar_cliente(puerto_escucha_fd, logger);
    if (cliente_fd < 0) {
      log_error_seguro(logger, "Error al aceptar cliente");
      continue;
    }

    int *fd_arg = malloc(sizeof(int));
    *fd_arg = cliente_fd;
    pthread_t hilo;
    pthread_create(&hilo, NULL, gestionar_conexiones, fd_arg);
    pthread_detach(hilo);
  }

  return 0;
}

void *gestionar_conexiones(void *arg) {
  int cliente_fd = *(int *)arg;
  free(arg);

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
    log_info_seguro(logger, "## Módulo: %s", nombre);

    if (strcmp(nombre, "CORE") == 0) {
      // extraer_dato() ya consumió el nombre del buffer: el ID es el siguiente dato
      uint32_t size_id = 0;
      uint32_t *id_ptr = (uint32_t *)extraer_dato(p, &size_id);
      uint32_t id_core = (id_ptr != NULL && size_id == sizeof(uint32_t)) ? *id_ptr : 0;
      free(id_ptr);

      t_core *nuevo_core = malloc(sizeof(t_core));
      nuevo_core->socket_core = cliente_fd;
      nuevo_core->id_core = id_core;

      pthread_t hilo_core;
      pthread_create(&hilo_core, NULL, gestionar_core, nuevo_core);
      pthread_detach(hilo_core);
    }
    else if (strcmp(nombre, "PLANIFICADOR") == 0) {
      t_planificador *planificador = malloc(sizeof(t_planificador));
      planificador->socket_planificador = cliente_fd;

      pthread_t hilo_pĺanificador;
      pthread_create(&hilo_pĺanificador, NULL, gestionar_planificador, planificador);
      pthread_detach(hilo_pĺanificador);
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