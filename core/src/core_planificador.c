#include "core_planificador.h"
#include "jobInterpreter.h"

int conectar_y_handshake_planificador(void) {
  int socket = crear_conexion(config_core->ip_planificador,
                              config_core->puerto_planificador, logger);

  if (socket < 0) {
    log_error(logger, "No se pudo conectar con el Planificador");
    return -1;
  }

  t_paquete *paquete = crear_paquete(HANDSHAKE);
  agregar_a_paquete(paquete, "CORE", strlen("CORE") + 1);
  agregar_a_paquete(paquete, &id_core, sizeof(uint32_t));
  enviar_paquete(paquete, socket);
  eliminar_paquete(paquete);

  t_paquete *respuesta = recibir_paquete(socket);
  if (!respuesta || respuesta->operacion != HANDSHAKE_OK) {
    log_error(logger, "Handshake rechazado por el Planificador");
    liberar_conexion(socket, logger);
    if (respuesta)
      eliminar_paquete(respuesta);
    return -1;
  }

  log_info(logger, "## Conectado a Planificador exitosamente");
  eliminar_paquete(respuesta);
  return socket;
}

typedef struct {
  uint32_t jid;
  t_registros registros;
} t_args_ejecucion;

// El ciclo de instrucción corre en su propio hilo para que atender_planificador siga
// leyendo el socket y pueda recibir la INTERRUPCION_FIN_QUANTUM mientras se ejecuta.
static void *ejecutar_job(void *arg) {
  t_args_ejecucion *a = (t_args_ejecucion *)arg;
  iniciar_ciclo_instruccion(a->jid, a->registros);
  free(a);
  return NULL;
}

void *atender_planificador(void *arg) {
  while (1) {
    t_paquete *p = recibir_paquete(fd_planificador);
    if (!p) {
      log_info(logger, "Planificador desconectado");
      liberar_conexion(fd_planificador, logger);
      return NULL;
    }

    uint32_t size;
    switch (p->operacion) {
      case EJECUTAR_JOB: {
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        t_registros *registros = (t_registros *)extraer_dato(p, &size);
        
        uint32_t jid = *jid_ptr;
        free(jid_ptr);

        log_info(logger, "## Ejecutando Job ID: %u", jid);

        // Se limpia la interrupción ACÁ (en el hilo lector) y no en el hilo de ejecución:
        // así una interrupción del NUEVO despacho nunca se pisa con este reset.
        pthread_mutex_lock(&mutex_estado);
        hay_interrupcion = false;
        pthread_mutex_unlock(&mutex_estado);

        t_args_ejecucion *args = malloc(sizeof(t_args_ejecucion));
        args->jid = jid;
        args->registros = *registros;
        free(registros);

        pthread_t hilo_ejecucion;
        pthread_create(&hilo_ejecucion, NULL, ejecutar_job, args);
        pthread_detach(hilo_ejecucion);
        break;
      }

      case OK: {
        // Respuesta a una syscall no bloqueante (INIT_JOB): despierta al hilo de ejecución
        sem_post(&sem_respuesta_planificador);
        break;
      }

      case INTERRUPCION_FIN_QUANTUM: {
        pthread_mutex_lock(&mutex_estado);
        hay_interrupcion = true;
        pthread_mutex_unlock(&mutex_estado);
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