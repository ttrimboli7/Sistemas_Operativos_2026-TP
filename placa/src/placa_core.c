#include "../includes/placa_core.h"

void* gestionar_core(void* arg) {
    t_core* core = (t_core*) arg;
    while (1) {
        int cod_op = recibir_operacion(core->socket);
        switch (cod_op)
        {
        case HANDSHAKE_CORE:
            log_info_seguro(placa_logger, "Se recibió con éxito el siguiente mensaje de CORE: %s", core->mensaje);
            
            t_buffer* buffer = crear_buffer();
            t_paquete* paquete = crear_paquete_con_codigo_de_operacion(HANDSHAKE_OK, buffer);
            enviar_paquete(paquete, core->socket);
            liberar_paquete(paquete);
            break;
        
        default:
            log_warning_seguro(placa_logger, "Operación desconocida");
            log_info_seguro(placa_logger, "Core desconectado");
            liberar_conexion(core->socket);
            break;
        }
    }
}