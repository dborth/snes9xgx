#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>devkitPro")
endif

include $(DEVKITPRO)/libnx/switch_rules
export	FREETYPE_CFLAGS :=	`$(PORTLIBS)/bin/aarch64-none-elf-pkg-config --cflags freetype2`
export	FREETYPE_LIBS	:=	`$(PORTLIBS)/bin/aarch64-none-elf-pkg-config --libs --static freetype2`

# Set TOPDIR to the repository root before any sub-make recursion
TOPDIR ?= $(CURDIR)
export TOPDIR

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# EXECUTABLES is the directory where final binaries (.elf, .nro) are placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
#---------------------------------------------------------------------------------
TARGET		:=	snes9xgx-switch
BUILD		:=	build/switch
EXECUTABLES	:=	executables

CORE_SOURCES	:=	source/snes9x source/snes9x/apu
SOURCES		:=	source source/menu source/libgui source/widgets source/coverflow source/utils source/utils/sz \
				source/drivers source/drivers/nx \
				$(CORE_SOURCES)
INCLUDES	:=	source source/snes9x
# The deko3d shaders (source/drivers/nx/shaders) are compiled to .dksh and linked in like the data
DATA		:=	data/images_hd data/sounds data/fonts data/lang source/drivers/nx/shaders

APP_TITLE	:=	Snes9x GX
APP_AUTHOR	:=	dborth
APP_VERSION	:=	$(shell grep -m1 "define APPVERSION" source/snes9xgx.h 2>/dev/null | sed 's/.*"\(.*\)".*/\1/')
APP_ICON	:=	$(TOPDIR)/data/meta/icon_switch.jpg

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
WARNFLAGS		:=	-Wall -Wextra
CORE_WARNFLAGS	:=	-Wall \
				-Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable \
				-Wno-format -Wno-format-overflow -Wno-stringop-truncation \
				-Wno-stringop-overflow -Wno-format-truncation -Wno-narrowing -Wno-sign-compare \
				-Wno-unused-function -Wno-write-strings -Wno-parentheses -Wno-uninitialized -Wno-infinite-recursion
CORE_CXXFLAGS	:=	-Wno-register


# Using -O3 for emulator performance
ARCH		:=	-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

# NX_USB_STORAGE links libusbhsfs for USB drives. Build with NX_USB_STORAGE=0 to leave it out.
NX_USB_STORAGE	?=	1
ifeq ($(NX_USB_STORAGE),1)
USB_DEFINES	:=	-DNX_USB_STORAGE
USB_LIBS	:=	-lusbhsfs
endif

CFLAGS		=	-g -O3 $(WARNFLAGS) $(ARCH) $(INCLUDE) $(FREETYPE_CFLAGS) \
				-DSNES9XGX -D__SWITCH__ -D_GNU_SOURCE $(USB_DEFINES) \
				-DHAVE_STDINT_H -DBLARGG_NONPORTABLE \
				-DZLIB -DRIGHTSHIFT_IS_SAR -DCPU_SHUTDOWN -DCORRECT_VRAM_READS \
				-D_SZ_ONE_DIRECTORY -D_LZMA_IN_CB -D_LZMA_OUT_READ \
				-ffunction-sections -fdata-sections
CXXFLAGS	=	$(CFLAGS) -std=gnu++17
ASFLAGS		:=	-g $(ARCH)
LDFLAGS		=	-specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
# usbhsfs, deko3d and smb2 come before libnx, which they depend on
LIBS :=	-lsmb2 $(USB_LIBS) -ldeko3d -lpng -lmxml -lz -lvorbisidec -logg $(FREETYPE_LIBS) -lnx

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(PORTLIBS) $(LIBNX)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifeq ($(filter %/$(BUILD),$(CURDIR)),)
#---------------------------------------------------------------------------------

export VPATH	:=	$(foreach dir,$(SOURCES),$(TOPDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(TOPDIR)/$(dir))
export DEPSDIR	:=	$(TOPDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
sFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.ttf) \
					$(patsubst %.lang,%.mo,$(wildcard $(dir)/*.lang)) $(wildcard $(dir)/*.png) \
					$(wildcard $(dir)/*.ogg) $(wildcard $(dir)/*.pcm) \
					$(patsubst %.glsl,%.dksh,$(wildcard $(dir)/*.glsl))))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(sFILES:.s=.o) $(SFILES:.S=.o)
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

# the objects built from CORE_SOURCES, which get CORE_WARNFLAGS (see the top of this file)
export CORE_COFILES	:=	$(foreach dir,$(CORE_SOURCES),$(patsubst %.c,%.o,$(notdir $(wildcard $(dir)/*.c))))
export CORE_CXXOFILES	:=	$(foreach dir,$(CORE_SOURCES),$(patsubst %.cpp,%.o,$(notdir $(wildcard $(dir)/*.cpp))))

export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES)))

#---------------------------------------------------------------------------------
# build a list of include paths
#---------------------------------------------------------------------------------
export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(TOPDIR)/$(dir)) \
				$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
				-I$(TOPDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# build a list of library paths
#---------------------------------------------------------------------------------
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export OUTPUT	:=	$(TOPDIR)/$(EXECUTABLES)/$(TARGET)
.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@[ -d $(TOPDIR)/$(EXECUTABLES) ] || mkdir -p $(TOPDIR)/$(EXECUTABLES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/make/switch.mk
	
#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).nro $(OUTPUT).nacp $(OUTPUT).elf

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

# the emulator core is built with CORE_WARNFLAGS rather than WARNFLAGS
$(CORE_COFILES) $(CORE_CXXOFILES): WARNFLAGS := $(CORE_WARNFLAGS)
$(CORE_CXXOFILES): CXXFLAGS += $(CORE_CXXFLAGS)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).nro	:	$(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf	:	$(OFILES)

NROFLAGS	+=	--icon=$(APP_ICON) --nacp=$(OUTPUT).nacp

$(OFILES_SOURCES): $(HFILES)

#---------------------------------------------------------------------------------
# This rule links in binary data with .ttf, .png, and .mp3 extensions
#---------------------------------------------------------------------------------
%.ttf.o %_ttf.h : %.ttf
	@echo $(notdir $<)
	$(bin2o)

.SECONDARY: $(filter %.mo,$(BINFILES)) $(filter %.dksh,$(BINFILES))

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
# deko3d shaders: GLSL compiled by uam, the stage is taken from the file name
# (name_vsh.glsl is a vertex shader, name_fsh.glsl a fragment shader)
#---------------------------------------------------------------------------------
%_vsh.dksh : %_vsh.glsl
	@echo {vert} $(notdir $<)
	@uam -s vert -o $@ $<

%_fsh.dksh : %_fsh.glsl
	@echo {frag} $(notdir $<)
	@uam -s frag -o $@ $<

%.dksh.o %_dksh.h : %.dksh
	@echo $(notdir $<)
	$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------