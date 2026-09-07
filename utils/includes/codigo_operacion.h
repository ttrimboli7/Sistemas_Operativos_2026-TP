#ifndef CODIGO_OPERACION_H_
#define CODIGO_OPERACION_H_

// Mensaje de control
#define DESCONEXION -1

typedef enum {
  // ── Comunes ──────────────────────────
  MENSAJE,
  HANDSHAKE,
  HANDSHAKE_OK,
  OK,
  ERROR,

  // ── Handshakes por módulo ────────────
  HANDSHAKE_CORE,
  HANDSHAKE_PLACA,
  HANDSHAKE_STORAGE,

  // ── Planificador ↔ Core ──────────────
  DESPACHAR_PROCESO,
  INTERRUPCION,
  INIT_JOB,
  EXIT,
  ALLOC,
  FREE,
  LOAD_BATCH,
  LABEL,
  REPORT,
  PAGE_FAULT,

  // ── Core ↔ Placa (memoria) ───────────
  LEER_MEMORIA,
  ESCRIBIR_MEMORIA,
  GUARDAR_CONTEXTO,
  OBTENER_CONTEXTO,

  // ── Planificador ↔ Storage ───────────
  SAVE_CHECKPOINT,
  LOAD_CHECKPOINT,
  DELETE_CHECKPOINT,
  STORAGE_OK,
} t_operacion;

#endif
