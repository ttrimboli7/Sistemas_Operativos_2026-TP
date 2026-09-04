#include "../includes/mainCore.h"

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso incorrecto. Sintaxis: ./bin/core [Archivo Config] [Identificador]\n");
        return EXIT_FAILURE;
    }

    char* path_config = argv[1];
    id_core = (uint32_t)atoi(argv[2]);

    if (!cargar_configuracion(path_config)) {
        printf("Error: No se pudo abrir la configuracion en %s\n", path_config);
        return EXIT_FAILURE;
    }

    if (!inicializar_logger()) {
        printf("Error: No se pudo crear el archivo de log.\n");
        finalizar_core();
        return EXIT_FAILURE;
    }

    log_info(logger, "Módulo Core iniciado correctamente - ID: %d", id_core);

    int socket_planificador = conectar_y_handshake_planificador();
    if (socket_planificador < 0) {
        finalizar_core();
        return EXIT_FAILURE;
    }

    int socket_placa = conectar_y_handshake_placa();
    if (socket_placa < 0) {
        liberar_conexion(socket_planificador);
        finalizar_core();
        return EXIT_FAILURE;
    }

    log_info(logger, "Checkpoint 1 alcanzado exitosamente. Manteniendo conexiones vivas...");

    liberar_conexion(socket_placa);
    liberar_conexion(socket_planificador);
    finalizar_core();

    return EXIT_SUCCESS;
}