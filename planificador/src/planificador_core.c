#include "planificador_core.h"
#include "planificador_placa.h"
#include "planificador_storage.h"


static void liberar_asignaciones(t_job *job) {
  if (job->asignaciones == NULL) return;
  while (list_size(job->asignaciones) > 0) {
    free(list_remove(job->asignaciones, 0));
  }
  list_destroy(job->asignaciones);
  job->asignaciones = NULL;
}

// HRRN: al terminar una ráfaga, estimación = alfa * ráfaga real + (1 - alfa) * estimación anterior
static void actualizar_estimacion(t_job *job) {
  double rafaga_real = (double)(temporal_gettime(job->reloj) - job->inicio_rafaga);
  double alfa = config_planificador->hrrn_alfa;
  job->estimacion_rafaga = alfa * rafaga_real + (1 - alfa) * job->estimacion_rafaga;
}

// EXEC -> BLOCK
static void bloquear_job(t_job *job) {
  pthread_mutex_lock(&mutex_block);
  list_add(cola_block, job);
  job->estado = BLOCK;
  pthread_mutex_unlock(&mutex_block);

  log_info_seguro(logger, "## (%d) Pasa del estado EXEC al estado BLOCK", job->jid);
}

// BLOCK -> READY
void desbloquear_job(t_job *job) {
  pthread_mutex_lock(&mutex_block);
  list_remove_element(cola_block, job);
  pthread_mutex_unlock(&mutex_block);

  job->ultima_marca = temporal_gettime(job->reloj);

  pthread_mutex_lock(&mutex_ready);
  list_add(cola_ready, job);
  job->estado = READY;
  pthread_mutex_unlock(&mutex_ready);

  log_info_seguro(logger, "## (%d) Pasa del estado BLOCK al estado READY", job->jid);
  sem_post(&sem_jobs_en_ready);
}

// <estado_origen> -> EXIT: libera las estructuras del Job en todo el sistema y loguea las estadísticas
static void finalizar_job(t_job *job, const char *estado_origen, const char *motivo) {
  pthread_mutex_lock(&mutex_exit);
  list_add(cola_exit, job);
  job->estado = EXIT;
  pthread_mutex_unlock(&mutex_exit);
  log_info_seguro(logger, "## (%d) Pasa del estado %s al estado EXIT", job->jid, estado_origen);

  // Notifico a Placa que el Job finalizó para que libere sus estructuras
  t_paquete *paquete_placa = crear_paquete(FINALIZAR_JOB);
  agregar_a_paquete(paquete_placa, &job->jid, sizeof(uint32_t));
  placa_solicitar(paquete_placa);
  eliminar_paquete(paquete_placa);

  int64_t tiempo_total = temporal_gettime(job->reloj);
  log_info_seguro(logger, "## (%d) finalizó su ejecución con motivo de %s. Estadísticas: Tiempo Total: %ld ms, Tiempo en NEW: %ld ms, Tiempo en READY: %ld ms, Transiciones a EXEC: %d, Syscalls: %d, Page Faults: %d, Memoria Max: %d bytes",
                  job->jid, motivo, tiempo_total, job->tiempo_en_new, job->tiempo_en_ready, job->transiciones_ready_exec, job->cant_syscalls, job->cant_page_faults, job->max_memoria);

  liberar_asignaciones(job);
  temporal_destroy(job->reloj);

  // Se liberan todas las estructuras del Job (ya nadie más lo referencia)
  pthread_mutex_lock(&mutex_exit);
  list_remove_element(cola_exit, job);
  pthread_mutex_unlock(&mutex_exit);
  pthread_mutex_destroy(&job->mutex_job);
  free(job->path_script);
  free(job);

  sem_post(&sem_grado_multiprogramacion);
}

void finalizar_job_bloqueado(t_job *job, const char *motivo) {
  pthread_mutex_lock(&mutex_block);
  list_remove_element(cola_block, job);
  pthread_mutex_unlock(&mutex_block);

  finalizar_job(job, "BLOCK", motivo);
}

// Page Fault

