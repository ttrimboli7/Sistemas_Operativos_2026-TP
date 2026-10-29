#include "globalStorage.h"

t_log *logger;
t_filesystem fs;
pthread_mutex_t mutex_fs = PTHREAD_MUTEX_INITIALIZER;