#include "fileSystem.h"
#include "globalStorage.h"

void iniciar_filesystem(t_storage_config *config) {
  char *ruta = string_from_format("%s/volumen.bin", config->path_storage);
  fs.ruta_volumen = strdup(ruta);

  fs.volumen = fopen(ruta, "rb");
  if (!(fs.volumen)) {
    formatear_volumen(ruta, config);
  }
  leer_volumen(ruta, config);
  free(ruta);
}

void formatear_volumen(char *ruta, t_storage_config *config) {
  fs.volumen = fopen(ruta, "wb");

  void *bloque_cero = calloc(1, config->tam_bloque);
  fwrite(bloque_cero, 1, config->tam_bloque, fs.volumen);
  free(bloque_cero);

  t_superbloque superbloque;
  strcpy(superbloque.firma, "FAT32_TRAIN");
  superbloque.tam_bloque = config->tam_bloque;
  superbloque.cant_bloques = config->cant_bloques;
  superbloque.bloques_directorio = config->bloques_directorio;
  fwrite(&superbloque, sizeof(t_superbloque), 1, fs.volumen);

  uint32_t *fat = calloc(config->cant_bloques, sizeof(uint32_t));
  int bloques_reservados = 1 + config->bloques_directorio;
  for (int i = 0; i < bloques_reservados; i++) {
    fat[i] = 0x0FFFFFFE;
  }
  fwrite(fat, sizeof(uint32_t), config->cant_bloques, fs.volumen);
  free(fat);

  int fat_bytes = config->cant_bloques * sizeof(uint32_t);
  int bloques_fat = (fat_bytes + config->tam_bloque - 1) / config->tam_bloque;
  int bytes_total_fat = bloques_fat * config->tam_bloque;
  if (bytes_total_fat > fat_bytes) {
    int padding = bytes_total_fat - fat_bytes;
    void *ceros = calloc(1, padding);
    fwrite(ceros, 1, padding, fs.volumen);
    free(ceros);
  }

  int cant_entradas = (config->bloques_directorio * config->tam_bloque) /
                      sizeof(t_entrada_directorio);
  t_entrada_directorio *dir =
      calloc(cant_entradas, sizeof(t_entrada_directorio));

  fwrite(dir, sizeof(t_entrada_directorio), cant_entradas, fs.volumen);
  free(dir);
}

void leer_volumen(char *ruta, t_storage_config *config) {
  fs.volumen = fopen(ruta, "rb");

  fs.superbloque = NULL;
  fs.fat = NULL;
  fs.directorios = NULL;

  fs.superbloque = malloc(sizeof(t_superbloque));
  fread(fs.superbloque, sizeof(t_superbloque), 1, fs.volumen);

  if (strcmp(fs.superbloque->firma, "FAT32_TRAIN") != 0) {
    fclose(fs.volumen);
    free(fs.superbloque);
    return;
  }

  fs.fat = malloc(config->cant_bloques * sizeof(uint32_t));
  fread(fs.fat, sizeof(uint32_t), config->cant_bloques, fs.volumen);

  int cant_entradas = (config->bloques_directorio * config->tam_bloque) /
                      sizeof(t_entrada_directorio);
  fs.directorios = malloc(cant_entradas * sizeof(t_entrada_directorio));
  fread(fs.directorios, sizeof(t_entrada_directorio), cant_entradas,
        fs.volumen);
}

