#include "mainPlanificador.h"

int main(int argc, char *argv[]) {
  if (argc != 3) {
    fprintf(stderr, "Uso: %s <config> <path_job_inicial>\n", argv[0]);
    return 1;
  }

  iniciar_planificador(argv[1]);

  // Inicializar Estructuras
  generador_jid = 0;
  cola_new = list_create();
  cola_ready = list_create();
  cola_exec = list_create();
  cola_block = list_create();
  cola_exit = list_create();
  lista_cores = list_create();

  pthread_mutex_init(&mutex_new, NULL);
  pthread_mutex_init(&mutex_ready, NULL);
  pthread_mutex_init(&mutex_exec, NULL);
  pthread_mutex_init(&mutex_block, NULL);
  pthread_mutex_init(&mutex_exit, NULL);
  pthread_mutex_init(&mutex_lista_cores, NULL);

  sem_init(&sem_jobs_en_new, 0, 0);
  sem_init(&sem_jobs_en_ready, 0, 0);
  sem_init(&sem_core_libre, 0, 0);
  sem_init(&sem_grado_multiprogramacion, 0, config_planificador->grado_multiprogramacion);

  log_info(logger, "Planificador iniciado");

  conectar_placa();
  conectar_storage();

  puerto_escucha_fd = iniciar_servidor(config_planificador->puerto_escucha, logger);
  if (puerto_escucha_fd < 0) return 1;

  pthread_t hilo_plp, hilo_pcp;
  pthread_create(&hilo_plp, NULL, planificador_largo_plazo, NULL);
  pthread_detach(hilo_plp);

  pthread_create(&hilo_pcp, NULL, planificador_corto_plazo, NULL);
  pthread_detach(hilo_pcp);

  crear_job_y_encolar(argv[2]);

  while (1) {
    int cliente_fd = esperar_cliente(puerto_escucha_fd, logger);
    if (cliente_fd < 0) continue;

    int *fd_arg = malloc(sizeof(int));
    *fd_arg = cliente_fd;
    pthread_t hilo_conexion;
    pthread_create(&hilo_conexion, NULL, gestionar_conexiones, fd_arg);
    pthread_detach(hilo_conexion);
  }

  return 0;
}

void *gestionar_conexiones(void *arg) {
  int cliente_fd = *(int *)arg;
  free(arg);
  t_paquete *p = recibir_paquete(cliente_fd); 

  if (!p) { 
      liberar_conexion(cliente_fd, logger); 
      return NULL; 
  }

  switch (p->operacion) {
    case HANDSHAKE: {
      uint32_t size;
      char *nombre = (char *)extraer_dato(p, &size); 
      log_info_seguro(logger, "## Módulo: %s", nombre);
      
      t_core *nuevo_core = NULL;

      if (strcmp(nombre, "CORE") == 0) {
        uint32_t *id_core_ptr = (uint32_t *)extraer_dato(p, &size);
        uint32_t id_core = id_core_ptr != NULL ? *id_core_ptr : 0;
        free(id_core_ptr);

        nuevo_core = malloc(sizeof(t_core));
        nuevo_core->socket = cliente_fd;
        nuevo_core->id_core = id_core;
        nuevo_core->libre = true;
        nuevo_core->job_asignado = NULL;
        nuevo_core->dispatch_id = 0;
      }
      free(nombre);

      // El HANDSHAKE_OK se envía ANTES de registrar al Core: apenas queda registrado el
      // planificador de corto plazo puede mandarle EJECUTAR_JOB, y el Core todavía estaría
      // esperando el HANDSHAKE_OK (lo confundiría con una respuesta de handshake inválida).
      t_paquete *respuesta = crear_paquete(HANDSHAKE_OK);
      enviar_paquete(respuesta, cliente_fd);
      eliminar_paquete(respuesta);

      if (nuevo_core != NULL) {
        pthread_mutex_lock(&mutex_lista_cores);
        list_add(lista_cores, nuevo_core);
        pthread_mutex_unlock(&mutex_lista_cores);

        sem_post(&sem_core_libre);

        pthread_t hilo_core;
        pthread_create(&hilo_core, NULL, atender_core, nuevo_core);
        pthread_detach(hilo_core);
      }
      break;
    }
    default:
      log_warning_seguro(logger, "Operación desconocida en Handshake: %d", p->operacion);
      break;
  }
  
  eliminar_paquete(p); 
  return NULL;
}

static pthread_mutex_t mutex_creacion = PTHREAD_MUTEX_INITIALIZER;

