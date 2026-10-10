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
  uint32_t id_core = 1; // ver variable del id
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

        iniciar_ciclo_instruccion(jid, *registros);

        free(registros);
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