#ifndef CONSOLE_STORAGE_H_
#define CONSOLE_STORAGE_H_

#include "globalStorage.h"
#include <ctype.h>
#include <readline/history.h>
#include <readline/readline.h>

typedef enum {
  CMD_INFO,
  CMD_LS,
  CMD_CAT,
  CMD_WRITE,
  CMD_RM,
  CMD_INVALIDO
} t_comando;

void *consola(void *arg);

#endif