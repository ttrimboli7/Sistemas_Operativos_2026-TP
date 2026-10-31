#include "iniciarCore.h"

// Devuelve una copia del valor, o NULL si la clave no existe
static char *copiar_string(t_config *cfg, char *clave) {
  if (!config_has_property(cfg, clave)) {
    printf("Error: falta el parametro %s en la configuracion\n", clave);
    return NULL;
  }
  return strdup(config_get_string_value(cfg, clave));
}

bool cargar_configuracion(char *path_config) {
  t_config *config_file = config_create(path_config);
  if (config_file == NULL) {
    return false;
  }

  config_core = calloc(1, sizeof(t_config_core));
  config_core->log_level = copiar_string(config_file, "LOG_LEVEL");
  config_core->ip_planificador = copiar_string(config_file, "IP_PLANIFICADOR");
  config_core->puerto_planificador = copiar_string(config_file, "PUERTO_PLANIFICADOR");
  config_core->ip_placa = copiar_string(config_file, "IP_PLACA");
  config_core->puerto_placa = copiar_string(config_file, "PUERTO_PLACA");

  // TAM_PAGINA no está en el config del enunciado: si la Placa lo informa en el handshake
  // se usa ese valor; si no, este parámetro (con 64 por defecto) es el que usa la MMU.
  if (config_has_property(config_file, "TAM_PAGINA")) {
    config_core->tam_pagina = (uint32_t) config_get_int_value(config_file, "TAM_PAGINA");
  } else {
    config_core->tam_pagina = 64;
  }

  bool completo = config_core->log_level && config_core->ip_planificador &&
                  config_core->puerto_planificador && config_core->ip_placa &&
                  config_core->puerto_placa;

  config_destroy(config_file);
  return completo;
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
    config_core = NULL;
  }

  if (logger != NULL) {
    log_destroy(logger);
    logger = NULL;
  }
}
