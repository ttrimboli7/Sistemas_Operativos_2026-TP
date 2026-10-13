#include "planificador_storage.h"
#include <string.h>

void conectar_storage(){
    fd_storage = crear_conexion(config_planificador->ip_storage, config_planificador->puerto_storage, logger);

    if(fd_storage < 0){
        log_error_seguro(logger, "No se pudo conectar con Storage");
        exit(EXIT_FAILURE);
    }

    t_paquete *hs = crear_paquete(HANDSHAKE);
    agregar_a_paquete(hs, "PLANIFICADOR", strlen("PLANIFICADOR") + 1);
    enviar_paquete(hs, fd_storage);
    eliminar_paquete(hs);

    t_paquete *resp = recibir_paquete(fd_storage);
    if(!resp || resp->operacion != HANDSHAKE_OK){
        log_error_seguro(logger, "Handshake rechazado por el Storage");
        if(resp) eliminar_paquete(resp);
        exit(EXIT_FAILURE);
    }
    eliminar_paquete(resp);

    log_info_seguro(logger, "Conectado a Storage");
}