// El Job ya está en BLOCK: se le pide a la Placa que cargue la página y, cuando termina, pasa a READY. Va en un hilo aparte para no demorar al hilo del Core (la carga puede pasar por el Offload).
static void *atender_page_fault(void *arg) {
  t_args_page_fault *pf = (t_args_page_fault *)arg;
  t_job *job = pf->job;

  if (placa_cargar_pagina(job->jid, pf->nro_pagina)) {
    log_debug_seguro(logger, "## (%d) - Página %u cargada por Page Fault", job->jid, pf->nro_pagina);
    desbloquear_job(job);
  } else {
    log_error_seguro(logger, "## (%d) - La Placa no pudo cargar la página %u: se finaliza el Job", job->jid, pf->nro_pagina);
    finalizar_job_bloqueado(job, "ERROR_PAGE_FAULT");
  }

  free(pf);
  return NULL;
}

// Checkpoints

typedef struct {
  t_job *job;
  const char *motivo;          // SAVE_CHECKPOINT / LOAD_CHECKPOINT / DELETE_CHECKPOINT
  t_pedido_servicio *pedido;   // nombre del Checkpoint + rango de memoria (no se usa en DELETE)
} t_args_checkpoint;

// El Job ya está en BLOCK: se opera contra el Storage y, al terminar, pasa a READY. Va en un hilo aparte para no demorar al hilo del Core.
static void *atender_checkpoint(void *arg) {
  t_args_checkpoint *a = (t_args_checkpoint *)arg;
  t_job *job = a->job;
  t_pedido_servicio *ped = a->pedido;
  bool ok = true;

  if (strcmp(a->motivo, "SAVE_CHECKPOINT") == 0) {
    void *datos = calloc(ped->tam_total > 0 ? ped->tam_total : 1, 1);
    ok = leer_segmentos(job->jid, ped->segmentos, ped->cant_segmentos, datos) &&
         storage_guardar(ped->nombre_archivo, datos, ped->tam_total);
    free(datos);
    placa_deslockear(job->jid);

  } else if (strcmp(a->motivo, "LOAD_CHECKPOINT") == 0) {
    void *datos = calloc(ped->tam_total > 0 ? ped->tam_total : 1, 1);
    ok = storage_cargar(ped->nombre_archivo, datos, ped->tam_total) &&
         escribir_segmentos(job->jid, ped->segmentos, ped->cant_segmentos, datos);
    free(datos);
    placa_deslockear(job->jid);

  } else {
    // DELETE_CHECKPOINT: si no existe se informa, pero el Job NO se finaliza
    if (!storage_eliminar(ped->nombre_archivo)) {
      log_warning_seguro(logger, "## (%u) - DELETE_CHECKPOINT: el Checkpoint %s no existe o no se pudo eliminar", job->jid, ped->nombre_archivo);
    }
  }

  if (ok) {
    desbloquear_job(job);
  } else {
    log_error_seguro(logger, "## (%u) - Falló %s sobre %s: se finaliza el Job", job->jid, a->motivo, ped->nombre_archivo);
    finalizar_job_bloqueado(job, "ERROR_CHECKPOINT");
  }

  free(ped->nombre_archivo);
  free(ped->segmentos);
  free(ped);
  free(a);
  return NULL;
}

// syscalls sobre memoria del Job

// Lee del paquete la lista de pares [DireccionFisica; Tamaño] que arma el Core: [cantidad] + cantidad x ([dir][tam])
static t_pedido_servicio *leer_pedido_servicio(t_paquete *p, t_job *job, bool con_nombre) {
  t_pedido_servicio *pedido = calloc(1, sizeof(t_pedido_servicio));
  pedido->job = job;
  uint32_t size = 0;

  if (con_nombre) {
    pedido->nombre_archivo = (char *)extraer_dato(p, &size);
  }

  uint32_t *cant_ptr = (uint32_t *)extraer_dato(p, &size);
  uint32_t cant = cant_ptr != NULL ? *cant_ptr : 0;
  free(cant_ptr);

  pedido->segmentos = calloc(cant > 0 ? cant : 1, sizeof(t_segmento));
  for (uint32_t i = 0; i < cant; i++) {
    uint32_t *dir = (uint32_t *)extraer_dato(p, &size);
    uint32_t *tam = (uint32_t *)extraer_dato(p, &size);
    if (dir == NULL || tam == NULL) {
      free(dir);
      free(tam);
      break;
    }
    pedido->segmentos[pedido->cant_segmentos].dir_fisica = *dir;
    pedido->segmentos[pedido->cant_segmentos].tam = *tam;
    pedido->cant_segmentos++;
    free(dir);
    free(tam);
  }

  pedido->tam_total = total_segmentos(pedido->segmentos, pedido->cant_segmentos);
  if (con_nombre && pedido->nombre_archivo == NULL) {
    pedido->nombre_archivo = strdup("");
  }
  return pedido;
}

