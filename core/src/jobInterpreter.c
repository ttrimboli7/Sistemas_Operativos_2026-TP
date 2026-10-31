#include "jobInterpreter.h"
#include "core_placa.h"
#include "mmu.h"
#include <commons/string.h>
#include <pthread.h>
#include <stdint.h>

#define MAX_TOKENS 8

// ═══════════════════════════════════════════════════════════════════════════
// Registros y operandos
// ═══════════════════════════════════════════════════════════════════════════

uint32_t* obtener_puntero_registro(t_registros* reg, char* nombre) {
  if (nombre == NULL) return NULL;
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

// El operando puede ser el nombre de un registro o un número decimal
uint32_t obtener_valor_operando(t_registros* reg, char* operando) {
  uint32_t* ptr = obtener_puntero_registro(reg, operando);
  if (ptr != NULL) {
    return *ptr;
  }
  return (uint32_t) strtoul(operando, NULL, 10);
}

// ═══════════════════════════════════════════════════════════════════════════
// Decode
// ═══════════════════════════════════════════════════════════════════════════

typedef enum {
  INS_NOOP, INS_SET, INS_SUM, INS_SUB, INS_JNZ,
  INS_FORWARD, INS_BACKWARD, INS_UPDATE,
  INS_INIT_JOB, INS_ALLOC, INS_FREE,
  INS_LOAD_BATCH, INS_LABEL, INS_REPORT,
  INS_SAVE_CHECKPOINT, INS_LOAD_CHECKPOINT, INS_DELETE_CHECKPOINT,
  INS_EXIT, INS_DESCONOCIDA
} t_codigo_ins;

static const struct {
  const char* nombre;
  t_codigo_ins codigo;
  int nargs;
} TABLA_INSTRUCCIONES[] = {
  {"NOOP", INS_NOOP, 0},
  {"SET", INS_SET, 2},
  {"SUM", INS_SUM, 2},
  {"SUB", INS_SUB, 2},
  {"JNZ", INS_JNZ, 2},
  {"FORWARD", INS_FORWARD, 4},
  {"BACKWARD", INS_BACKWARD, 4},
  {"UPDATE", INS_UPDATE, 3},
  {"INIT_JOB", INS_INIT_JOB, 1},
  {"ALLOC", INS_ALLOC, 2},
  {"FREE", INS_FREE, 1},
  {"LOAD_BATCH", INS_LOAD_BATCH, 3},
  {"LABEL", INS_LABEL, 2},
  {"REPORT", INS_REPORT, 2},
  {"SAVE_CHECKPOINT", INS_SAVE_CHECKPOINT, 3},
  {"LOAD_CHECKPOINT", INS_LOAD_CHECKPOINT, 3},
  {"DELETE_CHECKPOINT", INS_DELETE_CHECKPOINT, 1},
  {"EXIT", INS_EXIT, 0},
};

typedef struct {
  char* linea;                 // copia de trabajo (los tokens apuntan acá adentro)
  char* tokens[MAX_TOKENS + 1];
  int cant;                    // incluye el nombre de la instrucción
  t_codigo_ins codigo;
  const char* nombre;          // nombre canónico (string estático)
} t_instruccion;

static void decodificar(const char* texto, t_instruccion* in) {
  in->linea = strdup(texto);
  in->cant = 0;
  in->codigo = INS_DESCONOCIDA;
  in->nombre = NULL;
  memset(in->tokens, 0, sizeof(in->tokens));

  // Se tolera más de un espacio, tabs y '\r' (archivos con fin de línea de Windows)
  char* save = NULL;
  for (char* t = strtok_r(in->linea, " \t\r\n", &save); t != NULL && in->cant < MAX_TOKENS;
       t = strtok_r(NULL, " \t\r\n", &save)) {
    in->tokens[in->cant++] = t;
  }

  if (in->cant == 0) return;
  for (size_t i = 0; i < sizeof(TABLA_INSTRUCCIONES) / sizeof(TABLA_INSTRUCCIONES[0]); i++) {
    if (string_equals_ignore_case(in->tokens[0], (char*) TABLA_INSTRUCCIONES[i].nombre)) {
      in->codigo = TABLA_INSTRUCCIONES[i].codigo;
      in->nombre = TABLA_INSTRUCCIONES[i].nombre;
      if (in->cant - 1 < TABLA_INSTRUCCIONES[i].nargs) {
        in->codigo = INS_DESCONOCIDA; // faltan parámetros: no se puede ejecutar
      }
      return;
    }
  }
}

static void liberar_instruccion(t_instruccion* in) {
  free(in->linea);
}

// ═══════════════════════════════════════════════════════════════════════════
// Resultado de la ejecución de una instrucción
// ═══════════════════════════════════════════════════════════════════════════

typedef struct {
  const char* motivo;      // NULL: el Job sigue ejecutando. Si no, se lo devuelve al Planificador con este motivo
  bool pc_modificado;      // la instrucción cambió el PC: no se suma 1 al final del ciclo
  bool avanzar_pc;         // al devolver el Job por una syscall, el PC debe apuntar a la instrucción siguiente
  bool mantener_locks;     // syscall sobre memoria: las páginas siguen lockeadas hasta que el Planificador las libere
  bool abortar;            // se cayó el Planificador: no hay a quién devolverle el Job
  // Datos extra para el Planificador
  bool tiene_pagina;
  uint32_t pagina;
  char* nombre;
  bool tiene_rango;
  t_segmento* segs;
  uint32_t cant_segs;
} t_resultado;

static void liberar_resultado(t_resultado* res) {
  free(res->nombre);
  free(res->segs);
}

static void devolver_con_error(t_resultado* res) {
  res->motivo = "EXIT";
}

// Traduce un rango; si hay Page Fault o error deja en `res` el motivo con el que hay que devolver el Job
static bool traducir_o_devolver(t_mmu_ctx* mmu, t_resultado* res, uint32_t dir_logica,
                                uint32_t tam, t_segmento** segs, uint32_t* cant) {
  uint32_t pagina = 0;
  switch (mmu_traducir_rango(mmu, dir_logica, tam, segs, cant, &pagina)) {
    case MMU_OK:
      return true;
    case MMU_PAGE_FAULT:
      res->motivo = "PAGE_FAULT";
      res->tiene_pagina = true;
      res->pagina = pagina;
      return false;
    default:
      devolver_con_error(res);
      return false;
  }
}

// ═══════════════════════════════════════════════════════════════════════════
// Execute: instrucciones básicas
// ═══════════════════════════════════════════════════════════════════════════

static void ejecutar_aritmetica(t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t* destino = obtener_puntero_registro(reg, in->tokens[1]);
  if (destino == NULL) {
    log_error_seguro(logger, "Registro inválido: %s", in->tokens[1]);
    devolver_con_error(res);
    return;
  }
  uint32_t valor = obtener_valor_operando(reg, in->tokens[2]);

  if (in->codigo == INS_SET) *destino = valor;
  else if (in->codigo == INS_SUM) *destino += valor;
  else *destino -= valor;

  if (destino == &reg->PC) {
    res->pc_modificado = true;
  }
}

static void ejecutar_jnz(t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t valor = obtener_valor_operando(reg, in->tokens[1]);
  if (valor != 0) {
    reg->PC = (uint32_t) strtoul(in->tokens[2], NULL, 10);
    res->pc_modificado = true;
  }
}

// ═══════════════════════════════════════════════════════════════════════════
// Execute: instrucciones de entrenamiento
// ═══════════════════════════════════════════════════════════════════════════

// FORWARD  Pesos Entrada Salida Acumulador   : E1=[Pesos] E2=[Entrada]; acc += E1*E2; E3=acc; [Salida]=E3
// BACKWARD Pesos Activ. Gradientes Acumulador: E1=[Pesos] E2=[Activ.];   acc -= E1*E2; E3=acc; [Grad.]=E3
// UPDATE   Gradientes Estado Pesos           : E1=[Grad.] E2=[Estado] E3=[Pesos]; E2=(E2+E1)/2; E3=E3-E2;
//                                              [Estado]=E2; [Pesos]=E3
static void ejecutar_entrenamiento(t_mmu_ctx* mmu, t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t* E[3] = {&reg->E1, &reg->E2, &reg->E3};
  uint32_t dir[3];
  bool leer[3] = {false, false, false};
  bool escribir[3] = {false, false, false};
  uint32_t* acumulador = NULL;

  for (int i = 0; i < 3; i++) {
    dir[i] = obtener_valor_operando(reg, in->tokens[1 + i]);
  }

  if (in->codigo == INS_UPDATE) {
    leer[0] = leer[1] = leer[2] = true;   // E3 = E3 - E2 también consume E3
    escribir[1] = escribir[2] = true;     // se modifican E2 y E3
  } else {
    acumulador = obtener_puntero_registro(reg, in->tokens[4]);
    if (acumulador == NULL) {
      log_error_seguro(logger, "Registro acumulador inválido: %s", in->tokens[4]);
      devolver_con_error(res);
      return;
    }
    leer[0] = leer[1] = true;             // solo se leen E1 y E2
    escribir[2] = true;                   // se modifica E3
  }

  t_segmento* segs[3] = {NULL, NULL, NULL};
  uint32_t cant[3] = {0, 0, 0};
  bool ok = true;

  // 1) Todas las traducciones antes de tocar memoria o registros del Job
  for (int i = 0; i < 3 && ok; i++) {
    if (leer[i] || escribir[i]) {
      ok = traducir_o_devolver(mmu, res, dir[i], sizeof(uint32_t), &segs[i], &cant[i]);
    }
  }

  // 2) Carga de los registros de entrenamiento que la instrucción consume
  for (int i = 0; i < 3 && ok; i++) {
    if (leer[i] && !mem_leer(mmu->jid, segs[i], cant[i], E[i])) {
      devolver_con_error(res);
      ok = false;
    }
  }

  // 3) Operación
  if (ok) {
    if (in->codigo == INS_FORWARD) {
      *acumulador = *acumulador + reg->E1 * reg->E2;
      reg->E3 = *acumulador;
    } else if (in->codigo == INS_BACKWARD) {
      *acumulador = *acumulador - reg->E1 * reg->E2;
      reg->E3 = *acumulador;
    } else {
      reg->E2 = (reg->E2 + reg->E1) / 2;
      reg->E3 = reg->E3 - reg->E2;
    }
  }

  // 4) Los registros de entrenamiento modificados se escriben en la memoria del Job
  for (int i = 0; i < 3 && ok; i++) {
    if (escribir[i] && !mem_escribir(mmu->jid, segs[i], cant[i], E[i])) {
      devolver_con_error(res);
      ok = false;
    }
  }

  for (int i = 0; i < 3; i++) free(segs[i]);
}

// ═══════════════════════════════════════════════════════════════════════════
// Execute: syscalls
// ═══════════════════════════════════════════════════════════════════════════

// Envía una syscall no bloqueante al Planificador y espera su respuesta.
// Devuelve false si se cayó el Planificador (res->abortar queda en true).
static bool syscall_no_bloqueante(t_paquete* paquete, t_resultado* res, int* operacion, uint32_t* dato) {
  pthread_mutex_lock(&mutex_estado);
  esperando_respuesta = true;
  pthread_mutex_unlock(&mutex_estado);

  int rc = enviar_paquete(paquete, fd_planificador);
  eliminar_paquete(paquete);

  if (rc == 0) {
    sem_wait(&sem_respuesta_planificador);
  }

  pthread_mutex_lock(&mutex_estado);
  esperando_respuesta = false;
  *operacion = (rc == 0) ? respuesta_operacion : DESCONEXION;
  *dato = respuesta_dato;
  pthread_mutex_unlock(&mutex_estado);

  if (*operacion == DESCONEXION) {
    res->abortar = true;
    return false;
  }
  return true;
}

static void ejecutar_init_job(uint32_t jid, t_instruccion* in, t_resultado* res) {
  t_paquete* p = crear_paquete(SYSCALL_INIT_JOB);
  agregar_a_paquete(p, &jid, sizeof(uint32_t));
  agregar_a_paquete(p, in->tokens[1], strlen(in->tokens[1]) + 1);

  int op; uint32_t dato;
  if (syscall_no_bloqueante(p, res, &op, &dato) && op != OK) {
    log_error_seguro(logger, "## JID: %u - El Planificador rechazó INIT_JOB", jid);
    devolver_con_error(res);
  }
}

static void ejecutar_alloc(uint32_t jid, t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t* destino = obtener_puntero_registro(reg, in->tokens[1]);
  if (destino == NULL) {
    log_error_seguro(logger, "Registro inválido: %s", in->tokens[1]);
    devolver_con_error(res);
    return;
  }
  uint32_t tam = obtener_valor_operando(reg, in->tokens[2]);

  t_paquete* p = crear_paquete(RESERVAR_MEMORIA);
  agregar_a_paquete(p, &jid, sizeof(uint32_t));
  agregar_a_paquete(p, &tam, sizeof(uint32_t));

  int op; uint32_t dir_logica;
  if (!syscall_no_bloqueante(p, res, &op, &dir_logica)) return;

  if (op != RESERVAR_MEMORIA_OK) {
    log_error_seguro(logger, "## JID: %u - ALLOC de %u bytes rechazado: se finaliza el Job", jid, tam);
    devolver_con_error(res);
    return;
  }
  *destino = dir_logica;
  if (destino == &reg->PC) res->pc_modificado = true;
}

static void ejecutar_free(uint32_t jid, t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t dir_logica = obtener_valor_operando(reg, in->tokens[1]);

  t_paquete* p = crear_paquete(LIBERAR_MEMORIA);
  agregar_a_paquete(p, &jid, sizeof(uint32_t));
  agregar_a_paquete(p, &dir_logica, sizeof(uint32_t));

  int op; uint32_t dato;
  if (!syscall_no_bloqueante(p, res, &op, &dato)) return;

  if (op != OK) {
    log_error_seguro(logger, "## JID: %u - FREE de la dirección %u rechazado: se finaliza el Job", jid, dir_logica);
    devolver_con_error(res);
  }
}

// Syscalls bloqueantes que operan sobre la memoria del Job (LOAD_BATCH, LABEL, REPORT, SAVE/LOAD_CHECKPOINT):
// se traduce el rango a un par [DireccionFisica;Tamaño] por página y se devuelve el Job al Planificador,
// dejando las páginas lockeadas.
static void ejecutar_syscall_memoria(t_mmu_ctx* mmu, t_registros* reg, t_instruccion* in, t_resultado* res) {
  bool con_nombre = (in->codigo == INS_LOAD_BATCH || in->codigo == INS_SAVE_CHECKPOINT ||
                     in->codigo == INS_LOAD_CHECKPOINT);
  int i_dir = con_nombre ? 2 : 1;
  int i_tam = con_nombre ? 3 : 2;

  uint32_t dir_logica = obtener_valor_operando(reg, in->tokens[i_dir]);
  uint32_t tam = obtener_valor_operando(reg, in->tokens[i_tam]);

  t_segmento* segs = NULL;
  uint32_t cant = 0;
  if (!traducir_o_devolver(mmu, res, dir_logica, tam, &segs, &cant)) {
    return;
  }

  res->motivo = in->nombre;
  res->avanzar_pc = true;
  res->mantener_locks = true;
  res->tiene_rango = true;
  res->segs = segs;
  res->cant_segs = cant;
  if (con_nombre) res->nombre = strdup(in->tokens[1]);
}

// ═══════════════════════════════════════════════════════════════════════════
// Execute
// ═══════════════════════════════════════════════════════════════════════════

static void ejecutar_instruccion(t_mmu_ctx* mmu, t_registros* reg, t_instruccion* in, t_resultado* res) {
  uint32_t jid = mmu->jid;

  switch (in->codigo) {
    case INS_NOOP:
      break; // consume solamente el tiempo del ciclo
    case INS_SET:
    case INS_SUM:
    case INS_SUB:
      ejecutar_aritmetica(reg, in, res);
      break;
    case INS_JNZ:
      ejecutar_jnz(reg, in, res);
      break;
    case INS_FORWARD:
    case INS_BACKWARD:
    case INS_UPDATE:
      ejecutar_entrenamiento(mmu, reg, in, res);
      break;
    case INS_INIT_JOB:
      ejecutar_init_job(jid, in, res);
      break;
    case INS_ALLOC:
      ejecutar_alloc(jid, reg, in, res);
      break;
    case INS_FREE:
      ejecutar_free(jid, reg, in, res);
      break;
    case INS_LOAD_BATCH:
    case INS_LABEL:
    case INS_REPORT:
    case INS_SAVE_CHECKPOINT:
    case INS_LOAD_CHECKPOINT:
      ejecutar_syscall_memoria(mmu, reg, in, res);
      break;
    case INS_DELETE_CHECKPOINT:
      res->motivo = in->nombre;
      res->avanzar_pc = true;
      res->nombre = strdup(in->tokens[1]);
      break;
    case INS_EXIT:
      res->motivo = "EXIT";
      break;
    default:
      log_error_seguro(logger, "## JID: %u - Instrucción inválida o incompleta: %s", jid,
                       in->cant > 0 ? in->tokens[0] : "(vacía)");
      devolver_con_error(res);
      break;
  }
}

// ═══════════════════════════════════════════════════════════════════════════
// Devolución del Job al Planificador
// ═══════════════════════════════════════════════════════════════════════════

// Formato: [jid][motivo][registros] + datos extra según el motivo:
//   PAGE_FAULT:                          [nro_pagina]
//   LOAD_BATCH / SAVE / LOAD_CHECKPOINT: [nombre][cantidad][dir_fisica][tam]...
//   LABEL / REPORT:                      [cantidad][dir_fisica][tam]...
//   DELETE_CHECKPOINT:                   [nombre]
static void devolver_job(uint32_t jid, const char* motivo, const t_registros* reg, const t_resultado* res) {
  t_paquete* p = crear_paquete(CONTEXTO_ACTUALIZADO);
  agregar_a_paquete(p, &jid, sizeof(uint32_t));
  agregar_a_paquete(p, (void*) motivo, strlen(motivo) + 1);
  agregar_a_paquete(p, (void*) reg, sizeof(t_registros));

  if (res->tiene_pagina) {
    agregar_a_paquete(p, (void*) &res->pagina, sizeof(uint32_t));
  }
  if (res->nombre != NULL) {
    agregar_a_paquete(p, res->nombre, strlen(res->nombre) + 1);
  }
  if (res->tiene_rango) {
    agregar_a_paquete(p, (void*) &res->cant_segs, sizeof(uint32_t));
    for (uint32_t i = 0; i < res->cant_segs; i++) {
      agregar_a_paquete(p, &res->segs[i].dir_fisica, sizeof(uint32_t));
      agregar_a_paquete(p, &res->segs[i].tam, sizeof(uint32_t));
    }
  }

  enviar_paquete(p, fd_planificador);
  eliminar_paquete(p);
}

// ═══════════════════════════════════════════════════════════════════════════
// Ciclo de instrucción: Fetch -> Decode -> Execute -> Check Interrupt
// ═══════════════════════════════════════════════════════════════════════════

static char* unir_parametros(t_instruccion* in) {
  size_t total = 1;
  for (int i = 1; i < in->cant; i++) total += strlen(in->tokens[i]) + 1;
  char* r = calloc(total, 1);
  for (int i = 1; i < in->cant; i++) {
    if (i > 1) strcat(r, " ");
    strcat(r, in->tokens[i]);
  }
  return r;
}

void iniciar_ciclo_instruccion(uint32_t jid, t_registros reg) {
  const char* motivo = "EXIT";
  t_resultado res_final = {0};
  bool devolver = true;

  pthread_mutex_lock(&mutex_estado);
  jid_actual = jid;
  pthread_mutex_unlock(&mutex_estado);

  while (1) {
    // 1. FETCH
    log_info_seguro(logger, "## JID: %u - FETCH - Program Counter: %u", jid, reg.PC);

    t_paquete* p_fetch = crear_paquete(OBTENER_INSTRUCCION);
    agregar_a_paquete(p_fetch, &jid, sizeof(uint32_t));
    agregar_a_paquete(p_fetch, &reg.PC, sizeof(uint32_t));
    t_paquete* resp_fetch = placa_pedir(p_fetch);
    eliminar_paquete(p_fetch);

    char* linea = NULL;
    if (resp_fetch->operacion == OBTENER_INSTRUCCION_OK) {
      uint32_t size = 0;
      linea = (char*) extraer_dato(resp_fetch, &size);
    }
    eliminar_paquete(resp_fetch);

    if (linea == NULL) {
      log_error_seguro(logger, "No se pudo obtener la instrucción (JID: %u - PC: %u): se finaliza el Job", jid, reg.PC);
      motivo = "EXIT";
      break;
    }

    // 2. DECODE
    t_instruccion in;
    decodificar(linea, &in);
    free(linea);

    char* params = unir_parametros(&in);
    log_info_seguro(logger, "## JID: %u - Ejecutando: %s - %s", jid, in.cant > 0 ? in.tokens[0] : "", params);
    free(params);

    // 3. EXECUTE
    t_mmu_ctx mmu;
    mmu_iniciar(&mmu, jid);
    t_resultado res = {0};
    ejecutar_instruccion(&mmu, &reg, &in, &res);
    liberar_instruccion(&in);

    if (res.abortar) {
      // Se cayó el Planificador: no hay a quién devolverle el Job
      liberar_resultado(&res);
      devolver = false;
      break;
    }

    if (res.motivo != NULL) {
      // El Job vuelve al Planificador (syscall bloqueante, Page Fault, EXIT o error)
      if (res.avanzar_pc) reg.PC++;
      if (!res.mantener_locks) mmu_deslockear(&mmu); // las syscalls de memoria quedan lockeadas hasta que el Planificador las libere
      motivo = res.motivo;
      res_final = res;
      break;
    }

    // Fin del ciclo exitoso: PC + 1 (salvo que la instrucción lo haya modificado) y se liberan las páginas lockeadas
    if (!res.pc_modificado) reg.PC++;
    mmu_deslockear(&mmu);
    liberar_resultado(&res);

    // 4. CHECK INTERRUPT
    bool interrumpido = false;
    pthread_mutex_lock(&mutex_estado);
    if (hay_interrupcion) {
      hay_interrupcion = false;
      interrumpido = true;
    }
    pthread_mutex_unlock(&mutex_estado);

    if (interrumpido) {
      log_info_seguro(logger, "## Interrupción recibida");
      motivo = "FIN_QUANTUM";
      break;
    }
  }

  log_debug_seguro(logger, "## JID: %u - Contexto devuelto (%s): PC=%u AX=%u BX=%u CX=%u DX=%u P0=%u P1=%u P2=%u P3=%u P4=%u P5=%u E1=%u E2=%u E3=%u",
                   jid, motivo, reg.PC, reg.AX, reg.BX, reg.CX, reg.DX,
                   reg.P0, reg.P1, reg.P2, reg.P3, reg.P4, reg.P5, reg.E1, reg.E2, reg.E3);

  // El Core queda libre ANTES de avisarle al Planificador: apenas reciba el contexto puede despachar otro Job
  pthread_mutex_lock(&mutex_estado);
  ejecutando_job = false;
  pthread_mutex_unlock(&mutex_estado);

  if (devolver) {
    devolver_job(jid, motivo, &reg, &res_final);
  }
  liberar_resultado(&res_final);
}