int buscar_entrada_libre() {
  int cant_entradas =
      (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
      sizeof(t_entrada_directorio);

  for (int i = 0; i < cant_entradas; i++) {
    if (fs.directorios[i].estado == 0) {
      return i;
    }
  }
  return -1;
}

int *buscar_bloques_libres(int data_size) {
  int primer_bloque_datos = 1 + fs.superbloque->bloques_directorio;
  int cant_bloques =
      (data_size + fs.superbloque->tam_bloque - 1) / fs.superbloque->tam_bloque;
  int *bloques_encontrados = malloc(cant_bloques * sizeof(int));
  if (!bloques_encontrados) {
    return NULL;
  }
  int count = 0;

  for (int i = primer_bloque_datos; i < fs.superbloque->cant_bloques; i++) {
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

void escribir_bloques(void *data, int data_size, int *bloques,
                      int cant_bloques) {
  int bytes_escritos = 0;
  int tam_bloque = fs.superbloque->tam_bloque;

  for (int i = 0; i < cant_bloques; i++) {
    int offset = bloques[i] * tam_bloque;
    int bytes_a_escribir = data_size - bytes_escritos;
    if (bytes_a_escribir > tam_bloque) {
      bytes_a_escribir = tam_bloque;
    }
    fseek(fs.volumen, offset, SEEK_SET);
    fwrite((uint8_t *)data + bytes_escritos, 1, bytes_a_escribir, fs.volumen);

    bytes_escritos += bytes_a_escribir;
  }
}

void actualizar_fat(int *bloques, int cant_bloques) {
  for (int i = 0; i < cant_bloques - 1; i++) {
    fs.fat[bloques[i]] = bloques[i + 1];
  }
  fs.fat[bloques[cant_bloques - 1]] = 0x0FFFFFFF;
}

void actualizar_directorio(int entrada, char *nombre, int tamanio,
                           int bloque_inicial) {
  fs.directorios[entrada].estado = 1;
  strncpy(fs.directorios[entrada].nombre, nombre, 22);
  fs.directorios[entrada].nombre[22] = '\0';
  fs.directorios[entrada].tamanio = tamanio;
  fs.directorios[entrada].bloque_inicial = bloque_inicial;
}

void guardar_fat_a_disco() {
  int offset = fs.superbloque->tam_bloque;
  fseek(fs.volumen, offset, SEEK_SET);
  fwrite(fs.fat, sizeof(uint32_t), fs.superbloque->cant_bloques, fs.volumen);
  fflush(fs.volumen);
}

void guardar_directorio_a_disco() {
  int offset = fs.superbloque->tam_bloque +
               fs.superbloque->cant_bloques * sizeof(uint32_t);
  int cant_entradas =
      (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
      sizeof(t_entrada_directorio);
  fseek(fs.volumen, offset, SEEK_SET);
  fwrite(fs.directorios, sizeof(t_entrada_directorio), cant_entradas,
         fs.volumen);
  fflush(fs.volumen);
}

int buscar_checkpoint(char *name) {
  int cant_entradas =
      (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
      sizeof(t_entrada_directorio);
  for (int i = 0; i < cant_entradas; i++) {
    if (fs.directorios[i].estado == 1 &&
        strcmp(fs.directorios[i].nombre, name) == 0) {
      return i;
    }
  }
  return -1;
}

void liberar_bloques_checkpoint(int entrada) {
  uint32_t bloque_actual = fs.directorios[entrada].bloque_inicial;
  while (bloque_actual != 0x0FFFFFFF && bloque_actual != 0) {
    uint32_t siguiente_bloque = fs.fat[bloque_actual];
    fs.fat[bloque_actual] = 0;
    bloque_actual = siguiente_bloque;
  }
}

int guardar_checkpoint(char *name, void *data, int data_size) {
  int entrada;
  int entrada_existente = buscar_checkpoint(name); // DEFINIR DESPUES
  if (entrada_existente != -1) {
    liberar_bloques_checkpoint(entrada_existente); // DEFINIR DESPUES
    entrada = entrada_existente;
  } else {
    entrada = buscar_entrada_libre();
  }
  if (entrada == -1) {
    error_show("Directorio lleno");
    return -1;
  }

  int cant_bloques =
      (data_size + fs.superbloque->tam_bloque - 1) / fs.superbloque->tam_bloque;

  int *bloques = buscar_bloques_libres(data_size);
  if (!bloques) {
    error_show("Sin espacio");
    return -1;
  }

  escribir_bloques(data, data_size, bloques, cant_bloques);
  actualizar_fat(bloques, cant_bloques);
  actualizar_directorio(entrada, name, data_size, bloques[0]);

  guardar_fat_a_disco();
  guardar_directorio_a_disco();

  free(bloques);
  return 0;
}
