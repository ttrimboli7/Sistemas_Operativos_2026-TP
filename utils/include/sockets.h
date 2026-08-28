#ifndef UTILS_SOCKETS_H_
#define UTILS_SOCKETS_H_

// Bibliotecas de Commons
#include "codOperacion.h"
#include <commons/log.h>

typedef struct buffer {
  int size;
  void *stream;
} t_buffer;

typedef struct paquete {
  cod_operacion operacion;
  t_buffer *buffer;
} t_paquete;

int iniciar_servidor(const char *puerto, t_log *logger);
int esperar_cliente(int fd_servidor, t_log *logger);
int crear_conexion(const char *ip, const char *puerto, t_log *logger);
void liberar_conexion(int fd, t_log *logger);
int recibir_operacion(int fd_cliente);
void *recibir_buffer(int *size, int fd_cliente);
t_paquete *recibir_paquete(int fd_conexion);
void cargar_buffer(t_paquete *paquete, void *datos, int size);
void eliminar_paquete(t_paquete *paquete);
int enviar_paquete(t_paquete *paquete, int fd_cliente);
t_paquete *crear_paquete(int operacion);

#endif