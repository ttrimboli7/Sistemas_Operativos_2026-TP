#include "configStorage.h"

/**
 * Lee un archivo de configuración y devuelve un struct con todos los campos.
 *
 * @param ruta  Ruta al archivo .config.
 * @return      Puntero al struct de configuración (heap), o NULL si falla.
 */
t_storage_config *crear_config(const char *ruta) {
  t_config *cfg = config_create((char *)ruta);
  if (cfg == NULL) {
    error_show("El archivo no existe o no se pudo leer");
    return NULL;
  }

  t_storage_config *config = malloc(sizeof(t_storage_config));
  if (config == NULL) {
    config_destroy(cfg);
    return NULL;
  }

  config->puerto_escucha = config_get_int_value(cfg, "PUERTO_ESCUCHA");
  config->log_level = strdup(config_get_string_value(cfg, "LOG_LEVEL"));
  config->path_storage = strdup(config_get_string_value(cfg, "PATH_STORAGE"));
  config->cant_bloques = config_get_int_value(cfg, "CANT_BLOQUES");
  config->tam_bloque = config_get_int_value(cfg, "TAM_BLOQUE");
  config->bloques_directorio = config_get_int_value(cfg, "BLOQUES_DIRECTORIO");
  config->retardo_acceso_bloque =
      config_get_int_value(cfg, "RETARDO_ACCESO_BLOQUE");
  config->retardo_commit = config_get_int_value(cfg, "RETARDO_COMMIT");
  config->sincronizar_aplicacion =
      config_has_property(cfg, "SINCRONIZAR_APLICACION")
          ? config_get_int_value(cfg, "SINCRONIZAR_APLICACION")
          : 1;

  config_destroy(cfg);
  return config;
}

/**
 * Libera la memoria del struct de configuración.
 *
 * @param config  Puntero al struct a liberar.
 */
void destruir_config(t_storage_config *config) {
  free(config->log_level);
  free(config->path_storage);
  free(config);
}
