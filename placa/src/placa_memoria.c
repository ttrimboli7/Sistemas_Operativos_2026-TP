#include "placa_memoria.h"
#include <strings.h>

typedef struct {
    uint32_t numero;
    int marco;
    int slot_swap;
    bool presente;
    bool referenciada;
    bool modificada;
    uint64_t ultimo_acceso;
} t_pagina_memoria;

typedef struct {
    uint32_t jid;
    t_list *paginas;
} t_tabla_paginas;

typedef struct {
    bool ocupado;
    uint32_t jid;
    uint32_t pagina;
} t_marco;

static pthread_mutex_t mutex_memoria = PTHREAD_MUTEX_INITIALIZER;
static unsigned char *memoria_principal = NULL;
static t_marco *marcos = NULL;
static bool *slots_ocupados = NULL;
static uint32_t cantidad_marcos = 0;
static uint32_t cantidad_slots = 0;
static uint32_t mano_clock = 0;
static uint64_t reloj_accesos = 0;
static t_list *tablas_paginas = NULL;
static FILE *archivo_swap = NULL;
static bool memoria_inicializada = false;

static t_tabla_paginas *buscar_tabla(uint32_t jid) {
    if (tablas_paginas == NULL) return NULL;
    for (int i = 0; i < list_size(tablas_paginas); i++) {
        t_tabla_paginas *tabla = list_get(tablas_paginas, i);
        if (tabla != NULL && tabla->jid == jid) return tabla;
    }
    return NULL;
}

static t_pagina_memoria *buscar_pagina(t_tabla_paginas *tabla, uint32_t numero) {
    if (tabla == NULL) return NULL;
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_pagina_memoria *pagina = list_get(tabla->paginas, i);
        if (pagina != NULL && pagina->numero == numero) return pagina;
    }
    return NULL;
}

static t_pagina_memoria *buscar_pagina_marco(t_marco marco) {
    return buscar_pagina(buscar_tabla(marco.jid), marco.pagina);
}

static int buscar_slot_libre(void) {
    for (uint32_t i = 0; i < cantidad_slots; i++) {
        if (!slots_ocupados[i]) return (int)i;
    }
    return -1;
}

static bool pagina_desalojable(t_pagina_memoria *pagina) {
    return pagina != NULL && (!pagina->modificada || buscar_slot_libre() >= 0);
}

static int seleccionar_victima_lru(void) {
    int victima = -1;
    uint64_t acceso_mas_antiguo = UINT64_MAX;
    for (uint32_t i = 0; i < cantidad_marcos; i++) {
        if (!marcos[i].ocupado) continue;
        t_pagina_memoria *pagina = buscar_pagina_marco(marcos[i]);
        if (pagina_desalojable(pagina) && pagina->ultimo_acceso < acceso_mas_antiguo) {
            acceso_mas_antiguo = pagina->ultimo_acceso;
            victima = (int)i;
        }
    }
    return victima;
}

static int seleccionar_victima_clock_m(void) {
    for (int pasada = 0; pasada < 2; pasada++) {
        for (uint32_t revisados = 0; revisados < cantidad_marcos; revisados++) {
            uint32_t indice = mano_clock;
            mano_clock = (mano_clock + 1) % cantidad_marcos;
            if (!marcos[indice].ocupado) continue;
            t_pagina_memoria *pagina = buscar_pagina_marco(marcos[indice]);
            if (pagina == NULL) continue;
            if (!pagina->referenciada && !pagina->modificada && pagina_desalojable(pagina))
                return (int)indice;
            if (pasada == 1 && !pagina->referenciada && pagina->modificada &&
                pagina_desalojable(pagina))
                return (int)indice;
            if (pagina->referenciada) pagina->referenciada = false;
        }
    }
    return seleccionar_victima_lru();
}

static int seleccionar_victima(void) {
    if (strcasecmp(config_placa->algoritmo_reemplazo, "LRU") == 0)
        return seleccionar_victima_lru();
    return seleccionar_victima_clock_m();
}

static bool escribir_swap(int slot, const unsigned char *datos) {
    long offset = (long)slot * config_placa->tam_pagina;
    return slot >= 0 && fseek(archivo_swap, offset, SEEK_SET) == 0 &&
           fwrite(datos, 1, (size_t)config_placa->tam_pagina, archivo_swap) ==
               (size_t)config_placa->tam_pagina && fflush(archivo_swap) == 0;
}

