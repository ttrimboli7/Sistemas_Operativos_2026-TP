#include "journal.h"
#include "globalStorage.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef enum { MOD_FAT, MOD_DIR, MOD_WRITE } t_tipo_mod;

typedef struct {
  t_tipo_mod tipo;
  int entrada;
  uint32_t valor;
  int estado;
  char nombre[23];
  uint32_t tamanio;
  uint32_t bloque_inicial;
  int bloque;
  int bytes;
  void *contenido;
} t_modificacion;

static FILE *journal;
static char *journal_ruta;
static uint32_t proximo_id;
static int retardo_commit_ms;
static int sincronizar_aplicacion;

/**
 * Escribe una línea en el journal. Si sincronizar es 1, fuerza fflush + fsync
 * para que la línea quede efectivamente en disco.
 */
static void journal_escribir(int sincronizar, const char *formato, ...) {
  va_list args;
  va_start(args, formato);
  vfprintf(journal, formato, args);
  va_end(args);

  if (sincronizar) {
    fflush(journal);
    fsync(fileno(journal));
  }
}

/**
 * Agrega una modificación al arreglo del asiento en curso.
 */
static t_modificacion *agregar_modificacion(t_modificacion **mods, int *cant,
                                            int *capacidad) {
  if (*cant == *capacidad) {
    *capacidad = *capacidad == 0 ? 8 : *capacidad * 2;
    *mods = realloc(*mods, *capacidad * sizeof(t_modificacion));
  }
  t_modificacion *m = &(*mods)[*cant];
  (*cant)++;
  m->contenido = NULL;
  m->nombre[0] = '\0';
  return m;
}

/**
 * Decodifica un string hexadecimal a bytes.
 */
static void *hex_a_bytes(const char *hex, int bytes) {
  uint8_t *datos = malloc(bytes);
  for (int i = 0; i < bytes; i++) {
    unsigned int byte;
    sscanf(hex + 2 * i, "%2x", &byte);
    datos[i] = (uint8_t)byte;
  }
  return datos;
}

/**
 * Re-aplica (o descarta) un asiento leído del journal durante la recuperación.
 * Un asiento con commit y sin applied se re-aplica completo (las modificaciones
 * guardan valores absolutos, por lo que la re-aplicación es idempotente); los
 * demás casos se descartan.
 */
static void resolver_asiento(uint32_t id, t_modificacion *mods, int cant,
                             int commit, int applied, t_fn_rec_fat fn_fat,
                             t_fn_rec_dir fn_dir, t_fn_rec_write fn_write,
                             t_fn_rec_flush fn_flush) {
  if (commit && !applied) {
    for (int i = 0; i < cant; i++) {
      t_modificacion *m = &mods[i];
      switch (m->tipo) {
      case MOD_FAT:
        fn_fat(m->entrada, m->valor);
        break;
      case MOD_DIR:
        fn_dir(m->entrada, m->estado, m->nombre, m->tamanio,
               m->bloque_inicial);
        break;
      case MOD_WRITE:
        fn_write(m->nombre, m->bloque, m->contenido, m->bytes);
        break;
      }
    }
    fn_flush();
    journal_escribir(sincronizar_aplicacion, "RECORD_APPLIED: %u\n", id);
    log_info_seguro(logger, "## Recuperación - Asiento: %u - APLICADO", id);
  } else {
    log_info_seguro(logger, "## Recuperación - Asiento: %u - DESCARTADO", id);
  }

  for (int i = 0; i < cant; i++) {
    free(mods[i].contenido);
  }
  free(mods);
}

/**
 * Abre (o crea) el journal.txt en modo append+lectura y guarda los parámetros
 * de configuración. Debe llamarse antes de journal_recuperar().
 */
void journal_iniciar(const char *path_storage, int retardo_commit,
                     int sincronizar) {
  journal_ruta = string_from_format("%s/journal.txt", path_storage);
  retardo_commit_ms = retardo_commit;
  sincronizar_aplicacion = sincronizar;
  proximo_id = 1;

  journal = fopen(journal_ruta, "a+");
  if (journal == NULL) {
    error_show("No se pudo abrir %s", journal_ruta);
    exit(EXIT_FAILURE);
  }

  // Si una caída (kill -9) dejó la última línea cortada, se cierra con un
  // salto de línea para que lo próximo que se escriba empiece en una línea nueva
  fseek(journal, 0, SEEK_END);
  long largo = ftell(journal);
  if (largo > 0) {
    fseek(journal, largo - 1, SEEK_SET);
    int ultimo = fgetc(journal);
    fseek(journal, 0, SEEK_END);
    if (ultimo != '\n') {
      journal_escribir(1, "\n");
    }
  }
}

/**
 * Recorre el journal completo en orden cronológico y resuelve cada asiento:
 *   - sin marca commit            -> DESCARTADO
 *   - con commit y con applied    -> DESCARTADO
 *   - con commit y sin applied    -> se re-aplica y se marca applied
 * Al terminar deja el próximo id como el máximo visto + 1.
 */
