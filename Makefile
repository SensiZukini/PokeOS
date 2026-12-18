# PokéOS build.
#   make            host build (tests + host preview)
#   make test       run host test suite
#   make arm        cross-compile for RG Nano with the FunKey SDK
#   make shots      render 240x240 screenshots with the headless backend
SDK ?= /opt/FunKey-sdk-2.3.0
CROSS ?= $(SDK)/bin/arm-funkey-linux-musleabihf-
SYSROOT = $(SDK)/arm-funkey-linux-musleabihf/sysroot

CSTD = -std=gnu11
WARN = -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
INC  = -Isrc

CORE_SRC = src/core/util.c src/core/gen3.c src/core/gen3_synth.c src/core/gen2.c src/core/gen2_synth.c src/core/gen1.c src/core/gen1_synth.c src/core/convert.c src/core/journal.c src/core/inspect.c src/core/sprites.c src/core/sprites_synth.c src/core/events.c src/core/trade.c src/core/buddy.c src/core/sharkport.c src/core/rom.c \
           src/core/home.c src/core/txn.c src/core/vault.c src/core/library.c \
           src/core/config.c src/data/gen3_data.c src/data/dex_data.c src/data/gen2_data.c src/data/gen1_data.c
UI_SRC   = src/ui/fb.c src/ui/font.c src/ui/theme.c src/ui/widgets.c src/data/font_data.c
APP_SRC  = src/app/app.c src/app/screen_home.c src/app/screen_journal.c src/app/screen_events.c src/app/screen_buddy.c src/app/screen_worlds.c src/app/screen_pico.c \
           src/app/screen_summary.c src/app/screen_dex.c src/app/screen_trainer.c \
           src/app/screen_settings.c src/app/screen_vault.c src/app/launch.c

HOST_BUILD = build/host
ARM_BUILD  = build/arm

HOST_CFLAGS = $(CSTD) $(WARN) $(INC) -MMD -MP -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_LDFLAGS = -fsanitize=address,undefined

ARM_CFLAGS = $(CSTD) $(WARN) $(INC) -MMD -MP -O2 -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
             -ffunction-sections -fdata-sections $(shell $(SYSROOT)/usr/bin/sdl-config --cflags 2>/dev/null | sed 's|-I/opt/[^ ]*sysroot|-I$(SYSROOT)|g') -DPOKEOS_TARGET_RGNANO
ARM_LDFLAGS = -Wl,--gc-sections --sysroot=$(SYSROOT) -lSDL -lm

host_obj = $(patsubst src/%.c,$(HOST_BUILD)/%.o,$(1))
arm_obj  = $(patsubst src/%.c,$(ARM_BUILD)/%.o,$(1))

TESTS = test_util test_gen3 test_gen2 test_gen1 test_legacy test_journal test_inspect test_sprites test_events test_trade test_buddy test_home test_txn test_rom test_ui

.PHONY: all test arm arm-test shots clean data

all: $(HOST_BUILD)/pokeos-preview $(HOST_BUILD)/pokeos-headless $(HOST_BUILD)/pokecore-cli $(addprefix $(HOST_BUILD)/,$(TESTS))

$(HOST_BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

$(HOST_BUILD)/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

$(HOST_BUILD)/test_ui: $(HOST_BUILD)/tests/test_ui.o $(HOST_BUILD)/tests/testlib.o $(call host_obj,$(CORE_SRC) $(UI_SRC) $(APP_SRC)) $(HOST_BUILD)/app/platform_headless.o
	$(CC) $^ -o $@ $(HOST_LDFLAGS) -lm

$(HOST_BUILD)/test_%: $(HOST_BUILD)/tests/test_%.o $(HOST_BUILD)/tests/testlib.o $(call host_obj,$(CORE_SRC))
	$(CC) $^ -o $@ $(HOST_LDFLAGS) -lm

$(HOST_BUILD)/pokecore-cli: $(HOST_BUILD)/tools/pokecore_cli.o $(call host_obj,$(CORE_SRC))
	$(CC) $^ -o $@ $(HOST_LDFLAGS) -lm

$(HOST_BUILD)/tools/%.o: tools/%.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

$(HOST_BUILD)/pokeos-headless: $(call host_obj,$(CORE_SRC) $(UI_SRC) $(APP_SRC) src/app/platform_headless.c src/app/main.c)
	$(CC) $^ -o $@ $(HOST_LDFLAGS) -lm

$(HOST_BUILD)/app/platform_sdl.o: src/app/platform_sdl.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) $(shell sdl-config --cflags) -c $< -o $@

