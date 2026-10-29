#include "../includes/iniciarPlanificador.h"
#include <libgen.h>
#include <unistd.h>
#include <limits.h>

void iniciar_planificador(char *archivo_config){
    iniciar_config(archivo_config);
    iniciar_logger();
}

void iniciar_config(char *archivo_config){
    t_config* cfg = config_create(archivo_config);

    if(cfg == NULL){
        fprintf(stderr, "No se pudo cargar el archivo de configuracion: %s\n", archivo_config);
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
    
    config_planificador->estimacion_inicial = config_get_int_value(cfg, "ESTIMACION_INICIAL");
    config_planificador->hrrn_alfa = config_get_double_value(cfg, "HRRN_ALFA");
    config_planificador->path_datos = strdup(config_get_string_value(cfg, "PATH_DATOS"));
    config_planificador->retardo_loader = config_get_int_value(cfg, "RETARDO_LOADER");
    config_planificador->path_reportes = strdup(config_get_string_value(cfg, "PATH_REPORTES"));

    config_destroy(cfg);
}

void iniciar_logger(){
    logger = log_create("planificador.log", "PLANIFICADOR", true, log_level_from_string(config_planificador->log_level));

    if(logger == NULL){
        perror("No se pudo crear el archivo log");
        exit(EXIT_FAILURE);
    }
}