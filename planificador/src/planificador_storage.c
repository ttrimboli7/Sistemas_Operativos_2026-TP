#include "../includes/planificador_storage.h"

void conectar_storage(){
    fd_storage = crear_conexion(config_planificador->ip_storage, config_planificador->puerto_storage, logger);

    if(fd_storage < 0){
        log_error_seguro(logger, "No se pudo conectar con Storage");
        return;
    }
    log_info_seguro(logger, "Conectado a Storage");
}