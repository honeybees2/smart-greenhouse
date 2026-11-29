# Estufa Inteligente - BeagleBone Black
#
#   make local   -> binario para o notebook (usa ./mock_sys)
#   make arm     -> binario para a BBB (toolchain cruzada)
#   make run     -> cria o mock e roda a versao local
#   make clean

CROSS  ?= arm-tpse2-linux-musleabihf-
SRC    := $(wildcard src/*.c)
HDR    := $(wildcard include/*.h)

WARN   := -Wall -Wextra
CFLAGS_BASE := -std=gnu11 -O2 $(WARN) -Iinclude

BIN_LOCAL := build/local/estufa
BIN_ARM   := build/arm/estufa-daemon

.PHONY: all local arm check run clean buildroot

# Compila o codigo da PLACA (I2C real, sem SIMULACAO_LOCAL) com o gcc do host,
# so para conferir erros/warnings; o binario nao e executavel no notebook.
check:
	@mkdir -p build/check
	$(CC) $(CFLAGS_BASE) -o build/check/estufa-board-syntax $(SRC)

all: local

local: $(BIN_LOCAL)

$(BIN_LOCAL): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_BASE) -DSIMULACAO_LOCAL -o $@ $(SRC)

arm: $(BIN_ARM)

$(BIN_ARM): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CROSS)gcc $(CFLAGS_BASE) -o $@ $(SRC)

BIN_BR := build/buildroot/estufa-daemon

buildroot: $(BIN_BR)

$(BIN_BR): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_BASE) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS)

run: local
	@[ -d mock_sys ] || ./setup_mock.sh
	./$(BIN_LOCAL)

clean:
	rm -rf build
