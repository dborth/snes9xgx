/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlPlatform.cpp
 ***************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include "SdlPlatform.h"

void SdlPlatform::init(const PlatformConfig& config)
{
	this->config = config;

	// Steam's overlay and Game Mode's own handling want the app to be one that exits when it is
	// told to, and the quit event is how SDL reports that, so make sure it is not swallowed
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
	// Who the app is, for the window, the desktop (the app ID is also the name a .desktop file
	// would have) and the sound mixer. Before anything of SDL's starts
	SDL_SetAppMetadata(config.appName ? config.appName : config.appFolder, config.appVersion, config.appFolder);

	sdlOpen = SDL_Init(SDL_INIT_EVENTS);
	if(!sdlOpen)
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL init failed: %s", SDL_GetError());

	this->threadDriver = new SdlThreadDriver();
	this->threadDriver->init();

	this->videoDriver = new SdlVideoDriver();
	this->videoDriver->init(config.canvasHeight, config.displayAspect);
	gamescopeTouch.init(videoDriver->getWindow());

	this->audioDriver = new SdlAudioDriver();
	this->audioDriver->init();

	this->inputDriver = new SdlInputDriver();
	this->inputDriver->init();

	this->mouseDriver = new SdlMouseDriver();
	this->mouseDriver->init();

	this->fileSystemDriver = new SdlFileSystemDriver();
	this->fileSystemDriver->setAppFolder(config.appFolder);
	this->fileSystemDriver->init();

#if LOGGING_ENABLED
	this->logger = new Logger();
	this->logger->registerBackend(LOGGER_OSREPORT,	new SdlLoggerStderr());
	this->logger->registerBackend(LOGGER_UDP,		new SdlLoggerUdp());
	this->logger->registerBackend(LOGGER_FILE,		new LoggerFile());

	LogConfig logConfig;
	static const int deviceCandidates[] = { DEVICE_HOME_DIR };
	const char * mountPath = FindFirstMountedPath(this->fileSystemDriver, deviceCandidates, 1);
	if(mountPath[0] != '\0')
	{
		if(config.appFolder) // beside the app's other data
			(void)this->fileSystemDriver->getPath(logConfig.filePath, sizeof(logConfig.filePath), DEVICE_HOME_DIR, config.appFolder, "debug.log");
		else
			snprintf(logConfig.filePath, sizeof(logConfig.filePath), "%sdebug.log", mountPath);
	}

	this->logger->init(logConfig);
	videoDriver->logInfo();
#endif
}

void SdlPlatform::shutdown()
{
	// Needs the window's display, so before the video driver goes
	gamescopeTouch.shutdown();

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

	if(sdlOpen)
	{
		SDL_Quit();
		sdlOpen = false;
	}
}

void SdlPlatform::requestExit(int, bool)
{
	this->shutdown();
	exit(0);
}

void SdlPlatform::pumpEvents()
{
	SDL_Event event;
	while(SDL_PollEvent(&event))
	{
		switch(event.type)
		{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_TERMINATING:
				status = Status::Exiting;
				break;

			case SDL_EVENT_WINDOW_MINIMIZED:
			case SDL_EVENT_WINDOW_HIDDEN:
				if(status != Status::Exiting)
					status = Status::Paused;
				break;

			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_SHOWN:
				if(status != Status::Exiting)
					status = Status::Running;
				break;

			// Moved to another screen, or the screen changed mode (eg. a handheld being docked)
			case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
			case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
				if(videoDriver)
					videoDriver->updateRefreshRate();
				break;

			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				gamescopeTouch.refresh();
				break;

			case SDL_EVENT_KEY_DOWN:
				if(event.key.scancode == SDL_SCANCODE_F11 && !event.key.repeat && videoDriver)
					videoDriver->toggleFullscreen();
				break;

			case SDL_EVENT_MOUSE_MOTION:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
				if(mouseDriver)
					mouseDriver->handleEvent(event);
				break;

			default:
				if(inputDriver)
					inputDriver->handleEvent(event);
				break;
		}
	}

	gamescopeTouch.update();
}

//! Pumps SDL's event queue. Call once per frame, like WHBProcIsRunning() on Wii U.
SystemEvent SdlPlatform::getSystemEvent()
{
	// Once latched in Exiting, always report ShutdownRequested
	if(status == Status::Exiting)
		return SystemEvent::ShutdownRequested;

	pumpEvents();

	return (status == Status::Exiting) ? SystemEvent::ShutdownRequested : SystemEvent::None;
}

const char* SdlPlatform::getConsoleDetails()
{
	static char description[96];
	struct utsname name;
	const char * video = SDL_GetCurrentVideoDriver();
	if(uname(&name) != 0)
		snprintf(description, sizeof(description), "Linux (%s)", video ? video : "no video");
	else
		snprintf(description, sizeof(description), "Linux %s (%s)", name.machine, video ? video : "no video");
	return description;
}

//! MemAvailable, which is what the system could give a program without swapping: the free memory
//! the other platforms report
const char* SdlPlatform::getMemoryFreeInfo()
{
	static char memoryFreeInfo[50];
	unsigned long long availableKb = 0;

	FILE * meminfo = fopen("/proc/meminfo", "r");
	if(meminfo)
	{
		char line[128];
		while(fgets(line, sizeof(line), meminfo))
		{
			if(sscanf(line, "MemAvailable: %llu kB", &availableKb) == 1)
				break;
		}
		fclose(meminfo);
	}

	snprintf(memoryFreeInfo, sizeof(memoryFreeInfo), "MEM free: %.2fMB", (float)availableKb / 1024.0f);
	return memoryFreeInfo;
}
