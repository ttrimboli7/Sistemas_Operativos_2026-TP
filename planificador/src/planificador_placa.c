#include "../includes/planificador_placa.h"

void conectar_placa(){
    fd_placa = crear_conexion(config_planificador->ip_placa, config_planificador->puerto_placa, logger);

    if(fd_placa < 0){
        log_error_seguro(logger, "No se pudo conectar con Placa");
        return;
    }
    log_info_seguro(logger, "Conectado a Placa");
}