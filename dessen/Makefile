# CrossDeck's Tabletop tools as Dessen apps. Needs a Dessen checkout (for its
# SDK and its desktop runner) and a FreeInk SDK checkout beside it, as Dessen
# itself does. See README.md.
DESSEN ?= ../../dessen
FREEINK_SDK ?= $(DESSEN)/../freeink-sdk
# Any RV32 GCC: PlatformIO's, or a distribution's riscv64-unknown-elf-.
RISCV ?= $(shell command -v riscv64-unknown-elf-gcc >/dev/null 2>&1 && echo riscv64-unknown-elf- || \
                 echo $(HOME)/.platformio/tools/toolchain-riscv32-esp/bin/riscv32-esp-elf-)

APPS = cards hp dice oracle clocks turns prompts tables mythic mapcrawl tarot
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

ART_tarot = icon_tt_back2_224x348 icon_tt_wands_40 icon_tt_cups_40 icon_tt_swords_40 icon_tt_pentacles_40

ART_dice = icon_tt_d4_96 icon_tt_d6_96 icon_tt_d8_96 icon_tt_d10_96 icon_tt_d12_96 icon_tt_d20_96 icon_tt_d100_96 \
           icon_tt_d4_48 icon_tt_d6_48 icon_tt_d8_48 icon_tt_d10_48 icon_tt_d12_48 icon_tt_d20_48 icon_tt_d100_48 \
           font:toybox_44:0123456789+- font:toybox_20:0123456789?+-

.PHONY: all test shots sd zip clean runner art
all: $(APPS:%=build/%.bin)

