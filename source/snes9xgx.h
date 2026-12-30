/****************************************************************************
 * Snes9x GX
 *
 * softdev July 2006
 * crunchy2 May 2007-July 2007
 * Michniewski 2008
 * Daryl Borth 2008-2026
 *
 * snes9xgx.h
 *
 * This file controls overall program flow. Most things start and end here!
 ***************************************************************************/

#ifndef _SNES9XGX_H_
#define _SNES9XGX_H_

#include "drivers/InputDriver.h"
#include "drivers/FileSystemDriver.h"
#include "snes9x.h"
#include "filelist.h"

#define APPNAME 			"Snes9x GX"
#define APPVERSION 			"5.1.0"
#define APPFOLDER 			"snes9xgx"
#define PREF_FILE_NAME		"settings.xml"

#define MAXPATHLEN 1024
#define NOTSILENT 0
#define SILENT 1

enum {
    SAVEFOLDER_SAVES = 0,
    SAVEFOLDER_CHEATS,
    SAVEFOLDER_LENGTH
};

enum {
    LOADFOLDER_ROMS = 0,
    LOADFOLDER_SCREENSHOTS,
    LOADFOLDER_COVERS,
    LOADFOLDER_ARTWORK,
    LOADFOLDER_LENGTH
};

typedef struct {
    int id;
    const char *name;
} FolderDef;

const FolderDef saveFolder[] = {
    { SAVEFOLDER_SAVES,  "saves" },
    { SAVEFOLDER_CHEATS, "cheats" }
};

const FolderDef loadFolder[] = {
    { LOADFOLDER_ROMS,        "roms" },
    { LOADFOLDER_SCREENSHOTS, "screenshots" },
    { LOADFOLDER_COVERS,      "covers" },
    { LOADFOLDER_ARTWORK,     "artwork" }
};

enum {
	FILE_SRAM,
	FILE_STATE,
	FILE_ROM,
	FILE_CHEAT
};

// What is saved and loaded without being asked (see savemode.h)
enum {
	SAVEMODE_SNAPSHOT = 0,	// resume exactly where you left off
	SAVEMODE_GAMESAVE,		// keep the game's own save file; every start is a fresh boot
	SAVEMODE_MANUAL,		// nothing is saved or loaded unless asked
	SAVEMODE_LENGTH
};

enum {
	BROWSERVIEW_LIST = 0,		// the game list as rows (always available)
	BROWSERVIEW_COVERFLOW,		// covers in a flow; needs the cover memory (coverflow/CoverMemory.h)
	BROWSERVIEW_GRID,			// covers in a grid; same
	BROWSERVIEW_LENGTH
};

enum {
	PREVIEWIMAGE_SCREENSHOT = 0,
	PREVIEWIMAGE_COVER,
	PREVIEWIMAGE_ARTWORK,
	PREVIEWIMAGE_LENGTH
};

enum {
	// Stored in the settings file, so the values must not change. The menu has its own order
	VIDEO_ASPECT_RATIO_STRETCH = 0,
	VIDEO_ASPECT_RATIO_4_3,
	VIDEO_ASPECT_RATIO_PIXEL_PERFECT,
	VIDEO_ASPECT_RATIO_SQUARE,
	VIDEO_ASPECT_RATIO_LENGTH
};

// GameCube / Wii cannot do Pixel Perfect (VI resamples horizontally), and offer 4:3 at
// exactly 2x height in its place. It is the old "16:9 (Fixed Pixel Ratio)" value
const int VIDEO_ASPECT_RATIO_4_3_2X = VIDEO_ASPECT_RATIO_PIXEL_PERFECT;

// The shape of the TV, which only a GameCube has to be told
enum {
	TV_SHAPE_4_3 = 0,
	TV_SHAPE_16_9,
	TV_SHAPE_LENGTH
};

enum {
	VIDEO_HW_SOFTEN_OFF = 0,
	VIDEO_HW_SOFTEN_AUTO,
	VIDEO_HW_SOFTEN_SHARP,
	VIDEO_HW_SOFTEN_SOFT,
	VIDEO_HW_SOFTEN_LENGTH
};

enum {
	VIDEOMODE_AUTO = 0,
	VIDEOMODE_NTSC,
	VIDEOMODE_PROGRESSIVE,
	VIDEOMODE_PAL,
	VIDEOMODE_PAL60,
	VIDEOMODE_PROGRESSIVE_576P,
	VIDEOMODE_ORIGINAL_240P,
	VIDEOMODE_LENGTH
};

