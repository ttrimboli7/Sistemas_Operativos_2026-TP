#include "globalPlanificador.h"

int servidor_fd;
int fd_placa;
int fd_storage;
int puerto_escucha_fd;

t_log* logger;
t_planificador_config* config_planificador; 

uint32_t generador_jid = 0;

t_list *cola_new = NULL;
t_list *cola_ready = NULL;
t_list *cola_exec = NULL;
t_list *cola_block = NULL;
t_list *cola_exit = NULL;
t_list *lista_cores = NULL;

pthread_mutex_t mutex_new;
pthread_mutex_t mutex_ready;
pthread_mutex_t mutex_exec;
pthread_mutex_t mutex_block;
pthread_mutex_t mutex_exit;
pthread_mutex_t mutex_lista_cores;
pthread_mutex_t mutex_placa;
pthread_mutex_t mutex_creacion;

sem_t sem_jobs_en_new;
sem_t sem_jobs_en_ready;
sem_t sem_grado_multiprogramacion;
sem_t sem_core_libre;

t_cola_servicio servicios[SRV_CANT];
