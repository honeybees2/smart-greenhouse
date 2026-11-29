#ifndef OLED_SSD1306_H
#define OLED_SSD1306_H

#include "sensors.h"
#include "controller.h"

#define OLED_LARGURA  128
#define OLED_ALTURA   64
#define OLED_PAGINAS  (OLED_ALTURA / 8)

/* Abre o dispositivo (I2C_SLAVE 0x3C) e envia a sequencia de inicializacao.
 * Retorna 0 ou -errno. No modo SIMULACAO_LOCAL grava em arquivo de texto. */
int  oled_init(void);
void oled_close(void);

void oled_clear(void);
/* x em pixels (0..127), pagina 0..7 (cada pagina = 8 linhas de pixels). */
void oled_draw_string(int x, int pagina, const char *txt);
int  oled_flush(void);

/* Desenha o layout fixo da estufa e envia ao display. */
int  oled_show_estufa(const sensors_data_t *s, const controller_t *c);

#endif /* OLED_SSD1306_H */
