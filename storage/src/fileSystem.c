#include "../include/fileSystem.h"
#include "../include/globalStorage.h"

void iniciar_filesystem(t_storage_config *config) {
  char *ruta = string_from_format("%s/volumen.bin", config->path_storage);
  fs.ruta_volumen = strdup(ruta);

  FILE *f = fopen(ruta, "rb");
  if (f) {
    fclose(f);
  } else {
    formatear_volumen(ruta, config);
  }

  leer_volumen(ruta, config);
  free(ruta);
}

void formatear_volumen(char *ruta, t_storage_config *config) {
  FILE *f = fopen(ruta, "wb");

  t_superbloque superbloque;
  strcpy(superbloque.firma, "FAT32_TRAIN");
  superbloque.tam_bloque = config->tam_bloque;
  superbloque.cant_bloques = config->cant_bloques;
  superbloque.bloques_directorio = config->bloques_directorio;
  fwrite(&superbloque, sizeof(t_superbloque), 1, f);

  uint32_t *fat = calloc(config->cant_bloques, sizeof(uint32_t));

  int bloques_reservados = 1 + config->bloques_directorio;
  for (int i = 0; i < bloques_reservados; i++) {
    fat[i] = 0x0FFFFFFE;
  }

  fwrite(fat, sizeof(uint32_t), config->cant_bloques, f);
  free(fat);

  int cant_entradas = (config->bloques_directorio * config->tam_bloque) /
                      sizeof(t_entrada_directorio);
  t_entrada_directorio *dir =
      calloc(cant_entradas, sizeof(t_entrada_directorio));

  fwrite(dir, sizeof(t_entrada_directorio), cant_entradas, f);
  free(dir);

  fclose(f);
}

void leer_volumen(char *ruta, t_storage_config *config) {
  FILE *f = fopen(ruta, "rb");

  fs.superbloque = NULL;
  fs.fat = NULL;
  fs.directorios = NULL;

  fs.superbloque = malloc(sizeof(t_superbloque));
  fread(fs.superbloque, sizeof(t_superbloque), 1, f);

  if (strcmp(fs.superbloque->firma, "FAT32_TRAIN") != 0) {
    fclose(f);
    free(fs.superbloque);
    return;
  }

  fs.fat = malloc(config->cant_bloques * sizeof(uint32_t));
  fread(fs.fat, sizeof(uint32_t), config->cant_bloques, f);

  int cant_entradas = (config->bloques_directorio * config->tam_bloque) /
                      sizeof(t_entrada_directorio);
  fs.directorios = malloc(cant_entradas * sizeof(t_entrada_directorio));
  fread(fs.directorios, sizeof(t_entrada_directorio), cant_entradas, f);

  fclose(f);
}