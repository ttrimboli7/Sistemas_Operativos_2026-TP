#include "../includes/planificador_core.h"

void* atender_core(void* arg){

    t_core* core = (t_core*) arg;

    log_info_seguro(logger_planificador, "Modulo: Core <%s>", core -> id_core);

    while(1){

        int cod_op = recibir_operacion(core -> socket);

        switch(cod_op){

            case MENSAJE_TEST:

                log_info_seguro(logger_planificador, "Mensaje de prueba recibido desde %s", core -> id_core);

                break;

            case DESCONEXION:

                log_info_seguro(logger_planificador, "Core desconectado: %s", core -> id_core);

                return NULL;

            default:

                log_warning_seguro(logger_planificador, "Operacion desconocida");
        }
    }

    return NULL;
    
}