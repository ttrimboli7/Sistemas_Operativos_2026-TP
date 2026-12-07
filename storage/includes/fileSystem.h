#ifndef FILE_SYSTEM_H_
#define FILE_SYSTEM_H_

#include "configStorage.h"
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

typedef struct {
  char firma[11];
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
  FILE *volumen;
  uint32_t retardo_acceso_bloque;
  int sincronizar_aplicacion;
} t_filesystem;

int bloques_fat(void);
int primer_bloque_datos(void);
int offset_bloque(int nro_bloque);

void acceso_a_bloque(void);
int bloque_fat_de_entrada(int entrada);

void iniciar_filesystem(t_storage_config *config);
void formatear_volumen(char *ruta, t_storage_config *config);
void leer_volumen(char *ruta, t_storage_config *config);
int buscar_entrada_libre();
int *capturar_cadena(int entrada, int *cant);
int *buscar_bloques_libres(int data_size, int *liberados, int cant_liberados);
void escribir_bloques(char *name, void *data, int data_size, int *bloques,
                      int cant_bloques);
void actualizar_fat(int *bloques, int cant_bloques);
void actualizar_directorio(int entrada, char *nombre, int tamanio,
                           int bloque_inicial);
void liberar_bloques(int *bloques, int cant);
void guardar_fat_a_disco();
void guardar_directorio_a_disco();
void sincronizar_volumen();
int buscar_checkpoint(char *name);
int guardar_checkpoint(char *name, void *data, int data_size);

void *leer_checkpoint(char *name, int *data_size);
int eliminar_checkpoint(char *name);

// Callbacks de aplicación usados por la recuperación del journal.
void aplicar_op_fat(int entrada, uint32_t valor);
void aplicar_op_dir(int entrada, int estado, const char *nombre,
                    uint32_t tamanio, uint32_t bloque_inicial);
void aplicar_op_write(const char *nombre, int bloque, void *contenido,
                      int bytes);
void aplicar_op_flush(void);

#endif