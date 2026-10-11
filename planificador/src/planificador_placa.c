#include "planificador_placa.h"
#include <string.h>

void conectar_placa(){
    fd_placa = crear_conexion(config_planificador->ip_placa, config_planificador->puerto_placa, logger);

    if(fd_placa < 0){
        log_error_seguro(logger, "No se pudo conectar con Placa");
        exit(EXIT_FAILURE);
    }

    // Handshake: sin esto la Placa no sabe quién es este cliente y descarta CREAR_JOB
    t_paquete *hs = crear_paquete(HANDSHAKE);
    agregar_a_paquete(hs, "PLANIFICADOR", strlen("PLANIFICADOR") + 1);
    enviar_paquete(hs, fd_placa);
    eliminar_paquete(hs);

    t_paquete *resp = recibir_paquete(fd_placa);
    if(!resp || resp->operacion != HANDSHAKE_OK){
        log_error_seguro(logger, "Handshake rechazado por la Placa");
        if(resp) eliminar_paquete(resp);
        exit(EXIT_FAILURE);
    }
    eliminar_paquete(resp);

    log_info_seguro(logger, "Conectado a Placa");
}

bool placa_solicitar(t_paquete *paquete){
    pthread_mutex_lock(&mutex_placa);

    bool enviado = (enviar_paquete(paquete, fd_placa) == 0);
    t_paquete *resp = enviado ? recibir_paquete(fd_placa) : NULL;

    pthread_mutex_unlock(&mutex_placa);

    bool ok = (resp != NULL && resp->operacion == OK);
    eliminar_paquete(resp);
    return ok;
}
