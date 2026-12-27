/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2008-2026
 *
 * filebrowser.h
 *
 * Generic file routines - reading, writing, browsing
 ****************************************************************************/

#ifndef _FILEBROWSER_H_
#define _FILEBROWSER_H_

#include <unistd.h>
#include <stdint.h>
#include "snes9xgx.h"

#define MAXJOLIET 255
#ifdef HW_DOL
#define MAX_BROWSER_SIZE	1000
#else
#define MAX_BROWSER_SIZE	5000
#endif

typedef struct
{
	char dir[MAXPATHLEN + 1]; // directory path of browserList
	int numEntries; // # of entries in browserList
	int selIndex; // currently selected index of browserList
	int pageIndex; // starting index of browserList page display
	int size; // # of entries browerList has space allocated to store
} BROWSERINFO;

typedef struct
{
	size_t length; // file length
	int isdir; // 0 - file, 1 - directory
	char filename[MAXJOLIET + 1]; // full filename
	char displayname[MAXJOLIET + 1]; // name for browser display
	int filenum; // file # (for 7z support)
	int icon; // icon to display
	int favorite; // 1 - file is in the favorites list (set while the folder is read, see favorites.cpp)
} BROWSERENTRY;

extern BROWSERINFO browser;
extern BROWSERENTRY * browserList;
extern bool browserDeviceListChanged;
extern volatile uint32_t removedDeviceMask;

enum
{
	ICON_NONE,
	ICON_FOLDER,
	ICON_SD,
	ICON_USB,
	ICON_DVD,
	ICON_SMB,
	ICON_STAR,
	ICON_HOME_FOLDER
};

extern unsigned long SNESROMSize;
extern char szname[MAXPATHLEN];
extern bool inSz;

int ROMLoader();
bool isValidLoadDevice(int device);
bool isValidSaveDevice(int device);
int getNextLoadDevice(int device, int step = 1);
int getNextSaveDevice(int device, int step = 1);
// Moves the files an older version named differently to where they belong, for the game
// that is loaded: an auto slot Snapshot, and a Cartridge Save that was named for Auto
void MigrateSaveFileNames();
bool MakeFilePath(char filepath[], int type, char * filename = nullptr, int filenum = -2);
int UpdateDirName();
int OpenGameList();
void AutoDetectDevices();
int autoSaveMethod();
int FileSortCallback(const void *f1, const void *f2);
void StripExt(char* returnstring, const char * inputstring);
bool IsSz();
void ResetBrowser();
bool AddBrowserEntry();
int AddDeviceListing();
bool IsDeviceRoot(char * path);
void GetDefaultFolderPath(char * fullPath, const char * folderName);
//! The default ROM folder on a device, relative to it
void GetDefaultRomFolder(char * folderPath, int device);
//! Where Load Folder is a default that isn't on the load device, uses that device's default
void UpdateDefaultRomFolder();
//! false (with filepath emptied) when the path does not fit
__attribute__((warn_unused_result)) bool MakeFilePathForFolderPath(char * filepath, int device, const char * folder);
int BrowserLoadSz();
void CloseSzIfOpen();
int BrowserChangeFolder();
int BrowserLoadFile();
bool AutoloadGame(char* filepath, char* filename);
#ifdef __WIIU__
bool LoadBundledGame(); // the game bundled in this .wuhb (bundle.h); false when there is none
#endif

#endif
