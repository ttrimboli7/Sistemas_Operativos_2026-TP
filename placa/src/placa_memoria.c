#include "placa_memoria.h"
#include <strings.h>

typedef struct {
    uint32_t numero;
    int marco;
    int slot_swap;
    bool presente;
    bool referenciada;
    bool modificada;
    bool bloqueada;
    bool en_offload;      // su slot reservado del Offload tiene una copia válida de la página
    uint64_t ultimo_acceso;
} t_pagina_memoria;

typedef struct {
    uint32_t pagina_inicial;
    uint32_t cantidad;
    uint32_t tamanio;     // bytes pedidos en el ALLOC (para el log de Liberación)
} t_reserva;

typedef struct {
    uint32_t jid;
    t_list *paginas;
    t_list *reservas;
    uint32_t proxima_pagina;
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
    // Cada página tiene su lugar reservado en el Offload desde el ALLOC:
    // alcanza con que no esté lockeada para poder ser víctima.
    return pagina != NULL && !pagina->bloqueada;
}

static uint32_t contar_slots_libres(void) {
    uint32_t libres = 0;
    for (uint32_t i = 0; i < cantidad_slots; i++) {
        if (!slots_ocupados[i]) libres++;
    }
    return libres;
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
    if (cantidad_marcos == 0) return -1;
    for (int ciclo = 0; ciclo < 2; ciclo++) {
        for (uint32_t i = 0; i < cantidad_marcos; i++) {
            uint32_t indice = (mano_clock + i) % cantidad_marcos;
            if (!marcos[indice].ocupado) continue;
            t_pagina_memoria *pagina = buscar_pagina_marco(marcos[indice]);
            if (pagina == NULL || pagina->bloqueada) continue;
            if (!pagina->referenciada && !pagina->modificada && pagina_desalojable(pagina)) {
                mano_clock = (indice + 1) % cantidad_marcos;
                return (int)indice;
            }
        }
        for (uint32_t i = 0; i < cantidad_marcos; i++) {
            uint32_t indice = (mano_clock + i) % cantidad_marcos;
            if (!marcos[indice].ocupado) continue;
            t_pagina_memoria *pagina = buscar_pagina_marco(marcos[indice]);
            if (pagina == NULL || pagina->bloqueada) continue;
            if (!pagina->referenciada && pagina->modificada && pagina_desalojable(pagina)) {
                mano_clock = (indice + 1) % cantidad_marcos;
                return (int)indice;
            }
            pagina->referenciada = false;
        }
    }
    return -1;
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

    log_info_seguro(logger, "## Reemplazo - Marco: %u - JID Víctima: %u - Página Víctima: %u",
                    indice, marco->jid, marco->pagina);

    // Solo se escriben en el Offload las víctimas modificadas (en su slot reservado)
    if (pagina->modificada) {
        if (!escribir_swap(pagina->slot_swap, memoria_principal +
                                     (size_t)indice * config_placa->tam_pagina)) {
            log_error_seguro(logger, "Error al escribir offload para JID %u página %u",
                             marco->jid, marco->pagina);
            return false;
        }
        usleep((useconds_t)config_placa->retardo_offload * 1000);
        log_info_seguro(logger, "## JID: %u - Bajada al Offload - Página: %u",
                        marco->jid, marco->pagina);
        pagina->en_offload = true;
        pagina->modificada = false;
    }

    pagina->presente = false;
    pagina->marco = -1;
    pagina->referenciada = false;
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
    int marco = obtener_marco_libre();
    if (marco < 0) {
        log_error_seguro(logger, "JID: %u - No hay marcos libres ni víctimas sin lockear para la página %u",
                         jid, pagina->numero);
        return false;
    }

    unsigned char *destino = memoria_principal + (size_t)marco * config_placa->tam_pagina;
    if (pagina->en_offload) {
        // La página tiene contenido guardado en su slot del Offload
        if (!leer_swap(pagina->slot_swap, destino)) {
            log_error_seguro(logger, "Error al leer offload para JID %u página %u",
                             jid, pagina->numero);
            return false;
        }
        usleep((useconds_t)config_placa->retardo_offload * 1000);
    } else {
        // Nunca se bajó al Offload: arranca en ceros
        memset(destino, 0, (size_t)config_placa->tam_pagina);
    }

    pagina->presente = true;
    pagina->marco = marco;
    pagina->referenciada = true;
    pagina->modificada = false;
    pagina->ultimo_acceso = ++reloj_accesos;
    marcos[marco] = (t_marco){.ocupado = true, .jid = jid, .pagina = pagina->numero};
    log_info_seguro(logger, "## JID: %u - Subida a Memoria - Página: %u - Marco: %d",
                    jid, pagina->numero, marco);
    return true;
}

