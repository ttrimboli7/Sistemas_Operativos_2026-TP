#include "placa_core.h"
#include "placa_memoria.h"

static void responder(int socket, t_operacion operacion) {
    t_paquete *respuesta = crear_paquete(operacion);
    enviar_paquete(respuesta, socket);
    eliminar_paquete(respuesta);
}

void *gestionar_core(void *arg) {
    t_core *core = (t_core *)arg;

    log_debug_seguro(logger, "Hilo Core-%u iniciado", core->id_core);

    while (1) {
        t_paquete *p = recibir_paquete(core->socket_core);
        if (!p) {
            log_debug_seguro(logger, "Core-%u desconectado", core->id_core);
            liberar_conexion(core->socket_core, logger);
            free(core);
            return NULL;
        }

        switch (p->operacion) {
        case OBTENER_INSTRUCCION: {
            uint32_t jid, pc;
            if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &pc)) {
                log_debug_seguro(logger, "Paquete OBTENER_INSTRUCCION inválido");
                responder(core->socket_core, ERROR);
                break;
            }

            usleep(config_placa->retardo_memoria * 1000);

            char *instruccion = obtener_instruccion(jid, pc);
            if (instruccion) {
                t_paquete *respuesta = crear_paquete(OBTENER_INSTRUCCION_OK);
                agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);
                enviar_paquete(respuesta, core->socket_core);
                eliminar_paquete(respuesta);
                free(instruccion);
            } else {
                log_debug_seguro(logger, "Error al obtener la instrucción para JID: %u - PC: %u", jid, pc);
                responder(core->socket_core, ERROR);
            }
            break;
        }

        case OBTENER_MARCO: {
            uint32_t jid, pagina;
            if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &pagina)) {
                log_debug_seguro(logger, "Paquete OBTENER_MARCO inválido");
                responder(core->socket_core, ERROR);
                break;
            }

            int marco = -1;
            int resultado = memoria_obtener_marco(jid, pagina, &marco);
            if (resultado == 1) {
                uint32_t marco_u32 = (uint32_t)marco;
                t_paquete *respuesta = crear_paquete(OBTENER_MARCO_OK);
                agregar_a_paquete(respuesta, &marco_u32, sizeof(uint32_t));
                enviar_paquete(respuesta, core->socket_core);
                eliminar_paquete(respuesta);
            } else if (resultado == 0) {
                responder(core->socket_core, PAGE_FAULT);
            } else {
                responder(core->socket_core, ERROR);
            }
            break;
        }

        case LEER_MEMORIA:
            memoria_atender_leer(core->socket_core, p);
            break;

        case ESCRIBIR_MEMORIA:
            memoria_atender_escribir(core->socket_core, p);
            break;

        case DESBLOQUEAR_PAGINAS:
            memoria_atender_desbloquear(core->socket_core, p);
            break;

        default:

            log_debug_seguro(logger, "Operación desconocida de Core-%u: %d", core->id_core, p->operacion);
            responder(core->socket_core, ERROR);
            break;
        }

        eliminar_paquete(p);
    }
}