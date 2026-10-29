#include "iniciarCore.h"

bool cargar_configuracion(char *path_config) {
  t_config *config_file = config_create(path_config);
  if (config_file == NULL) {
    return false;
  }

  config_core = malloc(sizeof(t_config_core));
  config_core->log_level = strdup(config_get_string_value(config_file, "LOG_LEVEL"));
  config_core->ip_planificador = strdup(config_get_string_value(config_file, "IP_PLANIFICADOR"));
  config_core->puerto_planificador = strdup(config_get_string_value(config_file, "PUERTO_PLANIFICADOR"));
  config_core->ip_placa = strdup(config_get_string_value(config_file, "IP_PLACA"));
  config_core->puerto_placa = strdup(config_get_string_value(config_file, "PUERTO_PLACA"));

  if (config_has_property(config_file, "TAM_PAGINA")) {
    config_core->tam_pagina = (uint32_t) config_get_int_value(config_file, "TAM_PAGINA");
  } else {
    config_core->tam_pagina = 64; // Valor por defecto
  }

  config_destroy(config_file);
  return true;
}

bool inicializar_logger(void) {
  char *nombre_log = string_from_format("core_%d.log", id_core);
  logger = log_create(nombre_log, "CORE", true,
                      log_level_from_string(config_core->log_level));
  free(nombre_log);

  return (logger != NULL);
}

void finalizar_core(void) {
  if (config_core != NULL) {
    free(config_core->log_level);
    free(config_core->ip_planificador);
    free(config_core->puerto_planificador);
    free(config_core->ip_placa);
    free(config_core->puerto_placa);
    free(config_core);
  }

  if (logger != NULL) {
    log_destroy(logger);
  }
}