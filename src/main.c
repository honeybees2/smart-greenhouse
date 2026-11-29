/* Estufa Inteligente - BeagleBone Black (user space, via sysfs)
 *
 * Uso: estufa [-n ciclos] [-i periodo_ms]
 *   -n  numero de ciclos (0 = infinito, padrao)
 *   -i  periodo do laco em ms (padrao: LOOP_PERIODO_MS)
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "config.h"
#include "controller.h"
#include "gpio_sysfs.h"
#include "oled_ssd1306.h"
#include "sensors.h"

static volatile sig_atomic_t g_rodando = 1;

static void ao_receber_sinal(int sig)
{
    (void)sig;
    g_rodando = 0;
}

static void instalar_sinais(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = ao_receber_sinal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;             /* sem SA_RESTART: interrompe o nanosleep */
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static void dormir_ms(unsigned ms)
{
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);        /* retorna cedo com EINTR em SIGINT/SIGTERM */
}

/* Aplica no hardware apenas o que mudou. Retorna 0 ou -errno (falha critica).
 * O controlador ja garante que cooler e bomba nao partem juntos. */
static int aplicar_atuadores(const controller_t *c, controller_t *aplicado)
{
    int r;

    if (c->cooler != aplicado->cooler) {
        if ((r = atuador_cooler(c->cooler)) < 0) return r;
        aplicado->cooler = c->cooler;
    }
    if (c->bomba != aplicado->bomba) {
        if ((r = atuador_bomba(c->bomba)) < 0) return r;
        aplicado->bomba = c->bomba;
    }
    if (c->lampada != aplicado->lampada) {
        if ((r = atuador_lampada(c->lampada)) < 0) return r;
        aplicado->lampada = c->lampada;
    }
    return 0;
}

static const char *txt_bomba(const controller_t *c)
{
    if (c->bomba_aguardando) return "aguardando partida";
    return controller_nome_estado_bomba(c->bomba_estado);
}

static bool ha_falha_sensor(const sensors_data_t *s)
{
    return !s->sht_valido || !s->lux_valido || !s->solo_adc_valido;
}

static void registrar(uint64_t t0, const sensors_data_t *s, const controller_t *c)
{
    char sht[32], lux[16], solo[48];

    if (s->sht_valido) snprintf(sht, sizeof sht, "T=%.1fC U=%.0f%%", s->temp_c, s->umid_pct);
    else               snprintf(sht, sizeof sht, "T=-- U=--");
    if (s->lux_valido) snprintf(lux, sizeof lux, "Lux=%d", s->lux);
    else               snprintf(lux, sizeof lux, "Lux=--");
    if (s->solo_adc_valido) {
        if (s->solo_valido) snprintf(solo, sizeof solo, "Solo=%d%% (adc=%d)", s->solo_pct, s->solo_adc);
        else                snprintf(solo, sizeof solo, "Solo=adc %d (sem calib.)", s->solo_adc);
    } else {
        snprintf(solo, sizeof solo, "Solo=--");
    }

    printf("[%6.1fs] %s %s %s | BMB=%s CLR=%s%s LMP=%s%s (bomba:%s)\n",
           (millis_monotonic() - t0) / 1000.0, sht, solo, lux,
           c->bomba   ? "ON" : "OFF",
           c->cooler  ? "ON" : "OFF",
           c->cooler_aguardando ? "(aguardando partida)" : "",
           c->lampada ? "ON" : "OFF",
           c->lampada_aguardando ? "(aguardando partida)" : "",
           txt_bomba(c));
    fflush(stdout);
}

int main(int argc, char **argv)
{
    long max_ciclos = 0;
    unsigned periodo_ms = LOOP_PERIODO_MS;
    int opt;

    while ((opt = getopt(argc, argv, "n:i:")) != -1) {
        switch (opt) {
        case 'n': max_ciclos = atol(optarg); break;
        case 'i': periodo_ms = (unsigned)atoi(optarg); break;
        default:
            fprintf(stderr, "uso: %s [-n ciclos] [-i periodo_ms]\n", argv[0]);
            return 2;
        }
    }

    instalar_sinais();

        if (led_status_init() < 0)
            fprintf(stderr, "aviso: LED RGB indisponivel, seguindo sem sinalizacao\n");
    
        if (atuadores_init() < 0) {
        fprintf(stderr, "falha ao inicializar os GPIOs (precisa de root na BBB e do "
                        "DTB com os pinos; no notebook rode ./setup_mock.sh)\n");
        atuadores_shutdown();
        led_vermelho(true);
        return 1;
    }

#if !SOLO_CALIBRADO
    fprintf(stderr, "aviso: solo NAO calibrado (config.h) - a bomba ficara desligada "
                    "e o display mostra o valor bruto do ADC\n");
#endif

    int oled_ok = (oled_init() == 0);
    if (!oled_ok)
        fprintf(stderr, "aviso: OLED indisponivel (%s), seguindo sem display\n",
                OLED_DEVICE);

    controller_t ctrl, aplicado;
    controller_init(&ctrl);
    controller_init(&aplicado);

    sensors_data_t sens;
    memset(&sens, 0, sizeof sens);

    uint64_t t0 = millis_monotonic();
    uint64_t ultimo_log = 0;
    bool primeiro_log = true;
    int status = 0;
    bool falha_critica = false;
    bool vermelho_aceso = false;

    for (long ciclo = 0; g_rodando && (max_ciclos == 0 || ciclo < max_ciclos); ciclo++) {
        sensors_read_all(&sens);

        uint64_t agora = millis_monotonic();
        bool bomba_antes = ctrl.bomba, cooler_antes = ctrl.cooler, lamp_antes = ctrl.lampada;
        controller_step(&ctrl, &sens, agora);

        int r = aplicar_atuadores(&ctrl, &aplicado);
        if (r < 0) {
            fprintf(stderr, "falha critica ao acionar GPIO: %s\n", strerror(-r));
            status = 1;
            falha_critica = true;
            break;
        }
        
        bool falha = ha_falha_sensor(&sens);
        if (falha != vermelho_aceso){
            led_vermelho(falha);
            vermelho_aceso = falha;;
            fprintf(stderr, falha ? "FALHA: sensor sem dado valido (LED vermelho aceso)\n"
                                  : "sensores normalizados (LED vermelho apagado)\n");
        }

        if (oled_ok)
            oled_show_estufa(&sens, &ctrl);

        bool mudou = bomba_antes != ctrl.bomba || cooler_antes != ctrl.cooler ||
                     lamp_antes != ctrl.lampada;
        if (primeiro_log || mudou || agora - ultimo_log >= LOG_PERIODO_MS) {
            registrar(t0, &sens, &ctrl);
            ultimo_log = agora;
            primeiro_log = false;
        }

        dormir_ms(periodo_ms);
    }

    /* Encerramento seguro: tudo desligado e pinos liberados. */
    printf("encerrando: desligando atuadores e liberando GPIOs\n");
    atuadores_shutdown();
    
    if(falha_critica) {
        /* cargas desligadas, mas os LEDs ficam exportados e sinalizando a falha */
        led_verde(true);
        led_vermelho(true);
    } else {
        led_status_shutdown(); /* parada normal: apaga os dois e libera os pinos */
    }
    if (oled_ok) {
        oled_clear();
        oled_flush();
        oled_close();
    }
    return status;
}
