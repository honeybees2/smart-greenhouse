#ifndef SENSORS_H
#define SENSORS_H

#include <stdbool.h>

typedef struct {
    float temp_c;       /* SHT30, graus Celsius                    */
    float umid_pct;     /* SHT30, umidade relativa do ar           */
    int   lux;          /* VEML7700                                */
    int   solo_adc;     /* ADC do solo, media movel (0..4095)      */
    int   solo_pct;     /* umidade do solo 0..100 (so se calibrado)*/

    /* Um dado so e "valido" se foi lido com sucesso, esta dentro da faixa
     * e e recente (DADO_VALIDADE_MS). Atuadores nao agem sobre dado invalido. */
    bool  sht_valido;
    bool  lux_valido;
    bool  solo_adc_valido;  /* leitura bruta utilizavel                */
    bool  solo_valido;      /* percentual utilizavel (adc + calibrado) */
} sensors_data_t;

/* Leitura generica de arquivos sysfs. Retornam 0 ou -errno. */
int read_sysfs_int(const char *path, int *val);

/* Le todos os sensores respeitando o intervalo de cada um. */
void sensors_read_all(sensors_data_t *out);

#endif /* SENSORS_H */
