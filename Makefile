# Estufa Inteligente - BeagleBone Black
#   make clean

CROSS  ?= arm-tpse2-linux-musleabihf-
SRC    := $(wildcard src/*.c)
HDR    := $(wildcard include/*.h)

WARN   := -Wall -Wextra
CFLAGS_BASE := -std=gnu11 -O2 $(WARN) -Iinclude

BIN_LOCAL := build/local/estufa
BIN_ARM   := build/arm/estufa-daemon

.PHONY: all arm buildroot pkg check clean

check:
	@mkdir -p build/check
	$(CC) $(CFLAGS_BASE) -o build/check/estufa-board-syntax $(SRC)

all: arm

arm: $(BIN_ARM)

$(BIN_ARM): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CROSS)gcc $(CFLAGS_BASE) -o $@ $(SRC)

BIN_BR := build/buildroot/estufa-daemon

buildroot: $(BIN_BR)

$(BIN_BR): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_BASE) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS)

clean:
	rm -rf build
