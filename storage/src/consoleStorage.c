#include "consoleStorage.h"

// Respuesta de un comando de consola: se muestra por pantalla (no es un log).
// Con el mutex de los logs, para que no se mezcle con lo que imprimen los otros hilos.
static void mostrar(const char *formato, ...) {
  pthread_mutex_lock(&mutex_log);
  va_list args;
  va_start(args, formato);
  vprintf(formato, args);
  va_end(args);
  printf("\n");
  fflush(stdout);
  pthread_mutex_unlock(&mutex_log);
}

static t_comando comando_desde_string(char *s) {
  if (string_equals_ignore_case(s, "INFO"))
    return CMD_INFO;
  if (string_equals_ignore_case(s, "LS"))
    return CMD_LS;
  if (string_equals_ignore_case(s, "CAT"))
    return CMD_CAT;
  if (string_equals_ignore_case(s, "WRITE"))
    return CMD_WRITE;
  if (string_equals_ignore_case(s, "RM"))
    return CMD_RM;
  return CMD_INVALIDO;
}

static void *hexa_a_bytes(char *hexa, int *cantidad) {
  int len = strlen(hexa);
  if (len == 0 || len > 40 || len % 2 != 0)
    return NULL;

  for (int i = 0; i < len; i++) {
    if (!isxdigit((unsigned char)hexa[i]))
      return NULL;
  }

  int n = len / 2;
  uint8_t *bytes = malloc(n);
  for (int i = 0; i < n; i++) {
    unsigned int valor;
    sscanf(hexa + 2 * i, "%2x", &valor);
    bytes[i] = (uint8_t)valor;
  }
  *cantidad = n;
  return bytes;
}

static void comando_info(void) {
  mostrar("Firma: %.11s", fs.superbloque->firma);
  mostrar("Tamaño de bloque: %d", fs.superbloque->tam_bloque);
  mostrar("Cantidad de bloques: %d", fs.superbloque->cant_bloques);
  mostrar("Bloques de directorio: %d",
           fs.superbloque->bloques_directorio);
}

static void comando_ls(void) {
  int cant = (fs.superbloque->bloques_directorio * fs.superbloque->tam_bloque) /
             sizeof(t_entrada_directorio);
  int hay = 0;
  for (int i = 0; i < cant; i++) {
    if (fs.directorios[i].estado == 1) {
      mostrar("[%d] %s - Tamaño: %d - Bloque inicial: %d", i,
               fs.directorios[i].nombre, fs.directorios[i].tamanio,
               fs.directorios[i].bloque_inicial);
      hay++;
    }
  }
  if (!hay)
    mostrar("Directorio vacío");
}

static void comando_cat(char **partes) {
  if (!partes[1] || !partes[2]) {
    mostrar("Uso: CAT <nombre> <cantidad_bytes>");
    return;
  }
  int pedidos = atoi(partes[2]);
  if (pedidos <= 0) {
    mostrar("Cantidad de bytes inválida: %s", partes[2]);
    return;
  }

  int tamanio = 0;
  void *data = leer_checkpoint(partes[1], &tamanio);
  if (!data) {
    mostrar("No existe el checkpoint %s", partes[1]);
    return;
  }

  int a_mostrar = pedidos < tamanio ? pedidos : tamanio;
  char *hexa = string_new();
  for (int i = 0; i < a_mostrar; i++) {
    string_append_with_format(&hexa, "%02X ", ((uint8_t *)data)[i]);
  }
  mostrar("## Contenido de %s (%d bytes): %s", partes[1], a_mostrar,
           hexa);

  free(hexa);
  free(data);
}

static void comando_write(char **partes) {
  if (!partes[1] || !partes[2]) {
    mostrar("Uso: WRITE <nombre> <hexa>");
    return;
  }
  int cantidad = 0;
  void *data = hexa_a_bytes(partes[2], &cantidad);
  if (!data) {
    mostrar("Hexa inválido (máx. 20 bytes, pares de 0-9A-F): %s",
                partes[2]);
    return;
  }

  guardar_checkpoint(partes[1], data, cantidad);
  free(data);
}

static void comando_rm(char **partes) {
  if (!partes[1]) {
    mostrar("Uso: RM <nombre>");
    return;
  }
  eliminar_checkpoint(partes[1]);
}

void *consola(void *arg) {
  (void)arg;
  char *linea;

  // readline no debe atrapar las señales: así Ctrl+C (SIGINT) o kill
  // (SIGTERM) finalizan el Storage como cualquier otro módulo
  rl_catch_signals = 0;
  rl_catch_sigwinch = 0;
  // El eco de lo que se tipea va por stderr (misma terminal): no comparte el
  // buffer de stdout con los logs que escriben los otros hilos
  rl_outstream = stderr;

  while ((linea = readline("storage> ")) != NULL) {
    string_trim(&linea);
    if (!string_is_empty(linea)) {
      add_history(linea);

      char **partes = string_n_split(linea, 3, " ");
      for (int i = 0; partes[i]; i++) {
        string_trim(&partes[i]);
      }

      // compactar tokens vacíos (doble espacio entre palabras)
      int n = 0;
      for (int i = 0; partes[i]; i++) {
        if (string_is_empty(partes[i])) {
          free(partes[i]);
        } else {
          partes[n++] = partes[i];
        }
      }
      partes[n] = NULL;

      pthread_mutex_lock(&mutex_fs);
      switch (comando_desde_string(partes[0])) {
      case CMD_INFO:
        comando_info();
        break;
      case CMD_LS:
        comando_ls();
        break;
      case CMD_CAT:
        comando_cat(partes);
        break;
      case CMD_WRITE:
        comando_write(partes);
        break;
      case CMD_RM:
        comando_rm(partes);
        break;
      default:
        mostrar("Comando no reconocido: %s", partes[0]);
        break;
      }
      pthread_mutex_unlock(&mutex_fs);

      string_array_destroy(partes);
    }
    free(linea);
  }
  return NULL;
}