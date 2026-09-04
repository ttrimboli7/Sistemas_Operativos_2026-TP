#include "../includes/planificador_placa.h"

void conectar_placa(){

    fd_placa = crear_conexion_cliente(IP_PLACA, PUERTO_PLACA);

    if(fd_placa < 0){

        log_error_seguro(logger_planificador, "No se pudo conectar con placa");

        return;
    }

    log_info_seguro(logger_planificador, "Conectado a Placa");

}