#---------------------------------------------------------------------------------
# Linux (SteamOS and desktop) build: SDL3 + SDL_GPU (Vulkan). Needs a host C/C++ compiler, make,
# pkg-config, glslangValidator (GLSL to SPIR-V) and msgfmt (GNU gettext), plus the development
# files of SDL3 (3.2 or newer), FreeType, libpng, zlib, mxml, and Tremor (libvorbisidec) with libogg.
#---------------------------------------------------------------------------------
.SUFFIXES:

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# TARGETDIR is the directory where the final binary is placed
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# DATA is a list of directories containing binary data to link in. The GLSL shaders in
# source/drivers/sdl/shaders are compiled to SPIR-V and linked in the same way.
#---------------------------------------------------------------------------------
TARGET		:=	snes9xgx-linux
TARGETDIR	:=	executables
BUILD		:=	build/linux

CORE_SOURCES	:=	source/snes9x source/snes9x/apu
SOURCES		:=	source source/menu source/libgui source/widgets source/coverflow source/utils source/utils/sz \
				source/drivers source/drivers/sdl \
				$(CORE_SOURCES)
INCLUDES	:=	source source/snes9x
DATA		:=	data/images_hd data/sounds data/fonts data/lang source/drivers/sdl/shaders

CC			?=	gcc
CXX			?=	g++
PKG_CONFIG	?=	pkg-config
GLSLANG		?=	glslangValidator

PACKAGES	:=	sdl3 freetype2 libpng zlib vorbisidec ogg mxml

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
# -Wno-unused-result: the consoles' libcs do not mark fread() and ftruncate(), so call sites that ignore them predate the warning
WARNFLAGS		:=	-Wall -Wextra -Wno-unused-result
CORE_WARNFLAGS	:=	-Wall -Wno-unused-result \
				-Wno-format -Wno-format-overflow \
				-Wno-stringop-overflow -Wno-format-truncation \
				-Wno-unused-parameter -Wno-write-strings -Wno-stringop-truncation -Wno-sign-compare \
				-Wno-unused-variable -Wno-parentheses -Wno-unused-function -Wno-switch -Wno-unused-but-set-variable \
				-Wno-narrowing -Wno-misleading-indentation -Wno-restrict -Wno-maybe-uninitialized -Wno-infinite-recursion \
				-Wno-array-bounds -Wno-return-type
CORE_CFLAGS		:=	-Wno-incompatible-pointer-types
CORE_CXXFLAGS	:=	-Wno-register -Wno-catch-value -Wno-class-memaccess -Wno-volatile

# -fwrapv: the core was written for the consoles, where signed overflow wraps
CFLAGS		=	-g -O3 $(WARNFLAGS) -fwrapv $(INCLUDE) $(shell $(PKG_CONFIG) --cflags $(PACKAGES)) \
				-DSNES9XGX -D_GNU_SOURCE -DLIBGUI_SYSTEM_FREETYPE \
				-DHAVE_STDINT_H -DBLARGG_NONPORTABLE \
				-DZLIB -DRIGHTSHIFT_IS_SAR -DCPU_SHUTDOWN -DCORRECT_VRAM_READS \
				-D_SZ_ONE_DIRECTORY -D_LZMA_IN_CB -D_LZMA_OUT_READ \
				-ffunction-sections -fdata-sections
CXXFLAGS	=	$(CFLAGS) -std=gnu++17
# the build ID ties a core dump to its debug info; the map is written next to the objects
LDFLAGS		=	-g -Wl,--gc-sections -Wl,--build-id -Wl,-Map,$(TARGET).elf.map

LIBS		:=	$(shell $(PKG_CONFIG) --libs $(PACKAGES)) -lpthread -lm

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifeq ($(filter %/$(BUILD),$(CURDIR)),)
#---------------------------------------------------------------------------------

