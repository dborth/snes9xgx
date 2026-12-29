# Builds an application's real menus for the PC, with no console toolchain, SDL or GPU.
# The including Makefile sets: ROOT, SOURCE_DIRS, DEFINES and optionally SOURCES_EXTRA, DATA, EXCLUDE, LIBS_EXTRA.
# Needs: g++, make, python3, msgfmt, and the headers of FreeType, libpng, zlib and Tremor.
#
#   make                        run every script in scripts/ at 4:3  -> out/<script>/*.png
#   make WIDE=1                 the same at 16:9                     -> out-wide/<script>/*.png
#   make shots SCRIPT=name      just scripts/name.txt
#   make SD=1                   the SD art of GameCube and Wii -> out-sd[-wide]/<script>/*.png
#   make SAN=1                  build with address and undefined-behaviour sanitizers
CC ?= gcc
CXX ?= g++
SCALE ?= 1.5
WIDE ?= 0
SAN ?= 0
SD ?= 0
BUILD := build$(if $(filter 1,$(SD)),-sd)$(if $(filter 1,$(SAN)),-san)
OUT := out$(if $(filter 1,$(SD)),-sd)$(if $(filter 1,$(WIDE)),-wide)
ifeq ($(SD),1)
DATA := $(patsubst data/images_hd,data/images,$(DATA))
endif
HOST := host

PKGS := freetype2 libpng zlib
FLAGS = -g -O1 -w -DLIBGUI_HOST -DLIBGUI_SYSTEM_FREETYPE -D_GNU_SOURCE $(DEFINES) \
	-I$(HOST) -I$(ROOT)/source -I$(BUILD)/gen $(shell pkg-config --cflags $(PKGS)) -MMD -MP -ffunction-sections -fdata-sections
ifeq ($(SAN),1)
# (vptr needs type information from classes of the cores, which are not linked)
FLAGS += -fsanitize=address,undefined -fno-sanitize=vptr -fno-omit-frame-pointer
SANFLAGS := -fsanitize=address,undefined
endif
LIBS = $(shell pkg-config --libs $(PKGS)) $(LIBS_EXTRA) -lpthread -lm

SDL := $(ROOT)/source/drivers/sdl
ALL := $(foreach d,$(SOURCE_DIRS),$(wildcard $(ROOT)/$(d)/*.cpp $(ROOT)/$(d)/*.c)) \
	$(SDL)/SdlThreadDriver.cpp $(SDL)/SdlFileSystemDriver.cpp $(SDL)/SdlSmbDriver.cpp
SRCS := $(filter-out $(addprefix %/,$(EXCLUDE)),$(ALL)) $(HOST)/HostPlatform.cpp $(SOURCES_EXTRA)
obj = $(BUILD)/$(subst /,_,$(subst ../,,$(basename $(1)))).o
OBJS := $(foreach s,$(SRCS),$(call obj,$(s))) $(BUILD)/assets.o

all: run

$(BUILD)/gen/assets.s: $(HOST)/gen_assets.py $(foreach d,$(DATA),$(wildcard $(ROOT)/$(d)/*))
	python3 $(HOST)/gen_assets.py $(BUILD)/gen $(addprefix $(ROOT)/,$(DATA))

$(BUILD)/assets.o: $(BUILD)/gen/assets.s
	$(CC) -c $< -o $@

define compile
$(call obj,$(1)): $(1) | $(BUILD)/gen/assets.s
	$(if $(filter %.c,$(1)),$$(CC),$$(CXX) -std=gnu++17) $$(FLAGS) -c $$< -o $$@
endef
$(foreach s,$(SRCS),$(eval $(call compile,$(s))))

$(BUILD)/preview: $(OBJS)
	$(CXX) $(SANFLAGS) -Wl,--gc-sections -no-pie $^ $(LIBS) -o $@

SCRIPT ?=
SCRIPTS = $(if $(SCRIPT),scripts/$(SCRIPT).txt,$(wildcard scripts/*.txt))

# each script starts from a fresh home folder, copied from fixtures/home
run shots: $(BUILD)/preview
	@set -e; for s in $(SCRIPTS); do n=$$(basename $$s .txt); echo "== $$n"; \
		rm -rf $(BUILD)/home $(OUT)/$$n; mkdir -p $(BUILD)/home $(OUT)/$$n; \
		[ ! -d fixtures/home ] || cp -r fixtures/home/. $(BUILD)/home/; \
		env -u XDG_DATA_HOME -u XDG_CONFIG_HOME HOME=$(CURDIR)/$(BUILD)/home ASAN_OPTIONS=detect_leaks=0 \
		PREVIEW_SCRIPT=$$s PREVIEW_OUT=$(OUT)/$$n PREVIEW_SCALE=$(SCALE) PREVIEW_WIDE=$(WIDE) PREVIEW_SD=$(SD) $(BUILD)/preview; done

clean:
	rm -rf build build-san build-sd build-sd-san out out-wide out-sd out-sd-wide

-include $(wildcard $(BUILD)/*.d)
.PHONY: all run shots clean
