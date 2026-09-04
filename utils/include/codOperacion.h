#ifndef COD_OPERACION_H_
#define COD_OPERACION_H_

typedef enum {

  HANDSHAKE,  // Handshake
  STORAGE_OK, // Confirmación de Storage a Planificador

  SAVE_CHECKPOINT,
  OK,
  ERROR,

} cod_operacion;

#endif