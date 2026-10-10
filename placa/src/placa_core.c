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
        memcpy(&jid, jid_data, sizeof(uint32_t));
        free(jid_data);

        uint32_t pc_size = 0;
        void *pc_data = extraer_dato(p, &pc_size);
        if (pc_data == NULL || pc_size != sizeof(uint32_t)) {
          log_error_seguro(logger, "Paquete OBTENER_INSTRUCCION sin PC");
          free(pc_data);
          break;
        }
        uint32_t pc;
        memcpy(&pc, pc_data, sizeof(uint32_t));
        free(pc_data);

        usleep(config_placa->retardo_memoria * 1000);

        char *instruccion = obtener_instruccion(jid, pc);
        if (instruccion) {
          t_paquete *respuesta = crear_paquete(OBTENER_INSTRUCCION_OK);
          agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);
          enviar_paquete(respuesta, core->socket_core);
          eliminar_paquete(respuesta);
          free(instruccion);
        } else {
          log_error_seguro(logger, "Error al obtener la instrucción para JID: %u - PC: %u", jid, pc);
        }
        break;
      }
    }

    eliminar_paquete(p);
  }
}