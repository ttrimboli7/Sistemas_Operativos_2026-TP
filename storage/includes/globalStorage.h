#ifndef GLOBAL_STORAGE_H_
#define GLOBAL_STORAGE_H_

// ### BIBLIOTECAS INTERNAS ###
#include "configStorage.h"
#include "fileSystem.h"
#include "utils.h"

extern t_log *logger;
extern t_filesystem fs;
extern pthread_mutex_t mutex_fs;

#endif