#include "sensors.h"
#include "config.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>

/* ------------------------------------------------------------------------ */
/* Leitura generica de sysfs                                                */
/* ------------------------------------------------------------------------ */

static int ler_arquivo(const char *path, char *buf, size_t tam)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -errno;

    ssize_t n = read(fd, buf, tam - 1);
    int err = (n < 0) ? -errno : 0;
    close(fd);
    if (err)
        return err;
    if (n == 0)
        return -ENODATA;

    buf[n] = '\0';
    return 0;
}

int read_sysfs_int(const char *path, int *val)
{
    char buf[64];
    int r = ler_arquivo(path, buf, sizeof buf);
    if (r < 0)
        return r;

    char *fim;
    errno = 0;
    long v = strtol(buf, &fim, 10);
    if (errno || fim == buf)
        return -EINVAL;

    *val = (int)v;
    return 0;
}

/* ------------------------------------------------------------------------ */
/* Controle de intervalo e de validade (dado recente)                       */
/* ------------------------------------------------------------------------ */

typedef struct {
    uint64_t ultima_tentativa;
    bool     tentou;
    uint64_t ultimo_ok;
    bool     tem_ok;
} tempo_t;

/*-------------------------------------------------------------------------------------*/
/*Limita a drequencia de leitura (500ms para todos os sensores menos o SHT30 que é 1s )*/
/*-------------------------------------------------------------------------------------*/

static bool chegou_a_hora(tempo_t *t, uint64_t agora, unsigned intervalo_ms)
{
    if (t->tentou && agora - t->ultima_tentativa < intervalo_ms)
        return false;
    t->tentou = true;
    t->ultima_tentativa = agora;
    return true;
}


static void marcar_ok(tempo_t *t, uint64_t agora)
{
    t->ultimo_ok = agora;
    t->tem_ok = true;
}

static bool dado_recente(const tempo_t *t, uint64_t agora)
{
    return t->tem_ok && agora - t->ultimo_ok <= DADO_VALIDADE_MS;
}

/* ------------------------------------------------------------------------ */
/* SHT30 via HWMON (driver sht3x). O indice hwmonX e descoberto pelo "name". */
/* ------------------------------------------------------------------------ */

static int hwmon_descobrir(const char *nome, char *dir, size_t tam)
{
    DIR *d = opendir(HWMON_BASE_PATH);
    if (!d)
        return -errno;

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strncmp(e->d_name, "hwmon", 5) != 0)
            continue;

        char p[320], conteudo[64];
        snprintf(p, sizeof p, HWMON_BASE_PATH "/%.200s/name", e->d_name);
        if (ler_arquivo(p, conteudo, sizeof conteudo) < 0)
            continue;
        conteudo[strcspn(conteudo, "\r\n")] = '\0';

        if (strcmp(conteudo, nome) == 0) {
            snprintf(dir, tam, HWMON_BASE_PATH "/%.200s", e->d_name);
            closedir(d);
            return 0;
        }
    }
    closedir(d);
    return -ENOENT;
}

static struct {
    tempo_t t;
    char    dir[256];
    bool    tem_dir;
    float   temp_c, umid_pct;
} sht;

static void atualizar_sht(sensors_data_t *s, uint64_t agora)
{
    if (chegou_a_hora(&sht.t, agora, SHT_INTERVALO_MS)) {
        if (!sht.tem_dir && hwmon_descobrir(HWMON_NOME_SHT, sht.dir, sizeof sht.dir) == 0)
            sht.tem_dir = true;

        if (sht.tem_dir) {
            char p[320];
            int t_mc, h_mp;

            snprintf(p, sizeof p, "%s/" SHT_ARQ_TEMP, sht.dir);
            int r1 = read_sysfs_int(p, &t_mc);
            snprintf(p, sizeof p, "%s/" SHT_ARQ_UMID, sht.dir);
            int r2 = read_sysfs_int(p, &h_mp);

            float t = t_mc / 1000.0f;
            float h = h_mp / 1000.0f;

            if (r1 == 0 && r2 == 0 &&
                t >= -40.0f && t <= 125.0f && h >= 0.0f && h <= 100.0f) {
                sht.temp_c = t;
                sht.umid_pct = h;
                marcar_ok(&sht.t, agora);
            } else if (r1 != 0 || r2 != 0) {
                sht.tem_dir = false;   /* hwmonX pode ter mudado: redescobrir */
            }
        }
    }

    s->temp_c     = sht.temp_c;
    s->umid_pct   = sht.umid_pct;
    s->sht_valido = dado_recente(&sht.t, agora);
}