void journal_recuperar(t_fn_rec_fat fn_fat, t_fn_rec_dir fn_dir,
                       t_fn_rec_write fn_write, t_fn_rec_flush fn_flush) {
  // Handle de lectura separado: los asientos re-aplicados se marcan en el
  // handle de escritura y no deben interferir con el parseo.
  FILE *lectura = fopen(journal_ruta, "r");
  if (lectura == NULL) {
    return;
  }

  char *linea = NULL;
  size_t capacidad = 0;

  uint32_t id_actual = 0;
  int en_asiento = 0;
  int commit = 0, applied = 0;
  t_modificacion *mods = NULL;
  int cant_mods = 0, cap_mods = 0;

  while (getline(&linea, &capacidad, lectura) != -1) {
    uint32_t id;

    if (sscanf(linea, "RECORD_STARTED: %u", &id) == 1) {
      if (en_asiento) {
        resolver_asiento(id_actual, mods, cant_mods, commit, applied, fn_fat,
                         fn_dir, fn_write, fn_flush);
        mods = NULL;
        cant_mods = 0;
        cap_mods = 0;
      }
      id_actual = id;
      en_asiento = 1;
      commit = 0;
      applied = 0;
      if (id >= proximo_id) {
        proximo_id = id + 1;
      }

    } else if (!en_asiento) {
      continue;

    } else if (strncmp(linea, "OP_FAT:", 7) == 0) {
      t_modificacion *m = agregar_modificacion(&mods, &cant_mods, &cap_mods);
      m->tipo = MOD_FAT;
      sscanf(linea + 7, "%x|%x", (unsigned int *)&m->entrada, &m->valor);

    } else if (strncmp(linea, "OP_DIR:", 7) == 0) {
      t_modificacion *m = agregar_modificacion(&mods, &cant_mods, &cap_mods);
      m->tipo = MOD_DIR;
      sscanf(linea + 7, "%d|%d|%22[^|]|%u|%x", &m->entrada, &m->estado,
             m->nombre, &m->tamanio, &m->bloque_inicial);

    } else if (strncmp(linea, "OP_WRITE:", 9) == 0) {
      t_modificacion *m = agregar_modificacion(&mods, &cant_mods, &cap_mods);
      m->tipo = MOD_WRITE;
      sscanf(linea + 9, "%22[^|]|%x|%d", m->nombre, (unsigned int *)&m->bloque, &m->bytes);
      char *hex = strrchr(linea, '|');
      if (hex != NULL) {
        m->contenido = hex_a_bytes(hex + 1, m->bytes);
      }

    } else if (sscanf(linea, "RECORD_COMMITED: %u", &id) == 1) {
      // La marca solo cuenta si es del asiento que se está leyendo
      if (id == id_actual) commit = 1;

    } else if (sscanf(linea, "RECORD_APPLIED: %u", &id) == 1) {
      if (id == id_actual) applied = 1;
    }
  }

  if (en_asiento) {
    resolver_asiento(id_actual, mods, cant_mods, commit, applied, fn_fat,
                     fn_dir, fn_write, fn_flush);
  }

  free(linea);
  fclose(lectura);
}

/**
 * Abre un asiento nuevo: escribe RECORD_STARTED y devuelve su id único.
 */
uint32_t journal_iniciar_asiento(void) {
  uint32_t id = proximo_id++;
  journal_escribir(1, "RECORD_STARTED: %u\n", id);
  log_info_seguro(logger, "## Asiento iniciado: %u", id);
  return id;
}

/**
 * Registra la modificación de una entrada del directorio.
 */
void journal_op_dir(uint32_t id, int entrada, int estado, const char *nombre,
                    uint32_t tamanio, uint32_t bloque_inicial) {
  // Los punteros a bloque se representan en hexadecimal
  journal_escribir(1, "OP_DIR: %d|%d|%s|%u|0x%08X\n", entrada, estado,
                   nombre != NULL ? nombre : "", tamanio, bloque_inicial);
  log_info_seguro(logger, "## Asiento: %u - Modificacion: OP_DIR: %d|%d|%s|%u|0x%08X", id,
           entrada, estado, nombre != NULL ? nombre : "", tamanio,
           bloque_inicial);
}

/**
 * Registra la modificación de una entrada de la FAT.
 */
void journal_op_fat(uint32_t id, int entrada, uint32_t valor) {
  journal_escribir(1, "OP_FAT: 0x%08X|0x%08X\n", entrada, valor);
  log_info_seguro(logger, "## Asiento: %u - Modificacion: OP_FAT: 0x%08X|0x%08X", id, entrada,
           valor);
}

/**
 * Registra la escritura de un bloque de datos. El contenido se guarda
 * hexadecimado porque el journal es un archivo de texto.
 */
void journal_op_write(uint32_t id, const char *nombre, int bloque,
                      const void *contenido, int bytes) {
  char *hex = malloc(bytes * 2 + 1);
  for (int i = 0; i < bytes; i++) {
    sprintf(hex + i * 2, "%02X", ((const uint8_t *)contenido)[i]);
  }
  journal_escribir(1, "OP_WRITE: %s|0x%08X|%d|%s\n", nombre != NULL ? nombre : "",
                   bloque, bytes, hex);
  log_info_seguro(logger, "## Asiento: %u - Modificacion: OP_WRITE: %s|0x%08X|%d", id,
           nombre != NULL ? nombre : "", bloque, bytes);
  free(hex);
}

/**
 * Espera RETARDO_COMMIT y marca el asiento como COMMITED. La escritura del
 * asiento completo queda garantizada en disco (fflush + fsync) antes de
 * continuar con la aplicación en el filesystem.
 */
void journal_commit(uint32_t id) {
  usleep(retardo_commit_ms * 1000);
  journal_escribir(1, "RECORD_COMMITED: %u\n", id);
  log_info_seguro(logger, "## Nueva marca en asiento: %u: - [COMMIT]", id);
}

/**
 * Marca el asiento como APPLIED una vez aplicado en el filesystem.
 * El fflush/fsync de este paso es configurable (SINCRONIZAR_APLICACION).
 */
void journal_applied(uint32_t id) {
  journal_escribir(sincronizar_aplicacion, "RECORD_APPLIED: %u\n", id);
  log_info_seguro(logger, "## Nueva marca en asiento: %u: - [APPLIED]", id);
}
