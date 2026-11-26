#include "oled_ssd1306.h"
#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifndef SIMULACAO_LOCAL
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#endif

static int     fd = -1;
static uint8_t buf[OLED_LARGURA * OLED_PAGINAS];   /* 1024 bytes */

/* Fonte 5x7, colunas, bit 0 = linha de cima. Cobre ' ' (32) ate 'Z' (90);
 * minusculas sao convertidas para maiusculas. */
static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* !   */
    {0x00,0x07,0x00,0x07,0x00}, /* "   */
    {0x14,0x7F,0x14,0x7F,0x14}, /* #   */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* $   */
    {0x23,0x13,0x08,0x64,0x62}, /* %   */
    {0x36,0x49,0x55,0x22,0x50}, /* &   */
    {0x00,0x05,0x03,0x00,0x00}, /* '   */
    {0x00,0x1C,0x22,0x41,0x00}, /* (   */
    {0x00,0x41,0x22,0x1C,0x00}, /* )   */
    {0x14,0x08,0x3E,0x08,0x14}, /* *   */
    {0x08,0x08,0x3E,0x08,0x08}, /* +   */
    {0x00,0x50,0x30,0x00,0x00}, /* ,   */
    {0x08,0x08,0x08,0x08,0x08}, /* -   */
    {0x00,0x60,0x60,0x00,0x00}, /* .   */
    {0x20,0x10,0x08,0x04,0x02}, /* /   */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0   */
    {0x00,0x42,0x7F,0x40,0x00}, /* 1   */
    {0x42,0x61,0x51,0x49,0x46}, /* 2   */
    {0x21,0x41,0x45,0x4B,0x31}, /* 3   */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4   */
    {0x27,0x45,0x45,0x45,0x39}, /* 5   */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6   */
    {0x01,0x71,0x09,0x05,0x03}, /* 7   */
    {0x36,0x49,0x49,0x49,0x36}, /* 8   */
    {0x06,0x49,0x49,0x29,0x1E}, /* 9   */
    {0x00,0x36,0x36,0x00,0x00}, /* :   */
    {0x00,0x56,0x36,0x00,0x00}, /* ;   */
    {0x08,0x14,0x22,0x41,0x00}, /* <   */
    {0x14,0x14,0x14,0x14,0x14}, /* =   */
    {0x00,0x41,0x22,0x14,0x08}, /* >   */
    {0x02,0x01,0x51,0x09,0x06}, /* ?   */
    {0x32,0x49,0x79,0x41,0x3E}, /* @   */
    {0x7E,0x11,0x11,0x11,0x7E}, /* A   */
    {0x7F,0x49,0x49,0x49,0x36}, /* B   */
    {0x3E,0x41,0x41,0x41,0x22}, /* C   */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D   */
    {0x7F,0x49,0x49,0x49,0x41}, /* E   */
    {0x7F,0x09,0x09,0x09,0x01}, /* F   */
    {0x3E,0x41,0x49,0x49,0x7A}, /* G   */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H   */
    {0x00,0x41,0x7F,0x41,0x00}, /* I   */
    {0x20,0x40,0x41,0x3F,0x01}, /* J   */
    {0x7F,0x08,0x14,0x22,0x41}, /* K   */
    {0x7F,0x40,0x40,0x40,0x40}, /* L   */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* M   */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N   */
    {0x3E,0x41,0x41,0x41,0x3E}, /* O   */
    {0x7F,0x09,0x09,0x09,0x06}, /* P   */
    {0x3E,0x41,0x51,0x21,0x5E}, /* Q   */
    {0x7F,0x09,0x19,0x29,0x46}, /* R   */
    {0x46,0x49,0x49,0x49,0x31}, /* S   */
    {0x01,0x01,0x7F,0x01,0x01}, /* T   */
    {0x3F,0x40,0x40,0x40,0x3F}, /* U   */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V   */
    {0x3F,0x40,0x38,0x40,0x3F}, /* W   */
    {0x63,0x14,0x08,0x14,0x63}, /* X   */
    {0x07,0x08,0x70,0x08,0x07}, /* Y   */
    {0x61,0x51,0x49,0x45,0x43}, /* Z   */
};
#define FONT_PRIMEIRO  32
#define FONT_ULTIMO    (FONT_PRIMEIRO + (int)(sizeof font5x7 / sizeof font5x7[0]) - 1)

/* ------------------------------------------------------------------------ */
/* I2C (so na placa)                                                        */
/* ------------------------------------------------------------------------ */
#ifndef SIMULACAO_LOCAL

#define CTRL_CMD   0x00
#define CTRL_DADOS 0x40
#define CHUNK      16

static int enviar_cmds(const uint8_t *cmds, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        uint8_t pkt[2] = { CTRL_CMD, cmds[i] };
        if (write(fd, pkt, 2) != 2)
            return -errno ? -errno : -EIO;
    }
    return 0;
}

#endif

