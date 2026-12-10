#include "utils.h"

// ═══════════════════════════════════════
// LOGS THREAD-SAFE
// ═══════════════════════════════════════

pthread_mutex_t mutex_log = PTHREAD_MUTEX_INITIALIZER;

/**
 * @brief Función auxiliar para formatear y loguear con mutex.
 */
static void log_formateado_seguro(void (*log_func)(t_log *, const char *, ...),
                                  t_log *logger, const char *formato,
                                  va_list args) {
  char buffer[1024];
  vsnprintf(buffer, sizeof(buffer), formato, args);
  log_func(logger, "%s", buffer);
}

/**
 * @brief Loguea un mensaje de nivel INFO de forma thread-safe.
 *
 * @param logger   Logger de commons.
 * @param formato  Formato estilo printf.
 */
void log_info_seguro(t_log *logger, const char *formato, ...) {
  pthread_mutex_lock(&mutex_log);
  va_list args;
  va_start(args, formato);
  log_formateado_seguro(log_info, logger, formato, args);
  va_end(args);
  pthread_mutex_unlock(&mutex_log);
}

/**
 * @brief Loguea un mensaje de nivel DEBUG de forma thread-safe.
 */
void log_debug_seguro(t_log *logger, const char *formato, ...) {
  pthread_mutex_lock(&mutex_log);
  va_list args;
  va_start(args, formato);
  log_formateado_seguro(log_debug, logger, formato, args);
  va_end(args);
  pthread_mutex_unlock(&mutex_log);
}

/**
 * @brief Loguea un mensaje de nivel WARNING de forma thread-safe.
 */
void log_warning_seguro(t_log *logger, const char *formato, ...) {
  pthread_mutex_lock(&mutex_log);
  va_list args;
  va_start(args, formato);
  log_formateado_seguro(log_warning, logger, formato, args);
  va_end(args);
  pthread_mutex_unlock(&mutex_log);
}

/**
 * @brief Loguea un mensaje de nivel ERROR de forma thread-safe.
 */
void log_error_seguro(t_log *logger, const char *formato, ...) {
  pthread_mutex_lock(&mutex_log);
  va_list args;
  va_start(args, formato);
  log_formateado_seguro(log_error, logger, formato, args);
  va_end(args);
  pthread_mutex_unlock(&mutex_log);
}

// ═══════════════════════════════════════
// FUNCIONES DE CONEXIÓN
// ═══════════════════════════════════════

/**
 * @brief Levanta un socket TCP en el puerto dado y queda en listen.
 *
 * @param puerto  Puerto a bindear (ej. "8001").
 * @param logger  Logger de commons.
 * @return        fd del servidor, o -1 si falla.
 */
