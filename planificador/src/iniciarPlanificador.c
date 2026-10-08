#include "../includes/iniciarPlanificador.h"
#include <libgen.h>
#include <unistd.h>
#include <limits.h>

void iniciar_planificador(){
    iniciar_config();
    iniciar_logger();
}

void iniciar_config(){
    char exe_path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);

    if(len == -1){
        perror("No se pudo obtener la ruta del ejecutable");
        exit(EXIT_FAILURE);
    }

    exe_path[len] = '\0';
    char* dir = dirname(exe_path);
    
    char config_path[PATH_MAX];
    snprintf(config_path, sizeof(config_path), "%s/../planificador.config", dir);

    t_config* cfg = config_create(config_path);

    if(cfg == NULL){
        perror("No se pudo cargar planificador.config");
        exit(EXIT_FAILURE);
    }

    config_planificador = malloc(sizeof(t_planificador_config));

    config_planificador->puerto_escucha = strdup(config_get_string_value(cfg, "PUERTO_ESCUCHA"));
    config_planificador->ip_placa = strdup(config_get_string_value(cfg, "IP_PLACA"));
    config_planificador->puerto_placa = strdup(config_get_string_value(cfg, "PUERTO_PLACA"));
    config_planificador->ip_storage = strdup(config_get_string_value(cfg, "IP_STORAGE"));
    config_planificador->puerto_storage = strdup(config_get_string_value(cfg, "PUERTO_STORAGE"));
    config_planificador->log_level = strdup(config_get_string_value(cfg, "LOG_LEVEL"));
    config_planificador->algoritmo_planificacion = strdup(config_get_string_value(cfg, "ALGORITMO_PLANIFICACION"));
    config_planificador->rr_quantum = config_get_int_value(cfg, "RR_QUANTUM");
    config_planificador->grado_multiprogramacion = config_get_int_value(cfg, "GRADO_MULTIPROGRAMACION");
    
    config_destroy(cfg);
}

void iniciar_logger(){
    logger = log_create("planificador.log", "PLANIFICADOR", true, log_level_from_string(config_planificador->log_level));

    if(logger == NULL){
        perror("No se pudo crear el archivo log");
        exit(EXIT_FAILURE);
    }
}