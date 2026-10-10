#include "jobInterpreter.h"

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
  return (uint32_t) atoi(operando);
}

void iniciar_ciclo_instruccion(uint32_t jid, t_registros registros) {
  pthread_mutex_lock(&mutex_estado);
  jid_actual = jid;
  registros_actuales = registros;
  ejecutando_job = true;
  hay_interrupcion = false;
  pthread_mutex_unlock(&mutex_estado);

  char* motivo_finalizacion = "FIN_QUANTUM";

  while (1) {
    pthread_mutex_lock(&mutex_estado);
    if (!ejecutando_job) {
      pthread_mutex_unlock(&mutex_estado);
      break;
    }
    pthread_mutex_unlock(&mutex_estado);

    // 1. FETCH
    log_info(logger, "## JID: %u - FETCH - Program Counter: %u", jid_actual, registros_actuales.PC);

    t_paquete* p_fetch = crear_paquete(OBTENER_INSTRUCCION);
    agregar_a_paquete(p_fetch, &jid_actual, sizeof(uint32_t));
    enviar_paquete(p_fetch, fd_placa);
    eliminar_paquete(p_fetch);

    t_paquete* resp_fetch = recibir_paquete(fd_placa);
    if (!resp_fetch || resp_fetch->operacion != OBTENER_INSTRUCCION_OK) {
      log_error(logger, "Error al recibir instrucción desde la Placa");
      if (resp_fetch) eliminar_paquete(resp_fetch);
      break;
    }

    uint32_t size_inst = 0;
    char* linea_instruccion = (char*) extraer_dato(resp_fetch, &size_inst);
    eliminar_paquete(resp_fetch);

    if (!linea_instruccion) {
      log_error(logger, "Instrucción nula recibida");
      break;
    }

    // 2. DECODE
    char** tokens = string_split(linea_instruccion, " ");
    char* cmd = tokens[0];
    bool pc_modificado = false;

    // 3. EXECUTE
    if (string_equals_ignore_case(cmd, "NOOP")) {
      log_info(logger, "## JID: %u - Ejecutando: NOOP -", jid_actual);
    } 
    else if (string_equals_ignore_case(cmd, "SET")) {
      log_info(logger, "## JID: %u - Ejecutando: SET - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest = val;
    } 
    else if (string_equals_ignore_case(cmd, "SUM")) {
      log_info(logger, "## JID: %u - Ejecutando: SUM - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest += val;
    } 
    else if (string_equals_ignore_case(cmd, "SUB")) {
      log_info(logger, "## JID: %u - Ejecutando: SUB - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest -= val;
    } 
    else if (string_equals_ignore_case(cmd, "JNZ")) {
      log_info(logger, "## JID: %u - Ejecutando: JNZ - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t val_reg = obtener_valor_operando(&registros_actuales, tokens[1]);
      uint32_t target_pc = (uint32_t) atoi(tokens[2]);
      if (val_reg != 0) {
        registros_actuales.PC = target_pc;
        pc_modificado = true;
      }
    } 
    else if (string_equals_ignore_case(cmd, "EXIT")) {
      log_info(logger, "## JID: %u - Ejecutando: EXIT -", jid_actual);
      motivo_finalizacion = "EXIT";
      ejecutando_job = false;
    }

    string_array_destroy(tokens);
    free(linea_instruccion);

    // 4. CHECK INTERRUPT
    pthread_mutex_lock(&mutex_estado);
    if (ejecutando_job) {
      if (hay_interrupcion) {
        log_info(logger, "## Interrupción recibida");
        motivo_finalizacion = "FIN_QUANTUM";
        ejecutando_job = false;
      } else if (!pc_modificado) {
        registros_actuales.PC++;
      }
    }
    pthread_mutex_unlock(&mutex_estado);
  }

  // Devolución de contexto al Planificador (Formato: JID + MOTIVO + REGISTROS)
  t_paquete* p_dev = crear_paquete(CONTEXTO_ACTUALIZADO);
  agregar_a_paquete(p_dev, &jid_actual, sizeof(uint32_t));
  agregar_a_paquete(p_dev, motivo_finalizacion, strlen(motivo_finalizacion) + 1);
  agregar_a_paquete(p_dev, &registros_actuales, sizeof(t_registros));
  enviar_paquete(p_dev, fd_planificador);
  eliminar_paquete(p_dev);

  pthread_mutex_lock(&mutex_estado);
  ejecutando_job = false;
  hay_interrupcion = false;
  pthread_mutex_unlock(&mutex_estado);
}
=======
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
  return (uint32_t) atoi(operando);
}

void iniciar_ciclo_instruccion(uint32_t jid, t_registros registros) {
  pthread_mutex_lock(&mutex_estado);
  jid_actual = jid;
  registros_actuales = registros;
  ejecutando_job = true;
  hay_interrupcion = false;
  pthread_mutex_unlock(&mutex_estado);

  char* motivo_finalizacion = "FIN_QUANTUM";

  while (1) {
    pthread_mutex_lock(&mutex_estado);
    if (!ejecutando_job) {
      pthread_mutex_unlock(&mutex_estado);
      break;
    }
    pthread_mutex_unlock(&mutex_estado);

    // 1. FETCH
    log_info(logger, "## JID: %u - FETCH - Program Counter: %u", jid_actual, registros_actuales.PC);

    t_paquete* p_fetch = crear_paquete(OBTENER_INSTRUCCION);
    agregar_a_paquete(p_fetch, &jid_actual, sizeof(uint32_t));
    enviar_paquete(p_fetch, fd_placa);
    eliminar_paquete(p_fetch);

    t_paquete* resp_fetch = recibir_paquete(fd_placa);
    if (!resp_fetch || resp_fetch->operacion != OBTENER_INSTRUCCION_OK) {
      log_error(logger, "Error al recibir instrucción desde la Placa");
      if (resp_fetch) eliminar_paquete(resp_fetch);
      break;
    }

    uint32_t size_inst = 0;
    char* linea_instruccion = (char*) extraer_dato(resp_fetch, &size_inst);
    eliminar_paquete(resp_fetch);

    if (!linea_instruccion) {
      log_error(logger, "Instrucción nula recibida");
      break;
    }

    // 2. DECODE
    char** tokens = string_split(linea_instruccion, " ");
    char* cmd = tokens[0];
    bool pc_modificado = false;

    // 3. EXECUTE
    if (string_equals_ignore_case(cmd, "NOOP")) {
      log_info(logger, "## JID: %u - Ejecutando: NOOP -", jid_actual);
    } 
    else if (string_equals_ignore_case(cmd, "SET")) {
      log_info(logger, "## JID: %u - Ejecutando: SET - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest = val;
    } 
    else if (string_equals_ignore_case(cmd, "SUM")) {
      log_info(logger, "## JID: %u - Ejecutando: SUM - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest += val;
    } 
    else if (string_equals_ignore_case(cmd, "SUB")) {
      log_info(logger, "## JID: %u - Ejecutando: SUB - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t* reg_dest = obtener_puntero_registro(&registros_actuales, tokens[1]);
      uint32_t val = obtener_valor_operando(&registros_actuales, tokens[2]);
      if (reg_dest) *reg_dest -= val;
    } 
    else if (string_equals_ignore_case(cmd, "JNZ")) {
      log_info(logger, "## JID: %u - Ejecutando: JNZ - %s %s", jid_actual, tokens[1], tokens[2]);
      uint32_t val_reg = obtener_valor_operando(&registros_actuales, tokens[1]);
      uint32_t target_pc = (uint32_t) atoi(tokens[2]);
      if (val_reg != 0) {
        registros_actuales.PC = target_pc;
        pc_modificado = true;
      }
    } 
    else if (string_equals_ignore_case(cmd, "EXIT")) {
      log_info(logger, "## JID: %u - Ejecutando: EXIT -", jid_actual);
      motivo_finalizacion = "EXIT";
      ejecutando_job = false;
    }

    string_array_destroy(tokens);
    free(linea_instruccion);

    // 4. CHECK INTERRUPT
    pthread_mutex_lock(&mutex_estado);
    if (ejecutando_job) {
      if (hay_interrupcion) {
        log_info(logger, "## Interrupción recibida");
        motivo_finalizacion = "FIN_QUANTUM";
        ejecutando_job = false;
      } else if (!pc_modificado) {
        registros_actuales.PC++;
      }
    }
    pthread_mutex_unlock(&mutex_estado);
  }

  // Devolución de contexto al Planificador (Formato: JID + MOTIVO + REGISTROS)
  t_paquete* p_dev = crear_paquete(CONTEXTO_ACTUALIZADO);
  agregar_a_paquete(p_dev, &jid_actual, sizeof(uint32_t));
  agregar_a_paquete(p_dev, motivo_finalizacion, strlen(motivo_finalizacion) + 1);
  agregar_a_paquete(p_dev, &registros_actuales, sizeof(t_registros));
  enviar_paquete(p_dev, fd_planificador);
  eliminar_paquete(p_dev);

  pthread_mutex_lock(&mutex_estado);
  ejecutando_job = false;
  hay_interrupcion = false;
  pthread_mutex_unlock(&mutex_estado);
}
>>>>>>> 8d94d56 (handshakes corregidos)
