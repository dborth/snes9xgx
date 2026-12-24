/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlPlatform.h
 ***************************************************************************/
#pragma once
#include "../Platform.h"
#include "SdlAudioDriver.h"
#include "SdlVideoDriver.h"
#include "SdlInputDriver.h"
#include "SdlGamescopeTouch.h"
#include "SdlFileSystemDriver.h"
#include "SdlThreadDriver.h"
#include "SdlMouseDriver.h"
#include "SdlLoggerStderr.h"
#include "SdlLoggerUdp.h"
#include "../LoggerFile.h"

//!SDL3, currently built for Linux, including SteamOS and any desktop.
//!
//!SdlPlatform owns SDL's event queue. pumpEvents() empties it once per frame, from the main thread,
//!and hands each event to whoever wants it: the window events set the lifecycle, the rest go to the
//!input driver. It is called from getSystemEvent() and from the input driver's update(), so an app
//!that calls either gets a live window.
//!
//!Lifecycle: closing the window, Ctrl-C and SIGTERM (which is how Steam stops a game) arrive as SDL's
//!quit and latch the status in Exiting, so getSystemEvent() reports ShutdownRequested from then on.
//!The status is Paused while the window is minimized or hidden. There is no reset button.
//!
//!requestExit() is shutdown() and exit(0).
//!\ingroup grp_sdl
class SdlPlatform : public Platform
{
	public:
		SdlPlatform() {}
		void init(const PlatformConfig& config) override;
		void requestExit(int exitAction, bool autoloadedGame) override;
		SystemEvent getSystemEvent() override;
		Status getStatus() const override { return status; }
		void triggerExit() override { status = Status::Exiting; }
		const char* getConsoleDetails() override;
		const char* getMemoryFreeInfo() override;
		AudioDriver* getAudio() override { return audioDriver; }
		VideoDriver* getVideo() override { return videoDriver; }
		InputDriver* getInput() override { return inputDriver; }
		FileSystemDriver* getFileSystem() override { return fileSystemDriver; }
		ThreadDriver* getThread() override { return threadDriver; }
		Logger* getLogger() override { return logger; }
		MouseDriver* getMouse() override { return mouseDriver; }

		//!Empties SDL's event queue. Main thread only.
		void pumpEvents();
	protected:
		void shutdown() override;
	private:
		volatile Status status = Status::Running;
		SdlAudioDriver* audioDriver = nullptr;
		SdlVideoDriver* videoDriver = nullptr;
		SdlInputDriver* inputDriver = nullptr;
		SdlFileSystemDriver* fileSystemDriver = nullptr;
		SdlThreadDriver* threadDriver = nullptr;
		SdlMouseDriver* mouseDriver = nullptr;
		Logger* logger = nullptr;
		bool sdlOpen = false;
		SdlGamescopeTouch gamescopeTouch;
};
