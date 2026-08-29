#include <utils/comunicaciones.h>

#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

int serializar_paquete(
    op_code codigo_operacion,
    const void *payload,
    uint32_t payload_size,
    void **stream,
    uint32_t *stream_size
) {
    t_header header = {
        .codigo_operacion = codigo_operacion,
        .size = payload_size
    };

    *stream_size = sizeof(t_header) + payload_size;

    *stream = malloc(*stream_size);

    if (*stream == NULL) {
        return -1;
    }

    memcpy(*stream, &header, sizeof(t_header));

    if (payload_size > 0) {
        memcpy(
            (char *)*stream + sizeof(t_header),
            payload,
            payload_size
        );
    }

    return 0;
}

int deserializar_paquete(
    const void *stream,
    uint32_t stream_size,
    t_header *header,
    void **payload
) {
    if (stream == NULL || header == NULL || payload == NULL) {
        return -1;
    }

    if (stream_size < sizeof(t_header)) {
        return -1;
    }

    memcpy(header, stream, sizeof(t_header));

    if (stream_size < sizeof(t_header) + header->size) {
        return -1;
    }

    *payload = NULL;

    if (header->size > 0) {
        *payload = malloc(header->size);

        if (*payload == NULL) {
            return -1;
        }

        memcpy(
            *payload,
            (char *)stream + sizeof(t_header),
            header->size
        );
    }

    return 0;
}

int enviar_mensaje(int socket_fd, op_code codigo_operacion, const void *payload, uint32_t payload_size) {
    void *stream = NULL;
    uint32_t stream_size = 0;
    int resultado;

    resultado = serializar_paquete(codigo_operacion, payload, payload_size, &stream, &stream_size);

    if (resultado != 0) {
        return -1;
    }

    if (send(socket_fd, stream, stream_size, 0) < 0) {
        free(stream);
        return -1;
    }

    free(stream);
    return 0;
}

int recibir_mensaje(int socket_fd, t_header *header, void **payload) {
    char buffer_header[sizeof(t_header)];
    int bytes_leidos;

    if (socket_fd < 0 || header == NULL || payload == NULL) {
        return -1;
    }

    bytes_leidos = recv(socket_fd, buffer_header, sizeof(t_header), MSG_WAITALL);

    if (bytes_leidos <= 0) {
        return -1;
    }

    memcpy(header, buffer_header, sizeof(t_header));

    *payload = NULL;

    if (header->size == 0) {
        return 0;
    }

    *payload = malloc(header->size);

    if (*payload == NULL) {
        return -1;
    }

    bytes_leidos = recv(socket_fd, *payload, header->size, MSG_WAITALL);

    if (bytes_leidos <= 0) {
        free(*payload);
        *payload = NULL;
        return -1;
    }

    return 0;
}

int enviar_handshake(int socket_fd, op_code codigo_operacion, const char *nombre_modulo) {
    if (nombre_modulo == NULL) {
        return -1;
    }

    return enviar_mensaje(socket_fd, codigo_operacion, nombre_modulo, strlen(nombre_modulo) + 1);
}

int recibir_handshake(int socket_fd, op_code codigo_esperado, char **nombre_modulo) {
    t_header header;
    void *payload = NULL;

    if (recibir_mensaje(socket_fd, &header, &payload) != 0) {
        return -1;
    }

    if (header.codigo_operacion != codigo_esperado) {
        free(payload);
        return -1;
    }

    *nombre_modulo = payload;
    return 0;
}