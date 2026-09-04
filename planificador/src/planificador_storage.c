#include "../includes/planificador_storage.h"

void conectar_storage(){

    fd_storage = crear_conexion_cliente(IP_STORAGE, PUERTO_STORAGE);

    if(fd_storage < 0){

        log_error_seguro(logger_planificador, "No se pudo conectar con Storage");

        return;
    }

    log_info_seguro(logger_planificador, "Conectado a Storage");

}