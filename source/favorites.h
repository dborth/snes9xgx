/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * favorites.h
 * 
 * Favorites - mark ROMs as favorites and browse them in a virtual folder
 * that shows up next to SD / USB / ... on the device listing screen.
 * The list is stored in favorites.txt, next to settings.xml.
 ***************************************************************************/

#ifndef _FAVORITES_H_
#define _FAVORITES_H_

#include <stddef.h>

// Fake "directory" stored in browser.dir while the favorites list is shown.
// The same string is the filename of the entry on the device listing.
#define FAVORITES_DIR  "favorites:/"
#define FAVORITES_FILE "favorites.txt"   // stored in the preferences folder (where settings.xml is)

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

// Favorites are stored with a device tag instead of the platform's own prefix ("sd:/" instead of
// "/vol/external01/" on Wii U), so a card works in every console. Converts a stored path to this
// platform's path, eg. "sd:/roms/Game.rom" -> "/vol/external01/roms/Game.rom". *device may be NULL.
// False if the device does not exist on this platform.
bool ResolveFavoritePath(const char * stored, char * out, size_t outSize, int * device);

// OpenGameList(): reopen the Favorites folder if it was open last time. Returns true if it
// did; *result is then OpenGameList()'s return value.
bool OpenFavoritesIfRemembered(int * result);

// ParseDirEntries(): is dir + filename ("sd:/roms/" + "Game.rom") in the list? Thread-safe.
// The folder reader stores the answer in BROWSERENTRY.favorite, once per file.
bool IsFavoriteFile(const char * dir, const char * filename);

// --- filebrowser.cpp hooks -------------------------------------------------
// Top of BrowserChangeFolder(): returns true if the click was handled (enter /
// leave the favorites view, open a 7z from it and come back); *result is then
// BrowserChangeFolder()'s return value.
bool FavoritesChangeFolder(int * result);
// Top of BrowserLoadFile() while InFavoritesView() is true.
int BrowserLoadFavorite();
// AddDeviceListing(): adds the "Favorites" entry at browserList[index]. Returns 0 or 1.
int AddFavoritesListingEntry(int index);

// --- menu.cpp hooks --------------------------------------------------------
// Toggles the favorite state of the selected browser entry (list in memory only,
// nothing is written to disk). Returns a FAVORITE_* code. After FAVORITE_ADDED /
// FAVORITE_REMOVED call SaveFavoritesTask() - preferably on the worker thread.
int ToggleFavoriteOnSelection();

// Worker-thread tasks (BgTaskFn signature): load the list from / save it to the
// save device. Both return 1 on success.
int FavoritesLoadTask(void * arg);
int SaveFavoritesTask(void * arg);

#endif