enum {
	SFXOVERCLOCK_OFF = 0,
	SFXOVERCLOCK_20MHZ,
	SFXOVERCLOCK_40MHZ,
	SFXOVERCLOCK_60MHZ,
	SFXOVERCLOCK_80MHZ,
	SFXOVERCLOCK_100MHZ,
	SFXOVERCLOCK_120MHZ,
	SFXOVERCLOCK_LENGTH
};

enum {
	GAMEPAD_MENU_TOGGLE_DEFAULT = 0,
	GAMEPAD_MENU_TOGGLE_HOME_RIGHTSTICK,
	GAMEPAD_MENU_TOGGLE_LRSTART_12PLUS,
	GAMEPAD_MENU_TOGGLE_L3R3,
	GAMEPAD_MENU_TOGGLE_PLUSMINUS,
	GAMEPAD_MENU_TOGGLE_ZLZR,
	GAMEPAD_MENU_TOGGLE_LENGTH
};

enum
{
	CTRL_PAD,
	CTRL_SCOPE,
	CTRL_JUST,
	CTRL_MOUSE,
	CTRL_MOUSE_PORT2,
	CTRL_MOUSE_BOTH_PORTS,
	CTRL_PAD2,
	CTRL_PAD4,
	CTRL_LENGTH
};

#define CTRL_BTN_MAPPINGS 4 // CTRL_PAD, CTRL_SCOPE, CTRL_JUST, CTRL_MOUSE

const char ctrlName[CTRL_LENGTH][24] =
{ 
	"SNES Controller", 
	"Super Scope", 
	"Justifier", 
	"SNES Mouse",
	"SNES Mouse (Port 2)", 
	"SNES Mouse (Both Ports)",
	"SNES Controllers (2)", 
	"SNES Controllers (4)"
};

enum {
	TURBO_BUTTON_RSTICK = 0,
	TURBO_BUTTON_A,
	TURBO_BUTTON_B,
	TURBO_BUTTON_X,
	TURBO_BUTTON_Y,
	TURBO_BUTTON_L,
	TURBO_BUTTON_R,
	TURBO_BUTTON_ZL,
	TURBO_BUTTON_ZR,
	TURBO_BUTTON_Z,
	TURBO_BUTTON_C,
	TURBO_BUTTON_1,
	TURBO_BUTTON_2,
	TURBO_BUTTON_PLUS,
	TURBO_BUTTON_MINUS,
	TURBO_BUTTON_L3,
	TURBO_BUTTON_R3,
	TURBO_BUTTON_LENGTH
};

enum {
	LANG_JAPANESE = 0,
	LANG_ENGLISH,
	LANG_GERMAN,
	LANG_FRENCH,
	LANG_SPANISH,
	LANG_ITALIAN,
	LANG_DUTCH,
	LANG_SIMP_CHINESE,
	LANG_TRAD_CHINESE,
	LANG_KOREAN,
	LANG_PORTUGUESE,
	LANG_BRAZILIAN_PORTUGUESE,
	LANG_CATALAN,
	LANG_TURKISH,
	LANG_SWEDISH,
	LANG_LENGTH
};

struct SEmuSettings{
	int		saveMode;
	int		loadDevice;
	int		saveDevice;
	char	loadFolder[MAXPATHLEN];
	char	lastFileLoaded[MAXPATHLEN];
	char	saveFolder[MAXPATHLEN];
	char	cheatFolder[MAXPATHLEN];
	char	screenshotsFolder[MAXPATHLEN];
	char	coverFolder[MAXPATHLEN];
	char	artworkFolder[MAXPATHLEN];
	bool	autoloadGame;

	SmbShareInfo smbShare;

	int		videoMode;
	int		videoAspectRatioCorrection;
	int		tvShape; // GameCube only
	bool	videoBilinearFilter;
	int		videoHardwareSoften;
	bool	videoScanlines;
	int		videoUpscalingFilter;
	float	videoZoomHor;
	float	videoZoomVert;
	int		videoXshift;
	int		videoYshift;

	bool	hiResolution;
	bool	spriteLimit;
	bool	frameSkip;
	bool	crosshair;
	int		sfxOverclock;
	int		interpolation;
	bool	muteAudio;
	
	int		controller;
	int		wiimoteOrientation;
	int		exitAction;
	int		musicVolume;
	int		sfxVolume;
	bool	rumble;
	bool	stickPointer; // the left stick moves a pointer in the menu
	int		language;
	int		previewImage;
	int		browserView;	// BROWSERVIEW_*


	bool	turboModeEnabled;
	int		turboModeButton;
	int		gamepadMenuToggle;
	bool	mapAbxyRightStick;
};

void ExitApp();
extern struct SEmuSettings EmuSettings;
enum class AppRequest { NONE, MENU };
extern AppRequest appRequest;
extern char appPath[];
#endif
