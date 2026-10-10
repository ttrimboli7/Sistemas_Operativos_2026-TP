#ifndef CODIGO_OPERACION_H_
#define CODIGO_OPERACION_H_

#define DESCONEXION -1

typedef enum {
  //  Comunes 
  MENSAJE,
  OK,
  ERROR,
  HANDSHAKE,
  HANDSHAKE_OK,

  //  Planificador con Core 
  EJECUTAR_JOB,
  INTERRUPCION_FIN_QUANTUM,
  CONTEXTO_ACTUALIZADO,      // Cuando el Core devuelve el Job por Syscall o Fin
  SYSCALL_INIT_JOB,          // Syscall no bloqueante para crear nuevo Job
  
  //  Core con Placa 

  //  Planificador con placa

  CREAR_JOB,
  FINALIZAR_JOB

  //  Planificador con Storage 
  SAVE_CHECKPOINT,
  LOAD_CHECKPOINT,
  DELETE_CHECKPOINT,
  STORAGE_OK,
} t_operacion;

typedef t_operacion op_code;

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
