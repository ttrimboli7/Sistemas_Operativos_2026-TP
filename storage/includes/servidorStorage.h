#ifndef SERVIDOR_STORAGE_H_
#define SERVIDOR_STORAGE_H_

// ### BIBLIOTECAS INTERNAS ###
#include "globalStorage.h"

typedef struct hilo {
  int fd;
  t_log *logger;
} t_hilo_args;

void *atender_cliente_storage(void *arg);

#endif