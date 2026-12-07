#include "fileSystem.h"
#include "globalStorage.h"
#include "journal.h"

/**
 * Cantidad de bloques que ocupa la tabla FAT en el volumen.
 *
 * @return  Bloques reservados para la FAT: ceil(cant_bloques*4 /
 * tam_bloque).
 */
int bloques_fat(void) {
  int fat_bytes = fs.superbloque->cant_bloques * sizeof(uint32_t);
  return (fat_bytes + fs.superbloque->tam_bloque - 1) /
         fs.superbloque->tam_bloque;
}

/**
 * Primer bloque de datos del volumen. Los anteriores son superbloque,
 * FAT y directorio.
 *
 * @return  Número del primer bloque asignable a datos.
 */
int primer_bloque_datos(void) {
  return 1 + bloques_fat() + fs.superbloque->bloques_directorio;
}

/**
 * Offset en bytes de un bloque dentro de volumen.bin.
 *
 * @param nro_bloque  Número de bloque.
 * @return            Offset desde el inicio del archivo.
 */
int offset_bloque(int nro_bloque) {
  return nro_bloque * fs.superbloque->tam_bloque;
}

/**
 * Delay de un tiempo de acceso a bloque
 */
void acceso_a_bloque(void) { usleep(fs.retardo_acceso_bloque * 1000); }

int bloque_fat_de_entrada(int entrada) {
  return (entrada * sizeof(uint32_t)) / fs.superbloque->tam_bloque;
}

/**
 * Fuerza la persistencia de los cambios del paso de aplicación, si la
 * sincronización está habilitada por configuración (SINCRONIZAR_APLICACION).
 */
void sincronizar_volumen(void) {
  if (fs.sincronizar_aplicacion) {
    fflush(fs.volumen);
    fsync(fileno(fs.volumen));
  }
}

/**
 * Inicializa el filesystem. Si volumen.bin no existe, lo formatea.
 * Si existe, lo lee y carga en memoria. Luego recupera el journal.
 *
 * @param config  Configuración del Storage (path_storage, tam_bloque, etc.)
 */
void iniciar_filesystem(t_storage_config *config) {
  char *ruta = string_from_format("%s/volumen.bin", config->path_storage);
  fs.ruta_volumen = strdup(ruta);

  fs.retardo_acceso_bloque = config->retardo_acceso_bloque;
  fs.sincronizar_aplicacion = config->sincronizar_aplicacion;

  FILE *probe = fopen(ruta, "rb");
  if (!probe) {
    formatear_volumen(ruta, config);
  } else {
    fclose(probe);
  }
  leer_volumen(ruta, config);
  free(ruta);

  journal_iniciar(config->path_storage, config->retardo_commit,
                  config->sincronizar_aplicacion);
  journal_recuperar(aplicar_op_fat, aplicar_op_dir, aplicar_op_write,
                    aplicar_op_flush);
}

/**
 * Crea volumen.bin desde cero: superbloque (dentro del bloque 0),
 * FAT con las regiones administrativas reservadas y directorio vacío.
 * La FAT se completa con padding de ceros hasta el borde de bloque.
 *
 * @param ruta    Ruta completa de volumen.bin
 * @param config  Configuración del Storage
 */
