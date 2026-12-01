ifndef DEVKITPRO
$(error Set DEVKITPRO to the devkitPro Wii U SDK directory)
endif

WUT := $(DEVKITPRO)/wut
PPC := $(DEVKITPRO)/devkitPPC/bin/powerpc-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
FLAGS := -std=c11 -O2 -Wall -Wextra -Werror -DESPRESSO -mcpu=750 -meabi -mhard-float -I$(WUT)/include
SPECS := -specs=$(WUT)/share/wut.specs

.PHONY: all stage-sd clean
all: build/converter_probe.rpx build/converter_probe_a.rpl build/converter_probe_b.rpl

build:
	mkdir -p $@

build/exports.S: exports.def | build
	$(TOOLS)/rplexportgen $< $@

build/converter_probe.elf: launcher.c probe_abi.h | build
	$(PPC) $(FLAGS) $(SPECS) $< -L$(WUT)/lib -lwut -o $@

build/converter_probe_a.elf: module.c probe_abi.h build/exports.S
	$(PPC) $(FLAGS) $(SPECS) -nostdlib -Wl,-e,rpl_entry -DPROBE_GAME_ID=1 $< build/exports.S -o $@

build/converter_probe_b.elf: module.c probe_abi.h build/exports.S
	$(PPC) $(FLAGS) $(SPECS) -nostdlib -Wl,-e,rpl_entry -DPROBE_GAME_ID=2 $< build/exports.S -o $@

build/%.rpx: build/%.elf
	$(TOOLS)/elf2rpl $< $@

build/%.rpl: build/%.elf
	$(TOOLS)/elf2rpl --rpl $< $@

# STAGING_ROOT can be a local directory or the mounted SD card.
stage-sd: build/converter_probe_a.rpl build/converter_probe_b.rpl
	test -n "$(STAGING_ROOT)"
	install -D -m 644 build/converter_probe_a.rpl "$(STAGING_ROOT)/3ds-converter/probe/converter_sd_a.rpl"
	install -D -m 644 build/converter_probe_b.rpl "$(STAGING_ROOT)/3ds-converter/probe/converter_sd_b.rpl"

clean:
	rm -rf build
