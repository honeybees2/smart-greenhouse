#ifndef GPIO_SYSFS_H
#define GPIO_SYSFS_H

#include <stdbool.h>

/* Baixo nivel: /sys/class/gpio. Retornam 0 em sucesso ou -errno. */
int gpio_export(int pin);
int gpio_unexport(int pin);
int gpio_set_direction(int pin, const char *dir);   /* "in" "out" "high" "low" */
int gpio_write(int pin, int value);

/* Alto nivel: encapsulam a logica de hardware de cada atuador. */
int atuador_bomba(bool ligar);     /* 1 = LIGADA                     */
int atuador_cooler(bool ligar);    /* 1 = LIGADO                     */
int atuador_lampada(bool ligar);   /* 0 = LIGADA (SSR nivel baixo)   */

/* Exporta os 3 pinos ja com a saida no estado DESLIGADO (sem pulso). */
int atuadores_init(void);
/* Desliga tudo e faz unexport dos pinos. */
void atuadores_shutdown(void);

#endif /* GPIO_SYSFS_H */