static bool leer_swap(int slot, unsigned char *destino) {
    long offset = (long)slot * config_placa->tam_pagina;
    return slot >= 0 && fseek(archivo_swap, offset, SEEK_SET) == 0 &&
           fread(destino, 1, (size_t)config_placa->tam_pagina, archivo_swap) ==
               (size_t)config_placa->tam_pagina;
}

static bool desalojar_marco(uint32_t indice) {
    t_marco *marco = &marcos[indice];
    t_pagina_memoria *pagina = buscar_pagina_marco(*marco);
    if (pagina == NULL) return false;

    int slot = -1;
    if (pagina->modificada) {
        slot = buscar_slot_libre();
        if (slot < 0) {
            log_error_seguro(logger, "Sin espacio de offload para JID %u página %u",
                             marco->jid, marco->pagina);
            return false;
        }
        if (!escribir_swap(slot, memoria_principal +
                                     (size_t)indice * config_placa->tam_pagina)) {
            log_error_seguro(logger, "Error al escribir offload para JID %u página %u",
                             marco->jid, marco->pagina);
            return false;
        }
        slots_ocupados[slot] = true;
        usleep((useconds_t)config_placa->retardo_offload * 1000);
        log_info_seguro(logger, "## JID: %u - Offload OUT - Página: %u - Slot: %d",
                        marco->jid, marco->pagina, slot);
    }

    log_info_seguro(logger, "## JID: %u - Reemplazo OUT - Página: %u - Marco: %u",
                    marco->jid, marco->pagina, indice);
    pagina->presente = false;
    pagina->marco = -1;
    pagina->slot_swap = slot;
    marco->ocupado = false;
    return true;
}

static int obtener_marco_libre(void) {
    for (uint32_t i = 0; i < cantidad_marcos; i++) {
        if (!marcos[i].ocupado) return (int)i;
    }
    int victima = seleccionar_victima();
    if (victima < 0 || !desalojar_marco((uint32_t)victima)) return -1;
    return victima;
}

static bool traer_pagina(uint32_t jid, t_pagina_memoria *pagina) {
    unsigned char *copia_swap = NULL;
    int slot_original = pagina->slot_swap;
    if (slot_original >= 0) {
        copia_swap = malloc((size_t)config_placa->tam_pagina);
        if (copia_swap == NULL || !leer_swap(slot_original, copia_swap)) {
            free(copia_swap);
            log_error_seguro(logger, "Error al leer offload para JID %u página %u",
                             jid, pagina->numero);
            return false;
        }
        slots_ocupados[slot_original] = false;
        pagina->slot_swap = -1;
        usleep((useconds_t)config_placa->retardo_offload * 1000);
        log_info_seguro(logger, "## JID: %u - Offload IN - Página: %u - Slot: %d",
                        jid, pagina->numero, slot_original);
    }

    int marco = obtener_marco_libre();
    if (marco < 0) {
        if (slot_original >= 0) {
            slots_ocupados[slot_original] = true;
            pagina->slot_swap = slot_original;
        }
        free(copia_swap);
        return false;
    }

    if (copia_swap != NULL) {
        memcpy(memoria_principal + (size_t)marco * config_placa->tam_pagina,
               copia_swap, (size_t)config_placa->tam_pagina);
    } else {
        memset(memoria_principal + (size_t)marco * config_placa->tam_pagina, 0,
               (size_t)config_placa->tam_pagina);
    }
    free(copia_swap);
    pagina->presente = true;
    pagina->marco = marco;
    pagina->referenciada = true;
    pagina->ultimo_acceso = ++reloj_accesos;
    marcos[marco] = (t_marco){.ocupado = true, .jid = jid, .pagina = pagina->numero};
    log_info_seguro(logger, "## JID: %u - Swap IN - Página: %u - Marco: %d",
                    jid, pagina->numero, marco);
    return true;
}

