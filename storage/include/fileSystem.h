#ifndef FILE_SYSTEM_H_
#define FILE_SYSTEM_H_

#include "configStorage.h"
#include <stdint.h>

typedef struct {
  char firma[12];
  uint32_t tam_bloque;
  uint32_t cant_bloques;
  uint32_t bloques_directorio;
} __attribute__((packed)) t_superbloque;

typedef struct {
  uint8_t estado;
  char nombre[23];
  uint32_t tamanio;
  uint32_t bloque_inicial;
} __attribute__((packed)) t_entrada_directorio;

typedef struct {
  t_superbloque *superbloque;
  uint32_t *fat;
  t_entrada_directorio *directorios;
  char *ruta_volumen;
} t_filesystem;

void iniciar_filesystem(t_storage_config *config);
void formatear_volumen(char *ruta, t_storage_config *config);
void leer_volumen(char *ruta, t_storage_config *config);

#endif