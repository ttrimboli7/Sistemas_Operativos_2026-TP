#ifndef PLACA_MEMORIA_H_
#define PLACA_MEMORIA_H_

#include "globalPlaca.h"

bool inicializar_memoria(void);
void finalizar_memoria(void);
bool memoria_crear_job(uint32_t jid);
void memoria_finalizar_job(uint32_t jid);
bool memoria_reservar_paginas(uint32_t jid, uint32_t cantidad);
bool memoria_leer(uint32_t jid, uint32_t direccion, void *destino, uint32_t tamanio);
bool memoria_escribir(uint32_t jid, uint32_t direccion, const void *origen,
uint32_t tamanio);

int memoria_obtener_marco(uint32_t jid, uint32_t numero_pagina, int *marco);

bool memoria_desbloquear_paginas(uint32_t jid);

bool memoria_cargar_pagina(uint32_t jid, uint32_t numero_pagina);

bool memoria_reservar(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica);

bool memoria_liberar(uint32_t jid, uint32_t direccion_logica);

bool memoria_leer_fisica(uint32_t jid, uint32_t direccion_fisica, void *destino, uint32_t tamanio);
bool memoria_escribir_fisica(uint32_t jid, uint32_t direccion_fisica, const void *origen, uint32_t tamanio);

bool extraer_uint32(t_paquete *p, uint32_t *valor);
void memoria_atender_leer(int socket, t_paquete *p);
void memoria_atender_escribir(int socket, t_paquete *p);
void memoria_atender_desbloquear(int socket, t_paquete *p);

typedef struct {
    uint32_t frames_totales;
    uint32_t frames_libres;
    uint32_t frames_lockeados;
    uint32_t jobs_activos;
    uint32_t slots_totales;
    uint32_t slots_ocupados;
} t_info;

typedef struct {
    uint32_t jid;
    uint32_t pag_residentes;
    uint32_t pag_totales;
} t_tls;

t_info obtener_info(void);

t_list *obtener_tls(void);

#endif