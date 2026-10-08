#include "../includes/placa_core.h"
#include "../includes/placa_jobs.h"

void *gestionar_core(void *arg) {
  t_core *core = (t_core *)arg;

  log_info_seguro(logger, "Hilo Core-%u iniciado", core->id_core);

  while (1) {
    t_paquete *p = recibir_paquete(core->socket_core);
    if (!p) {
      log_info_seguro(logger, "Core-%u desconectado", core->id_core);
      liberar_conexion(core->socket_core, logger);
      free(core);
      return NULL;
    }

    switch (p->operacion) {
      case OBTENER_INSTRUCCION: {
        uint32_t jid;
        
        memcpy(&jid, p->buffer->stream, sizeof(uint32_t));
        char *instruccion = obtener_instruccion(jid);
        if (instruccion) {
          t_paquete *respuesta = crear_paquete(OBTENER_INSTRUCCION_OK);
          agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);
          enviar_paquete(respuesta, core->socket_core);
          eliminar_paquete(respuesta);
          free(instruccion);
        } else {
          log_error_seguro(logger, "Error al obtener la instrucción");
        }
        break;
      }

      case FINALIZAR_JOB: {
        uint32_t jid;
        memcpy(&jid, p->buffer->stream, sizeof(uint32_t));
        finalizar_job(jid);
        break;
      }

      default:
        log_warning_seguro(logger, "Operación desconocida de Core-%u: %d",
                         core->id_core, p->operacion);
        break;
    }

    eliminar_paquete(p);
  }
}