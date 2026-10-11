#include "iniciarPlaca.h"

void iniciar_placa(char *archivo_config) {
  iniciar_config(archivo_config);
  iniciar_loggers();
}

void iniciar_config(char *archivo_config) {
  t_config *cfg = config_create(archivo_config);

  if (cfg == NULL) {
    error_show("No se pudo cargar el archivo de configuración");
    exit(EXIT_FAILURE);
  }

  config_placa = malloc(sizeof(t_placa_config));

  config_placa->puerto_escucha =
      strdup(config_get_string_value(cfg, "PUERTO_ESCUCHA"));
  config_placa->log_level = strdup(config_get_string_value(cfg, "LOG_LEVEL"));
  config_placa->tam_memoria = config_get_int_value(cfg, "TAM_MEMORIA");
  config_placa->tam_pagina = config_get_int_value(cfg, "TAM_PAGINA");
  config_placa->retardo_memoria = config_get_int_value(cfg, "RETARDO_MEMORIA");
  config_placa->algoritmo_reemplazo =
      strdup(config_get_string_value(cfg, "ALGORITMO_REEMPLAZO"));
  config_placa->path_instrucciones =
      strdup(config_get_string_value(cfg, "PATH_INSTRUCCIONES"));
  config_placa->path_offload =
      strdup(config_get_string_value(cfg, "PATH_OFFLOAD"));
  config_placa->tam_offload = config_get_int_value(cfg, "TAM_OFFLOAD");
  config_placa->retardo_offload = config_get_int_value(cfg, "RETARDO_OFFLOAD");

  config_destroy(cfg);

  if (!config_placa->puerto_escucha || !config_placa->log_level ||
      !config_placa->algoritmo_reemplazo || !config_placa->path_instrucciones ||
      !config_placa->path_offload) {
    error_show("Faltan campos obligatorios en el config");
    exit(EXIT_FAILURE);
  }
}

void iniciar_loggers() {
  logger = log_create("placa.log", "P_LOG", 1,
                      log_level_from_string(config_placa->log_level));

  if (logger == NULL) {
    error_show("No se pudo crear el archivo log");
    exit(EXIT_FAILURE);
  }
}