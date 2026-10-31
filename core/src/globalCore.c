#include "globalCore.h"
#include <pthread.h>

t_log *logger = NULL;
t_config_core *config_core = NULL;
uint32_t id_core = 0;
int fd_planificador = 0;
int fd_placa = 0;

pthread_mutex_t mutex_estado = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_respuesta_planificador;
uint32_t jid_actual = 0;
t_registros registros_actuales = {0};
bool ejecutando_job = false;
bool hay_interrupcion = false;
bool esperando_respuesta = false;
int respuesta_operacion = 0;
uint32_t respuesta_dato = 0;
