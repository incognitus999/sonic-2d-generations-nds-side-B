# Makefile para NDS (devkitARM + libnds). Un solo juego con zoom 100% / 75% / 50% (SELECT).
ifeq ($(strip $(DEVKITARM)),)
$(error "Define DEVKITARM (instala devkitPro)")
endif
ifeq ($(strip $(DEVKITPRO)),)
$(error "Define DEVKITPRO (instala devkitPro)")
endif

# Programa del segundo procesador (ARM7): maine y ragdoll arrancan; lykoi no.
ARM7NAME ?= maine
EXCL    :=
EXTRA   :=
TARGET  := sonic2d
BUILD   := build
SRC     := $(filter-out $(EXCL),$(wildcard source/*.c) $(wildcard assets/*.c))
OBJ     := $(patsubst %.c,$(BUILD)/%.o,$(SRC))

CC      := $(DEVKITARM)/bin/arm-none-eabi-gcc
LIBNDS  := $(DEVKITPRO)/libnds
CALICO  := $(DEVKITPRO)/calico

ARCH    := -march=armv5te -mtune=arm946e-s
CFLAGS  := -g -Wall -O2 $(ARCH) -ffunction-sections -fdata-sections -DARM9 -D__NDS__ -D__ARM9__ $(EXTRA) \
           -Isource -Iassets -I$(LIBNDS)/include
LIBPATH := -L$(LIBNDS)/lib
LIBS    := -lnds9

ifneq ($(wildcard $(CALICO)/include),)
CFLAGS  += -I$(CALICO)/include
LIBPATH += -L$(CALICO)/lib
SPECS   := -specs=$(CALICO)/share/ds9.specs
ifneq ($(wildcard $(CALICO)/lib/libcalico_ds9.a),)
LIBS    += -lcalico_ds9
endif
else
SPECS   := -specs=ds_arm9.specs
endif

# Binario del ARM7: en esta version de calico se llaman como razas de gatos
# (sphynx, bobtail, lykoi, ragdoll, maine). Se elige por el nombre de la variante.
ARM7ELF := $(firstword $(shell find $(DEVKITPRO) -name 'ds7_$(ARM7NAME).elf' 2>/dev/null))
ifneq ($(ARM7ELF),)
NDS7    := -7 $(ARM7ELF)
endif

all: $(TARGET).nds

$(TARGET).nds: $(TARGET).elf
	@echo "ARM7 usado: $(ARM7ELF)"
	ndstool -c $@ -9 $< $(NDS7) -d nitrofiles

$(TARGET).elf: $(OBJ)
	$(CC) $(SPECS) -g $(ARCH) -Wl,--gc-sections $(OBJ) $(LIBPATH) -lfilesystem -lfat $(LIBS) -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SPECS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build build_test *.elf *.nds

# Prueba aparte de NitroFS (archivos dentro de la ROM)
nitrotest: nitrotest.nds

nitrotest.nds: nitrotest.elf
	ndstool -c $@ -9 $< $(NDS7) -d nitrotest_files

nitrotest.elf: test/nitrotest.c
	@mkdir -p build_test
	$(CC) $(SPECS) $(CFLAGS) -c test/nitrotest.c -o build_test/nitrotest.o
	$(CC) $(SPECS) -g $(ARCH) -Wl,--gc-sections build_test/nitrotest.o $(LIBPATH) -lfilesystem -lfat $(LIBS) -o $@

.PHONY: all clean nitrotest
