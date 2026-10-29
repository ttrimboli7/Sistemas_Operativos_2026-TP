#include "placa_consola.h"

void *gestionar_consola(void *arg) {
    char linea[128];

    while (fgets(linea, sizeof(linea), stdin)) {
        linea[strcspn(linea, "\n")] = '\0';

        if (strcmp(linea, "INFO") == 0) {
            t_info info = obtener_info();
            float memoria_ocupada;
            if (info.frames_totales == 0) {
                memoria_ocupada = 0;
            }
            else {
                memoria_ocupada = ((float)(info.frames_totales - info.frames_libres) / info.frames_totales) * 100;
            }
            
            float offload_ocupado;
            if (info.slots_totales == 0) {
                offload_ocupado = 0;
            }
            else {
                offload_ocupado = ((float)info.slots_ocupados / info.slots_totales) * 100;
            }

            printf("\n");
            printf("Memoria ocupada: %.2f%%\n", memoria_ocupada);
            printf("Offload ocupado: %.2f%%\n", offload_ocupado);
            printf("Frames totales: %u\n", info.frames_totales);
            printf("Frames libres: %u\n", info.frames_libres);
            printf("Frames lockeados: %u\n", info.frames_lockeados);
            printf("Jobs activos: %u\n", info.jobs_activos);
        }
        else if(strcmp(linea, "TLS") == 0) {
            t_list *tls = obtener_tls();

            printf("\n");
            printf("JID\tRESIDENTES\tTOTALES\n");

            for (int i = 0; i < list_size(tls); i++) {
                t_tls *job = list_get(tls, i);

                printf("%u\t%u\t\t%u\n", job->jid, job->pag_residentes, job->pag_totales);
            }

            list_destroy_and_destroy_elements(tls, free);
        }
        else {
            printf("Comando desconocido\n");
        }
    }
    return NULL;   
}