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

// int guardar_checkpoint(char *name, void *data, int data_size) {}

int buscar_entrada_libre(t_storage_config *config) {
  int cant_entradas = (config->bloques_directorio * config->tam_bloque) /
                      sizeof(t_entrada_directorio);

  for (int i = 0; i < cant_entradas; i++) {
    if (fs.directorios[i].estado == 0) {
      return i;
    }
  }
  return -1;
}

int *buscar_bloques_libres(int data_size, t_storage_config *config) {
  int primer_bloque_datos = 1 + config->bloques_directorio;
  int cant_bloques = (data_size + config->tam_bloque - 1) / config->tam_bloque;
  int *bloques_encontrados = malloc(cant_bloques * sizeof(int));
  if (!bloques_encontrados) {
    return NULL;
  }
  int count = 0;

  for (int i = primer_bloque_datos; i < config->cant_bloques; i++) {
    if (fs.fat[i] == 0) {
      bloques_encontrados[count] = i;
      count++;
      if (count == cant_bloques) {
        break;
      }
    }
  }

  if (count < cant_bloques) {
    free(bloques_encontrados);
    return NULL;
  }

  return bloques_encontrados;
}