static void liberar_recursos_pagina(uint32_t jid, t_pagina_memoria *pagina) {
    if (pagina->presente && pagina->marco >= 0) {
        memset(memoria_principal + (size_t)pagina->marco * config_placa->tam_pagina,
               0, (size_t)config_placa->tam_pagina);
        marcos[pagina->marco].ocupado = false;
    }
    if (pagina->slot_swap >= 0) {
        slots_ocupados[pagina->slot_swap] = false;
        pagina->slot_swap = -1;
        log_debug_seguro(logger, "## JID: %u - Offload liberado - Página: %u",
                         jid, pagina->numero);
    }
}

static bool crear_paginas(t_tabla_paginas *tabla, uint32_t cantidad) {
    // Se reserva en el Offload el lugar para respaldar todas las páginas asignadas
    if (contar_slots_libres() < cantidad) {
        log_error_seguro(logger, "## JID: %u - No hay espacio en el Offload para %u páginas",
                         tabla->jid, cantidad);
        return false;
    }

    uint32_t creadas = 0;
    for (; creadas < cantidad; creadas++) {
        t_pagina_memoria *pagina = calloc(1, sizeof(t_pagina_memoria));
        if (pagina == NULL) break;
        pagina->numero = tabla->proxima_pagina + creadas;
        pagina->marco = -1;
        pagina->slot_swap = buscar_slot_libre();
        slots_ocupados[pagina->slot_swap] = true;
        pagina->bloqueada = false;
        pagina->en_offload = false;
        list_add(tabla->paginas, pagina);
    }
    if (creadas < cantidad) {
        for (uint32_t i = 0; i < creadas; i++) {
            t_pagina_memoria *pagina = list_remove(tabla->paginas, list_size(tabla->paginas) - 1);
            slots_ocupados[pagina->slot_swap] = false;
            free(pagina);
        }
        return false;
    }
    log_debug_seguro(logger, "## JID: %u - Páginas reservadas: %u - Desde la página: %u",
                     tabla->jid, cantidad, tabla->proxima_pagina);
    tabla->proxima_pagina += cantidad;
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
                list_destroy_and_destroy_elements(tabla->reservas, free);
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
    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    tabla->jid = jid;
    tabla->paginas = list_create();
    tabla->reservas = list_create();
    tabla->proxima_pagina = 0;
    if (tabla->paginas == NULL || tabla->reservas == NULL) {
        if (tabla->paginas != NULL) list_destroy(tabla->paginas);
        if (tabla->reservas != NULL) list_destroy(tabla->reservas);
        free(tabla);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    list_add(tablas_paginas, tabla);
    pthread_mutex_unlock(&mutex_memoria);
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
        liberar_recursos_pagina(jid, pagina);
    }
    list_destroy_and_destroy_elements(tabla->paginas, free);
    list_destroy_and_destroy_elements(tabla->reservas, free);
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
    bool resultado = crear_paginas(tabla, cantidad);
    pthread_mutex_unlock(&mutex_memoria);
    return resultado;
}