bool inicializar_memoria(void) {
    pthread_mutex_lock(&mutex_memoria);
    if (memoria_inicializada || config_placa == NULL || config_placa->tam_memoria <= 0 ||
        config_placa->tam_pagina <= 0 || config_placa->tam_offload < 0 ||
        config_placa->tam_memoria % config_placa->tam_pagina != 0 ||
        config_placa->tam_offload % config_placa->tam_pagina != 0 ||
        config_placa->retardo_memoria < 0 || config_placa->retardo_offload < 0 ||
        config_placa->path_offload == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_error_seguro(logger, "Configuración de memoria u offload inválida");
        return false;
    }

    cantidad_marcos = (uint32_t)(config_placa->tam_memoria / config_placa->tam_pagina);
    cantidad_slots = (uint32_t)(config_placa->tam_offload / config_placa->tam_pagina);
    memoria_principal = calloc(1, (size_t)config_placa->tam_memoria);
    marcos = calloc(cantidad_marcos, sizeof(t_marco));
    slots_ocupados = cantidad_slots > 0 ? calloc(cantidad_slots, sizeof(bool)) : NULL;
    tablas_paginas = list_create();
    archivo_swap = fopen(config_placa->path_offload, "w+b");

    if (memoria_principal == NULL || marcos == NULL || tablas_paginas == NULL ||
        (cantidad_slots > 0 && slots_ocupados == NULL) || archivo_swap == NULL) {
        if (archivo_swap != NULL) fclose(archivo_swap);
        if (tablas_paginas != NULL) list_destroy(tablas_paginas);
        free(memoria_principal);
        free(marcos);
        free(slots_ocupados);
        memoria_principal = NULL;
        marcos = NULL;
        slots_ocupados = NULL;
        tablas_paginas = NULL;
        cantidad_marcos = 0;
        cantidad_slots = 0;
        pthread_mutex_unlock(&mutex_memoria);
        log_error_seguro(logger, "No se pudo inicializar memoria u offload");
        return false;
    }

    memoria_inicializada = true;
    pthread_mutex_unlock(&mutex_memoria);
    log_info_seguro(logger, "Memoria inicializada: %d bytes, %u marcos, %u slots de offload",
                    config_placa->tam_memoria, cantidad_marcos, cantidad_slots);
    return true;
}

void finalizar_memoria(void) {
    pthread_mutex_lock(&mutex_memoria);
    if (tablas_paginas != NULL) {
        while (list_size(tablas_paginas) > 0) {
            t_tabla_paginas *tabla = list_remove(tablas_paginas, 0);
            if (tabla != NULL) {
                list_destroy_and_destroy_elements(tabla->paginas, free);
                free(tabla);
            }
        }
        list_destroy(tablas_paginas);
    }
    if (archivo_swap != NULL) fclose(archivo_swap);
    free(memoria_principal);
    free(marcos);
    free(slots_ocupados);
    memoria_principal = NULL;
    marcos = NULL;
    slots_ocupados = NULL;
    tablas_paginas = NULL;
    archivo_swap = NULL;
    cantidad_marcos = 0;
    cantidad_slots = 0;
    memoria_inicializada = false;
    pthread_mutex_unlock(&mutex_memoria);
}

bool memoria_crear_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_memoria);
    if (!memoria_inicializada || buscar_tabla(jid) != NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    t_tabla_paginas *tabla = malloc(sizeof(t_tabla_paginas));
    t_pagina_memoria *pagina = malloc(sizeof(t_pagina_memoria));
    if (tabla == NULL || pagina == NULL) {
        free(tabla);
        free(pagina);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    tabla->jid = jid;
    tabla->paginas = list_create();
    if (tabla->paginas == NULL) {
        free(tabla);
        free(pagina);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    *pagina = (t_pagina_memoria){.numero = 0, .marco = -1, .slot_swap = -1};
    int marco = obtener_marco_libre();
    if (marco < 0) {
        list_destroy(tabla->paginas);
        free(tabla);
        free(pagina);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    pagina->presente = true;
    pagina->referenciada = true;
    pagina->marco = marco;
    pagina->ultimo_acceso = ++reloj_accesos;
    memset(memoria_principal + (size_t)marco * config_placa->tam_pagina, 0,
           (size_t)config_placa->tam_pagina);
    marcos[marco] = (t_marco){.ocupado = true, .jid = jid, .pagina = 0};
    list_add(tabla->paginas, pagina);
    list_add(tablas_paginas, tabla);
    pthread_mutex_unlock(&mutex_memoria);
    log_info_seguro(logger, "## JID: %u - Página inicial asignada - Marco: %d", jid, marco);
    return true;
}

void memoria_finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return;
    }
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_pagina_memoria *pagina = list_get(tabla->paginas, i);
        if (pagina->presente && pagina->marco >= 0) {
            memset(memoria_principal + (size_t)pagina->marco * config_placa->tam_pagina,
                   0, (size_t)config_placa->tam_pagina);
            marcos[pagina->marco].ocupado = false;
        }
        if (pagina->slot_swap >= 0) {
            slots_ocupados[pagina->slot_swap] = false;
            log_info_seguro(logger, "## JID: %u - Offload liberado - Slot: %d",
                            jid, pagina->slot_swap);
        }
    }
    list_destroy_and_destroy_elements(tabla->paginas, free);
    list_remove_element(tablas_paginas, tabla);
    free(tabla);
    pthread_mutex_unlock(&mutex_memoria);
    log_info_seguro(logger, "## JID: %u - Memoria liberada", jid);
}

