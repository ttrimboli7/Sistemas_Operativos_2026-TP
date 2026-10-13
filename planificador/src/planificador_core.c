#include "planificador_core.h"
#include "planificador_placa.h"

// Cuando un Core se desconecta: se lo saca de la lista y el Job que ejecutaba vuelve a READY
static void manejar_desconexion_core(t_core *core) {
  pthread_mutex_lock(&mutex_lista_cores);
  list_remove_element(lista_cores, core);
  t_job *job = core->job_asignado;
  bool estaba_libre = core->libre;
  core->job_asignado = NULL;
  core->libre = true;
  pthread_mutex_unlock(&mutex_lista_cores);

  if (estaba_libre) {
    // Su "token" de Core libre ya no corresponde a ningún Core
    sem_trywait(&sem_core_libre);
  }

  if (job != NULL) {
    pthread_mutex_lock(&mutex_exec);
    list_remove_element(cola_exec, job);
    pthread_mutex_unlock(&mutex_exec);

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
      // El t_core no se libera: un timer de quantum todavía podría referenciarlo
      return NULL;
    }

    uint32_t size;
    switch (p->operacion) {
      case CONTEXTO_ACTUALIZADO: {
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        char *motivo = (char *)extraer_dato(p, &size);
        t_registros *registros = (t_registros *)extraer_dato(p, &size);

        t_job *job = core->job_asignado;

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
          pthread_mutex_lock(&mutex_exit);
          list_add(cola_exit, job);
          job->estado = EXIT;
          pthread_mutex_unlock(&mutex_exit);
          log_info_seguro(logger, "## (%d) Pasa del estado EXEC al estado EXIT", job->jid);

          // Notifico a Placa que el Job finalizó para que libere sus estructuras
          t_paquete *paquete_placa = crear_paquete(FINALIZAR_JOB);
          agregar_a_paquete(paquete_placa, &job->jid, sizeof(uint32_t));
          placa_solicitar(paquete_placa);
          eliminar_paquete(paquete_placa);

          int64_t tiempo_total = temporal_gettime(job->reloj);
          log_info_seguro(logger, "## (%d) finalizó su ejecución con motivo de SUCCESS. Estadísticas: Tiempo Total: %ld ms, Tiempo en NEW: %ld ms, Tiempo en READY: %ld ms, Transiciones a EXEC: %d, Syscalls: %d, Page Faults: %d, Memoria Max: %d bytes",
                          job->jid, tiempo_total, job->tiempo_en_new, job->tiempo_en_ready, job->transiciones_ready_exec, job->cant_syscalls, job->cant_page_faults, job->max_memoria);

          temporal_destroy(job->reloj);
          sem_post(&sem_grado_multiprogramacion);

        } else {
          job->cant_syscalls++;

          log_info_seguro(logger, "## (%d) - Solicitó syscall: %s", job->jid, motivo);
          pthread_mutex_lock(&mutex_block);
          list_add(cola_block, job);
          job->estado = BLOCK;
          pthread_mutex_unlock(&mutex_block);
          log_info_seguro(logger, "## (%d) Pasa del estado EXEC al estado BLOCK", job->jid);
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

        t_job *solicitante = core->job_asignado;
        if (solicitante != NULL) {
          solicitante->cant_syscalls++;
          log_info_seguro(logger, "## (%d) - Solicitó syscall: INIT_JOB", solicitante->jid);
        }

        if (path != NULL) {
          crear_job_y_encolar(path);
        }

        free(jid_ptr);
        free(path);

        t_paquete *resp = crear_paquete(OK);
        enviar_paquete(resp, core->socket);
        eliminar_paquete(resp);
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
