#!/bin/sh
# Simula o /sys da BeagleBone Black no notebook (usado com: make local).
#
# Uso:
#   ./setup_mock.sh                 cria ./mock_sys com valores padrao
#   ./setup_mock.sh set temp 29000  SHT30: temperatura em milesimos de C
#   ./setup_mock.sh set umid 62000  SHT30: umidade em milesimos de %RH
#   ./setup_mock.sh set lux 250     VEML7700: iluminancia desejada em lux
#   ./setup_mock.sh set solo 3000   ADC do solo: leitura crua (0..4095)
#   ./setup_mock.sh fail <temp|umid|lux|solo>   remove o arquivo (sensor falhando)
#                                   (um novo "set" do mesmo sensor o restaura)
#   ./setup_mock.sh clean           remove ./mock_sys
#
# Os numeros dos GPIOs devem ser iguais aos de include/config.h.
# O SHT30 fica em hwmon3 de proposito: o daemon tem que descobrir o indice
# pelo arquivo "name", como na placa.

ROOT=./mock_sys
GPIOS="66 67 69 117 49"
FATOR_LUX=0.5376       # igual a VEML_LUX_POR_CONTAGEM em config.h

HWMON="$ROOT/class/hwmon/hwmon3"
ADC="$ROOT/bus/iio/devices/iio:device0/in_voltage0_raw"
VEML="$ROOT/veml7700_als_raw"

lux_para_contagem() {
    awk -v l="$1" -v f="$FATOR_LUX" 'BEGIN { printf "%d\n", l / f + 0.5 }'
}

criar() {
    mkdir -p "$ROOT/class/gpio" "$ROOT/class/hwmon/hwmon0" "$HWMON" \
             "$ROOT/bus/iio/devices/iio:device0"

    : > "$ROOT/class/gpio/export"
    : > "$ROOT/class/gpio/unexport"
    for g in $GPIOS; do
        mkdir -p "$ROOT/class/gpio/gpio$g"
        echo "in" > "$ROOT/class/gpio/gpio$g/direction"
        echo "0"  > "$ROOT/class/gpio/gpio$g/value"
    done

    # hwmon0 = outro sensor (distrator); hwmon3 = SHT30
    echo "cpu_thermal" > "$ROOT/class/hwmon/hwmon0/name"
    echo 45000         > "$ROOT/class/hwmon/hwmon0/temp1_input"
    echo "sht3x"       > "$HWMON/name"
    echo 26500         > "$HWMON/temp1_input"
    echo 62000         > "$HWMON/humidity1_input"

    echo 2200 > "$ADC"
    lux_para_contagem 1200 > "$VEML"

    echo "mock_sys criado em $ROOT"
}

alvo() {
    case "$1" in
        temp) echo "$HWMON/temp1_input" ;;
        umid) echo "$HWMON/humidity1_input" ;;
        lux)  echo "$VEML" ;;
        solo) echo "$ADC" ;;
        *)    echo "sensor desconhecido: $1 (temp|umid|lux|solo)" >&2; exit 1 ;;
    esac
}

[ "$1" = "set" ] || [ "$1" = "fail" ] && { [ -d "$ROOT" ] || { echo "rode ./setup_mock.sh primeiro" >&2; exit 1; }; }

case "$1" in
    ""|create) criar ;;
    set)
        f=$(alvo "$2") || exit 1
        if [ "$2" = "lux" ]; then lux_para_contagem "$3" > "$f"; else echo "$3" > "$f"; fi
        ;;
    fail)
        f=$(alvo "$2") || exit 1
        rm -f "$f"
        ;;
    clean) rm -rf "$ROOT"; echo "mock_sys removido" ;;
    *)     echo "uso: $0 [set <temp|umid|lux|solo> <valor> | fail <sensor> | clean]" >&2; exit 1 ;;
esac