bool memoria_reservar_paginas(uint32_t jid, uint32_t cantidad) {
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    if (!memoria_inicializada || tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    bool resultado = true;
    for (uint32_t i = 0; i < cantidad; i++) {
        uint32_t numero = (uint32_t)list_size(tabla->paginas);
        t_pagina_memoria *pagina = calloc(1, sizeof(t_pagina_memoria));
        if (pagina == NULL) {
            resultado = false;
            break;
        }
        pagina->numero = numero;
        pagina->marco = -1;
        pagina->slot_swap = -1;
        int marco = obtener_marco_libre();
        if (marco < 0) {
            free(pagina);
            resultado = false;
            break;
        }
        pagina->presente = true;
        pagina->referenciada = true;
        pagina->marco = marco;
        pagina->ultimo_acceso = ++reloj_accesos;
        memset(memoria_principal + (size_t)marco * config_placa->tam_pagina, 0,
               (size_t)config_placa->tam_pagina);
        marcos[marco] = (t_marco){.ocupado = true, .jid = jid, .pagina = numero};
        list_add(tabla->paginas, pagina);
        log_info_seguro(logger, "## JID: %u - Página asignada: %u - Marco: %d",
                        jid, numero, marco);
    }
    pthread_mutex_unlock(&mutex_memoria);
    return resultado;
}

static bool transferir(uint32_t jid, uint32_t direccion, void *buffer,
                       uint32_t tamanio, bool escritura) {
    if (buffer == NULL && tamanio > 0) return false;
    if (tamanio == 0) return true;
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    uint64_t fin = (uint64_t)direccion + tamanio;
    uint64_t capacidad = tabla == NULL ? 0 :
        (uint64_t)list_size(tabla->paginas) * config_placa->tam_pagina;
    if (!memoria_inicializada || tabla == NULL || fin > capacidad ||
        fin > (uint64_t)UINT32_MAX + 1) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    uint32_t desplazamiento = 0;
    while (desplazamiento < tamanio) {
        uint32_t actual = direccion + desplazamiento;
        uint32_t numero = actual / (uint32_t)config_placa->tam_pagina;
        uint32_t offset = actual % (uint32_t)config_placa->tam_pagina;
        uint32_t disponible = (uint32_t)config_placa->tam_pagina - offset;
        uint32_t por_copiar = tamanio - desplazamiento < disponible
                                  ? tamanio - desplazamiento : disponible;
        t_pagina_memoria *pagina = buscar_pagina(tabla, numero);
        if (pagina == NULL || (!pagina->presente && !traer_pagina(jid, pagina))) {
            pthread_mutex_unlock(&mutex_memoria);
            return false;
        }
        unsigned char *posicion = memoria_principal +
            (size_t)pagina->marco * config_placa->tam_pagina + offset;
        if (escritura) {
            memcpy(posicion, (unsigned char *)buffer + desplazamiento, por_copiar);
            pagina->modificada = true;
        } else {
            memcpy((unsigned char *)buffer + desplazamiento, posicion, por_copiar);
        }
        pagina->referenciada = true;
        pagina->ultimo_acceso = ++reloj_accesos;
        usleep((useconds_t)config_placa->retardo_memoria * 1000);
        desplazamiento += por_copiar;
    }
    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

bool memoria_leer(uint32_t jid, uint32_t direccion, void *destino, uint32_t tamanio) {
    return transferir(jid, direccion, destino, tamanio, false);
}

bool memoria_escribir(uint32_t jid, uint32_t direccion, const void *origen,
                      uint32_t tamanio) {
    return transferir(jid, direccion, (void *)origen, tamanio, true);
}