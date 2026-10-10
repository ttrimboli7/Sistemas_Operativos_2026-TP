#include "placa_planificador.h"

void *gestionar_planificador(void *arg) {
  t_planificador *planificador = (t_planificador *)arg;

  while (1) {
    t_paquete *p = recibir_paquete(planificador->socket_planificador);
    if (!p) {
        log_info_seguro(logger, "Planificador desconectado");
        liberar_conexion(planificador->socket_planificador, logger);
        free(planificador);
        return NULL;
    }
    log_info_seguro(logger, "Operación recibida del planificador: %d (CREAR_JOB es: %d)", p->operacion, CREAR_JOB);
    switch (p->operacion) {
      case CREAR_JOB: {
      uint32_t jid_size = 0;
      uint32_t path_size = 0;

      void *jid_data = extraer_dato(p, &jid_size);
      void *path_data = extraer_dato(p, &path_size);

      if (jid_data == NULL || jid_size != sizeof(uint32_t) ||
          path_data == NULL || path_size == 0 ||
          ((char *)path_data)[path_size - 1] != '\0') {
          log_error_seguro(logger, "Paquete CREAR_JOB inválido");
          free(jid_data);
          free(path_data);
          break;
      }

     uint32_t jid;
     memcpy(&jid, jid_data, sizeof(jid));

     crear_job(jid, (char *)path_data);

     free(jid_data);
     free(path_data);
     break;
       }

      case FINALIZAR_JOB: {
      uint32_t jid_size = 0;
      void *jid_data = extraer_dato(p, &jid_size);

      if (jid_data == NULL || jid_size != sizeof(uint32_t)) {
          log_error_seguro(logger, "Paquete FINALIZAR_JOB inválido");
          free(jid_data);
          break;
      }

      uint32_t jid;
      memcpy(&jid, jid_data, sizeof(uint32_t));

      finalizar_job(jid);
      free(jid_data);
      break;
      }

      default:
        log_warning_seguro(logger, "Operación desconocida de Planificador: %d",
                         p->operacion);
        break;
    }

    eliminar_paquete(p);
  }
}