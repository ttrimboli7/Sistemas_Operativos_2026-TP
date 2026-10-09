#include "planificador_core.h"

void *atender_core(void *arg) {
  t_core *core = (t_core *)arg;
  log_info_seguro(logger, "Hilo Core-%u iniciado", core->id_core);

  while (1) {
    t_paquete *p = recibir_paquete(core->socket);
    if (!p) {
      log_info_seguro(logger, "Core-%u desconectado", core->id_core);
      liberar_conexion(core->socket, logger);
      free(core);
      return NULL;
    }

    uint32_t size;
    switch (p->operacion) {
      case CONTEXTO_ACTUALIZADO: {
        uint32_t *jid_ptr = (uint32_t *)extraer_dato(p, &size);
        char *motivo = (char *)extraer_dato(p, &size);
        t_registros *registros = (t_registros *)extraer_dato(p, &size); 

        t_job *job = core->job_asignado;
        
        if (job) {
          pthread_mutex_lock(&job->mutex_job);
          job->registros = *registros;
          pthread_mutex_unlock(&job->mutex_job);
        }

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
          
          // Notifico a Placa que el Job finalizó para que cierre el archivo
          t_paquete *paquete_placa = crear_paquete(FINALIZAR_JOB);
          agregar_a_paquete(paquete_placa, &job->jid, sizeof(uint32_t));
          enviar_paquete(paquete_placa, fd_placa);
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
        char *path = (char *)extraer_dato(p, &size);
        crear_job_y_encolar(path);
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