/* ------------------------------------------------------------------------ */
/* VEML7700: I2C em user space (0x10). lux = contagem * fator.              */
/* ------------------------------------------------------------------------ */

static int veml_fd = -1;

static int veml_abrir(void)
{
    int fd = open(I2C_BUS_DEV, O_RDWR);
    if (fd < 0)
        return -errno;

    if (ioctl(fd, I2C_SLAVE, VEML_I2C_ADDR) < 0) {
        int e = -errno;
        close(fd);
        return e;
    }

    /* ALS_CONF: 16 bits, byte menos significativo primeiro */
    uint8_t cfg[3] = { VEML_REG_CONF,
                       VEML_CONF_VALOR & 0xFF, VEML_CONF_VALOR >> 8 };
    if (write(fd, cfg, sizeof cfg) != (ssize_t)sizeof cfg) {
        int e = errno ? -errno : -EIO;
        close(fd);
        return e;
    }

    usleep(150000);          /* aguarda a 1a integracao (100 ms) */
    veml_fd = fd;
    return 0;
}

static int veml_ler_contagem(int *raw)
{
    if (veml_fd < 0) {
        int r = veml_abrir();
        if (r < 0)
            return r;
    }

    uint8_t reg = VEML_REG_ALS, dados[2];
    struct i2c_msg msgs[2] = {
        { .addr = VEML_I2C_ADDR, .flags = 0,        .len = 1, .buf = &reg   },
        { .addr = VEML_I2C_ADDR, .flags = I2C_M_RD, .len = 2, .buf = dados  },
    };
    struct i2c_rdwr_ioctl_data io = { .msgs = msgs, .nmsgs = 2 };

    if (ioctl(veml_fd, I2C_RDWR, &io) < 0) {
        int e = errno ? -errno : -EIO;
        close(veml_fd);      /* reabre (e reconfigura) na proxima tentativa */
        veml_fd = -1;
        return e;
    }

    *raw = dados[0] | (dados[1] << 8);
    return 0;
}

static struct { tempo_t t; int lux; } veml;

static void atualizar_lux(sensors_data_t *s, uint64_t agora)
{
    if (chegou_a_hora(&veml.t, agora, VEML_INTERVALO_MS)) {
        int raw;
        if (veml_ler_contagem(&raw) == 0 && raw >= 0 && raw <= 0xFFFF) {
            veml.lux = (int)(raw * VEML_LUX_POR_CONTAGEM + 0.5f);
            marcar_ok(&veml.t, agora);
        }
    }

    s->lux = veml.lux;
    s->lux_valido = dado_recente(&veml.t, agora);
}

/* ------------------------------------------------------------------------ */
/* Solo (ADC): media movel de ADC_JANELA amostras.                          */
/* O percentual so existe se SOLO_CALIBRADO (ver config.h).                 */
/* ------------------------------------------------------------------------ */

static struct {
    tempo_t t;
    int     janela[ADC_JANELA];
    int     qtd, pos;
    long    soma;
} solo;

static void atualizar_solo(sensors_data_t *s, uint64_t agora)
{
    if (chegou_a_hora(&solo.t, agora, ADC_INTERVALO_MS)) {
        int raw;
        if (read_sysfs_int(PATH_ADC_SOLO, &raw) == 0 && raw >= 0 && raw <= 4095) {
            if (solo.qtd == ADC_JANELA)
                solo.soma -= solo.janela[solo.pos];
            else
                solo.qtd++;

            solo.janela[solo.pos] = raw;
            solo.soma += raw;
            solo.pos = (solo.pos + 1) % ADC_JANELA;
            marcar_ok(&solo.t, agora);
        }
    }

    s->solo_adc_valido = solo.qtd > 0 && dado_recente(&solo.t, agora);
    s->solo_valido = false;
    if (solo.qtd == 0)
        return;

    s->solo_adc = (int)(solo.soma / solo.qtd);

#if SOLO_CALIBRADO
    long faixa = ADC_SOLO_SECO - ADC_SOLO_MOLHADO;
    long pct = (long)(ADC_SOLO_SECO - s->solo_adc) * 100 / faixa;
    if (pct < 0)   pct = 0;
    if (pct > 100) pct = 100;
    s->solo_pct = (int)pct;
    s->solo_valido = s->solo_adc_valido;
#endif
}

void sensors_read_all(sensors_data_t *out)
{
    uint64_t agora = millis_monotonic();
    atualizar_sht(out, agora);
    atualizar_lux(out, agora);
    atualizar_solo(out, agora);
}
