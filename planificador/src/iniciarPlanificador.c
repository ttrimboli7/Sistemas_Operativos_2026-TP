#include "../includes/iniciarPlanificador.h"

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

    printf("config_path=%s\n", config_path);

    config_planificador = config_create(config_path);

    if(config_planificador == NULL){

        perror("No se pudo cargar planificador.config");

        exit(EXIT_FAILURE);
    }

    PUERTO_ESCUCHA = config_get_string_value(config_planificador, "PUERTO_ESCUCHA");

    IP_PLACA = config_get_string_value(config_planificador, "IP_PLACA");

    PUERTO_PLACA = config_get_string_value(config_planificador, "PUERTO_PLACA");

    IP_STORAGE = config_get_string_value(config_planificador, "IP_STORAGE");

    PUERTO_STORAGE = config_get_string_value(config_planificador, "PUERTO_STORAGE");

    LOG_LEVEL = config_get_string_value(config_planificador, "LOG_LEVEL");

}

void iniciar_logger(){

    logger_planificador = log_create("planificador.log", "PLANIFICADOR", true, LOG_LEVEL_INFO);
}