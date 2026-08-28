#include <../../utils/include/sockets.h>

// Bibliotecas estándar
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Bibliotecas de Commons
#include <commons/error.h>

// Bibliotecas de sockets
#include <netdb.h>
#include <sys/socket.h>

//  -------------- Funciones de Servidor ---------------

/**
 * Levanta un socket TCP en el puerto dado y queda en listen.
 *
 * @param puerto  Puerto a bindear (ej. "8001").
 * @param logger  Logger de commons; puede usarse en trace. No debe ser NULL si
 * logueás.
 * @return        fd del servidor, o -1 si falla
 * (getaddrinfo/socket/bind/listen).
 * @note          No acepta clientes: eso lo hace esperar_cliente().
 */
int iniciar_servidor(const char *puerto, t_log *logger) {
  struct addrinfo hints, *server_info;
  int fd_servidor;

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;

  if (getaddrinfo(NULL, puerto, &hints, &server_info) != 0) {
    error_show("getaddrinfo() falló");
    return -1;
  }

  fd_servidor = socket(server_info->ai_family, server_info->ai_socktype,
                       server_info->ai_protocol);
  if (fd_servidor == -1) {
    error_show("socket() falló");
    freeaddrinfo(server_info);
    return -1;
  }

  // Reusar puerto al reiniciar el proceso (evita TIME_WAIT / "Address already
  // in use")
  int reuse = 1;
  setsockopt(fd_servidor, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

  if (bind(fd_servidor, server_info->ai_addr, server_info->ai_addrlen) == -1) {
    error_show("bind() falló");
    close(fd_servidor);
    freeaddrinfo(server_info);
    return -1;
  }

  freeaddrinfo(server_info);

  if (listen(fd_servidor, SOMAXCONN) == -1) {
    error_show("listen() falló");
    close(fd_servidor);
    return -1;
  }

  log_trace(logger, "Listo para escuchar a mi cliente");

  return fd_servidor;
}

/**
 * Bloquea hasta que un cliente se conecta.
 *
 * @param fd_servidor File descriptor devuelto por iniciar_servidor().
 * @param logger Logger para el evento de conexión.
 * @return fd del cliente, o -1 si accept falla.
 * @note El caller cierra ese fd con liberar_conexion().
 */
int esperar_cliente(int fd_servidor, t_log *logger) {
  int fd_cliente = accept(fd_servidor, NULL, NULL);
  if (fd_cliente == -1) {
    error_show("accept() falló");
    return -1;
  }
  log_info(logger, "¡Se conectó un cliente!");
  return fd_cliente;
}

/**
 * Cliente: abre conexión TCP hacia IP y el Puerto.
 *
 * @param ip      IP o hostname del servidor (ej. "127.0.0.1").
 * @param puerto  Puerto del servidor (ej. "8001").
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

  log_info(logger, "¡Conexión creada!");
  freeaddrinfo(server_info);
  return fd_cliente;
}

/**
 * Cierra un socket.
 *
 * @param fd      File descriptor a cerrar.
 * @param logger  Logger (trace al cerrar).
 * @note          No libera paquetes ni buffers; solo close(fd).
 */
void liberar_conexion(int fd, t_log *logger) {
  close(fd);
  log_trace(logger, "¡Conexión cerrada!");
}

//  -------------- Funciones de Paquete ----------------

/**
 * Lee el primer int del stream: código de operación.
 * Protocolo: [operation][size][payload]
 *
 * @param fd_cliente  Socket desde el que se lee.
 * @return            Código de operación, o -1 si desconexión/error de recv.
 * @note              No cierra el fd; el caller decide.
 */
int recibir_operacion(int fd_cliente) {
  int operacion;

  if (recv(fd_cliente, &operacion, sizeof(int), MSG_WAITALL) <= 0) {
    return -1;
  }

  return operacion;
}

/**
 * Lee [size][payload] del socket (sin la operación).
 *
 * @param size        Cantidad de bytes del payload leídos de la red.
 * @param fd_cliente  Socket desde el que se lee.
 * @return            Puntero al payload (malloc), o NULL si size<=0, error o
 * desconexión.
 * @note              Caller debe free() del puntero si no es NULL.
 * @note              size==0 => sin payload => NULL (no es un string vacío
 * usable).
 */
void *recibir_buffer(int *size, int fd_cliente) {
  void *buffer;

  if (recv(fd_cliente, size, sizeof(int), MSG_WAITALL) <= 0) {
    return NULL;
  }

  if (*size <= 0) {
    return NULL;
  }

  buffer = malloc(*size);
  if (!buffer) {
    return NULL;
  }
  if (recv(fd_cliente, buffer, *size, MSG_WAITALL) <= 0) {
    free(buffer);
    return NULL;
  }

  return buffer;
}

/**
 * Arma un t_paquete leyendo [operation][size][payload].
 *
 * @param fd_conexion  Socket desde el que se lee el paquete completo.
 * @return             Paquete en heap, o NULL si falla.
 * @note               Payload vacío: buffer->size==0 y buffer->stream==NULL es
 * válido.
 * @note               Caller debe liberar con eliminar_paquete().
 */
t_paquete *recibir_paquete(int fd_conexion) {
  t_paquete *paquete = malloc(sizeof(t_paquete));
  if (!paquete) {
    return NULL;
  }

  paquete->operacion = recibir_operacion(fd_conexion);
  if (paquete->operacion == -1) {
    free(paquete);
    return NULL;
  }

  paquete->buffer = malloc(sizeof(t_buffer));
  if (!paquete->buffer) {
    free(paquete);
    return NULL;
  }

  paquete->buffer->size = 0;
  paquete->buffer->stream = NULL;
  paquete->buffer->stream = recibir_buffer(&paquete->buffer->size, fd_conexion);
  if (paquete->buffer->size > 0 && paquete->buffer->stream == NULL) {
    free(paquete->buffer);
    free(paquete);
    return NULL;
  }

  return paquete;
}

/**
 * Libera la memoria de un paquete y todo su contenido.
 *
 * @param paquete  Paquete a liberar. Si es NULL, no hace nada (no-op).
 * @note           Seguro llamar多次 con el mismo puntero no; solo una vez.
 * @note           Libera buffer->stream, buffer y paquete en ese orden.
 */
void eliminar_paquete(t_paquete *paquete) {
  if (!paquete) {
    return;
  }
  if (paquete->buffer) {
    free(paquete->buffer->stream);
    free(paquete->buffer);
  }
  free(paquete);
}

/**
 * Carga (o reemplaza) el payload de un paquete.
 *
 * @param paquete  Paquete ya creado con crear_paquete().
 * @param datos    Puntero a los datos a copiar al buffer.
 * @param size     Cantidad de bytes a copiar. 0 => sin payload.
 * @note           Si el buffer ya tenía datos, los libera antes de cargar.
 * @note           No valida que paquete o paquete->buffer no sean NULL.
 */
void cargar_buffer(t_paquete *paquete, void *datos, int size) {
  if (paquete->buffer->stream) {
    free(paquete->buffer->stream);
  }

  paquete->buffer->size = size;
  paquete->buffer->stream = NULL;

  if (size > 0) {
    paquete->buffer->stream = malloc(size);
    memcpy(paquete->buffer->stream, datos, size);
  }
}

/**
 * Envía un paquete completo por el socket.
 * Protocolo: [operation][size][payload]
 *
 * @param paquete    Paquete con operación y buffer ya cargados.
 * @param fd_cliente Socket destino.
 * @return           0 si envió OK, -1 si falla algún send o paquete inválido.
 * @note             Envía en 3 sends separados (op, size, payload).
 * @note             No libera el paquete; caller debe usar eliminar_paquete().
 */
int enviar_paquete(t_paquete *paquete, int fd_cliente) {
  if (!paquete || !paquete->buffer) {
    return -1;
  }

  if (send(fd_cliente, &(paquete->operacion), sizeof(int), 0) <= 0) {
    return -1;
  }
  if (send(fd_cliente, &(paquete->buffer->size), sizeof(int), 0) <= 0) {
    return -1;
  }
  if (paquete->buffer->size > 0) {
    if (!paquete->buffer->stream) {
      return -1;
    }
    if (send(fd_cliente, paquete->buffer->stream, paquete->buffer->size, 0) <=
        0) {
      return -1;
    }
  }
  return 0;
}

/**
 * Crea un paquete vacío con la operación indicada.
 *
 * @param operacion  Código de operación del mensaje (ej. MENSAJE).
 * @return           Paquete en heap con buffer vacío (size=0, stream=NULL).
 * @note             Luego se debe usar cargar_buffer() para asignar payload
 *                   y enviar_paquete() para transmitirlo.
 * @note             Caller debe liberar con eliminar_paquete().
 */
t_paquete *crear_paquete(int operacion) {
  t_paquete *paquete = malloc(sizeof(t_paquete));

  paquete->operacion = operacion;
  paquete->buffer = malloc(sizeof(t_buffer));
  paquete->buffer->size = 0;
  paquete->buffer->stream = NULL;

  return paquete;
}