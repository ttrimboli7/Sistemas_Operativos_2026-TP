#include "../includes/globalPlanificador.h"

char* PUERTO_ESCUCHA;

char* IP_PLACA;
char* PUERTO_PLACA;

char* IP_STORAGE;
char* PUERTO_STORAGE;

char* LOG_LEVEL;

int servidor_fd;
int fd_placa;
int fd_storage;

t_log* logger_planificador;

t_config* config_planificador;