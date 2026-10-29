#ifndef CODIGO_OPERACION_H_
#define CODIGO_OPERACION_H_

#define DESCONEXION -1

typedef enum {
  // ── Comunes ──────────────────────────
  MENSAJE,
  OK,
  ERROR,
  HANDSHAKE,
  HANDSHAKE_OK,

  // ── Planificador ↔ Core ──────────────
  EJECUTAR_JOB,
  INTERRUPCION_FIN_QUANTUM,
  CONTEXTO_ACTUALIZADO,
  SYSCALL_INIT_JOB,

  // ── Core ↔ Placa (Instrucciones) ─────
  OBTENER_INSTRUCCION,
  OBTENER_INSTRUCCION_OK,

  // ── Planificador ↔ Placa ─────────────
  CREAR_JOB,
  FINALIZAR_JOB,

  // ── Planificador ↔ Storage ───────────
  SAVE_CHECKPOINT,
  LOAD_CHECKPOINT,
  DELETE_CHECKPOINT,
  STORAGE_OK,

  //  Core con Placa (MMU y Traducción)
  OBTENER_MARCO,
  OBTENER_MARCO_OK,
  PAGE_FAULT,

  //  Core con Placa (Acceso a Memoria)
  //  El Planificador también usa LEER_MEMORIA / ESCRIBIR_MEMORIA contra la Placa:
  //    LEER_MEMORIA:    [jid][dir_fisica][tam]        -> LEER_MEMORIA_OK [bytes] | ERROR
  //    ESCRIBIR_MEMORIA: [jid][dir_fisica][tam][bytes] -> OK | ERROR
  LEER_MEMORIA,
  LEER_MEMORIA_OK,
  ESCRIBIR_MEMORIA,

  //  Operaciones internas Placa / Memoria
  //  El Planificador las usa contra la Placa (pedido/respuesta):
  //    CARGAR_PAGINA:       [jid][nro_pagina]        -> OK | ERROR
  //    DESBLOQUEAR_PAGINAS: [jid]                    -> OK
  //    RESERVAR_MEMORIA:    [jid][tamaño]            -> RESERVAR_MEMORIA_OK [dir_logica] | ERROR
  //    LIBERAR_MEMORIA:     [jid][dir_logica]        -> OK | ERROR
  //  Core -> Planificador (ALLOC y FREE, no bloqueantes) usan el mismo formato:
  //    RESERVAR_MEMORIA [jid][tamaño] -> RESERVAR_MEMORIA_OK [dir_logica] | ERROR
  //    LIBERAR_MEMORIA  [jid][dir_logica] -> OK | ERROR
  //    (ante ERROR el Core devuelve el Job con motivo EXIT y el Planificador lo finaliza)
  CARGAR_PAGINA,
  DESBLOQUEAR_PAGINAS,
  RESERVAR_MEMORIA,
  RESERVAR_MEMORIA_OK,
  LIBERAR_MEMORIA,

} t_operacion;

#endif