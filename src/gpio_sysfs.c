#include "gpio_sysfs.h"
#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int escrever_arquivo(const char *path, const char *txt)
{
    int fd = open(path, O_WRONLY | O_TRUNC);
    if (fd < 0)
        return -errno;

    ssize_t n = write(fd, txt, strlen(txt));
    int err = (n < 0) ? -errno : 0;
    close(fd);
    return err;
}

int gpio_export(int pin)
{
    char num[16];
    snprintf(num, sizeof num, "%d", pin);

    int r = escrever_arquivo(GPIO_BASE_PATH "/export", num);
    if (r == -EBUSY)            /* ja exportado: nao e erro */
        r = 0;
    if (r < 0)
        return r;

    /* O diretorio gpioN pode demorar alguns ms para aparecer (udev). */
    char dir[96];
    snprintf(dir, sizeof dir, GPIO_BASE_PATH "/gpio%d/direction", pin);
    for (int i = 0; i < 20; i++) {
        if (access(dir, F_OK) == 0)
            return 0;
        usleep(10000);
    }
    return -ENOENT;
}

int gpio_unexport(int pin)
{
    char num[16];
    snprintf(num, sizeof num, "%d", pin);

    int r = escrever_arquivo(GPIO_BASE_PATH "/unexport", num);
    if (r == -EINVAL)           /* pino nao estava exportado */
        r = 0;
    return r;
}

int gpio_set_direction(int pin, const char *dir)
{
    if (strcmp(dir, "in") && strcmp(dir, "out") &&
        strcmp(dir, "high") && strcmp(dir, "low"))
        return -EINVAL;

    char path[96];
    snprintf(path, sizeof path, GPIO_BASE_PATH "/gpio%d/direction", pin);
    return escrever_arquivo(path, dir);
}

int gpio_write(int pin, int value)
{
    char path[96];
    snprintf(path, sizeof path, GPIO_BASE_PATH "/gpio%d/value", pin);
    return escrever_arquivo(path, value ? "1" : "0");
}

/* A polaridade de cada carga fica em config.h (*_NIVEL_*); o resto do
 * daemon so fala em ligar/desligar. */
int atuador_bomba(bool ligar)
{
    return gpio_write(GPIO_BOMBA, ligar ? BOMBA_NIVEL_LIGADA : !BOMBA_NIVEL_LIGADA);
}

int atuador_cooler(bool ligar)
{
    return gpio_write(GPIO_COOLER, ligar ? COOLER_NIVEL_LIGADO : !COOLER_NIVEL_LIGADO);
}

int atuador_lampada(bool ligar)
{
    return gpio_write(GPIO_LAMPADA, ligar ? LAMPADA_NIVEL_LIGADA : !LAMPADA_NIVEL_LIGADA);
}

/* "high"/"low" ja define o nivel de saida no mesmo instante em que o pino
 * vira saida, entao a carga nunca pulsa no boot. Aqui: nivel DESLIGADO. */
#define DIR_DESLIGADO(nivel_ligado)  ((nivel_ligado) ? "low" : "high")

int atuadores_init(void)
{
    static const struct { int pin; const char *dir_inicial; } cfg[] = {
        { GPIO_BOMBA,   DIR_DESLIGADO(BOMBA_NIVEL_LIGADA)   },
        { GPIO_COOLER,  DIR_DESLIGADO(COOLER_NIVEL_LIGADO)  },
        { GPIO_LAMPADA, DIR_DESLIGADO(LAMPADA_NIVEL_LIGADA) },
    };

    for (unsigned i = 0; i < sizeof cfg / sizeof cfg[0]; i++) {
        int r = gpio_export(cfg[i].pin);
        if (r < 0) {
            fprintf(stderr, "gpio_export(%d): %s\n", cfg[i].pin, strerror(-r));
            return r;
        }
        r = gpio_set_direction(cfg[i].pin, cfg[i].dir_inicial);
        if (r < 0) {
            fprintf(stderr, "gpio_set_direction(%d): %s\n", cfg[i].pin, strerror(-r));
            return r;
        }
    }
    return 0;
}

static int led_set(int pin, bool aceso)
{
    return gpio_write(pin, aceso ? LED_NIVEL_ACESO : !LED_NIVEL_ACESO);
}

int led_verde(bool aceso)    { return led_set(GPIO_LED_VERDE, aceso); }
int led_vermelho(bool aceso) { return led_set(GPIO_LED_VERMELHO, aceso); }

int led_status_init(void)
{
    static const int pinos[] = { GPIO_LED_VERDE, GPIO_LED_VERMELHO };

    for (unsigned i = 0; i < sizeof pinos / sizeof pinos[0]; i++) {
        int r = gpio_export(pinos[i]);
        if (r < 0) {
            fprintf(stderr, "led gpio_export(%d): %s\n", pinos[i], strerror(-r));
            return r;
        }
        /* nasce apagado (high/low ja define o nivel junto com a direcao) */
        r = gpio_set_direction(pinos[i], DIR_DESLIGADO(LED_NIVEL_ACESO));
        if (r < 0) {
            fprintf(stderr, "led gpio_set_direction(%d): %s\n", pinos[i], strerror(-r));
            return r;
        }
    }
    return led_verde(true);      /* verde: daemon em execucao */
}

void led_status_shutdown(void)
{
    led_verde(false);
    led_vermelho(false);
    gpio_unexport(GPIO_LED_VERDE);
    gpio_unexport(GPIO_LED_VERMELHO);
}

void atuadores_shutdown(void)
{
    atuador_bomba(false);
    atuador_cooler(false);
    atuador_lampada(false);

    gpio_unexport(GPIO_BOMBA);
    gpio_unexport(GPIO_COOLER);
    gpio_unexport(GPIO_LAMPADA);
}
