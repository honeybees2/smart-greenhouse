#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>
#include <time.h>

/* ---------------------------------------------------------------------------
 * Raiz do sysfs: alterna entre o notebook (mock) e a BeagleBone Black
 * ------------------------------------------------------------------------ */
#ifdef SIMULACAO_LOCAL
    #define SYSFS_ROOT "./mock_sys"
#else
    #define SYSFS_ROOT "/sys"
#endif

#define GPIO_BASE_PATH    SYSFS_ROOT "/class/gpio"
#define HWMON_BASE_PATH   SYSFS_ROOT "/class/hwmon"
#define IIO_BASE_PATH     SYSFS_ROOT "/bus/iio/devices"

/* ---------------------------------------------------------------------------
 * GPIOs dos atuadores (numeracao global do Linux)
 * >>> PROVISORIOS (guia da Pessoa 1, 25/11): DTB ainda nao carregado na BBB.
 *     Fita Led P8_7 = GPIO2_2 = 66 | Cooler P8_8 = GPIO2_3 = 67
 *     Bomba   P8_9 = GPIO2_5 = 69
 * ------------------------------------------------------------------------ */
#define GPIO_LAMPADA  66
#define GPIO_COOLER   67
#define GPIO_BOMBA    69

/* ---------------------------------------------------------------------------
*  LED RGB de status
*  Verde P9_25 = GPIO3_21 = 117
*  Vermelho P9_23 = GPIO1_17 = 49
---------------------------------------------------------------------------*/
#define GPIO_LED_VERDE     117
#define GPIO_LED_VERMELHO   49

/* Nivel logico que LIGA cada carga. Polaridade ainda nao confirmada na
 * bancada: se mudar, e so alterar aqui. */
#define LAMPADA_NIVEL_LIGADA  0   /* relé ativo-baixo */
#define LED_NIVEL_ACESO       1 /* 1 = catodo comum 0 = anodo comum*/
#define COOLER_NIVEL_LIGADO   1   /* MOSFET ativo-alto */
#define BOMBA_NIVEL_LIGADA    1   /* MOSFET ativo-alto */

/* ---------------------------------------------------------------------------
 * SHT30 (temperatura/umidade do ar): driver sht3x do kernel -> HWMON.
 * O indice hwmonX muda, entao o daemon procura o diretorio cujo "name"
 * seja HWMON_NOME_SHT. Nao acessar 0x44 direto por /dev/i2c-2.
 * ------------------------------------------------------------------------ */
#define HWMON_NOME_SHT     "sht3x"
#define SHT_ARQ_TEMP       "temp1_input"        /* milesimos de grau C */
#define SHT_ARQ_UMID       "humidity1_input"    /* milesimos de %RH    */

/* ---------------------------------------------------------------------------
 * ADC do solo (AIN0 / P9_39) - IIO
 * ------------------------------------------------------------------------ */
#define PATH_ADC_SOLO  IIO_BASE_PATH "/iio:device0/in_voltage0_raw"

/* ---------------------------------------------------------------------------
 * I2C2 (P9_19 SCL / P9_20 SDA): VEML7700 (0x10) e OLED (0x3C) em user space.
 * No modo simulacao nao ha I2C: o OLED vira arquivo ASCII e o VEML7700 um
 * arquivo com a contagem bruta do ALS.
 * ------------------------------------------------------------------------ */
#define I2C_BUS_DEV      "/dev/i2c-2"
#define OLED_I2C_ADDR    0x3C
#define VEML_I2C_ADDR    0x10

#ifdef SIMULACAO_LOCAL
    #define OLED_DEVICE      SYSFS_ROOT "/oled_dump.txt"
    #define VEML_MOCK_PATH   SYSFS_ROOT "/veml7700_als_raw"
#else
    #define OLED_DEVICE      I2C_BUS_DEV
#endif

/* VEML7700: ALS_CONF (reg 0x00) = 0x1000 (ganho 1/8, integracao 100 ms);
 * leitura ALS no reg 0x04; lux = contagem * fator (valor do guia da Pessoa 1,
 * sem a correcao polinomial da Vishay). */
#define VEML_REG_CONF      0x00
#define VEML_REG_ALS       0x04
#define VEML_CONF_VALOR    0x1000
#define VEML_LUX_POR_CONTAGEM  0.5376f

/* ---------------------------------------------------------------------------
 * Limiares de controle (histerese / banda morta)
 * ------------------------------------------------------------------------ */
#define TEMP_COOLER_LIGA_C     28.0f
#define TEMP_COOLER_DESLIGA_C  25.5f
#define LUX_LAMPADA_LIGA       300
#define LUX_LAMPADA_DESLIGA    600

/* Irrigacao pulsada */
#define SOLO_LIMIAR_PCT        35
#define BOMBA_MAX_MS           3000u
#define BOMBA_COOLDOWN_MS      30000u

/* Protecao da fonte de 12 V: intervalo minimo entre DUAS partidas quaisquer
 * (cooler ou bomba). Cada carga so e ligada se nenhuma outra partiu nos
 * ultimos PARTIDA_INTERVALO_MS, para os picos de corrente nao se somarem.
 * Deve ser maior que o tempo de aceleracao do motor mais lento. */
#define PARTIDA_INTERVALO_MS   2000u

/* ---------------------------------------------------------------------------
 * Calibracao do sensor de solo (ADC 12 bits, 0..4095; valor ALTO = seco)
 *
 * PENDENTE: o guia da Pessoa 1 diz para NAO converter para % antes de medir
 * solo seco e solo umido (3126 = sonda fora da agua, 706 = agua; nao sao
 * pontos de calibracao de solo). Enquanto SOLO_CALIBRADO for 0, a bomba
 * nunca liga e o display mostra o valor bruto.
 * Para calibrar: meça os dois pontos, preencha abaixo e mude para 1.
 * ------------------------------------------------------------------------ */
#ifdef SIMULACAO_LOCAL
    #define SOLO_CALIBRADO    1       /* valores ficticios, so para o mock */
    #define ADC_SOLO_SECO     3200
    #define ADC_SOLO_MOLHADO  1300
#else
    #define SOLO_CALIBRADO    1
    #define ADC_SOLO_SECO     3312       /* <- medir em solo seco   */
    #define ADC_SOLO_MOLHADO  553       /* <- medir em solo umido  */
#endif
#define ADC_JANELA        5

#if SOLO_CALIBRADO && (ADC_SOLO_SECO <= ADC_SOLO_MOLHADO)
    #error "ADC_SOLO_SECO deve ser maior que ADC_SOLO_MOLHADO"
#endif

/* ---------------------------------------------------------------------------
 * Tempos (pontos de partida sugeridos no guia)
 * ------------------------------------------------------------------------ */
#define LOOP_PERIODO_MS      500u
#define SHT_INTERVALO_MS     1000u
#define VEML_INTERVALO_MS    500u
#define ADC_INTERVALO_MS     500u
#define LOG_PERIODO_MS       2000u

/* Leitura invalida, arquivo ausente ou erro de I2C: o ultimo valor bom e
 * tolerado por este tempo; depois disso o dado e considerado INVALIDO e o
 * atuador correspondente nao e acionado. */
#define DADO_VALIDADE_MS     5000u

/* Relogio monotonico em milissegundos */
static inline uint64_t millis_monotonic(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

#endif /* CONFIG_H */
