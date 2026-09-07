#include "globalPlanificador.h"

t_planificador_config *config_planificador = NULL;
t_log *logger = NULL;
int puerto_escucha_fd = 0;
int fd_placa = 0;
int fd_storage = 0;