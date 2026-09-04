#include "../includes/iniciarPlaca.h"

void iniciar_placa(char* archivo_configuracion) {
    iniciar_config(archivo_configuracion);
    iniciar_loggers();
}

void iniciar_config(char* archivo_config) {
    char exe_path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
    if (len == -1) {
        perror("No se pudo obtener la ruta del ejecutable");
        exit(EXIT_FAILURE);
    }
    exe_path[len] = '\0';

    char* dir = dirname(exe_path);

    char config_path[PATH_MAX];
    snprintf(config_path, sizeof(config_path), "%s/../placa.config", dir, archivo_config);

    placa_config = config_create(config_path);

    if (placa_config == NULL) {
        perror("No se pudo cargar el archivo de configuración");
        exit(EXIT_FAILURE);
    }

    PUERTO_ESCUCHA = config_get_string_value(placa_config, "PUERTO_ESCUCHA");
    LOG_LEVEL = config_get_string_value(placa_config, "LOG_LEVEL");
    TAM_MEMORIA = config_get_int_value(placa_config, "TAM_MEMORIA");
    TAM_PAGINA = config_get_int_value(placa_config, "TAM_PAGINA");
    RETARDO_MEMORIA = config_get_int_value(placa_config, "RETARDO_MEMORIA");
    ALGORITMO_REEMPLAZO = config_get_string_value(placa_config, "ALGORITMO_REEMPLAZO");
    PATH_INSTRUCCIONES = config_get_string_value(placa_config, "PATH_INSTRUCCIONES");
    PATH_OFFLOAD = config_get_string_value(placa_config, "PATH_OFFLOAD");
    TAM_OFFLOAD = config_get_int_value(placa_config, "TAM_OFFLOAD");
    RETARDO_OFFLOAD = config_get_int_value(placa_config, "RETARDO_OFFLOAD");

    if(PUERTO_ESCUCHA < 0 || LOG_LEVEL == NULL || TAM_MEMORIA < 0 || TAM_PAGINA < 0 || RETARDO_MEMORIA < 0 || ALGORITMO_REEMPLAZO == NULL || PATH_INSTRUCCIONES == NULL || PATH_OFFLOAD == NULL || TAM_OFFLOAD < 0 || RETARDO_OFFLOAD < 0) {
    printf("Error al intentar cargar el config");
    exit(EXIT_FAILURE);
  }
}

void iniciar_loggers() {
    placa_logger = log_create("placa.log", "P_LOG", 1, log_level_from_string(LOG_LEVEL));

    if (placa_logger == NULL)
    {
        perror("No se pudo crear el archivo log");
        exit(EXIT_FAILURE);
    }
}