void formatear_volumen(char *ruta, t_storage_config *config) {
  // mkdir -p
  char *tmp = strdup(config->path_storage);
  for (char *c = tmp + 1; *c; c++) {
    if (*c == '/') {
      *c = '\0';
      mkdir(tmp, 0777);
      *c = '/';
    }
  }
  mkdir(tmp, 0777);
  free(tmp);

  fs.volumen = fopen(ruta, "wb");
  if (!fs.volumen) {
    error_show("No se pudo crear volumen.bin");
    exit(EXIT_FAILURE);
  }

  fs.superbloque = malloc(sizeof(t_superbloque));
  memcpy(fs.superbloque->firma, "FAT32_TRAIN", 11);
  fs.superbloque->tam_bloque = config->tam_bloque;
  fs.superbloque->cant_bloques = config->cant_bloques;
  fs.superbloque->bloques_directorio = config->bloques_directorio;

  void *bloque_cero = calloc(1, config->tam_bloque);
  memcpy(bloque_cero, fs.superbloque, sizeof(t_superbloque));
  fwrite(bloque_cero, 1, config->tam_bloque, fs.volumen);
  free(bloque_cero);

  uint32_t *fat = calloc(config->cant_bloques, sizeof(uint32_t));
  int inicio_datos = primer_bloque_datos();
  for (int i = 0; i < inicio_datos; i++) {
    fat[i] = 0x0FFFFFFE;
  }
  fwrite(fat, sizeof(uint32_t), config->cant_bloques, fs.volumen);
  free(fat);

  int fat_bytes = config->cant_bloques * sizeof(uint32_t);
  int bytes_total_fat = bloques_fat() * config->tam_bloque;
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

  fclose(fs.volumen);
}

/**
 * Abre volumen.bin y carga superbloque, FAT y directorio en memoria.
 * Verifica la firma "FAT32_TRAIN". Si no coincide, aborta el módulo.
 *
 * @param ruta    Ruta completa de volumen.bin
 * @param config  Configuración del Storage
 */
void leer_volumen(char *ruta, t_storage_config *config) {
  fs.volumen = fopen(ruta, "r+b");
  if (!fs.volumen) {
    error_show("No se pudo abrir volumen.bin");
    exit(EXIT_FAILURE);
  }

  acceso_a_bloque();
  if (fs.superbloque)
    free(fs.superbloque);
  fs.superbloque = malloc(sizeof(t_superbloque));
  fread(fs.superbloque, sizeof(t_superbloque), 1, fs.volumen);

  if (memcmp(fs.superbloque->firma, "FAT32_TRAIN", 11) != 0) {
    error_show("Volumen inválido: firma FAT32_TRAIN no encontrada");
    exit(EXIT_FAILURE);
  }

  fs.fat = malloc(config->cant_bloques * sizeof(uint32_t));
  for (int b = 0; b < bloques_fat(); b++) {
    acceso_a_bloque();
  }
  fseek(fs.volumen, offset_bloque(1), SEEK_SET);
  fread(fs.fat, sizeof(uint32_t), config->cant_bloques, fs.volumen);

  int cant_entradas =
      (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
      sizeof(t_entrada_directorio);
  fs.directorios = malloc(cant_entradas * sizeof(t_entrada_directorio));
  for (int b = 0; b < fs.superbloque->bloques_directorio; b++) {
    acceso_a_bloque();
  }
  fseek(fs.volumen, offset_bloque(1 + bloques_fat()), SEEK_SET);
  fread(fs.directorios, sizeof(t_entrada_directorio), cant_entradas,
        fs.volumen);
}

/**
 * Busca la primera entrada libre en el directorio (estado == 0).
 *
 * @return  Índice de la entrada libre, o -1 si el directorio está lleno.
 */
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

/**
 * Recorre la cadena FAT de una entrada en modo solo lectura y devuelve la
 * lista de bloques que la componen (en orden).
 *
 * @param entrada  Índice de la entrada del directorio.
 * @param cant     out: cantidad de bloques capturados.
 * @return         Array de números de bloque. Caller hace free().
 */
int *capturar_cadena(int entrada, int *cant) {
  int capacidad = 8;
  int cantidad = 0;
  int *bloques = malloc(capacidad * sizeof(int));
  uint32_t bloque_actual = fs.directorios[entrada].bloque_inicial;
  int bloque_anterior = -1;

  while (bloque_actual != 0x0FFFFFFF && bloque_actual != 0) {
    int actual = bloque_actual;
    if (bloque_fat_de_entrada(actual) != bloque_anterior) {
      acceso_a_bloque();
      bloque_anterior = bloque_fat_de_entrada(actual);
    }
    log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", actual,
             fs.fat[actual]);

    if (cantidad == capacidad) {
      capacidad *= 2;
      bloques = realloc(bloques, capacidad * sizeof(int));
    }
    bloques[cantidad++] = actual;
    bloque_actual = fs.fat[actual];
  }

  *cant = cantidad;
  return bloques;
}