$(HOST_BUILD)/pokeos-preview: $(call host_obj,$(CORE_SRC) $(UI_SRC) $(APP_SRC) src/app/platform_sdl.c src/app/main.c)
	$(CC) $^ -o $@ $(HOST_LDFLAGS) $(shell sdl-config --libs) -lm

test: $(addprefix $(HOST_BUILD)/,$(TESTS))
	@set -e; for t in $(TESTS); do echo "== $$t"; ./$(HOST_BUILD)/$$t; done

$(ARM_BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CROSS)gcc $(ARM_CFLAGS) -c $< -o $@

arm: $(ARM_BUILD)/pokeos $(ARM_BUILD)/pokecore-cli

$(ARM_BUILD)/pokeos: $(call arm_obj,$(CORE_SRC) $(UI_SRC) $(APP_SRC) src/app/platform_sdl.c src/app/main.c)
	$(CROSS)gcc $^ -o $@ $(ARM_LDFLAGS)
	$(CROSS)strip $@

$(ARM_BUILD)/tools/%.o: tools/%.c
	@mkdir -p $(dir $@)
	$(CROSS)gcc $(ARM_CFLAGS) -c $< -o $@

$(ARM_BUILD)/pokecore-cli: $(ARM_BUILD)/tools/pokecore_cli.o $(call arm_obj,$(CORE_SRC))
	$(CROSS)gcc $^ -o $@ $(ARM_LDFLAGS)
	$(CROSS)strip $@

# Test suite cross-compiled for ARMv7 and executed under qemu-arm (user mode).
QEMU ?= qemu-arm
ARM_TESTS = $(filter-out test_ui,$(TESTS))
$(ARM_BUILD)/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CROSS)gcc $(ARM_CFLAGS) -c $< -o $@

$(ARM_BUILD)/test_%: $(ARM_BUILD)/tests/test_%.o $(ARM_BUILD)/tests/testlib.o $(call arm_obj,$(CORE_SRC))
	$(CROSS)gcc $^ -o $@ $(ARM_LDFLAGS)

arm-test: $(addprefix $(ARM_BUILD)/,$(ARM_TESTS))
	@set -e; for t in $(ARM_TESTS); do echo "== arm $$t"; $(QEMU) -L $(SYSROOT) ./$(ARM_BUILD)/$$t; done

shots: $(HOST_BUILD)/pokeos-headless
	./tools/render_screenshots.sh

# make data POKEEMERALD=<pret/pokeemerald> POKECRYSTAL=<pret/pokecrystal> POKERED=<pret/pokered> POKEAPI=<PokeAPI/pokeapi>
data:
	python3 tools/gen_gen3_data.py $(POKEEMERALD) $(POKEAPI) src/data/gen3_data.c manifests/gen3_data_provenance.json
	python3 tools/gen_gen2_data.py $(POKECRYSTAL) $(POKEAPI) src/data/gen2_data.c
	python3 tools/gen_gen1_data.py $(POKERED) src/data/gen1_data.c
	python3 tools/gen_dex_data.py $(POKEAPI) src/data/dex_data.c

clean:
	rm -rf build

# header dependencies (-MMD)
-include $(shell find build -name '*.d' 2>/dev/null)
