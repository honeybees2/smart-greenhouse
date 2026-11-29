#ifndef GPIO_SYSFS_H
#define GPIO_SYSFS_H

#include <stdbool.h>

/* Baixo nivel: /sys/class/gpio. Retornam 0 em sucesso ou -errno. */
int gpio_export(int pin);
int gpio_unexport(int pin);
int gpio_set_direction(int pin, const char *dir);   /* "in" "out" "high" "low" */
int gpio_write(int pin, int value);

/* Alto nivel: encapsulam a logica de hardware de cada atuador.*/
int atuador_bomba(bool ligar);     /* 1 = LIGADA*/
int atuador_cooler(bool ligar);    /* 1 = LIGADO*/
int atuador_lampada(bool ligar);   /* fita LED: 0 = LIGADA (rele ativo-baixo)*/

/* LED RGB de status*/
int led_status_init(void); /*exporta com verde aceso e vermelho apagado0*/
int led_verde(bool aceso); /*1 = LIGADO*/
int led_vermelho(bool aceso); /*1 = LIGADO*/
void led_status_shutdown(void); /*apaga os dois leds e faz unexport*/

/* Exporta os 3 pinos ja com a saida no estado DESLIGADO (sem pulso). */
int atuadores_init(void);
/* Desliga tudo e faz unexport dos pinos. */
void atuadores_shutdown(void);

#endif /* GPIO_SYSFS_H */
