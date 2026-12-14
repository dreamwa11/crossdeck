# CrossDeck's Tabletop tools as Dessen apps. Needs a Dessen checkout (for its
# SDK and its desktop runner) and a FreeInk SDK checkout beside it, as Dessen
# itself does. See README.md.
DESSEN ?= ../../dessen
FREEINK_SDK ?= $(DESSEN)/../freeink-sdk
# Any RV32 GCC: PlatformIO's, or a distribution's riscv64-unknown-elf-.
RISCV ?= $(shell command -v riscv64-unknown-elf-gcc >/dev/null 2>&1 && echo riscv64-unknown-elf- || \
                 echo $(HOME)/.platformio/tools/toolchain-riscv32-esp/bin/riscv32-esp-elf-)

APPS = cards hp
SDK = $(DESSEN)/sdk
APPFLAGS = -march=rv32im -mabi=ilp32 -Os -ffreestanding -nostdlib -mno-relax \
           -fno-tree-loop-distribute-patterns -Wall -Wextra -Werror -I$(SDK) -Iapps \
           -T $(SDK)/app.ld -Wl,--no-warn-rwx-segments
TABLETOP = ../src/apps_local/tabletop
TABLETOP_SRC = $(TABLETOP)/TabletopCore.cpp $(TABLETOP)/TabletopOracle.cpp $(TABLETOP)/TabletopEngines.cpp
RUNNER = $(DESSEN)/build/dessen
CXX ?= c++

# The CrossDeck art each app draws, copied from src/apps_local/tabletop/TabletopArt.h.
ART_cards = icon_tt_spades_96 icon_tt_hearts_96 icon_tt_diamonds_96 icon_tt_clubs_96 \
            icon_tt_spades_40 icon_tt_hearts_40 icon_tt_diamonds_40 icon_tt_clubs_40 \
            icon_tt_spades_24 icon_tt_hearts_24 icon_tt_diamonds_24 icon_tt_clubs_24 \
            icon_tt_joker_220 icon_tt_joker_40 icon_tt_back0_224x318 icon_tt_back1_224x318

ART_hp = font:toybox_64:0123456789- font:toybox_44:0123456789-+ font:toybox_30:15-+

.PHONY: all test shots sd clean runner art
all: $(APPS:%=build/%.bin)

build/%.bin: apps/%.c apps/%_core.h $(wildcard apps/*_art.h) $(SDK)/crt0.S $(SDK)/rt.c $(SDK)/app.ld $(SDK)/dessen.h
	@mkdir -p build
	$(RISCV)gcc $(APPFLAGS) $(SDK)/crt0.S $(SDK)/rt.c $< -o build/$*.elf
	$(RISCV)objcopy -O binary build/$*.elf $@
	@echo "$@: $$(wc -c < $@) bytes"

build/test_%: tests/test_%.cpp apps/%_core.h $(TABLETOP_SRC)
	@mkdir -p build
	$(CXX) -std=c++20 -Wall -Wextra -Werror -o $@ $< $(TABLETOP_SRC)

art:
	python3 tools/gen_art.py apps/cards_art.h $(ART_cards)
	python3 tools/gen_art.py apps/hp_art.h $(ART_hp)

runner:
	$(MAKE) -C $(DESSEN) build/dessen FREEINK_SDK=$(abspath $(FREEINK_SDK)) RISCV=$(RISCV)

# Unit tests for each app's logic, then each app driven through its screens
# in the desktop runner, on a buttons board and a touch board.
test: $(APPS:%=build/test_%) $(APPS:%=build/%.bin) runner
	python3 tools/gen_art.py --check apps/cards_art.h $(ART_cards)
	python3 tools/gen_art.py --check apps/hp_art.h $(ART_hp)
	@for a in $(APPS); do build/test_$$a || exit 1; done
	@for a in $(APPS); do ./tests/drive.sh $(RUNNER) $$a || exit 1; done

# Pictures of every screen, at the three sizes Dessen's screen tests use, in
# build/shots/.
shots: $(APPS:%=build/%.bin) runner
	@for a in $(APPS); do ./tests/shots.sh $(RUNNER) $$a || exit 1; done

# One folder per app, ready for /plugins/ on the SD card.
sd: $(APPS:%=build/%.bin)
	@for a in $(APPS); do mkdir -p build/sd/plugins/$$a && cp build/$$a.bin build/sd/plugins/$$a/app.bin && \
	  cp apps/$$a.json build/sd/plugins/$$a/manifest.json; done
	@echo "build/sd/plugins/: copy these folders to /plugins/ on the card"

clean:
	rm -rf build
