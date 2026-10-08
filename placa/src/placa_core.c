#include "../includes/placa_core.h"

void *gestionar_core(void *arg) {
  t_core *core = (t_core *)arg;

  log_info_seguro(logger, "Hilo Core-%u iniciado", core->id_core);

  while (1) {
    t_paquete *p = recibir_paquete(core->socket);
    if (!p) {
      log_info_seguro(logger, "Core-%u desconectado", core->id_core);
      liberar_conexion(core->socket, logger);
      free(core);
      return NULL;
    }

    switch (p->operacion) {
      // Aca irían las operaciones del core, decision de ustedes.z
    default:
      log_warning_seguro(logger, "Operación desconocida de Core-%u: %d",
                         core->id_core, p->operacion);
      break;
    }

    eliminar_paquete(p);
  }

  return NULL;
}