int iniciar_servidor(const char *puerto, t_log *logger) {
  struct addrinfo hints, *servinfo;
  int fd_servidor;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;

  if (getaddrinfo(NULL, puerto, &hints, &servinfo) != 0) {
    error_show("getaddrinfo() falló");
    return -1;
  }

  fd_servidor =
      socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
  if (fd_servidor == -1) {
    error_show("socket() falló");
    freeaddrinfo(servinfo);
    return -1;
  }

  int reuse = 1;
  setsockopt(fd_servidor, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

  if (bind(fd_servidor, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
    error_show("bind() falló");
    close(fd_servidor);
    freeaddrinfo(servinfo);
    return -1;
  }

  freeaddrinfo(servinfo);

  if (listen(fd_servidor, SOMAXCONN) == -1) {
    error_show("listen() falló");
    close(fd_servidor);
    return -1;
  }

  log_trace(logger, "Listo para escuchar a mi cliente");
  return fd_servidor;
}

/**
 * @brief Bloquea hasta que un cliente se conecta.
 *
 * @param fd_servidor  fd devuelto por iniciar_servidor().
 * @param logger       Logger para el evento de conexión.
 * @return             fd del cliente, o -1 si accept falla.
 */
int esperar_cliente(int fd_servidor, t_log *logger) {
  int fd_cliente = accept(fd_servidor, NULL, NULL);
  if (fd_cliente == -1) {
    error_show("accept() falló");
    return -1;
  }
  log_debug_seguro(logger, "¡Se conectó un cliente!");
  return fd_cliente;
}

/**
 * @brief Cliente: abre conexión TCP hacia IP y puerto.
 *
 * @param ip      IP o hostname del servidor.
 * @param puerto  Puerto del servidor.
 * @param logger  Logger para el evento de conexión.
 * @return        fd de la conexión, o -1 si falla.
 */
int crear_conexion(const char *ip, const char *puerto, t_log *logger) {
  struct addrinfo hints, *server_info;
  int fd_cliente;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;

  if (getaddrinfo(ip, puerto, &hints, &server_info) != 0) {
    error_show("getaddrinfo() falló");
    return -1;
  }

  fd_cliente = socket(server_info->ai_family, server_info->ai_socktype,
                      server_info->ai_protocol);
  if (fd_cliente == -1) {
    error_show("socket() falló");
    freeaddrinfo(server_info);
    return -1;
  }

  if (connect(fd_cliente, server_info->ai_addr, server_info->ai_addrlen) ==
      -1) {
    error_show("connect() falló");
    close(fd_cliente);
    freeaddrinfo(server_info);
    return -1;
  }

  log_debug_seguro(logger, "¡Conexión creada!");
  freeaddrinfo(server_info);
  return fd_cliente;
}

/**
 * @brief Cierra un socket.
 *
 * @param fd      File descriptor a cerrar.
 * @param logger  Logger (trace al cerrar).
 */
void liberar_conexion(int fd, t_log *logger) {
  close(fd);
  log_trace(logger, "¡Conexión cerrada!");
}

// ═══════════════════════════════════════
// FUNCIONES INTERNAS DE BUFFER
// ═══════════════════════════════════════

/**
 * WARNING: No usar fuera
 */
static t_buffer *crear_buffer(void) {
  t_buffer *buffer = malloc(sizeof(t_buffer));
  buffer->size = 0;
  buffer->stream = NULL;
  return buffer;
}

/**
 * WARNING: No usar fuera
 */
static void liberar_buffer(t_buffer *buffer) {
  if (buffer->stream != NULL) {
    free(buffer->stream);
  }
  free(buffer);
}

/**
 * WARNING: No usar fuera
 */
static void *recibir_buffer(uint32_t *size, int fd) {
  void *buffer;

  if (recv(fd, size, sizeof(uint32_t), MSG_WAITALL) <= 0) {
    return NULL;
  }

  if (*size <= 0) {
    return NULL;
  }

  buffer = malloc(*size);
  if (!buffer) {
    return NULL;
  }

  if (recv(fd, buffer, *size, MSG_WAITALL) <= 0) {
    free(buffer);
    return NULL;
  }

  return buffer;
}

/**
 * WARNING: No usar fuera
 */
static int enviar_todos(int fd, const void *datos, int total) {
  int enviados = 0;
  while (enviados < total) {
    // MSG_NOSIGNAL: si el otro extremo se cayó (ej. un Core finalizado en medio
    // de la prueba) send devuelve error en vez de matar al proceso con SIGPIPE
    int r = send(fd, (char *)datos + enviados, total - enviados, MSG_NOSIGNAL);
    if (r <= 0) {
      return -1;
    }
    enviados += r;
  }
  return 0;
}

// ═══════════════════════════════════════
// FUNCIONES DE PAQUETE
// ═══════════════════════════════════════

/**
 * @brief Crea un paquete vacío con la operación indicada.
 *
 * @param operacion  Código de operación (t_paquete).
 * @return           Paquete en heap con buffer vacío.
 * @note             Caller debe usar agregar_a_paquete(),
 *                   enviar_paquete() y eliminar_paquete().
 */
t_paquete *crear_paquete(t_operacion operacion) {
  t_paquete *paquete = malloc(sizeof(t_paquete));
  paquete->operacion = operacion;
  paquete->buffer = crear_buffer();
  return paquete;
}

/**
 * @brief Agrega datos al payload del paquete.
 * Formato interno: [tamaño_del_dato][datos].
 *
 * @param paquete  Paquete destino.
 * @param datos    Puntero a los datos a copiar.
 * @param size     Cantidad de bytes.
 */
void agregar_a_paquete(t_paquete *paquete, void *datos, uint32_t size) {
  t_buffer *buffer = paquete->buffer;
  buffer->stream =
      realloc(buffer->stream, buffer->size + sizeof(uint32_t) + size);
  memcpy(buffer->stream + buffer->size, &size, sizeof(uint32_t));
  memcpy(buffer->stream + buffer->size + sizeof(uint32_t), datos, size);
  buffer->size += sizeof(uint32_t) + size;
}

/**
 * @brief Extrae el siguiente dato del buffer del paquete.
 * Lee automáticamente [size][dato] y avanza el buffer.
 *
 * @param paquete   Paquete con buffer a extraer.
 * @param size_out  out: tamaño del dato extraído.
 * @return          Puntero al dato (malloc), o NULL si no hay más datos.
 * @note            Caller debe hacer free() del puntero devuelto.
 */
void *extraer_dato(t_paquete *paquete, uint32_t *size_out) {
  t_buffer *buffer = paquete->buffer;

  if (!buffer->stream || buffer->size < sizeof(uint32_t)) {
    return NULL;
  }

  uint32_t size_dato;
  memcpy(&size_dato, buffer->stream, sizeof(uint32_t));

  if (buffer->size < sizeof(uint32_t) + size_dato) {
    return NULL;
  }

  void *dato = malloc(size_dato);
  memcpy(dato, buffer->stream + sizeof(uint32_t), size_dato);

  uint32_t nuevo_size = buffer->size - sizeof(uint32_t) - size_dato;
  if (!nuevo_size) {

    free(buffer->stream);

    buffer->stream = NULL;
    buffer->size = 0;

  } else {

    void *nuevo_stream = malloc(nuevo_size);

    memcpy(nuevo_stream, buffer->stream + sizeof(uint32_t) + size_dato,
           nuevo_size);

    free(buffer->stream);

    buffer->stream = nuevo_stream;
    buffer->size = nuevo_size;
  }

  *size_out = size_dato;

  return dato;
}

/**
 * @brief Envía un paquete completo por el socket.
 * Serializa todo en un solo buffer y hace un solo send.
 * Protocolo: [operacion][size][payload].
 *
 * @param paquete     Paquete con operación y buffer cargados.
 * @param fd_cliente  Socket destino.
 * @return            0 si OK, -1 si falla.
 */
int enviar_paquete(t_paquete *paquete, int fd) {
  if (!paquete || !paquete->buffer) {
    return -1;
  }
  uint32_t payload_size = paquete->buffer->size;
  int total = sizeof(uint32_t) + sizeof(uint32_t) + payload_size;

  void *buffer = malloc(total);
  if (!buffer) {
    return -1;
  }

  int offset = 0;

  memcpy(buffer + offset, &(paquete->operacion), sizeof(uint32_t));
  offset += sizeof(uint32_t);

  memcpy(buffer + offset, &(paquete->buffer->size), sizeof(uint32_t));
  offset += sizeof(uint32_t);

  if (payload_size > 0) {
    if (!paquete->buffer->stream) {
      free(buffer);
      return -1;
    }

    memcpy(buffer + offset, paquete->buffer->stream, payload_size);
  }

  int resultado = enviar_todos(fd, buffer, total);
  free(buffer);

  return resultado;
}

/**
 * @brief Recibe un paquete completo del socket: [operacion][size][payload].
 *
 * @param fd  Socket desde el que se lee.
 * @return    Paquete en heap, o NULL si falla.
 */
t_paquete *recibir_paquete(int fd) {
  t_paquete *paquete = malloc(sizeof(t_paquete));
  if (!paquete) {
    return NULL;
  }

  if (recv(fd, &(paquete->operacion), sizeof(uint32_t), MSG_WAITALL) <= 0) {
    free(paquete);
    return NULL;
  }

  paquete->buffer = crear_buffer();
  paquete->buffer->stream = recibir_buffer(&paquete->buffer->size, fd);

  if (paquete->buffer->size > 0 && paquete->buffer->stream == NULL) {
    free(paquete->buffer);
    free(paquete);
    return NULL;
  }

  return paquete;
}

/**
 * @brief Libera un paquete y todo su contenido.
 *
 * @param paquete  Paquete a liberar. NULL es seguro (no-op).
 */
void eliminar_paquete(t_paquete *paquete) {
  if (!paquete)
    return;
  if (paquete->buffer) {
    liberar_buffer(paquete->buffer);
  }
  free(paquete);
}