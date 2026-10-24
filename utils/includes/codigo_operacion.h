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

  // ── Core ↔ Placa (MMU y Traducción) ─
  OBTENER_MARCO,
  OBTENER_MARCO_OK,
  PAGE_FAULT,

  // ── Core ↔ Placa (Acceso a Memoria) ──
  LEER_MEMORIA,
  LEER_MEMORIA_OK,
  ESCRIBIR_MEMORIA,

  // ── Operaciones Internas Placa / Mem ──
  CARGAR_PAGINA,
  DESBLOQUEAR_PAGINAS,
  RESERVAR_MEMORIA,
  RESERVAR_MEMORIA_OK,
  LIBERAR_MEMORIA

} t_operacion;

#endif