/****************************************************************************
 * Platform Abstraction Layer (Switch driver)
 * Daryl Borth 2026
 * NxPlatform.cpp
 ***************************************************************************/
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include "NxPlatform.h"

// The one Platform. A function, so that app code can reach it without including NxPlatform.h and so libnx:
// its u8..u64 typedefs clash with the emulator core's
Platform * NxGetPlatform()
{
	static NxPlatform instance;
	return &instance;
}

// Called by libnx from inside appletMainLoop(), on the main thread, as the OS sends messages
void NxPlatform::AppletHookCallback(AppletHookType type, void* param)
{
	NxPlatform* self = static_cast<NxPlatform*>(param);

	switch(type)
	{
		case AppletHookType_OnFocusState:
			if(self->isExiting())
				break;

			if(appletGetFocusState() == AppletFocusState_InFocus)
			{
				self->status = Status::Running;
			}
			else if(self->status == Status::Running)
			{
				// The foreground is going away (HOME menu, a library applet, sleep). Because the app is not
				// suspended (see init()), this is the last chance to save before it can be closed from the
				// HOME menu without being told. Nothing may be drawn from here on.
				self->status = Status::Paused;
				if(self->saveHandler)
					self->saveHandler();
			}
			break;
		case AppletHookType_OnOperationMode:
			self->docked = (appletGetOperationMode() == AppletOperationMode_Console);
			break;
		default:
			break;
	}
}

void NxPlatform::init(const PlatformConfig& config)
{
	this->config = config;

	docked = (appletGetOperationMode() == AppletOperationMode_Console);

	// Out of the foreground the OS would suspend the process and, if the player then chose Close Software
	// from the HOME menu, kill it without a word: nothing could be saved. Not being suspended lets the app
	// see the focus change, save, and then wait in getSystemEvent() as if it were. Audio and drawing stop.
	appletSetFocusHandlingMode(AppletFocusHandlingMode_NoSuspend);

	// An exit request then gets a grace period to finish saving, until requestExit() lets go
	appletLockExit();

	appletHook(&hookCookie, AppletHookCallback, this);
	hookInstalled = true;

	this->threadDriver = new NxThreadDriver();
	this->threadDriver->init();

	this->videoDriver = new NxVideoDriver();
	this->videoDriver->init(config.canvasWidth, config.canvasHeight);

	this->audioDriver = new NxAudioDriver();
	this->audioDriver->init();

	this->inputDriver = new NxInputDriver();
	this->inputDriver->init();

	this->fileSystemDriver = new NxFileSystemDriver();
	this->fileSystemDriver->init();

	this->mouseDriver = new NxMouseDriver();
	this->mouseDriver->init();

#if LOGGING_ENABLED
	this->logger = new Logger();
	this->logger->registerBackend(LOGGER_OSREPORT,	new NxLoggerSvc());
	this->logger->registerBackend(LOGGER_UDP,		new NxLoggerUdp());
	this->logger->registerBackend(LOGGER_FILE,		new LoggerFile());

	LogConfig logConfig;
	static const int deviceCandidates[] = { DEVICE_SD };
	const char * mountPath = FindFirstMountedPath(this->fileSystemDriver, deviceCandidates, 1);
	if(mountPath[0] != '\0')
	{
		// in the app's own folder, never one that other apps share
		snprintf(logConfig.filePath, sizeof(logConfig.filePath), "%ssnes9xgx", mountPath);
		mkdir(logConfig.filePath, 0777); // fails harmlessly if it already exists
		snprintf(logConfig.filePath, sizeof(logConfig.filePath), "%ssnes9xgx/debug.log", mountPath);
	}

	this->logger->init(logConfig);
#endif
}

void NxPlatform::shutdown()
{
	if(logger)
	{
		logger->shutdown();
		delete logger;
		logger = nullptr;
	}

	if(mouseDriver)
	{
		mouseDriver->shutdown();
		delete mouseDriver;
		mouseDriver = nullptr;
	}

	if(fileSystemDriver)
	{
		fileSystemDriver->shutdown();
		delete fileSystemDriver;
		fileSystemDriver = nullptr;
	}

	if(inputDriver)
	{
		inputDriver->shutdown();
		delete inputDriver;
		inputDriver = nullptr;
	}

	if(audioDriver)
	{
		audioDriver->shutdown();
		delete audioDriver;
		audioDriver = nullptr;
	}

	if(videoDriver)
	{
		videoDriver->shutdown();
		delete videoDriver;
		videoDriver = nullptr;
	}

	if(threadDriver)
	{
		threadDriver->shutdown();
		delete threadDriver;
		threadDriver = nullptr;
	}

	if(hookInstalled)
	{
		appletUnhook(&hookCookie);
		hookInstalled = false;
	}
}

// A homebrew NRO ends by returning to whatever launched it (the Homebrew Menu), which libnx
// does when the process exits. There is no separate "power off" path as on Wii, and no exit
// action to choose between: both arguments are ignored.
void NxPlatform::requestExit(int, bool)
{
	this->shutdown();
	appletUnlockExit();
	exit(0);
}

//! Pumps the applet message queue, once per frame like WHBProcIsRunning() on Wii U. Out of the
//! foreground it does not return: it waits, as ProcUI does, so nothing runs in the background.
//! Transitions permanently to Exiting (or Closed, if the foreground had already been lost, when
//! saving is no longer allowed) once the OS asks the app to close.
SystemEvent NxPlatform::getSystemEvent()
{
	// Once latched in Exiting/Closed, always return ShutdownRequested
	if(isExiting())
		return SystemEvent::ShutdownRequested;

	// Handles focus, operation mode and exit messages, calling our hook for each
	bool waited = false;
	while(true)
	{
		if(!appletMainLoop())
		{
			status = (status == Status::Paused) ? Status::Closed : Status::Exiting;
			return SystemEvent::ShutdownRequested;
		}

		if(status != Status::Paused)
		{
			if(waited && videoDriver)
				videoDriver->setFrameTimer(0);
			return SystemEvent::None;
		}

		waited = true;
		svcSleepThread(16000000LL);
	}
}

/****************************************************************************
 * Console/memory info
 ***************************************************************************/
const char* NxPlatform::getConsoleDetails()
{
	static char description[64];
	snprintf(description, sizeof(description), "Switch (%s)", docked ? "docked" : "handheld");
	return description;
}

const char* NxPlatform::getMemoryFreeInfo()
{
	static char memoryFreeInfo[50];

	u64 total = 0, used = 0;
	svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
	svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);

	const float freeMb = (float)(total > used ? total - used : 0) / (1024.0f * 1024.0f);
	snprintf(memoryFreeInfo, sizeof(memoryFreeInfo), "MEM free: %.2fMB", freeMb);
	return memoryFreeInfo;
}