// El Job asignado a un Core se lee con el mismo mutex con el que lo escribe el planificador de corto plazo
static t_job *job_del_core(t_core *core) {
  pthread_mutex_lock(&mutex_lista_cores);
  t_job *job = core->job_asignado;
  pthread_mutex_unlock(&mutex_lista_cores);
  return job;
}

static void responder(t_core *core, t_operacion operacion) {
  t_paquete *resp = crear_paquete(operacion);
  enviar_paquete(resp, core->socket);
  eliminar_paquete(resp);
}

// Cuando un Core se desconecta se lo saca de la lista y el Job que ejecutaba vuelve a READY
static void manejar_desconexion_core(t_core *core) {
  pthread_mutex_lock(&mutex_lista_cores);
  list_remove_element(lista_cores, core);
  t_job *job = core->job_asignado;
  bool estaba_libre = core->libre;
  core->job_asignado = NULL;
  core->libre = true;
  pthread_mutex_unlock(&mutex_lista_cores);

  if (estaba_libre) {
    // Su token de Core libre ya no corresponde a ningún Core
    sem_trywait(&sem_core_libre);
  }

  if (job != NULL) {
    pthread_mutex_lock(&mutex_exec);
    list_remove_element(cola_exec, job);
    pthread_mutex_unlock(&mutex_exec);

    // El Core dejó páginas del Job lockeadas en la Placa: hay que liberarlas
    placa_deslockear(job->jid);

    job->ultima_marca = temporal_gettime(job->reloj);

    pthread_mutex_lock(&mutex_ready);
    list_add(cola_ready, job);
    job->estado = READY;
    pthread_mutex_unlock(&mutex_ready);

    log_info_seguro(logger, "## (%d) Pasa del estado EXEC al estado READY", job->jid);
    sem_post(&sem_jobs_en_ready);
  }
}

