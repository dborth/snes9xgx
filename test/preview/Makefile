# The real menus of Snes9x GX on a PC. See host/preview.mk for usage.
ROOT := ../..
SOURCE_DIRS := source source/menu source/libgui source/widgets source/coverflow source/utils source/utils/sz source/drivers
DATA := data/images_hd data/sounds data/fonts data/lang
DEFINES := -DHOST_EMULATOR -I$(ROOT)/source/snes9x -fwrapv -DSNES9XGX -DHAVE_STDINT_H -DBLARGG_NONPORTABLE \
	-DZLIB -DRIGHTSHIFT_IS_SAR -DCPU_SHUTDOWN -DCORRECT_VRAM_READS -D_SZ_ONE_DIRECTORY -D_LZMA_IN_CB -D_LZMA_OUT_READ
# emulator core stand-ins
SOURCES_EXTRA := emulator.cpp
LIBS_EXTRA := -lmxml -lvorbisidec -logg
include host/preview.mk