export TOPDIR	:=	$(CURDIR)
export OUTPUT	:=	$(CURDIR)/$(TARGETDIR)/$(TARGET)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.ttf) \
					$(patsubst %.lang,%.mo,$(wildcard $(dir)/*.lang)) $(wildcard $(dir)/*.png) \
					$(wildcard $(dir)/*.ogg) $(wildcard $(dir)/*.pcm) \
					$(patsubst %.glsl,%.spv,$(wildcard $(dir)/*.glsl))))

export OFILES_BIN		:=	$(addsuffix .o,$(BINFILES))
export OFILES_SOURCES	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o)
export OFILES			:=	$(OFILES_BIN) $(OFILES_SOURCES)

# the objects built from CORE_SOURCES, which get CORE_WARNFLAGS (see the top of this file)
export CORE_COFILES		:=	$(foreach dir,$(CORE_SOURCES),$(patsubst %.c,%.o,$(notdir $(wildcard $(dir)/*.c))))
export CORE_CXXOFILES	:=	$(foreach dir,$(CORE_SOURCES),$(patsubst %.cpp,%.o,$(notdir $(wildcard $(dir)/*.cpp))))

export HFILES			:=	$(addsuffix .h,$(subst .,_,$(BINFILES)))
export INCLUDE			:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CURDIR)/$(BUILD)

.PHONY: $(BUILD) clean

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@[ -d $(TARGETDIR) ] || mkdir -p $(TARGETDIR)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/make/linux.mk

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT)

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

# the emulator core is built with CORE_WARNFLAGS rather than WARNFLAGS
$(CORE_COFILES) $(CORE_CXXOFILES): WARNFLAGS := $(CORE_WARNFLAGS)
$(CORE_COFILES): CFLAGS += $(CORE_CFLAGS)
$(CORE_CXXOFILES): CXXFLAGS += $(CORE_CXXFLAGS)

all	:	$(OUTPUT)

$(OUTPUT)	:	$(OFILES)
	@echo linking $(notdir $@)
	@$(CXX) $(LDFLAGS) $(OFILES) $(LIBS) -o $@

$(OFILES_SOURCES) : $(HFILES)

%.o : %.cpp
	@echo $(notdir $<)
	@$(CXX) -MMD -MP -MF $*.d $(CXXFLAGS) -c $< -o $@

%.o : %.c
	@echo $(notdir $<)
	@$(CC) -MMD -MP -MF $*.d $(CFLAGS) -c $< -o $@

#---------------------------------------------------------------------------------
# Binary data is linked in as an assembler .incbin, with a header that declares
#	extern const uint8_t name_ext[], name_ext_end[]; extern const uint32_t name_ext_size;
# for every file name.ext. It does what devkitPro's bin2o does for the console builds.
# The object is named explicitly rather than $@: the rules below make the object and the header
# together, and make may be asking for either.
#---------------------------------------------------------------------------------
define bin2o
	@sym=$$(echo '$(notdir $<)' | sed 's/[^A-Za-z0-9_]/_/g'); \
	printf '\t.section .rodata\n\t.balign 32\n\t.global %s\n%s:\n\t.incbin "%s"\n\t.global %s_end\n%s_end:\n\t.balign 4\n\t.global %s_size\n%s_size:\n\t.long %s_end - %s\n\t.section .note.GNU-stack,"",@progbits\n' \
		$$sym $$sym '$<' $$sym $$sym $$sym $$sym $$sym $$sym | $(CC) -x assembler -c -o $(notdir $<).o - && \
	printf '#pragma once\n#include <stdint.h>\n#ifdef __cplusplus\nextern "C" {\n#endif\nextern const uint8_t %s[];\nextern const uint8_t %s_end[];\nextern const uint32_t %s_size;\n#ifdef __cplusplus\n}\n#endif\n' \
		$$sym $$sym $$sym > $$sym.h
endef

%.ttf.o %_ttf.h : %.ttf
	@echo $(notdir $<)
	$(bin2o)

# The language files are compiled to message catalogs (GNU gettext .mo) and the catalogs are linked in: GuiTextTranslator
# reads one where it lies. Needs msgfmt (GNU gettext). msgfmt writes nothing for a .lang with no translation in it, so
# English has no .lang file: it is the text in the program, and needs no catalog.
.SECONDARY: $(filter %.mo,$(BINFILES)) $(filter %.spv,$(BINFILES))

%.mo : %.lang
	@echo msgfmt $(notdir $<)
	@command -v msgfmt >/dev/null 2>&1 || { echo "msgfmt (GNU gettext) is required to build the language files"; exit 1; }
	@{ grep -q 'charset=' $< || printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\n'; tr -d '\r' < $<; } | msgfmt --no-hash -o $@ -
	@test -f $@ || { echo "$(notdir $<) has no translations, so there is nothing to compile: remove it"; exit 1; }

%.mo.o %_mo.h : %.mo
	@echo $(notdir $<)
	$(bin2o)

%.png.o %_png.h : %.png
	@echo $(notdir $<)
	$(bin2o)

%.ogg.o %_ogg.h : %.ogg
	@echo $(notdir $<)
	$(bin2o)

%.pcm.o %_pcm.h : %.pcm
	@echo $(notdir $<)
	$(bin2o)

#---------------------------------------------------------------------------------
# SDL_GPU shaders: GLSL compiled to SPIR-V by glslangValidator, the stage is taken from the
# file name (name_vsh.glsl is a vertex shader, name_fsh.glsl a fragment shader)
#---------------------------------------------------------------------------------
%_vsh.spv : %_vsh.glsl
	@echo {vert} $(notdir $<)
	@$(GLSLANG) -V -S vert -o $@ $< > /dev/null

%_fsh.spv : %_fsh.glsl
	@echo {frag} $(notdir $<)
	@$(GLSLANG) -V -S frag -o $@ $< > /dev/null

%.spv.o %_spv.h : %.spv
	@echo $(notdir $<)
	$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
