#include "consoleStorage.h"

void *consola(void *arg) {
  (void)arg;
  char *linea;

  while ((linea = readline("storage> ")) != NULL) {
    string_trim(&linea);
    if (!string_is_empty(linea)) {
      add_history(linea);

      char **partes = string_n_split(linea, 3, " ");
      for (int i = 0; partes[i]; i++) {
        string_trim(&partes[i]);
      }

      pthread_mutex_lock(&mutex_fs);
      if (string_equals_ignore_case(partes[0], "INFO")) {
        log_info(logger, "Tamaño de bloque: %d", fs.superbloque->tam_bloque);
        log_info(logger, "Cantidad de bloques: %d",
                 fs.superbloque->cant_bloques);
        log_info(logger, "Bloques de directorio: %d",
                 fs.superbloque->bloques_directorio);
      } else if (string_equals_ignore_case(partes[0], "LS")) {
        int cant =
            (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
            sizeof(t_entrada_directorio);
        int hay = 0;
        for (int i = 0; i < cant; i++) {
          if (fs.directorios[i].estado == 1) {
            log_info(logger, "[%d] %s - Tamaño: %d - Bloque inicial: %d", i,
                     fs.directorios[i].nombre, fs.directorios[i].tamanio,
                     fs.directorios[i].bloque_inicial);
            hay++;
          }
        }
        if (!hay)
          log_info(logger, "Directorio vacío");
      } else {
        log_warning(logger, "Comando no reconocido: %s", partes[0]);
      }
      pthread_mutex_unlock(&mutex_fs);

      string_array_destroy(partes);
    }
    free(linea);
  }
  return NULL;
}