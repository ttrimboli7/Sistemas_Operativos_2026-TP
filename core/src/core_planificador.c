#include "../includes/core_planificador.h"

int conectar_y_handshake_planificador(void)
{
    int socket_planificador =
        crear_conexion_cliente(
            config_core->ip_planificador,
            config_core->puerto_planificador
        );

    if (socket_planificador < 0)
    {
        log_error(
            logger,
            "No se pudo conectar con el Planificador (%s:%s)",
            config_core->ip_planificador,
            config_core->puerto_planificador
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

    enviar_paquete(paquete, socket_planificador);
    liberar_paquete(paquete);

    int cod_op = recibir_operacion(socket_planificador);

    if (cod_op == HANDSHAKE_OK)
    {
        log_info(
            logger,
            "## Conectado a Planificador exitosamente"
        );
        return socket_planificador;
    }
    else
    {
        log_error(
            logger,
            "Handshake rechazado por el Planificador"
        );

        liberar_conexion(socket_planificador);
        return -1;
    }
}