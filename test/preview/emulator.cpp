/****************************************************************************
 * Snes9x GX host preview
 *
 * Stand-ins for what the menus reach in the SNES core and the emulator's video
 * and audio drivers. Nothing is emulated. When a menu change calls something
 * new, the link fails: add it here.
 ***************************************************************************/
#include <stdlib.h>
#include <string.h>
#include "HostPlatform.h"
#include "filebrowser.h"
#include "drivers/EmulatorAudioDriver.h"
#include "drivers/EmulatorVideoDriver.h"
#include "drivers/sdl/SdlUpscaleFilters.h"
#include "snes9x/snes9x.h"
#include "snes9x/memmap.h"
#include "snes9x/apu/apu.h"
#include "snes9x/cheats.h"
#include "snes9x/controls.h"
#include "snes9x/gfx.h"
#include "snes9x/snapshot.h"
#include "snes9x/srtc.h"
#include "snes9x/stream.h"
#include "snes9x/fxemu.h"
#include "snes9x/msu1.h"

namespace {
struct Video : EmulatorVideoDriver
{
	void init(VideoDriver *) override {}
	void resetVideo() override {}
	void presentFrame(int, int) override { HostGameFrame(); }
	void forceVideoUpdate() override {}
	// the screenshot the menus show behind themselves: a test card (RGB24, 512 wide at most)
	void readFrameRGB24(uint8_t * dst) override { memset(dst, 0x60, 256 * 224 * 3); }
} video;

struct Audio : EmulatorAudioDriver
{
	void init() override {}
	void resetAudio() override {}
} audio;
}

EmulatorVideoDriver * HostEmulatorVideo() { return &video; }
EmulatorAudioDriver * HostEmulatorAudio() { return &audio; }

const char * GetUpscaleFilterName(int filter)
{
	return filter == UPSCALE_SCALEFX ? "ScaleFX" : filter == UPSCALE_SHARP_BILINEAR ? "Sharp Bilinear" : "None";
}

// ---- the SNES core
struct SSettings Settings;
struct SGFX GFX;
struct SPPU PPU;
CMemory Memory;
SCheatData Cheat;
struct SRTCData RTCData;

bool8 CMemory::Init() { return TRUE; }
// PREVIEW_CRC=38C9626C makes the loaded game one the database knows (Mario Paint)
static uint32 PreviewCrc()
{
	const char * crc = getenv("PREVIEW_CRC");
	return crc ? (uint32)strtoul(crc, NULL, 16) : 0;
}
bool8 CMemory::LoadROM(const char *) { SNESROMSize = 0x8000; ROMCRC32 = PreviewCrc(); return TRUE; } // every ROM "loads" (the app reads the size)
void CMemory::ClearSRAM(bool8) {}

void S9xMainLoop() { HostGameFrame(); } // so the app's input handling, and its way back to the menu, runs
void S9xReset() {}
void S9xSoftReset() {}
void S9xResetSuperFX() {}
bool8 S9xGraphicsInit() { return TRUE; }
bool8 S9xInitAPU() { return TRUE; }
bool8 S9xInitSound(int, int) { return TRUE; }
void S9xMSU1Suspend() {}
void S9xMSU1Resume() {}
void S9xDeleteCheats() {}
void S9xDisableCheatGroup(uint32) {}
void S9xEnableCheatGroup(uint32) {}
uint32 S9xFreezeSize() { return 16; }
bool8 S9xFreezeGameMem(uint8 * data, uint32 size) { memset(data, 0, size); return TRUE; }
void S9xFreezeToStream(Stream *) {}
int S9xUnfreezeFromStream(Stream *) { return 0; }
Stream::Stream() {}
Stream::~Stream() {}
char * Stream::getline() { return nullptr; }
std::string Stream::getline(bool &) { return std::string(); }

// Saving a Snapshot succeeds and writes no data, so the Saves screen can show its note
namespace {
class NullStream : public Stream
{
	public:
		int get_char() override { return -1; }
		char * gets(char *, size_t) override { return nullptr; }
		size_t read(void *, size_t) override { return 0; }
		size_t write(void *, size_t size) override { return size; }
		size_t pos() override { return 0; }
		size_t size() override { return 0; }
		int revert(uint8, int32) override { return 0; }
		void closeStream() override {}
};
}
// An empty file is left behind, so the save is listed like any other
Stream * openStreamFromFSTREAM(const char * path, const char * mode)
{
	FILE * file = mode[0] == 'w' ? fopen(path, "wb") : nullptr;
	if(!file)
		return nullptr;
	fclose(file);
	return new NullStream;
}
s9xcommand_t S9xGetCommandT(const char *) { s9xcommand_t c; memset(&c, 0, sizeof(c)); return c; }
bool S9xMapButton(uint32, s9xcommand_t, bool) { return true; }
bool S9xMapPointer(uint32, s9xcommand_t, bool) { return true; }
void S9xReportButton(uint32, bool) {}
void S9xReportPointer(uint32, int16, int16) {}
void S9xSetController(int, enum controllers, int8, int8, int8, int8) {}
void S9xUnmapAllControls() {}
