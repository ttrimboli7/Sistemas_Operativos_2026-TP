#include "../includes/mainPlanificador.h"

int main(int argc, char* argv[]){

    iniciar_planificador();
    conectar_placa();
    conectar_storage();

    servidor_fd = iniciar_servidor(PUERTO_ESCUCHA, logger_planificador);

    pthread_t hilo_conexiones;

    pthread_create(&hilo_conexiones, NULL, gestionar_conexiones, NULL);

    pthread_join(hilo_conexiones, NULL);

    return 0;
}

void* gestionar_conexiones(void* _){

    while(1){

        int cliente_fd = esperar_cliente(servidor_fd, logger_planificador);

        // log_info_seguro(logger_planificador, "Cliente conectado");

        int cod_op = recibir_operacion(cliente_fd);

        if(cod_op == ENVIAR_ID_CORE){

            t_buffer* buffer = recibir_buffer(cliente_fd);

            char* id_core = extraer_string(buffer);

            liberar_buffer(buffer);

            t_core* nuevo_core = malloc(sizeof(t_core));

            nuevo_core -> socket = cliente_fd;

            nuevo_core -> id_core = id_core;

            pthread_t hilo_core;

            pthread_create(&hilo_core, NULL, atender_core, nuevo_core);
        }
    }
    return NULL;
}