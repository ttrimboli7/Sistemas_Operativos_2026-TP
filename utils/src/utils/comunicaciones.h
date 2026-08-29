#ifndef UTILS_COMUNICACIONES_H_
#define UTILS_COMUNICACIONES_H_

#include <stdint.h>

typedef enum {
    HANDSHAKE_CORE,
    HANDSHAKE_PLANIFICADOR,
    MENSAJE_PRUEBA
} op_code;

typedef struct __attribute__((packed)) {
    op_code codigo_operacion;
    uint32_t size;
} t_header;

int serializar_paquete(op_code codigo_operacion, const void *payload, uint32_t payload_size, void **stream, uint32_t *stream_size);

int deserializar_paquete(const void *stream, uint32_t stream_size, t_header *header, void **payload);

int enviar_mensaje(int socket_fd, op_code codigo_operacion, const void *payload, uint32_t payload_size);

int recibir_mensaje(int socket_fd, t_header *header, void **payload);

int enviar_handshake(int socket_fd, op_code codigo_operacion, const char *nombre_modulo);

int recibir_handshake(int socket_fd, op_code codigo_esperado, char **nombre_modulo);

#endif





