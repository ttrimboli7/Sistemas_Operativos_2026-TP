#include "jobInterpreter.h"
#include <stdint.h>
#include <pthread.h>
#include <commons/string.h>
#include "globalCore.h"
#include "../../utils/includes/utils.h"


uint32_t* obtener_puntero_registro(t_registros* reg, char* nombre) {
  if (string_equals_ignore_case(nombre, "PC")) return &(reg->PC);
  if (string_equals_ignore_case(nombre, "P0")) return &(reg->P0);
  if (string_equals_ignore_case(nombre, "P1")) return &(reg->P1);
  if (string_equals_ignore_case(nombre, "P2")) return &(reg->P2);
  if (string_equals_ignore_case(nombre, "P3")) return &(reg->P3);
  if (string_equals_ignore_case(nombre, "P4")) return &(reg->P4);
  if (string_equals_ignore_case(nombre, "P5")) return &(reg->P5);
  if (string_equals_ignore_case(nombre, "AX")) return &(reg->AX);
  if (string_equals_ignore_case(nombre, "BX")) return &(reg->BX);
  if (string_equals_ignore_case(nombre, "CX")) return &(reg->CX);
  if (string_equals_ignore_case(nombre, "DX")) return &(reg->DX);
  if (string_equals_ignore_case(nombre, "E1")) return &(reg->E1);
  if (string_equals_ignore_case(nombre, "E2")) return &(reg->E2);
  if (string_equals_ignore_case(nombre, "E3")) return &(reg->E3);
  return NULL;
}

uint32_t obtener_valor_operando(t_registros* reg, char* operando) {
  uint32_t* ptr = obtener_puntero_registro(reg, operando);
  if (ptr != NULL) {
    return *ptr;
  }
  return (uint32_t) strtoul(operando, NULL, 10);
}

// Une tokens[1..] con espacios (los parámetros de la instrucción) para el log
static char* unir_parametros(char** tokens) {
  size_t total = 1;
  for (int i = 1; tokens[i] != NULL; i++) total += strlen(tokens[i]) + 1;
  char* r = calloc(total, 1);
  for (int i = 1; tokens[i] != NULL; i++) {
    if (i > 1) strcat(r, " ");
    strcat(r, tokens[i]);
  }
  return r;
}

