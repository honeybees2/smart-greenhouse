#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdbool.h>
#include <stdint.h>
#include "sensors.h"

typedef enum {
    BOMBA_OCIOSA,
    BOMBA_IRRIGANDO,
    BOMBA_COOLDOWN
} bomba_estado_t;

typedef struct {
    /* saidas logicas (true = ligado) */
    bool bomba;
    bool cooler;
    bool lampada;

    /* maquina de estados da irrigacao pulsada */
    bomba_estado_t bomba_estado;
    uint64_t       bomba_t0_ms;        /* inicio do estado atual */

    /* arbitro de partidas (protecao da fonte de 12 V) */
    uint64_t ultima_partida_ms;
    bool     houve_partida;

    /* a carga quer ligar mas esta esperando sua vez (so informativo) */
    bool bomba_aguardando;
    bool cooler_aguardando;
    bool lampada_aguardando;
} controller_t;

void controller_init(controller_t *c);

/* Um ciclo de controle. now_ms = relogio monotonico em milissegundos. */
void controller_step(controller_t *c, const sensors_data_t *s, uint64_t now_ms);

const char *controller_nome_estado_bomba(bomba_estado_t e);

#endif /* CONTROLLER_H */
