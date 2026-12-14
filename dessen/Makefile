# CrossDeck's Tabletop tools as Dessen apps. Needs a Dessen checkout (for its
# SDK and its desktop runner) and a FreeInk SDK checkout beside it, as Dessen
# itself does. See README.md.
DESSEN ?= ../../dessen
FREEINK_SDK ?= $(DESSEN)/../freeink-sdk
# Any RV32 GCC: PlatformIO's, or a distribution's riscv64-unknown-elf-.
RISCV ?= $(shell command -v riscv64-unknown-elf-gcc >/dev/null 2>&1 && echo riscv64-unknown-elf- || \
                 echo $(HOME)/.platformio/tools/toolchain-riscv32-esp/bin/riscv32-esp-elf-)

APPS = cards hp dice oracle
# The apps with logic of their own to unit-test, and the oracle's C library.
UNITS = cards hp dice libc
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

ART_dice = icon_tt_d4_96 icon_tt_d6_96 icon_tt_d8_96 icon_tt_d10_96 icon_tt_d12_96 icon_tt_d20_96 icon_tt_d100_96 \
           icon_tt_d4_48 icon_tt_d6_48 icon_tt_d8_48 icon_tt_d10_48 icon_tt_d12_48 icon_tt_d20_48 icon_tt_d100_48 \
           font:toybox_44:0123456789 font:toybox_20:0123456789?

.PHONY: all test shots sd clean runner art
all: $(APPS:%=build/%.bin)

build/%.bin: apps/%.c apps/%_core.h $(wildcard apps/*_art.h) $(SDK)/crt0.S $(SDK)/rt.c $(SDK)/app.ld $(SDK)/dessen.h
	@mkdir -p build
	$(RISCV)gcc $(APPFLAGS) $(SDK)/crt0.S $(SDK)/rt.c $< -o build/$*.elf
	$(RISCV)objcopy -O binary build/$*.elf $@
	@echo "$@: $$(wc -c < $@) bytes"

# The oracle is C++: CrossDeck's own oracle and engine sources, built without a
# C++ library against ./apps/include and ./apps/libc, in 128 KB rather than 64.
ORACLE_SRC = $(TABLETOP)/TabletopOracle.cpp $(TABLETOP)/TabletopEngines.cpp
build/oracle.bin: apps/oracle.cpp $(ORACLE_SRC) $(wildcard $(TABLETOP)/*.h) $(wildcard apps/include/*) apps/libc/dsn_libc.c \
                  $(SDK)/crt0.S $(SDK)/rt.c $(SDK)/app.ld $(SDK)/dessen.h
	@mkdir -p build
	$(RISCV)gcc $(APPFLAGS) -isystem apps/include -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	  -fno-use-cxa-atexit -c apps/oracle.cpp -o build/oracle-app.o
	$(RISCV)gcc $(APPFLAGS) -isystem apps/include -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	  -fno-use-cxa-atexit -c $(TABLETOP)/TabletopOracle.cpp -o build/oracle-tables.o
	$(RISCV)gcc $(APPFLAGS) -isystem apps/include -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	  -fno-use-cxa-atexit -c $(TABLETOP)/TabletopEngines.cpp -o build/oracle-engines.o
	$(RISCV)gcc $(APPFLAGS) -Wl,--defsym=APP_MEM=131072 $(SDK)/crt0.S $(SDK)/rt.c apps/libc/dsn_libc.c \
	  build/oracle-app.o build/oracle-tables.o build/oracle-engines.o -o build/oracle.elf
	$(RISCV)objcopy -O binary build/oracle.elf $@
	@echo "$@: $$(wc -c < $@) bytes"

build/test_libc: tests/test_libc.cpp apps/libc/dsn_libc.c
	@mkdir -p build
	$(CXX) -std=c++20 -Wall -Wextra -Werror -Wno-format-security -Wno-format-truncation -o $@ $<

build/test_%: tests/test_%.cpp apps/%_core.h $(TABLETOP_SRC)
	@mkdir -p build
	$(CXX) -std=c++20 -Wall -Wextra -Werror -o $@ $< $(TABLETOP_SRC)

art:
	python3 tools/gen_art.py apps/cards_art.h $(ART_cards)
	python3 tools/gen_art.py apps/hp_art.h $(ART_hp)
	python3 tools/gen_art.py apps/dice_art.h $(ART_dice)

runner:
	$(MAKE) -C $(DESSEN) build/dessen FREEINK_SDK=$(abspath $(FREEINK_SDK)) RISCV=$(RISCV)

# Unit tests for each app's logic, then each app driven through its screens
# in the desktop runner, on a buttons board and a touch board.
test: $(UNITS:%=build/test_%) $(APPS:%=build/%.bin) runner
	python3 tools/gen_art.py --check apps/cards_art.h $(ART_cards)
	python3 tools/gen_art.py --check apps/hp_art.h $(ART_hp)
	python3 tools/gen_art.py --check apps/dice_art.h $(ART_dice)
	@for a in $(UNITS); do build/test_$$a || exit 1; done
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