void crear_job_y_encolar(char* path_script) {
  // Lo pueden invocar el main y varios hilos de Core (INIT_JOB): se serializa para que
  // el JID, la notificación a la Placa y el encolado en NEW mantengan el mismo orden.
  pthread_mutex_lock(&mutex_creacion);

  t_job* nuevo_job = malloc(sizeof(t_job));
  nuevo_job->reloj = temporal_create();
  nuevo_job->tiempo_en_new = 0;
  nuevo_job->tiempo_en_ready = 0;
  nuevo_job->ultima_marca = temporal_gettime(nuevo_job->reloj);
  nuevo_job->transiciones_ready_exec = 0;
  nuevo_job->cant_syscalls = 0;
  nuevo_job->cant_page_faults = 0;
  nuevo_job->max_memoria = 0;
  nuevo_job->jid = generador_jid++;
  nuevo_job->path_script = strdup(path_script);
  nuevo_job->estado = NEW;
  memset(&nuevo_job->registros, 0, sizeof(t_registros));
  pthread_mutex_init(&nuevo_job->mutex_job, NULL);

  // Notificamos a Placa para que registre y cargue el archivo de instrucciones del Job.
  // Se espera su respuesta: así el Job existe en la Placa antes de que un Core pueda pedir su FETCH.
  t_paquete* paquete_placa = crear_paquete(CREAR_JOB);
  agregar_a_paquete(paquete_placa, &nuevo_job->jid, sizeof(uint32_t));
  agregar_a_paquete(paquete_placa, nuevo_job->path_script, strlen(nuevo_job->path_script) + 1);
  if (!placa_solicitar(paquete_placa)) {
    log_error_seguro(logger, "La Placa no pudo crear el Job %u (%s)", nuevo_job->jid, nuevo_job->path_script);
  }
  eliminar_paquete(paquete_placa);

  pthread_mutex_lock(&mutex_new);
  list_add(cola_new, nuevo_job);
  pthread_mutex_unlock(&mutex_new);

  log_info(logger, "## (%d) Se crea el Job - Estado: NEW", nuevo_job->jid);
  sem_post(&sem_jobs_en_new);

  pthread_mutex_unlock(&mutex_creacion);
}

void* planificador_largo_plazo(void* arg) {
  while (1) {
    sem_wait(&sem_jobs_en_new);
    sem_wait(&sem_grado_multiprogramacion); 

    pthread_mutex_lock(&mutex_new);
    t_job* job = list_remove(cola_new, 0);
    pthread_mutex_unlock(&mutex_new);

    int64_t ahora = temporal_gettime(job->reloj);
    job->tiempo_en_new += ahora - job->ultima_marca;
    job->ultima_marca = ahora;

    pthread_mutex_lock(&mutex_ready);
    list_add(cola_ready, job);
    job->estado = READY;
    pthread_mutex_unlock(&mutex_ready);

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY", job->jid);
    sem_post(&sem_jobs_en_ready);
  }
  return NULL;
}

t_core* obtener_core_libre() {
  t_core* core_libre = NULL;
  for (int i = 0; i < list_size(lista_cores); i++) {
    t_core* core = list_get(lista_cores, i);
    if (core->libre) {
      core_libre = core;
      break;
    }
  }
  return core_libre;
}

typedef struct {
  t_core* core;
  uint64_t dispatch_id;
} t_args_quantum;

void* planificador_corto_plazo(void* arg) {
  while (1) {
    sem_wait(&sem_jobs_en_ready);
    sem_wait(&sem_core_libre);

    pthread_mutex_lock(&mutex_ready);
    t_job* job = list_remove(cola_ready, 0);
    pthread_mutex_unlock(&mutex_ready);

    pthread_mutex_lock(&mutex_lista_cores);
    t_core* core = obtener_core_libre();
    if (core == NULL || job == NULL) {
      // El Core se desconectó mientras tanto: el Job vuelve al frente de READY
      pthread_mutex_unlock(&mutex_lista_cores);
      if (job != NULL) {
        pthread_mutex_lock(&mutex_ready);
        list_add_in_index(cola_ready, 0, job);
        pthread_mutex_unlock(&mutex_ready);
        sem_post(&sem_jobs_en_ready);
      }
      continue;
    }
    core->libre = false;
    core->job_asignado = job;
    uint64_t dispatch_id = ++core->dispatch_id;
    pthread_mutex_unlock(&mutex_lista_cores);

    int64_t ahora = temporal_gettime(job->reloj);
    job->tiempo_en_ready += ahora - job->ultima_marca;
    job->ultima_marca = ahora;
    job->transiciones_ready_exec++;

    pthread_mutex_lock(&mutex_exec);
    list_add(cola_exec, job);
    job->estado = EXEC;
    pthread_mutex_unlock(&mutex_exec);

    log_info(logger, "## (%d) Pasa del estado READY al estado EXEC", job->jid);

    t_paquete* p = crear_paquete(EJECUTAR_JOB);
    agregar_a_paquete(p, &job->jid, sizeof(uint32_t));
    agregar_a_paquete(p, &job->registros, sizeof(t_registros));

    enviar_paquete(p, core->socket);
    eliminar_paquete(p);

    if (strcmp(config_planificador->algoritmo_planificacion, "RR") == 0) {
      t_args_quantum* args = malloc(sizeof(t_args_quantum));
      args->core = core;
      args->dispatch_id = dispatch_id;
      pthread_t hilo_quantum;
      pthread_create(&hilo_quantum, NULL, temporizador_quantum, args);
      pthread_detach(hilo_quantum);
    }
  }
  return NULL;
}

void* temporizador_quantum(void* arg) {
  t_args_quantum* args = (t_args_quantum*) arg;
  t_core* core = args->core;
  uint64_t dispatch_id = args->dispatch_id;
  free(args);

  usleep(config_planificador->rr_quantum * 1000);

  pthread_mutex_lock(&mutex_lista_cores);
  // Solo se interrumpe si el Core sigue con el MISMO despacho que armó este timer
  if (!core->libre && core->job_asignado != NULL && core->dispatch_id == dispatch_id) {
    t_paquete* p = crear_paquete(INTERRUPCION_FIN_QUANTUM);
    enviar_paquete(p, core->socket);
    eliminar_paquete(p);
  }
  pthread_mutex_unlock(&mutex_lista_cores);

  return NULL;
}
