#include "../includes/iniciarPlanificador.h"

void iniciar_planificador(char *archivo_config) {
  t_config *cfg = config_create(archivo_config);

  if (cfg == NULL) {
    error_show("No se pudo cargar el archivo de configuración");
    exit(EXIT_FAILURE);
  }

  config_planificador = malloc(sizeof(t_planificador_config));
  config_planificador->puerto_escucha =
      strdup(config_get_string_value(cfg, "PUERTO_ESCUCHA"));
  config_planificador->ip_placa =
      strdup(config_get_string_value(cfg, "IP_PLACA"));
  config_planificador->puerto_placa =
      strdup(config_get_string_value(cfg, "PUERTO_PLACA"));
  config_planificador->ip_storage =
      strdup(config_get_string_value(cfg, "IP_STORAGE"));
  config_planificador->puerto_storage =
      strdup(config_get_string_value(cfg, "PUERTO_STORAGE"));
  config_planificador->log_level =
      strdup(config_get_string_value(cfg, "LOG_LEVEL"));

  config_destroy(cfg);

  if (!config_planificador->puerto_escucha || !config_planificador->ip_placa ||
      !config_planificador->puerto_placa || !config_planificador->ip_storage ||
      !config_planificador->puerto_storage || !config_planificador->log_level) {
    error_show("Faltan campos obligatorios en el config");
    exit(EXIT_FAILURE);
  }
}

void iniciar_loggers() {
  logger = log_create("planificador.log", "PLANIFICADOR", true,
                      log_level_from_string(config_planificador->log_level));

  if (logger == NULL) {
    error_show("No se pudo crear el archivo log");
    exit(EXIT_FAILURE);
  }
}