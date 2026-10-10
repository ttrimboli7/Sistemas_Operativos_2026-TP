#include "placa_core.h"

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
         uint32_t jid_size = 0;
        void *jid_data = extraer_dato(p, &jid_size);

        if (jid_data == NULL || jid_size != sizeof(uint32_t)) {
          log_error_seguro(logger, "Paquete OBTENER_INSTRUCCION inválido");
          free(jid_data);
          break;
        }

        uint32_t jid;
        memcpy(&jid, jid_data, sizeof(jid));
        free(jid_data);

        char *instruccion = obtener_instruccion(jid);
        if (instruccion == NULL) {
          log_error_seguro(logger,
                           "No se pudo obtener una instrucción para el JID %u",
                           jid);
          break;
        }

        t_paquete *respuesta = crear_paquete(OBTENER_INSTRUCCION_OK);
        agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);
        enviar_paquete(respuesta, core->socket_core);
        eliminar_paquete(respuesta);
        free(instruccion);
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