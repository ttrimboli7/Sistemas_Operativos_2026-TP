#include "placa_jobs.h"

static pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;

static t_job *buscar_job(uint32_t jid) {
    if (lista_jobs == NULL) {
        return NULL;
    }

    for (int i = 0; i < list_size(lista_jobs); i++) {
        t_job *job = list_get(lista_jobs, i);

        if (job != NULL && job->jid == jid) {
            return job;
        }
    }

    return NULL;
}

static char *resolver_path(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }

    if (path[0] == '/' ||
        config_placa == NULL ||
        config_placa->path_instrucciones == NULL ||
        config_placa->path_instrucciones[0] == '\0') {
        return strdup(path);
    }

    const char *base = config_placa->path_instrucciones;
    size_t largo_base = strlen(base);
    size_t largo_path = strlen(path);
    bool agregar_barra = base[largo_base - 1] != '/';

    char *ruta = malloc(largo_base + agregar_barra + largo_path + 1);
    if (ruta == NULL) {
        return NULL;
    }

    memcpy(ruta, base, largo_base);
    size_t offset = largo_base;

    if (agregar_barra) {
        ruta[offset++] = '/';
    }

    memcpy(ruta + offset, path, largo_path + 1);
    return ruta;
}

void inicializar_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        lista_jobs = list_create();
    }

    pthread_mutex_unlock(&mutex_jobs);
}

t_job *crear_job(uint32_t jid, char *path) {
    if (path == NULL || path[0] == '\0') {
        log_error_seguro(logger, "Ruta vacía al crear el Job %u", jid);
        return NULL;
    }

    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        lista_jobs = list_create();

        if (lista_jobs == NULL) {
            pthread_mutex_unlock(&mutex_jobs);
            log_error_seguro(logger, "No se pudo crear la lista de Jobs");
            return NULL;
        }
    }

    if (buscar_job(jid) != NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_warning_seguro(logger, "Ya existe el Job %u", jid);
        return NULL;
    }

    char *ruta = resolver_path(path);
    if (ruta == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No se pudo construir la ruta del Job %u", jid);
        return NULL;
    }

    FILE *archivo = fopen(ruta, "r");
    if (archivo == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No se pudo abrir el archivo del Job %u: %s", jid, ruta);
        free(ruta);
        return NULL;
    }

    t_job *job = malloc(sizeof(t_job));
    if (job == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No hay memoria para crear el Job %u", jid);
        fclose(archivo);
        free(ruta);
        return NULL;
    }

    job->jid = jid;
    job->archivo_instrucciones = ruta;
    job->fp = archivo;
    job->pc_actual = 0;

    list_add(lista_jobs, job);

    pthread_mutex_unlock(&mutex_jobs);
    log_info_seguro(logger, "## JID: %u - Job Creado", jid);
    return job;
}

void finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return;
    }

    for (int i = 0; i < list_size(lista_jobs); i++) {
        t_job *job = list_get(lista_jobs, i);

        if (job != NULL && job->jid == jid) {
            list_remove(lista_jobs, i);

            if (job->fp != NULL) {
                fclose(job->fp);
            }

            free(job->archivo_instrucciones);
            free(job);

            pthread_mutex_unlock(&mutex_jobs);
            log_info_seguro(logger, "Job %u finalizado", jid);
            return;
        }
    }

    pthread_mutex_unlock(&mutex_jobs);
    log_warning_seguro(logger, "No existe el Job %u", jid);
}static char *resolver_path(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }

    if (path[0] == '/' ||
        config_placa == NULL ||
        config_placa->path_instrucciones == NULL ||
        config_placa->path_instrucciones[0] == '\0') {
        return strdup(path);
    }

    const char *base = config_placa->path_instrucciones;
    size_t largo_base = strlen(base);
    size_t largo_path = strlen(path);
    bool agregar_barra = base[largo_base - 1] != '/';

    char *ruta = malloc(largo_base + agregar_barra + largo_path + 1);
    if (ruta == NULL) {
        return NULL;
    }

    memcpy(ruta, base, largo_base);
    size_t offset = largo_base;

    if (agregar_barra) {
        ruta[offset++] = '/';
    }

    memcpy(ruta + offset, path, largo_path + 1);
    return ruta;
}

void inicializar_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        lista_jobs = list_create();
    }

    pthread_mutex_unlock(&mutex_jobs);
}

t_job *crear_job(uint32_t jid, char *path) {
    if (path == NULL || path[0] == '\0') {
        log_error_seguro(logger, "Ruta vacía al crear el Job %u", jid);
        return NULL;
    }

    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        lista_jobs = list_create();

        if (lista_jobs == NULL) {
            pthread_mutex_unlock(&mutex_jobs);
            log_error_seguro(logger, "No se pudo crear la lista de Jobs");
            return NULL;
        }
    }

    if (buscar_job(jid) != NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_warning_seguro(logger, "Ya existe el Job %u", jid);
        return NULL;
    }

    char *ruta = resolver_path(path);
    if (ruta == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No se pudo construir la ruta del Job %u", jid);
        return NULL;
    }

    FILE *archivo = fopen(ruta, "r");
    if (archivo == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No se pudo abrir el archivo del Job %u: %s", jid, ruta);
        free(ruta);
        return NULL;
    }

    t_job *job = malloc(sizeof(t_job));
    if (job == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        log_error_seguro(logger, "No hay memoria para crear el Job %u", jid);
        fclose(archivo);
        free(ruta);
        return NULL;
    }

    job->jid = jid;
    job->archivo_instrucciones = ruta;
    job->fp = archivo;
    job->pc_actual = 0;

    list_add(lista_jobs, job);

    pthread_mutex_unlock(&mutex_jobs);
    log_info_seguro(logger, "## JID: %u - Job Creado", jid);
    return job;
}

void finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);

    if (lista_jobs == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return;
    }

    for (int i = 0; i < list_size(lista_jobs); i++) {
        t_job *job = list_get(lista_jobs, i);

        if (job != NULL && job->jid == jid) {
            list_remove(lista_jobs, i);

            if (job->fp != NULL) {
                fclose(job->fp);
            }

            free(job->archivo_instrucciones);
            free(job);

            pthread_mutex_unlock(&mutex_jobs);
            log_info_seguro(logger, "Job %u finalizado", jid);
            return;
        }
    }

    pthread_mutex_unlock(&mutex_jobs);
    log_warning_seguro(logger, "No existe el Job %u", jid);
}

char *obtener_instruccion(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);

    t_job *job = buscar_job(jid);
    if (job == NULL || job->fp == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return NULL;
    }

    char *instruccion = NULL;
    size_t capacidad = 0;
    ssize_t leidos = getline(&instruccion, &capacidad, job->fp);

    if (leidos < 0) {
        free(instruccion);
        pthread_mutex_unlock(&mutex_jobs);
        return NULL;
    }

    job->pc_actual++;

    while (leidos > 0 &&
           (instruccion[leidos - 1] == '\n' )) {
        instruccion[--leidos] = '\0';
    }

    log_info_seguro(logger,
        "## JID: %u - Obtener instrucción: %u - Instrucción: %s",
        jid, job->pc_actual - 1, instruccion);

    pthread_mutex_unlock(&mutex_jobs);
    return instruccion;
}