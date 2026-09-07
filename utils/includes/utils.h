#ifndef UTILS_H_
#define UTILS_H_

// ═══════════════════════════════════════
// Bibliotecas del sistema
// ═══════════════════════════════════════

#include <assert.h>
#include <libgen.h>
#include <limits.h>
#include <netdb.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

// ═══════════════════════════════════════
// Bibliotecas commons
// ═══════════════════════════════════════

#include <commons/collections/list.h>
#include <commons/config.h>
#include <commons/error.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/temporal.h>

// ═══════════════════════════════════════
// Operaciones
// ═══════════════════════════════════════

#include "codigo_operacion.h"

// ═══════════════════════════════════════
// Estructuras
// ═══════════════════════════════════════

/**
 * @brief Buffer genérico para datos en memoria.
 *
 * Contiene un puntero a datos crudos y su tamaño.
 * Se usa para construir payloads antes de enviarlos
 * o para almacenar datos recibidos del socket.
 */
typedef struct {
  uint32_t size;
  void *stream;
} t_buffer;

/**
 * @brief Paquete de comunicación entre módulos.
 *
 * Estructura que se serializa y envía por el socket.
 * Protocolo en el cable: [operacion][size][stream].
 */
typedef struct {
  t_operacion operacion;
  t_buffer *buffer;
} t_paquete;

// ═══════════════════════════════════════
// Logs thread-safe
// ═══════════════════════════════════════

extern pthread_mutex_t mutex_log;

void log_info_seguro(t_log *logger, const char *formato, ...);
void log_debug_seguro(t_log *logger, const char *formato, ...);
void log_error_seguro(t_log *logger, const char *formato, ...);
void log_warning_seguro(t_log *logger, const char *formato, ...);

// ═══════════════════════════════════════
// Conexiones (servidor / cliente)
// ═══════════════════════════════════════

int iniciar_servidor(const char *puerto, t_log *logger);
int esperar_cliente(int fd_servidor, t_log *logger);
int crear_conexion(const char *ip, const char *puerto, t_log *logger);
void liberar_conexion(int fd, t_log *logger);

// ═══════════════════════════════════════
// Paquetes (crear, enviar, recibir, liberar)
// ═══════════════════════════════════════

t_paquete *crear_paquete(t_operacion operacion);
void agregar_a_paquete(t_paquete *paquete, void *datos, uint32_t size);
void *extraer_dato(t_paquete *paquete, uint32_t *size_out);
int enviar_paquete(t_paquete *paquete, int fd);
t_paquete *recibir_paquete(int fd);
void eliminar_paquete(t_paquete *paquete);

#endif