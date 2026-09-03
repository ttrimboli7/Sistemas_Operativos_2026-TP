#include <../includes/mainPlaca>

int main(int argc, char* argv[]) {
    if (argc != 2)
    {
        fprintf(stderr, "Uso: %s [archivo_config] \n", argv[0]);
        return 1;
    }
    archivo_config = argv[1];

    iniciar_placa(archivo_config);

    puerto_escucha_fd = iniciar_servidor(PUERTO_ESCUCHA, placa_logger);
    pthread_t hilo_conexiones;
    pthread_create(&hilo_conexiones, NULL, gestionar_conexiones, NULL);
    pthread_detach(hilo_conexiones);

    liberar_recursos();
    return 0;
}

void* gestionar_conexiones(void* _) {
    while (1)
    {
        int nuevo_cliente_fd = esperar_cliente(puerto_escucha_fd, placa_logger);
        if (nuevo_cliente_fd < 0)
        {
            log_error_seguro(placa_logger, "Error al aceptar un cliente");
            continue;
        }
        
        int cod_op = recibir_operacion(nuevo_cliente_fd);

        if(cod_op == HANDSHAKE_CORE) { // CORE
            log_info_seguro(placa_ĺogger, "## Módulo: CORE - conectado");
            t_buffer* buffer = recibir_buffer(nuevo_cliente_fd);
            if(buffer == NULL) {
                log_error_seguro(placa_logger, "Error al extraer buffer de CORE");
                close(nuevo_cliente_fd);
                pthread_exit(NULL);
            }
            char* mensaje_core = extraer_string(buffer);
            liberar_buffer(buffer);

            t_core* nuevo_core = malloc(sizeof(t_core));
            nuevo_core->socket = nuevo_cliente_fd;
            nuevo_core->mensaje = mensaje_core;
            pthread_t hilo_core;
            pthread_create(&hilo_core, NULL, gestionar_core, nuevo_core);

        } if else
        {
            log_info_seguro(placa_ĺogger, "## Módulo: PLANIFICADOR - conectado");
        }
    }
}

void liberar_recursos() {
    log_destroy(placa_logger);
    config_destroy(placa_config);
    close(puerto_escucha_fd);
}