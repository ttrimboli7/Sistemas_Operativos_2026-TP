#ifndef GLOBAL_STORAGE_H_
#define GLOBAL_STORAGE_H_

// ### BIBLIOTECAS EXTERNAS ###
#include <stdlib.h>
#include <string.h>

// ### BIBLIOTECAS COMMONS ###
#include <commons/error.h>
#include <commons/log.h>
#include <commons/string.h>

// ### BIBLIOTECAS INTERNAS ###
#include "configStorage.h"
#include "fileSystem.h"
#include <../include/hello.h>
#include <../include/sockets.h>

extern t_log *logger;
extern t_filesystem fs;

#endif