/**
 * Busca bloques libres en la FAT para almacenar datos. Los bloques de la
 * lista `liberados` también cuentan como libres (se liberarán en la misma
 * operación que los reutiliza).
 *
 * @param data_size   Tamaño en bytes del payload a guardar.
 * @param liberados   Bloques que se liberarán en esta operación (puede ser
 *                    NULL).
 * @param cant_lib    Cantidad de bloques en `liberados`.
 * @return            Array con los índices de los bloques libres, o NULL si
 *                    no hay suficientes. Caller hace free().
 */
int *buscar_bloques_libres(int data_size, int *liberados, int cant_lib) {
  int primer_datos = primer_bloque_datos();
  int cant_bloques =
      (data_size + fs.superbloque->tam_bloque - 1) / fs.superbloque->tam_bloque;
  int *bloques_encontrados = malloc(cant_bloques * sizeof(int));
  if (!bloques_encontrados) {
    return NULL;
  }
  int count = 0;
  int bloque_anterior = -1;

  for (int i = primer_datos; i < fs.superbloque->cant_bloques; i++) {
    if (bloque_fat_de_entrada(i) != bloque_anterior) {
      acceso_a_bloque();
      bloque_anterior = bloque_fat_de_entrada(i);
    }
    log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", i, fs.fat[i]);

    int es_liberado = 0;
    for (int j = 0; j < cant_lib && !es_liberado; j++) {
      es_liberado = (liberados[j] == i);
    }
    if (fs.fat[i] == 0 || es_liberado) {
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

/**
 * Escribe datos del checkpoint a los bloques correspondientes en volumen.bin.
 * @param nombre       Nombre del checkpoint.
 * @param data         Puntero a los datos a escribir.
 * @param data_size    Cantidad de bytes a escribir.
 * @param bloques      Array con los índices de bloques asignados.
 * @param cant_bloques Cantidad de bloques en el array.
 */
void escribir_bloques(char *nombre, void *data, int data_size, int *bloques,
                      int cant_bloques) {
  int bytes_escritos = 0;
  int tam_bloque = fs.superbloque->tam_bloque;

  for (int i = 0; i < cant_bloques; i++) {
    acceso_a_bloque();
    log_info_seguro(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %d", nombre,
             bloques[i]);

    int offset = offset_bloque(bloques[i]);
    int bytes_a_escribir = data_size - bytes_escritos;
    if (bytes_a_escribir > tam_bloque) {
      bytes_a_escribir = tam_bloque;
    }
    fseek(fs.volumen, offset, SEEK_SET);
    fwrite((uint8_t *)data + bytes_escritos, 1, bytes_a_escribir, fs.volumen);

    bytes_escritos += bytes_a_escribir;
  }
}

/**
 * Cadena los bloques en la FAT. Cada bloque apunta al siguiente;
 * el último apunta a 0x0FFFFFFF (fin de cadena).
 *
 * @param bloques      Array con los índices de bloques.
 * @param cant_bloques Cantidad de bloques.
 */
void actualizar_fat(int *bloques, int cant_bloques) {
  int bloque_anterior = -1;

  for (int i = 0; i < cant_bloques - 1; i++) {
    int entrada = bloques[i];
    if (bloque_fat_de_entrada(entrada) != bloque_anterior) {
      acceso_a_bloque();
      bloque_anterior = bloque_fat_de_entrada(entrada);
    }
    log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", entrada,
             bloques[i + 1]);
    fs.fat[entrada] = bloques[i + 1];
  }

  int ultima = bloques[cant_bloques - 1];
  if (bloque_fat_de_entrada(ultima) != bloque_anterior) {
    acceso_a_bloque();
  }
  log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", ultima,
           0x0FFFFFFF);
  fs.fat[ultima] = 0x0FFFFFFF;
}

/**
 * Marca como libres (valor 0) una lista de entradas de la FAT.
 *
 * @param bloques  Array con los números de bloque a liberar.
 * @param cant     Cantidad de bloques en el array.
 */
void liberar_bloques(int *bloques, int cant) {
  int bloque_anterior = -1;

  for (int i = 0; i < cant; i++) {
    int actual = bloques[i];
    if (bloque_fat_de_entrada(actual) != bloque_anterior) {
      acceso_a_bloque();
      bloque_anterior = bloque_fat_de_entrada(actual);
    }
    log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", actual, 0);
    fs.fat[actual] = 0;
  }
}

/**
 * Actualiza la entrada del directorio con los datos del checkpoint.
 *
 * @param entrada        Índice de la entrada en el directorio.
 * @param nombre         Nombre del checkpoint.
 * @param tamanio        Tamaño en bytes del checkpoint.
 * @param bloque_inicial Primer bloque de datos.
 */
void actualizar_directorio(int entrada, char *nombre, int tamanio,
                           int bloque_inicial) {
  acceso_a_bloque();
  fs.directorios[entrada].estado = 1;
  strncpy(fs.directorios[entrada].nombre, nombre, 22);
  fs.directorios[entrada].nombre[22] = '\0';
  fs.directorios[entrada].tamanio = tamanio;
  fs.directorios[entrada].bloque_inicial = bloque_inicial;
}

/**
 * Guarda la FAT completa de memoria a volumen.bin (bloque 1).
 */
void guardar_fat_a_disco() {
  fseek(fs.volumen, offset_bloque(1), SEEK_SET);
  fwrite(fs.fat, sizeof(uint32_t), fs.superbloque->cant_bloques, fs.volumen);
  fflush(fs.volumen);
}

/**
 * Guarda el directorio completo de memoria a volumen.bin
 * (bloque 1 + bloques de la FAT).
 */
void guardar_directorio_a_disco() {
  fseek(fs.volumen, offset_bloque(1 + bloques_fat()), SEEK_SET);
  int cant_entradas =
      (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
      sizeof(t_entrada_directorio);
  fwrite(fs.directorios, sizeof(t_entrada_directorio), cant_entradas,
         fs.volumen);
  fflush(fs.volumen);
}

/**
 * Busca un checkpoint por nombre en el directorio.
 *
 * @param name  Nombre del checkpoint a buscar.
 * @return      Índice de la entrada si existe, o -1 si no existe.
 */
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

/**
 * Guarda un checkpoint en el filesystem (write-ahead logging):
 *   1. PLAN: calcular entrada, cadena vieja y bloques nuevos (sin tocar nada)
 *   2. JOURNAL: asentar todas las modificaciones y marcar COMMITED
 *   3. APPLY: escribir en el filesystem, sincronizar y marcar APPLIED
 * Si ya existe, reemplaza el contenido (libera bloques viejos y asigna
 * nuevos).
 *
 * @param name      Nombre del checkpoint.
 * @param data      Puntero a los datos del checkpoint.
 * @param data_size Tamaño en bytes.
 * @return          0 si salió bien, -1 si falló (directorio lleno o sin
 * espacio).
 */
int guardar_checkpoint(char *name, void *data, int data_size) {
  log_info_seguro(logger, "## Solicitud Guardar Checkpoint: %s", name);

  // ── PLAN ──
  int entrada;
  int entrada_existente = buscar_checkpoint(name);
  if (entrada_existente != -1) {
    entrada = entrada_existente;
  } else {
    entrada = buscar_entrada_libre();
  }
  if (entrada == -1) {
    log_error_seguro(logger, "## ERROR - Directorio lleno al intentar guardar: %s",
              name);
    return -1;
  }

  int cant_viejos = 0;
  int *viejos = NULL;
  if (entrada_existente != -1) {
    viejos = capturar_cadena(entrada_existente, &cant_viejos);
  }

  int cant_bloques =
      (data_size + fs.superbloque->tam_bloque - 1) / fs.superbloque->tam_bloque;
  int *nuevos = buscar_bloques_libres(data_size, viejos, cant_viejos);
  if (!nuevos) {
    log_error_seguro(logger, "## ERROR - Falta de espacio en FAT al intentar guardar: %s",
              name);
    free(viejos);
    return -1;
  }

  // ── JOURNAL: se asientan las modificaciones antes de aplicarlas ──
  uint32_t id = journal_iniciar_asiento();

  for (int i = 0; i < cant_viejos; i++) {
    journal_op_fat(id, viejos[i], 0);
  }

  int bytes_escritos = 0;
  for (int i = 0; i < cant_bloques; i++) {
    int bytes_a_escribir = data_size - bytes_escritos;
    if (bytes_a_escribir > fs.superbloque->tam_bloque) {
      bytes_a_escribir = fs.superbloque->tam_bloque;
    }
    journal_op_write(id, name, nuevos[i],
                     (uint8_t *)data + bytes_escritos, bytes_a_escribir);
    bytes_escritos += bytes_a_escribir;
  }

  for (int i = 0; i < cant_bloques - 1; i++) {
    journal_op_fat(id, nuevos[i], (uint32_t)nuevos[i + 1]);
  }
  journal_op_fat(id, nuevos[cant_bloques - 1], 0x0FFFFFFF);

  journal_op_dir(id, entrada, 1, name, data_size, nuevos[0]);

  journal_commit(id);

  // ── APPLY ──
  liberar_bloques(viejos, cant_viejos);
  escribir_bloques(name, data, data_size, nuevos, cant_bloques);
  actualizar_fat(nuevos, cant_bloques);
  actualizar_directorio(entrada, name, data_size, nuevos[0]);
  guardar_fat_a_disco();
  guardar_directorio_a_disco();
  sincronizar_volumen();
  journal_applied(id);

  free(nuevos);
  free(viejos);
  log_info_seguro(logger, "## Guardado Checkpoint: %s - Tamaño: %d completada", name,
           data_size);

  return 0;
}

/**
 * Carga el contenido completo de un checkpoint desde volumen.bin.
 *
 * @param name       Nombre del checkpoint.
 * @param data_size  out: tamaño en bytes del contenido.
 * @return           Buffer con el contenido (caller hace free()), o NULL si
 *                   el checkpoint no existe.
 */
void *leer_checkpoint(char *name, int *data_size) {
  log_info_seguro(logger, "## Solicitud Cargar Checkpoint: %s", name);

  int entrada = buscar_checkpoint(name);
  if (entrada == -1) {
    log_error_seguro(logger, "## ERROR - El checkpoint no existe: %s", name);
    return NULL;
  }

  *data_size = fs.directorios[entrada].tamanio;
  void *data = malloc(*data_size);
  int bytes_leidos = 0;
  uint32_t bloque_actual = fs.directorios[entrada].bloque_inicial;
  int bloque_fat_anterior = -1;

  while (bytes_leidos < *data_size && bloque_actual != 0x0FFFFFFF) {
    acceso_a_bloque();
    log_info_seguro(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %d", name,
             bloque_actual);

    int bytes_a_leer = *data_size - bytes_leidos;
    if (bytes_a_leer > fs.superbloque->tam_bloque) {
      bytes_a_leer = fs.superbloque->tam_bloque;
    }
    fseek(fs.volumen, offset_bloque(bloque_actual), SEEK_SET);
    fread((uint8_t *)data + bytes_leidos, 1, bytes_a_leer, fs.volumen);
    bytes_leidos += bytes_a_leer;

    if (bloque_fat_de_entrada(bloque_actual) != bloque_fat_anterior) {
      acceso_a_bloque();
      bloque_fat_anterior = bloque_fat_de_entrada(bloque_actual);
    }
    uint32_t siguiente = fs.fat[bloque_actual];
    log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", bloque_actual,
             siguiente);
    bloque_actual = siguiente;
  }

  log_info_seguro(logger, "## Carga Checkpoint: %s - Tamaño: %d completada", name,
           *data_size);
  return data;
}

/**
 * Elimina un checkpoint (write-ahead logging): asienta la liberación de sus
 * bloques y el vaciado de su entrada de directorio antes de aplicar.
 *
 * @param name  Nombre del checkpoint.
 * @return      0 si salió bien, -1 si no existe.
 */
int eliminar_checkpoint(char *name) {
  log_info_seguro(logger, "## Solicitud Eliminacion Checkpoint: %s", name);

  int entrada = buscar_checkpoint(name);
  if (entrada == -1) {
    log_error_seguro(logger, "## ERROR - El checkpoint no existe: %s", name);
    return -1;
  }

  int tamanio = fs.directorios[entrada].tamanio;

  // ── PLAN ──
  int cant_viejos = 0;
  int *viejos = capturar_cadena(entrada, &cant_viejos);

  // ── JOURNAL ──
  uint32_t id = journal_iniciar_asiento();

  for (int i = 0; i < cant_viejos; i++) {
    journal_op_fat(id, viejos[i], 0);
  }
  journal_op_dir(id, entrada, 0, name, 0, 0);

  journal_commit(id);

  // ── APPLY ──
  liberar_bloques(viejos, cant_viejos);
  acceso_a_bloque();
  fs.directorios[entrada].estado = 0;
  fs.directorios[entrada].nombre[0] = '\0';
  fs.directorios[entrada].tamanio = 0;
  fs.directorios[entrada].bloque_inicial = 0;
  guardar_fat_a_disco();
  guardar_directorio_a_disco();
  sincronizar_volumen();
  journal_applied(id);

  free(viejos);
  log_info_seguro(logger, "## Eliminacion Checkpoint: %s - Tamaño: %d completada",
           name, tamanio);
  return 0;
}

// ═══════════════════════════════════════
// CALLBACKS DE RECUPERACIÓN DEL JOURNAL
// ═══════════════════════════════════════

/**
 * Re-aplica la modificación de una entrada de la FAT durante la recuperación.
 */
void aplicar_op_fat(int entrada, uint32_t valor) {
  acceso_a_bloque();
  log_info_seguro(logger, "## Acceso FAT - Entrada: %d - Valor: 0x%X", entrada, valor);
  fs.fat[entrada] = valor;
}

/**
 * Re-aplica la modificación de una entrada del directorio durante la
 * recuperación. Si el estado es 0, se limpia la entrada completa.
 */
void aplicar_op_dir(int entrada, int estado, const char *nombre,
                    uint32_t tamanio, uint32_t bloque_inicial) {
  acceso_a_bloque();
  fs.directorios[entrada].estado = estado;
  if (estado == 0) {
    fs.directorios[entrada].nombre[0] = '\0';
    fs.directorios[entrada].tamanio = 0;
    fs.directorios[entrada].bloque_inicial = 0;
    return;
  }
  strncpy(fs.directorios[entrada].nombre, nombre, 22);
  fs.directorios[entrada].nombre[22] = '\0';
  fs.directorios[entrada].tamanio = tamanio;
  fs.directorios[entrada].bloque_inicial = bloque_inicial;
}

/**
 * Re-aplica la escritura de un bloque de datos durante la recuperación.
 */
void aplicar_op_write(const char *nombre, int bloque, void *contenido,
                      int bytes) {
  acceso_a_bloque();
  log_info_seguro(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %d", nombre,
           bloque);
  fseek(fs.volumen, offset_bloque(bloque), SEEK_SET);
  fwrite(contenido, 1, bytes, fs.volumen);
}

/**
 * Persiste FAT y directorio al volumen y sincroniza. Se invoca durante la
 * recuperación después de re-aplicar cada asiento, antes de marcarlo
 * APPLIED: la marca nunca queda en disco antes que sus datos.
 */
void aplicar_op_flush(void) {
  guardar_fat_a_disco();
  guardar_directorio_a_disco();
  sincronizar_volumen();
}
