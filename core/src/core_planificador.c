#include "core_planificador.h"
#include "jobInterpreter.h"
#include <unistd.h>

int conectar_y_handshake_planificador(void) {
  // Se reintenta unos segundos por si el Planificador todavía está levantando
  int socket = -1;
  for (int intento = 1; intento <= 20 && socket < 0; intento++) {
    socket = crear_conexion(config_core->ip_planificador, config_core->puerto_planificador, logger);
    if (socket < 0) {
      log_warning(logger, "No se pudo conectar con el Planificador (intento %d/20), reintentando...", intento);
      sleep(1);
    }
  }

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
      log_info_seguro(logger, "Planificador desconectado");

      // Si el hilo de ejecución estaba esperando la respuesta de una syscall, se lo despierta con DESCONEXION
      pthread_mutex_lock(&mutex_estado);
      respuesta_operacion = DESCONEXION;
      bool despertar = esperando_respuesta;
      pthread_mutex_unlock(&mutex_estado);
      if (despertar) sem_post(&sem_respuesta_planificador);

      liberar_conexion(fd_planificador, logger);
      return NULL;
    }

    uint32_t size;
    switch (p->operacion) {
      case EJECUTAR_JOB: {
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        t_registros *registros = (t_registros *)extraer_dato(p, &size);

        if (jid_ptr == NULL || registros == NULL || size != sizeof(t_registros)) {
          log_error_seguro(logger, "EJECUTAR_JOB inválido: se ignora");
          free(jid_ptr);
          free(registros);
          break;
        }

        uint32_t jid = *jid_ptr;
        free(jid_ptr);

        log_debug_seguro(logger, "## Ejecutando Job ID: %u", jid);

        // La interrupción vieja se limpia acá (hilo lector) y no en el hilo de ejecución:
        // así una interrupción del NUEVO despacho nunca se pisa con este reset.
        pthread_mutex_lock(&mutex_estado);
        hay_interrupcion = false;
        ejecutando_job = true;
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

      // Respuestas a syscalls no bloqueantes que espera el hilo de ejecución:
      //   INIT_JOB -> OK            ALLOC -> RESERVAR_MEMORIA_OK [dir_logica] | ERROR
      //   FREE     -> OK | ERROR
      case OK:
      case ERROR:
      case RESERVAR_MEMORIA_OK: {
        uint32_t dato = 0;
        if (p->operacion == RESERVAR_MEMORIA_OK) {
          uint32_t *dir_ptr = (uint32_t *)extraer_dato(p, &size);
          if (dir_ptr != NULL && size == sizeof(uint32_t)) dato = *dir_ptr;
          free(dir_ptr);
        }

        pthread_mutex_lock(&mutex_estado);
        bool despertar = esperando_respuesta;
        if (despertar) {
          respuesta_operacion = (int)p->operacion;
          respuesta_dato = dato;
        }
        pthread_mutex_unlock(&mutex_estado);

        if (despertar) {
          sem_post(&sem_respuesta_planificador);
        } else {
          log_warning_seguro(logger, "Respuesta %d del Planificador sin syscall pendiente: se ignora", p->operacion);
        }
        break;
      }

      case INTERRUPCION_FIN_QUANTUM: {
        pthread_mutex_lock(&mutex_estado);
        hay_interrupcion = true;
        pthread_mutex_unlock(&mutex_estado);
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