bool memoria_reservar(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica) {
    if (direccion_logica == NULL || tamanio == 0) return false;
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    if (!memoria_inicializada || tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    uint32_t tam_pagina = (uint32_t)config_placa->tam_pagina;
    uint32_t cantidad = (uint32_t)(((uint64_t)tamanio + tam_pagina - 1) / tam_pagina);
    uint32_t inicio = tabla->proxima_pagina;

    if (((uint64_t)inicio + cantidad) * tam_pagina > (uint64_t)UINT32_MAX + 1) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    t_reserva *reserva = malloc(sizeof(t_reserva));
    if (reserva == NULL || !crear_paginas(tabla, cantidad)) {
        free(reserva);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    reserva->pagina_inicial = inicio;
    reserva->cantidad = cantidad;
    reserva->tamanio = tamanio;
    list_add(tabla->reservas, reserva);
    *direccion_logica = inicio * tam_pagina;
    pthread_mutex_unlock(&mutex_memoria);
    log_info_seguro(logger, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u",
                    jid, *direccion_logica, tamanio);
    return true;
}

bool memoria_liberar(uint32_t jid, uint32_t direccion_logica) {
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    if (!memoria_inicializada || tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    uint32_t tam_pagina = (uint32_t)config_placa->tam_pagina;
    uint32_t pagina_inicial = direccion_logica / tam_pagina;

    t_reserva *reserva = NULL;
    int indice = -1;
    if (direccion_logica % tam_pagina == 0) {
        for (int i = 0; i < list_size(tabla->reservas); i++) {
            t_reserva *candidata = list_get(tabla->reservas, i);
            if (candidata->pagina_inicial == pagina_inicial) {
                reserva = candidata;
                indice = i;
                break;
            }
        }
    }
    if (reserva == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    uint32_t cantidad = reserva->cantidad;
    uint32_t tamanio = reserva->tamanio;
    for (uint32_t n = 0; n < cantidad; n++) {
        t_pagina_memoria *pagina = buscar_pagina(tabla, pagina_inicial + n);
        if (pagina == NULL) continue;
        liberar_recursos_pagina(jid, pagina);
        list_remove_element(tabla->paginas, pagina);
        free(pagina);
    }
    list_remove(tabla->reservas, indice);
    free(reserva);
    pthread_mutex_unlock(&mutex_memoria);
    log_info_seguro(logger, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u",
                    jid, direccion_logica, tamanio);
    return true;
}

static bool transferir(uint32_t jid, uint32_t direccion, void *buffer,
                       uint32_t tamanio, bool escritura) {
    if (buffer == NULL && tamanio > 0) return false;
    if (tamanio == 0) return true;
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas *tabla = buscar_tabla(jid);
    uint64_t fin = (uint64_t)direccion + tamanio;
    uint64_t capacidad = tabla == NULL ? 0 :
        (uint64_t)tabla->proxima_pagina * config_placa->tam_pagina;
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

int memoria_obtener_marco(uint32_t jid, uint32_t numero_pagina, int *marco) {
    pthread_mutex_lock(&mutex_memoria);

    if (!memoria_inicializada || marco == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return -1;
    }

    t_tabla_paginas *tabla = buscar_tabla(jid);
    t_pagina_memoria *pagina = buscar_pagina(tabla, numero_pagina);
    if (pagina == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return -1;
    }

    if (!pagina->presente || pagina->marco < 0) {
        pthread_mutex_unlock(&mutex_memoria);
        return 0;
    }

    *marco = pagina->marco;
    pagina->bloqueada = true;

    pthread_mutex_unlock(&mutex_memoria);
    return 1;
}

bool memoria_desbloquear_paginas(uint32_t jid) {
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = buscar_tabla(jid);
    if (!memoria_inicializada || tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_pagina_memoria *pagina = list_get(tabla->paginas, i);
        if (pagina != NULL) {
            pagina->bloqueada = false;
        }
    }

    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

bool memoria_cargar_pagina(uint32_t jid, uint32_t numero_pagina) {
    pthread_mutex_lock(&mutex_memoria);

    if (!memoria_inicializada) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    t_tabla_paginas *tabla = buscar_tabla(jid);
    t_pagina_memoria *pagina = buscar_pagina(tabla, numero_pagina);
    if (pagina == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    bool ok = pagina->presente || traer_pagina(jid, pagina);

    pthread_mutex_unlock(&mutex_memoria);
    return ok;
}

static bool acceso_fisico(uint32_t jid, uint32_t direccion_fisica, void *buffer,
                          uint32_t tamanio, bool escritura) {
    if (tamanio == 0) return true;
    if (buffer == NULL) return false;
    pthread_mutex_lock(&mutex_memoria);
    if (!memoria_inicializada) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    uint32_t tam_pagina = (uint32_t)config_placa->tam_pagina;
    uint32_t marco = direccion_fisica / tam_pagina;
    uint32_t offset = direccion_fisica % tam_pagina;
    if (marco >= cantidad_marcos || !marcos[marco].ocupado || marcos[marco].jid != jid ||
        tamanio > tam_pagina - offset) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    t_pagina_memoria *pagina = buscar_pagina_marco(marcos[marco]);
    if (pagina == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    unsigned char *posicion = memoria_principal + (size_t)direccion_fisica;
    log_info_seguro(logger, "## JID: %u - %s - Dir. Física: %u - Tamaño: %u",
                    jid, escritura ? "Escritura" : "Lectura", direccion_fisica, tamanio);
    if (escritura) {
        memcpy(posicion, buffer, tamanio);
        pagina->modificada = true;
    } else {
        memcpy(buffer, posicion, tamanio);
    }
    pagina->referenciada = true;
    pagina->ultimo_acceso = ++reloj_accesos;
    usleep((useconds_t)config_placa->retardo_memoria * 1000);
    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

bool memoria_leer_fisica(uint32_t jid, uint32_t direccion_fisica, void *destino, uint32_t tamanio) {
    return acceso_fisico(jid, direccion_fisica, destino, tamanio, false);
}

bool memoria_escribir_fisica(uint32_t jid, uint32_t direccion_fisica, const void *origen,
                             uint32_t tamanio) {
    return acceso_fisico(jid, direccion_fisica, (void *)origen, tamanio, true);
}

bool extraer_uint32(t_paquete *p, uint32_t *valor) {
    uint32_t size = 0;
    void *dato = extraer_dato(p, &size);
    bool ok = dato != NULL && size == sizeof(uint32_t);
    if (ok) memcpy(valor, dato, sizeof(uint32_t));
    free(dato);
    return ok;
}

static void responder_memoria(int socket, t_operacion operacion) {
    t_paquete *respuesta = crear_paquete(operacion);
    enviar_paquete(respuesta, socket);
    eliminar_paquete(respuesta);
}

void memoria_atender_leer(int socket, t_paquete *p) {
    uint32_t jid = 0, direccion = 0, tamanio = 0;
    if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &direccion) ||
        !extraer_uint32(p, &tamanio)) {
        log_error_seguro(logger, "Paquete LEER_MEMORIA inválido");
        responder_memoria(socket, ERROR);
        return;
    }
    unsigned char *buffer = malloc(tamanio > 0 ? tamanio : 1);
    if (buffer == NULL || !memoria_leer_fisica(jid, direccion, buffer, tamanio)) {
        free(buffer);
        log_error_seguro(logger, "JID: %u - No se pudo leer %u bytes en la dirección física %u",
                         jid, tamanio, direccion);
        responder_memoria(socket, ERROR);
        return;
    }
    t_paquete *respuesta = crear_paquete(LEER_MEMORIA_OK);
    agregar_a_paquete(respuesta, buffer, tamanio);
    enviar_paquete(respuesta, socket);
    eliminar_paquete(respuesta);
    free(buffer);
}

void memoria_atender_escribir(int socket, t_paquete *p) {
    uint32_t jid = 0, direccion = 0, tamanio = 0, size_datos = 0;
    if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &direccion) ||
        !extraer_uint32(p, &tamanio)) {
        log_error_seguro(logger, "Paquete ESCRIBIR_MEMORIA inválido");
        responder_memoria(socket, ERROR);
        return;
    }
    void *datos = extraer_dato(p, &size_datos);
    if (datos == NULL || size_datos != tamanio ||
        !memoria_escribir_fisica(jid, direccion, datos, tamanio)) {
        free(datos);
        log_error_seguro(logger, "JID: %u - No se pudo escribir %u bytes en la dirección física %u",
                         jid, tamanio, direccion);
        responder_memoria(socket, ERROR);
        return;
    }
    free(datos);
    responder_memoria(socket, OK);
}

void memoria_atender_desbloquear(int socket, t_paquete *p) {
    uint32_t jid = 0;
    if (!extraer_uint32(p, &jid)) {
        log_error_seguro(logger, "Paquete DESBLOQUEAR_PAGINAS inválido");
        responder_memoria(socket, ERROR);
        return;
    }
    if (!memoria_desbloquear_paginas(jid)) {
        log_warning_seguro(logger, "DESBLOQUEAR_PAGINAS: no existe el Job %u", jid);
        responder_memoria(socket, ERROR);
        return;
    }
    responder_memoria(socket, OK);
}

t_info obtener_info(void) {
    t_info info = {0};
    pthread_mutex_lock(&mutex_memoria);
    if (memoria_inicializada) {
        info.frames_totales = cantidad_marcos;
        for (uint32_t i = 0; i < cantidad_marcos; i++) {
            if (!marcos[i].ocupado) {
                info.frames_libres++;
                continue;
            }
            t_pagina_memoria *pagina = buscar_pagina_marco(marcos[i]);
            if (pagina != NULL && pagina->bloqueada) info.frames_lockeados++;
        }
        info.jobs_activos = (uint32_t)list_size(tablas_paginas);
        info.slots_totales = cantidad_slots;
        for (uint32_t i = 0; i < cantidad_slots; i++) {
            if (slots_ocupados[i]) info.slots_ocupados++;
        }
    }
    pthread_mutex_unlock(&mutex_memoria);
    return info;
}

t_list *obtener_tls(void) {
    t_list *lista = list_create();
    if (lista == NULL) return NULL;
    pthread_mutex_lock(&mutex_memoria);
    if (memoria_inicializada) {
        for (int i = 0; i < list_size(tablas_paginas); i++) {
            t_tabla_paginas *tabla = list_get(tablas_paginas, i);
            t_tls *tls = malloc(sizeof(t_tls));
            if (tls == NULL) break;
            tls->jid = tabla->jid;
            tls->pag_totales = (uint32_t)list_size(tabla->paginas);
            tls->pag_residentes = 0;
            for (int k = 0; k < list_size(tabla->paginas); k++) {
                t_pagina_memoria *pagina = list_get(tabla->paginas, k);
                if (pagina != NULL && pagina->presente) tls->pag_residentes++;
            }
            list_add(lista, tls);
        }
    }
    pthread_mutex_unlock(&mutex_memoria);
    return lista;
}