int oled_init(void)
{
#ifdef SIMULACAO_LOCAL
    FILE *f = fopen(OLED_DEVICE, "w");
    if (!f)
        return -errno;
    fclose(f);
    fd = 0;                      /* marca como "aberto" */
    oled_clear();
    return 0;
#else
    fd = open(OLED_DEVICE, O_RDWR);
    if (fd < 0)
        return -errno;

    if (ioctl(fd, I2C_SLAVE, OLED_I2C_ADDR) < 0) {
        int e = -errno;
        close(fd);
        fd = -1;
        return e;
    }

    static const uint8_t init[] = {
        0xAE,             /* display off                      */
        0xD5, 0x80,       /* clock divide / oscilador         */
        0xA8, 0x3F,       /* multiplex 1/64 (128x64)          */
        0xD3, 0x00,       /* display offset 0                 */
        0x40,             /* start line 0                     */
        0x8D, 0x14,       /* charge pump habilitada           */
        0x20, 0x00,       /* enderecamento HORIZONTAL         */
        0xA1,             /* segment remap                    */
        0xC8,             /* COM scan invertido               */
        0xDA, 0x12,       /* COM pins                         */
        0x81, 0xCF,       /* contraste                        */
        0xD9, 0xF1,       /* pre-charge                       */
        0xDB, 0x40,       /* VCOMH                            */
        0xA4,             /* mostra o conteudo da RAM         */
        0xA6,             /* modo normal (nao invertido)      */
        0xAF,             /* display on                       */
    };

    int r = enviar_cmds(init, sizeof init);
    if (r < 0) {
        close(fd);
        fd = -1;
        return r;
    }

    oled_clear();
    return oled_flush();
#endif
}

void oled_close(void)
{
    if (fd < 0)
        return;
#ifndef SIMULACAO_LOCAL
    close(fd);
#endif
    fd = -1;
}

void oled_clear(void)
{
    memset(buf, 0, sizeof buf);
}

void oled_draw_string(int x, int pagina, const char *txt)
{
    if (pagina < 0 || pagina >= OLED_PAGINAS)
        return;

    for (; *txt; txt++) {
        if (x + 5 > OLED_LARGURA)
            break;

        int c = toupper((unsigned char)*txt);
        if (c < FONT_PRIMEIRO || c > FONT_ULTIMO)
            c = '?';

        memcpy(&buf[pagina * OLED_LARGURA + x], font5x7[c - FONT_PRIMEIRO], 5);
        x += 6;                  /* 5 colunas + 1 de espaco */
    }
}

int oled_flush(void)
{
    if (fd < 0)
        return -ENODEV;

#ifdef SIMULACAO_LOCAL
    FILE *f = fopen(OLED_DEVICE, "w");
    if (!f)
        return -errno;

    for (int y = 0; y < OLED_ALTURA; y++) {
        for (int x = 0; x < OLED_LARGURA; x++) {
            int bit = (buf[(y / 8) * OLED_LARGURA + x] >> (y % 8)) & 1;
            fputc(bit ? '#' : '.', f);
        }
        fputc('\n', f);
    }
    fclose(f);
    return 0;
#else
    static const uint8_t janela[] = {
        0x21, 0, OLED_LARGURA - 1,       /* colunas 0..127 */
        0x22, 0, OLED_PAGINAS - 1,       /* paginas 0..7   */
    };
    int r = enviar_cmds(janela, sizeof janela);
    if (r < 0)
        return r;

    for (size_t i = 0; i < sizeof buf; i += CHUNK) {
        uint8_t pkt[1 + CHUNK];
        pkt[0] = CTRL_DADOS;
        memcpy(&pkt[1], &buf[i], CHUNK);
        if (write(fd, pkt, sizeof pkt) != (ssize_t)sizeof pkt)
            return errno ? -errno : -EIO;
    }
    return 0;
#endif
}

/* Layout (cabem 21 caracteres por linha: 128 px / 6 px):
 *
 *   ESTUFA BBB - LIVE
 *   Temp:26.5C Umid:62%
 *   Solo:45%  Lux:1200
 *   B:OFF C:ON L:ON
 */
int oled_show_estufa(const sensors_data_t *s, const controller_t *c)
{
    char l[4][32];
    static char anterior[4][32];

    memset(l, 0, sizeof l);      /* memcmp abaixo precisa de bytes definidos */
    snprintf(l[0], sizeof l[0], "ESTUFA BBB - LIVE");

    if (s->sht_valido)
        snprintf(l[1], sizeof l[1], "Temp:%.1fC Umid:%.0f%%", s->temp_c, s->umid_pct);
    else
        snprintf(l[1], sizeof l[1], "Temp:--C Umid:--%%");

    /* Solo: % se calibrado; senao o valor bruto do ADC ("r") para calibrar */
    char solo[12], lux[8];
    if (s->solo_valido)           snprintf(solo, sizeof solo, "%d%%", s->solo_pct);
    else if (s->solo_adc_valido)  snprintf(solo, sizeof solo, "r%d", s->solo_adc);
    else                          snprintf(solo, sizeof solo, "--");
    if (s->lux_valido) snprintf(lux, sizeof lux, "%d", s->lux);
    else               snprintf(lux, sizeof lux, "--");
    snprintf(l[2], sizeof l[2], "Solo:%s Lux:%s", solo, lux);

    snprintf(l[3], sizeof l[3], "B:%s C:%s L:%s",
             c->bomba   ? "ON" : "OFF",
             c->cooler  ? "ON" : "OFF",
             c->lampada ? "ON" : "OFF");

    /* So redesenha (e usa o barramento I2C) se algum texto mudou */
    if (memcmp(l, anterior, sizeof l) == 0)
        return 0;
    memcpy(anterior, l, sizeof l);

    oled_clear();
    for (int i = 0; i < 4; i++)
        oled_draw_string(0, i * 2, l[i]);

    return oled_flush();
}
