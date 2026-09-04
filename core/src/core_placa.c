#include "../includes/core_placa.h"

int conectar_y_handshake_placa(void)
{
    int socket_placa = crear_conexion_cliente(
        config_core->ip_placa,
        config_core->puerto_placa
    );

    if (socket_placa < 0)
    {
        log_error(
            logger,
            "No se pudo conectar con la Placa (%s:%s)",
            config_core->ip_placa,
            config_core->puerto_placa
        );
        return -1;
    }

    t_buffer* buffer = crear_buffer();

    agregar_a_buffer(
        buffer,
        &id_core,
        sizeof(uint32_t)
    );

    t_paquete* paquete =
        crear_paquete_con_codigo_de_operacion(
            HANDSHAKE_CORE,
            buffer
        );

    enviar_paquete(paquete, socket_placa);
    liberar_paquete(paquete);

    int cod_op = recibir_operacion(socket_placa);

    if (cod_op == HANDSHAKE_OK)
    {
        log_info(logger, "## Conectado a Placa exitosamente");
        return socket_placa;
    }

    log_error(logger, "Handshake rechazado por la Placa");
    liberar_conexion(socket_placa);

    return -1;
}