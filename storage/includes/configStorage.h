#ifndef CONFIG_STORAGE_H_
#define CONFIG_STORAGE_H_

#include <commons/config.h>
#include <commons/error.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int puerto_escucha;
  char *log_level;
  char *path_storage;
  int cant_bloques;
  int tam_bloque;
  int bloques_directorio;
  int retardo_acceso_bloque;
  int retardo_commit;
  int sincronizar_aplicacion;
} t_storage_config;

t_storage_config *crear_config(const char *ruta);
void destruir_config(t_storage_config *config);

#endif