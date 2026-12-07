#include "planificador_placa.h"
#include <string.h>
#include <unistd.h>

void conectar_placa(){
    // Se reintenta unos segundos: así no importa si el Placa todavía está levantando
    for(int intento = 1; intento <= 20; intento++){
        fd_placa = crear_conexion(config_planificador->ip_placa, config_planificador->puerto_placa, logger);
        if(fd_placa >= 0) break;
        log_warning_seguro(logger, "No se pudo conectar con Placa (intento %d/20), reintentando...", intento);
        sleep(1);
    }

    if(fd_placa < 0){
        log_error_seguro(logger, "No se pudo conectar con Placa");
        exit(EXIT_FAILURE);
    }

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

t_paquete *placa_pedir(t_paquete *paquete){
    pthread_mutex_lock(&mutex_placa);

    t_paquete *resp = NULL;
    if(enviar_paquete(paquete, fd_placa) == 0){
        resp = recibir_paquete(fd_placa);
    }

    pthread_mutex_unlock(&mutex_placa);
    return resp;
}

bool placa_solicitar(t_paquete *paquete){
    t_paquete *resp = placa_pedir(paquete);

    bool ok = (resp != NULL && resp->operacion != ERROR);
    if(resp) eliminar_paquete(resp);
    return ok;
}

bool placa_asignar(uint32_t jid, uint32_t tam, uint32_t *dir_logica){
    t_paquete *p = crear_paquete(RESERVAR_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &tam, sizeof(uint32_t));
    t_paquete *resp = placa_pedir(p);
    eliminar_paquete(p);

    bool ok = false;
    if(resp != NULL && resp->operacion != ERROR){
        uint32_t size = 0;
        uint32_t *dir = (uint32_t *)extraer_dato(resp, &size);
        if(dir != NULL && size == sizeof(uint32_t)){
            *dir_logica = *dir;
            ok = true;
        }
        free(dir);
    }
    if(resp) eliminar_paquete(resp);
    return ok;
}

bool placa_liberar(uint32_t jid, uint32_t dir_logica){
    t_paquete *p = crear_paquete(LIBERAR_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &dir_logica, sizeof(uint32_t));
    bool ok = placa_solicitar(p);
    eliminar_paquete(p);
    return ok;
}

bool placa_cargar_pagina(uint32_t jid, uint32_t nro_pagina){
    t_paquete *p = crear_paquete(CARGAR_PAGINA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &nro_pagina, sizeof(uint32_t));
    bool ok = placa_solicitar(p);
    eliminar_paquete(p);
    return ok;
}

bool placa_leer(uint32_t jid, uint32_t dir_fisica, uint32_t tam, void *destino){
    if(tam == 0) return true;

    log_info_seguro(logger, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u", jid, dir_fisica, tam);

    t_paquete *p = crear_paquete(LEER_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, &tam, sizeof(uint32_t));
    t_paquete *resp = placa_pedir(p);
    eliminar_paquete(p);

    bool ok = false;
    if(resp != NULL && resp->operacion != ERROR){
        uint32_t size = 0;
        void *datos = extraer_dato(resp, &size);
        if(datos != NULL && size == tam){
            memcpy(destino, datos, tam);
            ok = true;
        }
        free(datos);
    }
    if(resp) eliminar_paquete(resp);
    return ok;
}

bool placa_escribir(uint32_t jid, uint32_t dir_fisica, uint32_t tam, const void *datos){
    if(tam == 0) return true;

    log_info_seguro(logger, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", jid, dir_fisica, tam);

    t_paquete *p = crear_paquete(ESCRIBIR_MEMORIA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, &tam, sizeof(uint32_t));
    agregar_a_paquete(p, (void *)datos, tam);
    bool ok = placa_solicitar(p);
    eliminar_paquete(p);
    return ok;
}

void placa_deslockear(uint32_t jid){
    t_paquete *p = crear_paquete(DESBLOQUEAR_PAGINAS);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    placa_solicitar(p);
    eliminar_paquete(p);

    log_info_seguro(logger, "## (%u) - Deslockeo de páginas", jid);
}

uint32_t total_segmentos(const t_segmento *segmentos, uint32_t cant){
    uint32_t total = 0;
    for(uint32_t i = 0; i < cant; i++) total += segmentos[i].tam;
    return total;
}

bool leer_segmentos(uint32_t jid, const t_segmento *segmentos, uint32_t cant, void *destino){
    uint32_t offset = 0;
    for(uint32_t i = 0; i < cant; i++){
        if(!placa_leer(jid, segmentos[i].dir_fisica, segmentos[i].tam, (char *)destino + offset)){
            return false;
        }
        offset += segmentos[i].tam;
    }
    return true;
}

bool escribir_segmentos(uint32_t jid, const t_segmento *segmentos, uint32_t cant, const void *datos){
    uint32_t offset = 0;
    for(uint32_t i = 0; i < cant; i++){
        if(!placa_escribir(jid, segmentos[i].dir_fisica, segmentos[i].tam, (const char *)datos + offset)){
            return false;
        }
        offset += segmentos[i].tam;
    }
    return true;
}