build/%.bin: apps/%.c apps/%_core.h $(wildcard apps/*_art.h) $(SDK)/crt0.S $(SDK)/rt.c $(SDK)/app.ld $(SDK)/dessen.h
	@mkdir -p build
	$(RISCV)gcc $(APPFLAGS) $(SDK)/crt0.S $(SDK)/rt.c $< -o build/$*.elf
	$(RISCV)objcopy -O binary build/$*.elf $@
	@echo "$@: $$(wc -c < $@) bytes"

# The C++ apps: each compiles CrossDeck's own sources for its tool, unchanged,
# without a C or C++ library (./apps/include and ./apps/libc stand in for the
# little they use). Unused code is dropped at the link, so an app that only
# needs the trackers does not carry the oracle's tables.
STORY = ../src/apps_local/story
CXX_SRC_oracle = $(TABLETOP)/TabletopOracle.cpp $(TABLETOP)/TabletopEngines.cpp
# The oracle's tables keep their text in build/oracle.dat, beside the app on
# the card, so it fits in 64 KB (see tools/gen_oracle_file.py).
DEFS_oracle = -Ibuild -DTABLETOP_ORACLE_TABLES='"oracle_text.h"'
EXTRA_oracle = build/oracle_tables_file.h
build/oracle_tables_file.h build/oracle.dat &: $(TABLETOP)/OracleTables.h tools/gen_oracle_file.py
	@mkdir -p build
	python3 tools/gen_oracle_file.py $< build/oracle_tables_file.h build/oracle.dat
CXX_SRC_clocks = $(TABLETOP)/TabletopCore.cpp $(TABLETOP)/TabletopOracle.cpp $(TABLETOP)/TabletopEngines.cpp
CXX_SRC_turns = $(STORY)/TurnsCore.cpp
CXX_SRC_prompts = $(STORY)/PromptsCore.cpp
CXX_SRC_tables = $(TABLETOP)/MyTables.cpp
# What fits beside the code in 64 KB; CrossDeck keeps 120 tables and 30 rolls.
DEFS_tables = -DMYTABLES_TABLES=100 -DMYTABLES_ROLLS=16
# Mythic's Meaning Tables keep their words in build/mythic.dat, beside the app
# on the card; the rest of the book's text is in the program.
CXX_SRC_mythic = $(TABLETOP)/Mythic.cpp
DEFS_mythic = -DMYTHIC_WORDS_IN_FILE
EXTRA_mythic = $(TABLETOP)/mythic/MythicText.h
build/mythic.dat: $(TABLETOP)/mythic/mythic.txt ../tools_local/gen_mythic.py
	@mkdir -p build
	python3 ../tools_local/gen_mythic.py --words $@
CXX_SRC_mapcrawl = $(STORY)/MapCrawlCore.cpp
# Tarot's 78 drawings are a megabyte: they live in build/tarot.dat, beside the
# app on the card (see tools/gen_tarot_file.py).
CXX_SRC_tarot = $(CXX_SRC_clocks)
EXTRA_tarot = apps/tarot_art.h
build/tarot.dat: $(TABLETOP)/TabletopRws.h tools/gen_tarot_file.py
	@mkdir -p build
	python3 tools/gen_tarot_file.py $< $@
CXXFLAGS_APP = $(APPFLAGS) -isystem apps/include -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
               -fno-use-cxa-atexit -ffunction-sections -fdata-sections

define CXX_APP
build/$(1).bin: apps/$(1).cpp apps/ui.h apps/folder.h $(CXX_SRC_$(1)) $(EXTRA_$(1)) $(wildcard apps/oracle_text.h) $(wildcard $(TABLETOP)/*.h) $(wildcard $(STORY)/*.h) \
                $(wildcard apps/include/*) apps/libc/dsn_libc.c $(SDK)/crt0.S $(SDK)/rt.c $(SDK)/app.ld $(SDK)/dessen.h
	@mkdir -p build/obj/$(1)
	$(RISCV)gcc $(CXXFLAGS_APP) $(DEFS_$(1)) -c apps/$(1).cpp -o build/obj/$(1)/app.o
	@for s in $(CXX_SRC_$(1)); do echo "  $$$$s"; \
	  $(RISCV)gcc $(CXXFLAGS_APP) $(DEFS_$(1)) -c $$$$s -o build/obj/$(1)/$$$$(basename $$$$s .cpp).o || exit 1; done
	$(RISCV)gcc $(APPFLAGS) -ffunction-sections -fdata-sections -Wl,--gc-sections \
	  $(if $(MEM_$(1)),-Wl$(comma)--defsym=APP_MEM=$(MEM_$(1))) $(SDK)/crt0.S $(SDK)/rt.c apps/libc/dsn_libc.c \
	  build/obj/$(1)/*.o -o build/$(1).elf
	$(RISCV)objcopy -O binary build/$(1).elf $$@
	@echo "$$@: $$$$(wc -c < $$@) bytes"
endef
comma = ,
CXX_APPS = oracle clocks turns prompts tables mythic mapcrawl tarot
$(foreach a,$(CXX_APPS),$(eval $(call CXX_APP,$(a))))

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
	python3 tools/gen_art.py apps/tarot_art.h $(ART_tarot)

runner:
	$(MAKE) -C $(DESSEN) build/dessen FREEINK_SDK=$(abspath $(FREEINK_SDK)) RISCV=$(RISCV)

# Unit tests for each app's logic, then each app driven through its screens
# in the desktop runner, on a buttons board and a touch board.
test: $(UNITS:%=build/test_%) $(APPS:%=build/%.bin) build/oracle.dat build/tarot.dat build/mythic.dat runner
	python3 tools/gen_art.py --check apps/cards_art.h $(ART_cards)
	python3 tools/gen_art.py --check apps/hp_art.h $(ART_hp)
	python3 tools/gen_art.py --check apps/dice_art.h $(ART_dice)
	python3 tools/gen_art.py --check apps/tarot_art.h $(ART_tarot)
	@for a in $(UNITS); do build/test_$$a || exit 1; done
	./tests/test_oracle_file.sh
	./tests/test_mythic_file.sh
	@for a in $(APPS); do ./tests/drive.sh $(RUNNER) $$a || exit 1; done

# Pictures of every screen, at the three sizes Dessen's screen tests use, in
# build/shots/.
shots: $(APPS:%=build/%.bin) build/oracle.dat build/tarot.dat build/mythic.dat runner
	@for a in $(APPS); do ./tests/shots.sh $(RUNNER) $$a || exit 1; done

# One folder per app, ready for /plugins/ on the SD card.
sd: $(APPS:%=build/%.bin) build/oracle.dat build/tarot.dat build/mythic.dat
	rm -rf build/sd
	@for a in $(APPS); do mkdir -p build/sd/plugins/$$a && cp build/$$a.bin build/sd/plugins/$$a/app.bin && \
	  cp apps/$$a.json build/sd/plugins/$$a/manifest.json; done
	cp build/oracle.dat build/sd/plugins/oracle/oracle.dat
	cp build/tarot.dat build/sd/plugins/tarot/tarot.dat
	cp build/mythic.dat build/sd/plugins/mythic/mythic.dat
	cp $(TABLETOP)/mythic/LICENSE.md build/sd/plugins/mythic/LICENSE.md
	cp sd/INSTALL.txt sd/CREDITS.txt build/sd/
	cp ../LICENSE build/sd/LICENSE.txt
	@echo "build/sd/plugins/: copy these folders to /plugins/ on the card"

# The same as one download, for the releases page, named after CrossDeck's version.
VERSION = $(shell sed -n '/^\[crossplay\]/{n;s/^version = //p}' ../platformio.ini)
zip: sd
	rm -f build/crossdeck-*-dessen-plugins.zip
	python3 tools/make_zip.py build/sd build/crossdeck-$(VERSION)-dessen-plugins.zip $(APPS)

clean:
	rm -rf build
