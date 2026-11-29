#include "controller.h"
#include "config.h"

void controller_init(controller_t *c)
{
    c->bomba = false;
    c->cooler = false;
    c->lampada = false;
    c->bomba_estado = BOMBA_OCIOSA;
    c->bomba_t0_ms = 0;
    c->ultima_partida_ms = 0;
    c->houve_partida = false;
    c->bomba_aguardando = false;
    c->cooler_aguardando = false;
    c->lampada_aguardando = false;
}

const char *controller_nome_estado_bomba(bomba_estado_t e)
{
    switch (e) {
    case BOMBA_OCIOSA:     return "ociosa";
    case BOMBA_IRRIGANDO:  return "irrigando";
    case BOMBA_COOLDOWN:   return "cooldown";
    }
    return "?";
}

/* Arbitro de partidas: a fonte de 12 V so tolera uma partida de motor por
 * vez. Desligar e sempre imediato; LIGAR exige que nenhuma outra carga
 * (cooler ou bomba) tenha partido nos ultimos PARTIDA_INTERVALO_MS. */
static bool partida_liberada(const controller_t *c, uint64_t now_ms)
{
    return !c->houve_partida ||
           now_ms - c->ultima_partida_ms >= PARTIDA_INTERVALO_MS;
}

static void registrar_partida(controller_t *c, uint64_t now_ms)
{
    c->ultima_partida_ms = now_ms;
    c->houve_partida = true;
}

void controller_step(controller_t *c, const sensors_data_t *s, uint64_t now_ms)
{
    c->bomba_aguardando = false;
    c->cooler_aguardando = false;
    c->lampada_aguardando = false;

    /* --- Cooler: histerese 25.5 / 28.0 C. Sem dado valido: desligado. --- */
    bool cooler_quer = false;
    if (s->sht_valido) {
        if (c->cooler)
            cooler_quer = s->temp_c > TEMP_COOLER_DESLIGA_C;
        else
            cooler_quer = s->temp_c >= TEMP_COOLER_LIGA_C;
    }

    if (!cooler_quer) {
        c->cooler = false;
    } else if (!c->cooler) {
        if (partida_liberada(c, now_ms)) {
            c->cooler = true;
            registrar_partida(c, now_ms);
        } else {
            c->cooler_aguardando = true;
        }
    }

    /* --- Lampada (relé, 12V).
     *     Histerese 300 / 600 lux. Sem dado valido: desligada. --- */
    bool lampada_quer = c->lampada;
     if (!s->lux_valido)
        lampada_quer = false;
    else if (!c->lampada && s->lux <= LUX_LAMPADA_LIGA)
        lampada_quer = true;
    else if (c->lampada && s->lux >= LUX_LAMPADA_DESLIGA)
        lampada_quer = false;

    if(!lampada_quer) {
        c->lampada = false;
    } else if (!c->lampada){
        if (partida_liberada(c, now_ms)){
            c->lampada = true;
            registrar_partida (c, now_ms);
        } else {
            c->lampada_aguardando = true;
        }
    }

    /* --- Bomba: irrigacao pulsada (3 s ligada, 30 s de cooldown) --- */
    switch (c->bomba_estado) {
    case BOMBA_OCIOSA:
        if (s->solo_valido && s->solo_pct < SOLO_LIMIAR_PCT) {
            if (partida_liberada(c, now_ms)) {
                c->bomba = true;
                c->bomba_estado = BOMBA_IRRIGANDO;
                c->bomba_t0_ms = now_ms;       /* os 3 s contam da partida real */
                registrar_partida(c, now_ms);
            } else {
                c->bomba_aguardando = true;
            }
        }
        break;

    case BOMBA_IRRIGANDO:
        /* termina por tempo, ou na hora se o dado do solo ficou invalido */
        if (!s->solo_valido || now_ms - c->bomba_t0_ms >= BOMBA_MAX_MS) {
            c->bomba = false;
            c->bomba_estado = BOMBA_COOLDOWN;
            c->bomba_t0_ms = now_ms;
        }
        break;

    case BOMBA_COOLDOWN:
        if (now_ms - c->bomba_t0_ms >= BOMBA_COOLDOWN_MS){
            c->bomba_estado = BOMBA_OCIOSA;
        }
        break;
    }
}
