#ifndef CODIGO_OPERACION_H_
#define CODIGO_OPERACION_H_

// Mensaje de control
#define DESCONEXION -1

typedef enum {
  // ── Comunes ──────────────────────────
  MENSAJE,
  OK,
  ERROR,
  HANDSHAKE,
  HANDSHAKE_OK,

  // ── Planificador ↔ Core ──────────────

  // ── Planificador ↔ Placa ─────────────
  CREAR_JOB,
  FINALIZAR_JOB,

  // ── Core ↔ Placa ─────────────────────
  OBTENER_INSTRUCCION,
  OBTENER_INSTRUCCION_OK,

  // ── Planificador ↔ Storage ───────────
  SAVE_CHECKPOINT,
  LOAD_CHECKPOINT,
  DELETE_CHECKPOINT,
  STORAGE_OK,

} t_operacion;

#endif
