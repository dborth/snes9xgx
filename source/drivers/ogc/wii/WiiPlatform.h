/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2026
 * WiiPlatform.h
 ***************************************************************************/
#pragma once

#include <stdint.h>

#include "../../Platform.h"
#include "../OgcVideoDriver.h"
#include "WiiInputDriver.h"
#include "../OgcThreadDriver.h"
#include "WiiAudioDriver.h"
#include "WiiFileSystemDriver.h"
#include "WiiMouseDriver.h"
#include "../OgcLoggerSysReport.h"
#include "../OgcLoggerUdp.h"
#include "../OgcLoggerUsbGecko.h"
#include "../../LoggerFile.h"

enum {
	EXITACTION_WII_AUTO = 0,
	EXITACTION_WII_RETURN_TO_MENU,
	EXITACTION_WII_POWER_OFF,
	EXITACTION_WII_RETURN_TO_LOADER,
	EXITACTION_WII_LENGTH
};

typedef enum {
	CONSOLE_WII,
	CONSOLE_WIIU_VWII,
	CONSOLE_WIIU_WIIVC,
	CONSOLE_DOLPHIN
} ConsoleType;

bool SupportedIOS(uint32_t ios);
bool SaneIOS(uint32_t ios);

void NotifyWiiShutdownRequested();

//!Wii Platform, built on the shared GC/Wii driver set (OgcVideoDriver,
//!OgcAudioDriver, OgcThreadDriver), WiiInputDriver (the GameCube pads plus the
//!Wiimote and its extensions) and WiiFileSystemDriver
//!for hot-pluggable SD/USB/DVD.
//!\ingroup grp_ogc
class WiiPlatform : public Platform
{
	public:
		WiiPlatform() {}

		void init(const PlatformConfig& config) override;

		SystemEvent getSystemEvent() override;
		Status getStatus() const override { return status; }
		void triggerExit() override { status = Status::Exiting; }

		const char* getConsoleDetails() override;
		const char* getMemoryFreeInfo() override;

		void requestExit(int exitAction, bool autoloadedGame) override;
		
		bool isWiiU();
		ConsoleType getConsoleType();
		u32 getCPUSpeedMHz();

		AudioDriver* getAudio() override { return audioDriver; }
		VideoDriver* getVideo() override { return videoDriver; }
		InputDriver* getInput() override { return inputDriver; }
		FileSystemDriver* getFileSystem() override { return fileSystemDriver; }
		MouseDriver* getMouse() override { return mouseDriver; }
		ThreadDriver* getThread() override { return threadDriver; }
		Logger* getLogger() override { return logger; }

	protected:
		void shutdown() override;

	private:
		Status status = Status::Running;
		WiiAudioDriver* audioDriver = nullptr;
		OgcVideoDriver* videoDriver = nullptr;
		WiiInputDriver* inputDriver = nullptr;
		WiiFileSystemDriver* fileSystemDriver = nullptr;
		WiiMouseDriver* mouseDriver = nullptr;
		OgcThreadDriver* threadDriver = nullptr;
		Logger* logger = nullptr;
};
