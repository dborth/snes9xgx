/****************************************************************************
 * libgui host preview
 * HostPlatform.h
 *
 * A headless Platform for a PC: draws into memory with a software renderer,
 * takes its input from a script and writes PNGs. The application, its menus
 * and libgui are the real code, only the drivers underneath are replaced.
 * The thread, filesystem, SMB and stderr logger drivers are the SDL build's,
 * which make no SDL calls.
 ***************************************************************************/
#pragma once
#include "drivers/Platform.h"
#include "drivers/sdl/SdlThreadDriver.h"
#include "drivers/sdl/SdlFileSystemDriver.h"

class HostVideo;
class HostAudio;
class HostInput;

class HostPlatform : public Platform
{
	public:
		void init(const PlatformConfig& config) override;
		void requestExit();               // libgui
		void requestExit(int, bool);      // the emulators
		SystemEvent getSystemEvent() override;
		Status getStatus() const override { return status; }
		void triggerExit() override { status = Status::Exiting; }
		const char* getConsoleDetails() { return "Host preview (1.24 GHz)"; }
		const char* getMemoryFreeInfo() { return "MEM free: 992.00MB"; }
		AudioDriver* getAudio() override;
		VideoDriver* getVideo() override;
		InputDriver* getInput() override;
		FileSystemDriver* getFileSystem() override { return fileSystem; }
		ThreadDriver* getThread() override { return threads; }
		Logger* getLogger() override { return nullptr; }
	protected:
		void shutdown() override {}
	private:
		Status status = Status::Running;
		HostVideo* video = nullptr;
		HostAudio* audio = nullptr;
		HostInput* input = nullptr;
		SdlFileSystemDriver* fileSystem = nullptr;
		SdlThreadDriver* threads = nullptr;
};

#ifdef HOST_EMULATOR
// provided by each emulator's test/preview/emulator.cpp
// (its video stand-in calls HostGameFrame() for each frame the "game" presents, so scripts keep running in game)
void HostGameFrame();
EmulatorVideoDriver* HostEmulatorVideo();
EmulatorAudioDriver* HostEmulatorAudio();
#endif