// Ciclo de instrucción: Fetch -> Decode -> Execute -> Check Interrupt.
// Todo el estado del Job vive en variables locales: los globales del Core solo se usan
// para la interrupción, que escribe el hilo que lee el socket del Planificador.
void iniciar_ciclo_instruccion(uint32_t jid, t_registros reg) {
  const char* motivo = "FIN_QUANTUM";
  bool seguir = true;

  while (seguir) {
    // 1. FETCH
    log_info(logger, "## JID: %u - FETCH - Program Counter: %u", jid, reg.PC);

    t_paquete* p_fetch = crear_paquete(OBTENER_INSTRUCCION);
    agregar_a_paquete(p_fetch, &jid, sizeof(uint32_t));
    agregar_a_paquete(p_fetch, &reg.PC, sizeof(uint32_t));
    enviar_paquete(p_fetch, fd_placa);
    eliminar_paquete(p_fetch);

    t_paquete* resp_fetch = recibir_paquete(fd_placa);
    if (!resp_fetch || resp_fetch->operacion != OBTENER_INSTRUCCION_OK) {
      log_error(logger, "Error al recibir instruccion desde la Placa (JID: %u - PC: %u)", jid, reg.PC);
      if (resp_fetch) eliminar_paquete(resp_fetch);
      motivo = "EXIT";
      break;
    }

    uint32_t size_inst = 0;
    char* linea_instruccion = (char*) extraer_dato(resp_fetch, &size_inst);
    eliminar_paquete(resp_fetch);

    if (!linea_instruccion) {
      log_error(logger, "Instruccion nula recibida (JID: %u - PC: %u)", jid, reg.PC);
      motivo = "EXIT";
      break;
    }

    // 2. DECODE
    char** tokens = string_split(linea_instruccion, " ");
    char* cmd = tokens[0];
    bool pc_modificado = false;

    char* params = unir_parametros(tokens);
    log_info(logger, "## JID: %u - Ejecutando: %s - %s", jid, cmd, params);
    free(params);

    // 3. EXECUTE
    if (string_equals_ignore_case(cmd, "NOOP")) {
      // No hace nada: solo consume el ciclo
    }
    else if (string_equals_ignore_case(cmd, "SET")) {
      uint32_t* reg_dest = obtener_puntero_registro(&reg, tokens[1]);
      uint32_t val = obtener_valor_operando(&reg, tokens[2]);
      if (reg_dest) *reg_dest = val;
    }
    else if (string_equals_ignore_case(cmd, "SUM")) {
      uint32_t* reg_dest = obtener_puntero_registro(&reg, tokens[1]);
      uint32_t val = obtener_valor_operando(&reg, tokens[2]);
      if (reg_dest) *reg_dest += val;
    }
    else if (string_equals_ignore_case(cmd, "SUB")) {
      uint32_t* reg_dest = obtener_puntero_registro(&reg, tokens[1]);
      uint32_t val = obtener_valor_operando(&reg, tokens[2]);
      if (reg_dest) *reg_dest -= val;
    }
    else if (string_equals_ignore_case(cmd, "JNZ")) {
      uint32_t val_reg = obtener_valor_operando(&reg, tokens[1]);
      uint32_t target_pc = (uint32_t) strtoul(tokens[2], NULL, 10);
      if (val_reg != 0) {
        reg.PC = target_pc;
        pc_modificado = true;
      }
    }
    else if (string_equals_ignore_case(cmd, "INIT_JOB")) {
      // Syscall NO bloqueante: se pide al Planificador y se espera su OK sin liberar el Core
      t_paquete* p_sys = crear_paquete(SYSCALL_INIT_JOB);
      agregar_a_paquete(p_sys, &jid, sizeof(uint32_t));
      agregar_a_paquete(p_sys, tokens[1], strlen(tokens[1]) + 1);
      enviar_paquete(p_sys, fd_planificador);
      eliminar_paquete(p_sys);

      // La respuesta la lee atender_planificador (único lector del socket) y nos despierta
      sem_wait(&sem_respuesta_planificador);
    }
    else if (string_equals_ignore_case(cmd, "EXIT")) {
      motivo = "EXIT";
      seguir = false;
    }
    else {
      log_warning(logger, "Instruccion no implementada en este checkpoint: %s", cmd);
    }

    string_array_destroy(tokens);
    free(linea_instruccion);

    // 4. PC++ (si la instrucción no lo modificó) y CHECK INTERRUPT
    if (seguir) {
      if (!pc_modificado) {
        reg.PC++;
      }

      pthread_mutex_lock(&mutex_estado);
      if (hay_interrupcion) {
        hay_interrupcion = false;
        seguir = false;
        motivo = "FIN_QUANTUM";
        log_info(logger, "## Interrupción recibida");
      }
      pthread_mutex_unlock(&mutex_estado);
    }
  }

  log_info(logger, "## JID: %u - Contexto devuelto (%s): PC=%u AX=%u BX=%u CX=%u DX=%u P0=%u P1=%u P2=%u P3=%u P4=%u P5=%u E1=%u E2=%u E3=%u",
           jid, motivo, reg.PC, reg.AX, reg.BX, reg.CX, reg.DX,
           reg.P0, reg.P1, reg.P2, reg.P3, reg.P4, reg.P5, reg.E1, reg.E2, reg.E3);

  // Devolución de contexto al Planificador (Formato: JID + MOTIVO + REGISTROS).
  // Es lo ÚLTIMO que se hace: apenas se envía, el Planificador puede asignar otro Job a este Core.
  t_paquete* p_dev = crear_paquete(CONTEXTO_ACTUALIZADO);
  agregar_a_paquete(p_dev, &jid, sizeof(uint32_t));
  agregar_a_paquete(p_dev, (void*) motivo, strlen(motivo) + 1);
  agregar_a_paquete(p_dev, &reg, sizeof(t_registros));
  enviar_paquete(p_dev, fd_planificador);
  eliminar_paquete(p_dev);
}