void *atender_core(void *arg) {
  t_core *core = (t_core *)arg;
  log_info_seguro(logger, "Hilo Core-%u iniciado", core->id_core);

  while (1) {
    t_paquete *p = recibir_paquete(core->socket);
    if (!p) {
      log_info_seguro(logger, "Core-%u desconectado", core->id_core);
      manejar_desconexion_core(core);
      liberar_conexion(core->socket, logger);
      // Ya no está en lista_cores: un timer de quantum que lo tenga lo descarta
      // (verifica que siga en la lista antes de usarlo), así que se puede liberar
      free(core);
      return NULL;
    }

    uint32_t size;
    switch (p->operacion) {
      case CONTEXTO_ACTUALIZADO: {
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        char *motivo = (char *)extraer_dato(p, &size);
        t_registros *registros = (t_registros *)extraer_dato(p, &size);

        t_job *job = job_del_core(core);

        if (job == NULL) {
          log_warning_seguro(logger, "Contexto recibido del Core-%u sin Job asignado", core->id_core);
          free(jid_ptr);
          free(motivo);
          free(registros);
          break;
        }

        pthread_mutex_lock(&job->mutex_job);
        job->registros = *registros;
        pthread_mutex_unlock(&job->mutex_job);

        actualizar_estimacion(job);

        pthread_mutex_lock(&mutex_exec);
        list_remove_element(cola_exec, job);
        pthread_mutex_unlock(&mutex_exec);

        if (strcmp(motivo, "FIN_QUANTUM") == 0) {
          log_info_seguro(logger, "## (%d) - Desalojado por fin de quantum", job->jid);

          int64_t ahora = temporal_gettime(job->reloj);
          job->ultima_marca = ahora;

          pthread_mutex_lock(&mutex_ready);
          list_add(cola_ready, job);
          job->estado = READY;
          pthread_mutex_unlock(&mutex_ready);
          log_info_seguro(logger, "## (%d) Pasa del estado EXEC al estado READY", job->jid);
          sem_post(&sem_jobs_en_ready);

        } else if (strcmp(motivo, "EXIT") == 0) {
          // EXIT también es una syscall: se loguea y se cuenta (salvo que el Core lo haya devuelto como EXIT porque falló un ALLOC/FREE: ahí no la ejecutó el Job y motivo_fin ya tiene la causa)
          if (job->motivo_fin == NULL) {
            job->cant_syscalls++;
            log_info_seguro(logger, "## (%d) - Solicitó syscall: EXIT", job->jid);
          }
          finalizar_job(job, "EXEC", job->motivo_fin != NULL ? job->motivo_fin : "SUCCESS");

        } else if (strcmp(motivo, "PAGE_FAULT") == 0) {
          // Payload extra: [nro_pagina]. No es una syscall: se cuenta como Page Fault.
          uint32_t *pagina_ptr = (uint32_t *)extraer_dato(p, &size);
          uint32_t pagina = pagina_ptr != NULL ? *pagina_ptr : 0;
          free(pagina_ptr);

          job->cant_page_faults++;
          log_debug_seguro(logger, "## (%d) - Page Fault - Página: %u", job->jid, pagina);

          bloquear_job(job);

          t_args_page_fault *pf = malloc(sizeof(t_args_page_fault));
          pf->job = job;
          pf->nro_pagina = pagina;
          pthread_t hilo_pf;
          pthread_create(&hilo_pf, NULL, atender_page_fault, pf);
          pthread_detach(hilo_pf);

        } else if (strcmp(motivo, "LOAD_BATCH") == 0 ||
                   strcmp(motivo, "LABEL") == 0 ||
                   strcmp(motivo, "REPORT") == 0) {
          job->cant_syscalls++;
          log_info_seguro(logger, "## (%d) - Solicitó syscall: %s", job->jid, motivo);

          t_servicio servicio = SRV_LOADER;
          if (strcmp(motivo, "LABEL") == 0) servicio = SRV_LABELER;
          if (strcmp(motivo, "REPORT") == 0) servicio = SRV_LOGGER;

          t_pedido_servicio *pedido = leer_pedido_servicio(p, job, servicio == SRV_LOADER);

          bloquear_job(job);
          servicio_encolar(servicio, pedido);

        } else if (strcmp(motivo, "SAVE_CHECKPOINT") == 0 ||
                   strcmp(motivo, "LOAD_CHECKPOINT") == 0 ||
                   strcmp(motivo, "DELETE_CHECKPOINT") == 0) {
          job->cant_syscalls++;
          log_info_seguro(logger, "## (%d) - Solicitó syscall: %s", job->jid, motivo);

          t_pedido_servicio *pedido;
          if (strcmp(motivo, "DELETE_CHECKPOINT") == 0) {
            // Payload: [nombre]
            pedido = calloc(1, sizeof(t_pedido_servicio));
            pedido->job = job;
            pedido->nombre_archivo = (char *)extraer_dato(p, &size);
            if (pedido->nombre_archivo == NULL) pedido->nombre_archivo = strdup("");
            pedido->segmentos = calloc(1, sizeof(t_segmento));
          } else {
            // Payload: [nombre][cantidad][dir_fisica][tam]...
            pedido = leer_pedido_servicio(p, job, true);
          }

          bloquear_job(job);

          t_args_checkpoint *args = malloc(sizeof(t_args_checkpoint));
          args->job = job;
          args->motivo = strcmp(motivo, "SAVE_CHECKPOINT") == 0 ? "SAVE_CHECKPOINT"
                       : strcmp(motivo, "LOAD_CHECKPOINT") == 0 ? "LOAD_CHECKPOINT"
                       : "DELETE_CHECKPOINT";
          args->pedido = pedido;
          pthread_t hilo_cp;
          pthread_create(&hilo_cp, NULL, atender_checkpoint, args);
          pthread_detach(hilo_cp);

        } else {
          // Motivo desconocido: se ignora y el Job vuelve a READY
          job->cant_syscalls++;
          log_info_seguro(logger, "## (%d) - Solicitó syscall: %s", job->jid, motivo);
          log_warning_seguro(logger, "## (%d) - Syscall %s no implementada: se ignora", job->jid, motivo);
          bloquear_job(job);
          desbloquear_job(job);
        }

        pthread_mutex_lock(&mutex_lista_cores);
        core->job_asignado = NULL;
        core->libre = true;
        pthread_mutex_unlock(&mutex_lista_cores);
        sem_post(&sem_core_libre);

        free(jid_ptr);
        free(motivo);
        free(registros);
        break;
      }

      case SYSCALL_INIT_JOB: {
        // Syscall NO bloqueante: se crea el Job en NEW y se responde al Core para que siga
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        char *path = (char *)extraer_dato(p, &size);

        t_job *solicitante = job_del_core(core);
        if (solicitante != NULL) {
          pthread_mutex_lock(&solicitante->mutex_job);
          solicitante->cant_syscalls++;
          pthread_mutex_unlock(&solicitante->mutex_job);
          log_info_seguro(logger, "## (%d) - Solicitó syscall: INIT_JOB", solicitante->jid);
        }

        if (path != NULL) {
          crear_job_y_encolar(path);
        }

        free(jid_ptr);
        free(path);

        responder(core, OK);
        break;
      }

      case RESERVAR_MEMORIA: {
        // Syscall ALLOC (no bloqueante). Request: [jid][tamaño]. Respuesta: RESERVAR_MEMORIA_OK [dir_logica] o ERROR.
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        uint32_t *tam_ptr = (uint32_t *)extraer_dato(p, &size);
        t_job *job = job_del_core(core);

        if (job == NULL || tam_ptr == NULL) {
          responder(core, ERROR);
        } else {
          pthread_mutex_lock(&job->mutex_job);
          job->cant_syscalls++;
          pthread_mutex_unlock(&job->mutex_job);
          log_info_seguro(logger, "## (%d) - Solicitó syscall: ALLOC", job->jid);

          uint32_t dir_logica = 0;
          if (placa_asignar(job->jid, *tam_ptr, &dir_logica)) {
            t_asignacion *asignacion = malloc(sizeof(t_asignacion));
            asignacion->dir_logica = dir_logica;
            asignacion->tam = *tam_ptr;
            list_add(job->asignaciones, asignacion);

            job->memoria_actual += *tam_ptr;
            if ((int)job->memoria_actual > job->max_memoria) {
              job->max_memoria = (int)job->memoria_actual;
            }

            t_paquete *resp = crear_paquete(RESERVAR_MEMORIA_OK);
            agregar_a_paquete(resp, &dir_logica, sizeof(uint32_t));
            enviar_paquete(resp, core->socket);
            eliminar_paquete(resp);
          } else {
            // La Placa no tiene lugar en el Offload: el Job se finaliza cuando el Core lo devuelva con EXIT
            log_error_seguro(logger, "## (%d) - La Placa no pudo asignar %u bytes: se finalizará el Job", job->jid, *tam_ptr);
            job->motivo_fin = "OUT_OF_MEMORY";
            responder(core, ERROR);
          }
        }

        free(jid_ptr);
        free(tam_ptr);
        break;
      }

      case LIBERAR_MEMORIA: {
        // Syscall FREE (no bloqueante). Request: [jid][dir_logica]. Respuesta: OK o ERROR (mismo criterio que ALLOC).
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        uint32_t *dir_ptr = (uint32_t *)extraer_dato(p, &size);
        t_job *job = job_del_core(core);

        if (job == NULL || dir_ptr == NULL) {
          responder(core, ERROR);
        } else {
          pthread_mutex_lock(&job->mutex_job);
          job->cant_syscalls++;
          pthread_mutex_unlock(&job->mutex_job);
          log_info_seguro(logger, "## (%d) - Solicitó syscall: FREE", job->jid);

          if (placa_liberar(job->jid, *dir_ptr)) {
            for (int i = 0; i < list_size(job->asignaciones); i++) {
              t_asignacion *asignacion = list_get(job->asignaciones, i);
              if (asignacion->dir_logica == *dir_ptr) {
                job->memoria_actual -= asignacion->tam;
                list_remove(job->asignaciones, i);
                free(asignacion);
                break;
              }
            }
            responder(core, OK);
          } else {
            log_error_seguro(logger, "## (%d) - La Placa no pudo liberar la dirección %u: se finalizará el Job", job->jid, *dir_ptr);
            job->motivo_fin = "INVALID_FREE";
            responder(core, ERROR);
          }
        }

        free(jid_ptr);
        free(dir_ptr);
        break;
      }

      default:
        log_warning_seguro(logger, "Operación desconocida: %d", p->operacion);
        break;
    }
    eliminar_paquete(p);
  }
  return NULL;
}
