/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * favorites.h
 *
 * Favorites and Recent games - mark ROMs as favorites, and remember the last
 * few games played. The game list shows them as two more "modes" next to
 * Browse (the normal file browser): Browse | Favorites | Recent. Both are
 * virtual folders: browser.dir holds FAVORITES_DIR or RECENT_DIR while one is
 * shown, and each entry's filename is the stored full path of its ROM.
 * The lists are stored in favorites.txt and recent.txt, next to settings.xml.
 ***************************************************************************/

#ifndef _FAVORITES_H_
#define _FAVORITES_H_

#include <stddef.h>

// Fake "directories" stored in browser.dir while the favorites / recent list is shown.
#define FAVORITES_DIR  "favorites:/"
#define FAVORITES_FILE "favorites.txt"   // stored in the preferences folder (where settings.xml is)
#define RECENT_DIR     "recent:/"
#define RECENT_FILE    "recent.txt"      // same folder, same format: one path per line, newest first

// Only as many games as fit on one screen of the list are "recent"
#define MAX_RECENT     8

// The game list's modes, in the order of the tabs
enum
{
	BROWSE_MODE_FILES = 0,
	BROWSE_MODE_FAVORITES,
	BROWSE_MODE_RECENT,
	BROWSE_MODE_COUNT
};

enum
{
	FAVORITE_REMOVED    = 0,
	FAVORITE_ADDED      = 1,
	FAVORITE_NOT_USABLE = -1, // selected entry can't be a favorite (folder, 7z content, ...)
	FAVORITE_LIST_FULL  = -2,
	FAVORITE_SAVE_ERROR = -3, // only used by the menu code when SaveFavoritesTask fails
	FAVORITE_NO_LOCATION = -4 // favorites.txt can't be reached (device missing, settings location unknown)
};

bool InFavoritesView();
bool InRecentView();
bool InVirtualListView(); // Favorites or Recent: browser.dir is not a real folder

// Which mode the game list is in (BROWSE_MODE_*). A 7z that was opened from the Favorites or
// Recent list still counts as that list.
int CurrentBrowseMode();
const char * BrowseModeName(int mode);

// Short name of a device for a small label ("SD", "USB", "SMB", "DVD"), or NULL if it has none.
// All the SD slots of a GameCube are "SD".
const char * DeviceChipLabel(int device);
// The same for the device of a stored path (the "file name" of a Favorites or Recent entry)
const char * StoredPathDeviceLabel(const char * stored);

// Number of favorites, or -1 if the list can't be used (its file is out of reach)
int FavoritesCount();

// Worker thread. Switches the game list to another mode and returns the number of entries.
// Browse remembers the folder it was in, and each list remembers its selected game, so
// switching away and back leaves things as they were. The selection is applied the way
// SelectBrowserEntry() does (selectLoadedFile becomes 2).
int SwitchBrowseMode(int mode);

// Favorites are stored with a device tag instead of the platform's own prefix ("sd:/" instead of
// "/vol/external01/" on Wii U), so a card works in every console. Converts a stored path to this
// platform's path, eg. "sd:/roms/Game.rom" -> "/vol/external01/roms/Game.rom". *device may be NULL.
// False if the device does not exist on this platform.
bool ResolveFavoritePath(const char * stored, char * out, size_t outSize, int * device);

// OpenGameList(): reopen the Favorites or Recent list if it was open last time. Returns true if
// it did; *result is then OpenGameList()'s return value.
bool OpenFavoritesIfRemembered(int * result);

// ParseDirEntries(): is dir + filename ("sd:/roms/" + "Game.rom") in the list? Thread-safe.
// The folder reader stores the answer in BROWSERENTRY.favorite, once per file.
bool IsFavoriteFile(const char * dir, const char * filename);

// --- filebrowser.cpp hooks -------------------------------------------------
// Top of BrowserChangeFolder(): returns true if the click was handled (open a 7z from a
// list, or leave it and come back); *result is then BrowserChangeFolder()'s return value.
bool FavoritesChangeFolder(int * result);
// Top of BrowserLoadFile() while InVirtualListView() is true.
int BrowserLoadFavorite();
// BrowserLoadFile(), once a game has loaded: puts it first in the Recent list (memory only;
// SaveRecentTask() writes the file).
void RecordRecentLoad();

// --- menu.cpp hooks --------------------------------------------------------
// Toggles the favorite state of the selected browser entry (list in memory only,
// nothing is written to disk). Works in Browse and in Recent (where the entry stays) and,
// in Favorites, removes it. Returns a FAVORITE_* code. After FAVORITE_ADDED /
// FAVORITE_REMOVED call SaveFavoritesTask() - preferably on the worker thread.
int ToggleFavoriteOnSelection();

// Worker-thread tasks (BgTaskFn signature): load the lists from / save them to the
// save device. Both return 1 on success. (FavoritesLoadTask() loads both lists.)
int FavoritesLoadTask(void * arg);
int SaveFavoritesTask(void * arg);
int SaveRecentTask(void * arg);

#endif
