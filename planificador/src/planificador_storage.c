#include "planificador_storage.h"
#include <string.h>
#include <unistd.h>

static pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;

void conectar_storage(){
    // Se reintenta unos segundos: así no importa si el Storage todavía está levantando
    for(int intento = 1; intento <= 20; intento++){
        fd_storage = crear_conexion(config_planificador->ip_storage, config_planificador->puerto_storage, logger);
        if(fd_storage >= 0) break;
        log_warning_seguro(logger, "No se pudo conectar con Storage (intento %d/20), reintentando...", intento);
        sleep(1);
    }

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

// Envía un pedido al Storage y espera su respuesta. NULL si falló la comunicación.
static t_paquete *storage_pedir(t_paquete *paquete){
    pthread_mutex_lock(&mutex_storage);

    t_paquete *resp = NULL;
    if(enviar_paquete(paquete, fd_storage) == 0){
        resp = recibir_paquete(fd_storage);
    }

    pthread_mutex_unlock(&mutex_storage);
    return resp;
}

// Request: [nombre][contenido] -> OK | ERROR
bool storage_guardar(const char *nombre, const void *datos, uint32_t tam){
    t_paquete *p = crear_paquete(SAVE_CHECKPOINT);
    agregar_a_paquete(p, (void *)nombre, strlen(nombre) + 1);
    agregar_a_paquete(p, (void *)datos, tam);
    t_paquete *resp = storage_pedir(p);
    eliminar_paquete(p);

    bool ok = (resp != NULL && resp->operacion != ERROR);
    if(resp) eliminar_paquete(resp);
    return ok;
}

// Request: [nombre] -> STORAGE_OK [contenido] | ERROR
bool storage_cargar(const char *nombre, void *destino, uint32_t tam){
    t_paquete *p = crear_paquete(LOAD_CHECKPOINT);
    agregar_a_paquete(p, (void *)nombre, strlen(nombre) + 1);
    t_paquete *resp = storage_pedir(p);
    eliminar_paquete(p);

    bool ok = false;
    if(resp != NULL && resp->operacion != ERROR){
        uint32_t size = 0;
        void *contenido = extraer_dato(resp, &size);
        memset(destino, 0, tam);
        if(contenido != NULL){
            memcpy(destino, contenido, size < tam ? size : tam);
            free(contenido);
        }
        ok = true;
    }
    if(resp) eliminar_paquete(resp);
    return ok;
}

// Request: [nombre] -> OK | ERROR
bool storage_eliminar(const char *nombre){
    t_paquete *p = crear_paquete(DELETE_CHECKPOINT);
    agregar_a_paquete(p, (void *)nombre, strlen(nombre) + 1);
    t_paquete *resp = storage_pedir(p);
    eliminar_paquete(p);

    bool ok = (resp != NULL && resp->operacion != ERROR);
    if(resp) eliminar_paquete(resp);
    return ok;
}

