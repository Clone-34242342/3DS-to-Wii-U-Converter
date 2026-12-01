ifndef DEVKITPRO
$(error Set DEVKITPRO to the devkitPro Wii U SDK directory)
endif

WUT := $(DEVKITPRO)/wut
PPC := $(DEVKITPRO)/devkitPPC/bin/powerpc-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
FLAGS := -std=c11 -O2 -Wall -Wextra -Werror -DESPRESSO -mcpu=750 -meabi -mhard-float -I$(WUT)/include
SPECS := -specs=$(WUT)/share/wut.specs

.PHONY: all clean
all: build/converter_probe.rpx build/converter_probe_a.rpl build/converter_probe_b.rpl

build:
	mkdir -p $@

build/exports.S: exports.def | build
	$(TOOLS)/rplexportgen $< $@

build/converter_probe.elf: launcher.c probe_abi.h | build
	$(PPC) $(FLAGS) $(SPECS) $< -L$(WUT)/lib -lwut -o $@

build/converter_probe_a.elf: module.c probe_abi.h build/exports.S
	$(PPC) $(FLAGS) $(SPECS) -specs=$(WUT)/share/rpl.specs -DPROBE_GAME_ID=1 $< build/exports.S -L$(WUT)/lib -lwut -o $@

build/converter_probe_b.elf: module.c probe_abi.h build/exports.S
	$(PPC) $(FLAGS) $(SPECS) -specs=$(WUT)/share/rpl.specs -DPROBE_GAME_ID=2 $< build/exports.S -L$(WUT)/lib -lwut -o $@

build/%.rpx: build/%.elf
	$(TOOLS)/elf2rpl $< $@

build/%.rpl: build/%.elf
	$(TOOLS)/elf2rpl --rpl $< $@

clean:
	rm -rf build
