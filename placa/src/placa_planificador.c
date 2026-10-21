#include "placa_planificador.h"
#include "placa_memoria.h"

static void responder(int socket, t_operacion operacion) {
t_paquete *respuesta = crear_paquete(operacion);
enviar_paquete(respuesta, socket);
eliminar_paquete(respuesta);
}

void *gestionar_planificador(void *arg) {
t_planificador *planificador = (t_planificador *)arg;

while (1) {
t_paquete *p = recibir_paquete(planificador->socket_planificador);
if (!p) {
log_info_seguro(logger, "Planificador desconectado");
liberar_conexion(planificador->socket_planificador, logger);
free(planificador);
return NULL;
    }

switch (p->operacion) {
case CREAR_JOB: {
uint32_t jid_size = 0;
uint32_t path_size = 0;

void *jid_data = extraer_dato(p, &jid_size);
void *path_data = extraer_dato(p, &path_size);

if (jid_data == NULL || jid_size != sizeof(uint32_t) ||
path_data == NULL || path_size == 0 ||
            ((char *)path_data)[path_size - 1] != '\0') {
log_error_seguro(logger, "Paquete CREAR_JOB inválido");
free(jid_data);
free(path_data);
responder(planificador->socket_planificador, ERROR);
break;
        }

uint32_t jid;
memcpy(&jid, jid_data, sizeof(jid));

t_job *job = crear_job(jid, (char *)path_data);

free(jid_data);
free(path_data);
responder(planificador->socket_planificador, job != NULL ? OK : ERROR);
break;
      }

case FINALIZAR_JOB: {
uint32_t jid_size = 0;
void *jid_data = extraer_dato(p, &jid_size);

if (jid_data == NULL || jid_size != sizeof(uint32_t)) {
log_error_seguro(logger, "Paquete FINALIZAR_JOB inválido");
free(jid_data);
responder(planificador->socket_planificador, ERROR);
break;
        }

uint32_t jid;
memcpy(&jid, jid_data, sizeof(uint32_t));

finalizar_job(jid);
free(jid_data);
responder(planificador->socket_planificador, OK);
break;
      }

case CARGAR_PAGINA: {
uint32_t jid, pagina;
if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &pagina)) {
log_error_seguro(logger, "Paquete CARGAR_PAGINA inválido");
responder(planificador->socket_planificador, ERROR);
break;
        }
responder(planificador->socket_planificador,
memoria_cargar_pagina(jid, pagina) ? OK : ERROR);
break;
      }

case DESBLOQUEAR_PAGINAS: {
uint32_t jid;
if (!extraer_uint32(p, &jid)) {
log_error_seguro(logger, "Paquete DESBLOQUEAR_PAGINAS inválido");
responder(planificador->socket_planificador, ERROR);
break;
        }
memoria_desbloquear_paginas(jid);
responder(planificador->socket_planificador, OK);
break;
      }

case RESERVAR_MEMORIA: {
uint32_t jid, tamanio, direccion_logica = 0;
if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &tamanio)) {
log_error_seguro(logger, "Paquete RESERVAR_MEMORIA inválido");
responder(planificador->socket_planificador, ERROR);
break;
        }
if (memoria_reservar(jid, tamanio, &direccion_logica)) {
t_paquete *respuesta = crear_paquete(RESERVAR_MEMORIA_OK);
agregar_a_paquete(respuesta, &direccion_logica, sizeof(uint32_t));
enviar_paquete(respuesta, planificador->socket_planificador);
eliminar_paquete(respuesta);
        } else {
responder(planificador->socket_planificador, ERROR);
        }
break;
      }

case LIBERAR_MEMORIA: {
uint32_t jid, direccion_logica;
if (!extraer_uint32(p, &jid) || !extraer_uint32(p, &direccion_logica)) {
log_error_seguro(logger, "Paquete LIBERAR_MEMORIA inválido");
responder(planificador->socket_planificador, ERROR);
break;
        }
responder(planificador->socket_planificador,
memoria_liberar(jid, direccion_logica) ? OK : ERROR);
break;
      }

case LEER_MEMORIA:
memoria_atender_leer(planificador->socket_planificador, p);
break;

case ESCRIBIR_MEMORIA:
memoria_atender_escribir(planificador->socket_planificador, p);
break;

default:
log_warning_seguro(logger, "Operación desconocida de Planificador: %d",
p->operacion);
responder(planificador->socket_planificador, ERROR);
break;
    }

eliminar_paquete(p);
  }
}