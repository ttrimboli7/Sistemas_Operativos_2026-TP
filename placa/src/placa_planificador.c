#include "placa_planificador.h"
#include "placa_jobs.h"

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

    switch (p->operacion) {
      case CREAR_JOB: {
        uint32_t jid;
        uint32_t path_size;
        char *path;
        int offset = 0;

        memcpy(&jid, p->buffer->stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        memcpy(&path_size, p->buffer->stream + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        path = malloc(path_size + 1);
        memcpy(path, p->buffer->stream + offset, path_size);
        path[path_size] = '\0';

        crear_job(jid, path);
        free(path);
        break;
      }

      case FINALIZAR_JOB: {
        uint32_t jid;
        memcpy(&jid, p->buffer->stream, sizeof(uint32_t));
        finalizar_job(jid);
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