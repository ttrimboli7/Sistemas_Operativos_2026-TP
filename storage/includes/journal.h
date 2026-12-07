#ifndef JOURNAL_H_
#define JOURNAL_H_

#include <stdint.h>

// Callbacks de aplicación de modificaciones durante la recuperación.
// fn_flush se invoca tras aplicar cada asiento y antes de marcarlo APPLIED.
typedef void (*t_fn_rec_fat)(int entrada, uint32_t valor);
typedef void (*t_fn_rec_dir)(int entrada, int estado, const char *nombre,
                             uint32_t tamanio, uint32_t bloque_inicial);
typedef void (*t_fn_rec_write)(const char *nombre, int bloque, void *contenido,
                               int bytes);
typedef void (*t_fn_rec_flush)(void);

void journal_iniciar(const char *path_storage, int retardo_commit,
                     int sincronizar);
void journal_recuperar(t_fn_rec_fat fn_fat, t_fn_rec_dir fn_dir,
                       t_fn_rec_write fn_write, t_fn_rec_flush fn_flush);

uint32_t journal_iniciar_asiento(void);
void journal_op_dir(uint32_t id, int entrada, int estado, const char *nombre,
                    uint32_t tamanio, uint32_t bloque_inicial);
void journal_op_fat(uint32_t id, int entrada, uint32_t valor);
void journal_op_write(uint32_t id, const char *nombre, int bloque,
                      const void *contenido, int bytes);
void journal_commit(uint32_t id);
void journal_applied(uint32_t id);

#endif
