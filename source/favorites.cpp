/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * favorites.cpp
 *
 * A favorite is a ROM's full path, e.g. "sd:/roms/Contra III.rom".
 * The list is kept in a text file, one path per line, called favorites.txt.
 * It lives in the preferences folder - the folder settings.xml is in.
 *
 * The Recent list is the same thing for the last MAX_RECENT games played, newest first, in
 * recent.txt next to it. It is kept in memory in order, and needs no hashes: a star on one of its
 * rows is a lookup in the favorites. Both lists, and the three modes of the game list (Browse,
 * Favorites, Recent), are handled here.
 *
 * The device part of a stored path is a fixed tag (sd, usb, usb2, usb3, smb, ...), NOT the
 * platform's own prefix: the Wii U's SD card is "/vol/external01/" and its USB drives are
 * "usb1:/" ..., while the Wii uses "sd:/" and "usb:/". An SD card that is used in both
 * consoles must read the same file on both. Paths are converted when they are added to the
 * list and when they are used (ResolveFavoritePath()). Lines written with a platform prefix
 * by earlier versions are still accepted and converted when the file is read.
 *
 * Two copies of the list are kept in memory:
 *  - favorites:      the full paths. Needed for the "Favorites" folder and for
 *                    writing the file back.
 *  - favoriteHashes: a sorted array of 32-bit hashes of those paths. This is
 *                    what the file browser asks while it reads a folder, to
 *                    decide whether an entry gets a star: hash the entry's
 *                    path once, binary search. The answer is stored in
 *                    BROWSERENTRY.favorite, so nothing is hashed while drawing.
 *                    A hash collision would only show a star that should not
 *                    be there - the list itself is always compared as text.
 *
 * Threads: folders are read by the background worker while the menu (main
 * thread) can toggle a favorite. Everything that touches the two lists above
 * takes favoritesLock. No file access happens while it is held.
 *
 * Note: plain fopen() is used on purpose instead of LoadFile()/SaveFile() -
 * those call HaltParseThread(), which would cut short the background scan of
 * the folder the user is currently browsing.
 ***************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <algorithm>

#include "filebrowser.h"
#include "favorites.h"
#include "recentlist.h"
#include "fileop.h"
#include "preferences.h"
#include "menu/menu.h"
#include "drivers/Platform.h"
#include "drivers/FileSystemDriver.h"
#include "drivers/Mutex.h"
#include "drivers/safestr.h"

// More than a few hundred favorites is not a favorites list any more. The cap also keeps the
// "Favorites" folder well below MAX_BROWSER_SIZE (1000 on GameCube) and the memory use small.
#define MAX_FAVORITES   300

// The file is never read past this many bytes (MAX_FAVORITES long paths fit with room to spare),
// so a huge or endless file cannot stall the menu or use up memory.
#define FAV_FILE_MAX    (128 * 1024)

static std::vector<std::string> favorites;     // full paths, in the order they were added
static std::vector<uint32_t> favoriteHashes;   // sorted hashes of the paths above
static bool favoritesLoaded = false;           // false: list not read yet, or its file could not be reached
static char lastFavoriteLoaded[MAXJOLIET + 1] = { 0 }; // stored path of the favorite or recent game launched last (this session)

// The Recent list: stored paths, newest first (under favoritesLock, like the favorites)
static std::vector<std::string> recents;
static bool recentsLoaded = false;             // false: not read yet, or its file could not be reached
static char recentsPathLoaded[MAXPATHLEN] = { 0 };
static std::string pendingRecentSave;
static bool recentsDirty = false;

// IsFavoriteFile(): the folder that was converted last, and its stored form (under favoritesLock)
static char hashDirSource[MAXPATHLEN + 1] = { 0 };
static char hashDirStored[MAXPATHLEN + 1] = { 0 };
static char favoritesPathLoaded[MAXPATHLEN] = { 0 };

// snapshot of the list that SaveFavoritesTask() writes
static std::string pendingSave;
static bool favoritesDirty = false;

// A 7z opened from the Favorites or Recent list (BROWSE_MODE_*, or 0): "Up One Level" returns
// there, not to the 7z's folder
static int szOpenedFromList = 0;

// Where the Browse mode was when another mode was shown, and what each list had selected
static int savedBrowseDevice = 0;                       // EmuSettings.loadDevice (0 = the device listing)
static char savedBrowseFolder[MAXPATHLEN] = { 0 };      // EmuSettings.loadFolder
static char savedBrowseSelected[MAXJOLIET + 1] = { 0 }; // the selected file name
static char listSelected[BROWSE_MODE_COUNT][MAXJOLIET + 1] = { { 0 } }; // stored path, by mode

// Created on first use: a Mutex needs the platform, which does not exist yet while static
// objects are being constructed. The first use is EnsureLoaded(), before any other thread asks.
static Mutex & FavoritesLock()
{
	static Mutex lock;
	return lock;
}

/****************************************************************************
 * Small helpers
 ***************************************************************************/
static bool GetFavoritesPath(char * path, size_t pathSize)
{
	char folder[MAXPATHLEN];

	if(!GetPrefsFolder(folder, sizeof(folder)))
		return false; // the settings location is not known (yet)

	return FormatString(path, pathSize, "%s/%s", folder, FAVORITES_FILE);
}

// Case-folded FNV-1a (the same hash preferences.cpp uses for its change check). The folding
// matches how FAT treats names, so "GAME.ROM" and "Game.rom" are one ROM. The hash is fed in
// two parts so the browser can hash "<folder>/" and "<file name>" without joining them first.
#define FAV_HASH_START  2166136261u

static uint32_t HashPathPart(uint32_t hash, const char * s)
{
	for(; *s != 0; s++)
	{
		unsigned char c = (unsigned char)*s;
		if(c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
		hash ^= c;
		hash *= 16777619u;
	}
	return hash;
}

// (caller holds favoritesLock)
static int FindFavorite(const char * fullpath)
{
	for(size_t i = 0; i < favorites.size(); i++)
	{
		if(strcasecmp(favorites[i].c_str(), fullpath) == 0)
			return (int)i;
	}
	return -1;
}

// (caller holds favoritesLock)
static void RebuildHashes()
{
	favoriteHashes.clear();
	for(size_t i = 0; i < favorites.size(); i++)
		favoriteHashes.push_back(HashPathPart(FAV_HASH_START, favorites[i].c_str()));
	std::sort(favoriteHashes.begin(), favoriteHashes.end());
}

// (caller holds favoritesLock)
static void BuildPendingSave()
{
	pendingSave.clear();
	for(size_t i = 0; i < favorites.size(); i++)
	{
		pendingSave += favorites[i];
		pendingSave += '\n';
	}
	if(pendingSave.empty())
		pendingSave = "\n"; // never write a 0-byte file
	favoritesDirty = true;
}

/****************************************************************************
 * Device tags - how the device is written in favorites.txt
 ***************************************************************************/
struct FavDeviceTag
{
	int device;
	const char * tag;
};

static const FavDeviceTag favDeviceTags[] =
{
	{ DEVICE_SD, "sd" },
	{ DEVICE_USB, "usb" },
	{ DEVICE_USB2, "usb2" },
	{ DEVICE_USB3, "usb3" },
	{ DEVICE_DVD, "dvd" },
	{ DEVICE_SMB, "smb" },
	{ DEVICE_SD_SLOTA, "carda" },
	{ DEVICE_SD_SLOTB, "cardb" },
	{ DEVICE_SD_PORT2, "port2" },
	{ DEVICE_SD_GCLOADER, "gcloader" }
};

static const char * TagForDevice(int device)
{
	for(size_t i = 0; i < sizeof(favDeviceTags) / sizeof(favDeviceTags[0]); i++)
	{
		if(favDeviceTags[i].device == device)
			return favDeviceTags[i].tag;
	}
	return NULL;
}

// Does path start with "<tag>:/"? Sets *device and *restOffset (where the part after "<tag>:/" begins).
static bool ParseTag(const char * path, int * device, size_t * restOffset)
{
	for(size_t i = 0; i < sizeof(favDeviceTags) / sizeof(favDeviceTags[0]); i++)
	{
		size_t n = strlen(favDeviceTags[i].tag);
		if(strncmp(path, favDeviceTags[i].tag, n) == 0 && path[n] == ':' && path[n + 1] == '/')
		{
			if(device != NULL)
				*device = favDeviceTags[i].device;
			if(restOffset != NULL)
				*restOffset = n + 2;
			return true;
		}
	}
	return false;
}

// A real path on this platform ("/vol/external01/roms/" or "sd:/roms/") -> the stored form
// ("sd:/roms/"). False if the path is not on a known device.
static bool ToStoredPath(const char * path, char * out, size_t outSize)
{
	int device;

	// (FindDevice() only reads the text)
	if(!FindDevice(const_cast<char *>(path), &device))
		return false;

	const char * tag = TagForDevice(device);
	const char * prefix = platform->getFileSystem()->getDevicePrefix(device);
	if(tag == NULL || prefix == NULL || prefix[0] == 0)
		return false;

	// FindDevice() ignores the prefix's trailing '/': "sd:" alone is not a path in the device
	size_t prefixLen = strlen(prefix);
	if(strncmp(path, prefix, prefixLen) != 0)
		return false;

	return FormatString(out, outSize, "%s:/%s", tag, path + prefixLen);
}

bool ResolveFavoritePath(const char * stored, char * out, size_t outSize, int * device)
{
	int dev;
	size_t rest;

	if(!ParseTag(stored, &dev, &rest))
		return false;

	const char * prefix = platform->getFileSystem()->getDevicePrefix(dev);
	if(prefix == NULL || prefix[0] == 0)
		return false; // this device does not exist on this platform

	if(!FormatString(out, outSize, "%s%s", prefix, stored + rest))
		return false;

	if(device != NULL)
		*device = dev;
	return true;
}

// "sd:/roms/Game.rom" -> dir "sd:/roms/", name "Game.rom"
static bool SplitPath(const char * full, char * dir, size_t dirSize, char * name, size_t nameSize)
{
	const char * slash = strrchr(full, '/');
	if(slash == NULL || slash[1] == 0)
		return false;

	size_t dirLen = (size_t)(slash - full) + 1;
	if(dirLen >= dirSize || strlen(slash + 1) >= nameSize)
		return false;

	memcpy(dir, full, dirLen);
	dir[dirLen] = 0;
	memcpy(name, slash + 1, strlen(slash + 1) + 1);
	return true;
}

static bool IsSelectionValid()
{
	return browser.numEntries > 0 && browser.selIndex >= 0 && browser.selIndex < browser.numEntries;
}

static BROWSERENTRY * FindBrowserEntry(const char * filename)
{
	for(int i = 0; i < browser.numEntries; i++)
	{
		if(strcmp(browserList[i].filename, filename) == 0)
			return &browserList[i];
	}
	return NULL;
}

/****************************************************************************
 * Is this file a favorite? Called by the folder reader (background thread)
 * for every file it adds to the game list.
 ***************************************************************************/
bool IsFavoriteFile(const char * dir, const char * filename)
{
	if(!favoritesLoaded) // (set once, after the lock exists)
		return false;

	if(dir[0] == 0)
		return false;

	MutexLock lock(FavoritesLock());

	// Every file of a folder asks with the same dir: convert it to its stored form once
	if(strcmp(dir, hashDirSource) != 0)
	{
		hashDirSource[0] = 0;
		if(!ToStoredPath(dir, hashDirStored, sizeof(hashDirStored)) ||
		   !FormatString(hashDirSource, sizeof(hashDirSource), "%s", dir))
		{
			hashDirSource[0] = 0;
			return false;
		}
	}

	uint32_t hash = HashPathPart(HashPathPart(FAV_HASH_START, hashDirStored), filename);
	return std::binary_search(favoriteHashes.begin(), favoriteHashes.end(), hash);
}

/****************************************************************************
 * Reading the file
 *
 * The file may have been edited by hand, damaged, or be something else
 * altogether. Every line is checked on its own: whatever is valid is used,
 * the rest is skipped. The file itself is NOT rewritten after reading - it
 * is only written when the user changes the list, so reading can never
 * destroy anything.
 ***************************************************************************/

// A line is usable when it is a ROM path on a known device without control characters (no NUL,
// tab, CR in the middle, ...) and without "." / ".." parts. The line is either in the stored form
// ("sd:/dir/Game.rom") or - written by an earlier version - with this platform's device prefix
// ("/vol/external01/dir/Game.rom"). stored (MAXJOLIET + 1 bytes) receives the stored form.
static bool NormalizeFavoriteLine(const char * line, size_t len, char * stored)
{
	if(len == 0 || len > MAXJOLIET) // longer paths do not fit in a browser entry
		return false;

	for(size_t i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char)line[i];
		if(c < 0x20 || c == 0x7F)
			return false;
	}

	char path[MAXJOLIET + 1];
	memcpy(path, line, len);
	path[len] = 0;

	// A stored tag is accepted even if this platform does not have that device (eg. a card
	// shared with a GameCube): the entry is kept, it just can't be launched here.
	if(ParseTag(path, NULL, NULL))
		memcpy(stored, path, len + 1);
	else if(!ToStoredPath(path, stored, MAXJOLIET + 1))
		return false;

	if(strstr(stored, "/../") != NULL || strstr(stored, "/./") != NULL)
		return false;

	const char * slash = strrchr(stored, '/');
	return slash[1] != 0 && IsGameFileName(slash + 1);
}

// Adds one line from the file to list, unless it is unusable or already there
static void AddFavoriteLine(std::vector<std::string> & list, char * line, size_t len, bool tooLong, size_t maxItems)
{
	if(tooLong)
		return;

	// CRLF line ends, and spaces around the path
	while(len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' '))
		len--;
	size_t start = 0;
	while(start < len && line[start] == ' ')
		start++;

	char stored[MAXJOLIET + 1];
	if(list.size() >= maxItems || !NormalizeFavoriteLine(line + start, len - start, stored))
		return;

	std::string path(stored);
	for(size_t i = 0; i < list.size(); i++)
	{
		if(strcasecmp(list[i].c_str(), path.c_str()) == 0)
			return; // duplicate
	}
	list.push_back(path);
}

// Reads at most FAV_FILE_MAX bytes, a few hundred at a time, so no big buffer is needed
// (and a file without a single line break cannot grow a line without bound).
static void ReadFavoritesFile(FILE * fp, std::vector<std::string> & list, size_t maxItems)
{
	char line[MAXJOLIET + 2]; // one more than the longest valid line, so too long lines are noticed
	size_t len = 0;
	bool tooLong = false;
	size_t total = 0;
	bool first = true;
	bool endedOnLineBreak = true;
	unsigned char chunk[512];

	while(total < FAV_FILE_MAX)
	{
		size_t n = fread(chunk, 1, sizeof(chunk), fp);
		if(n == 0)
			break;
		total += n;

		size_t i = 0;
		if(first && n >= 3 && chunk[0] == 0xEF && chunk[1] == 0xBB && chunk[2] == 0xBF)
			i = 3; // UTF-8 byte order mark
		first = false;

		for(; i < n; i++)
		{
			char c = (char)chunk[i];
			endedOnLineBreak = (c == '\n');

			if(c == '\n')
			{
				AddFavoriteLine(list, line, len, tooLong, maxItems);
				len = 0;
				tooLong = false;
			}
			else if(len < sizeof(line))
				line[len++] = c;
			else
				tooLong = true;
		}
	}

	// The last line has no line break at the end of the file - but if reading stopped at the size
	// limit instead, that line is cut off somewhere and must not be used.
	if(!endedOnLineBreak && total < FAV_FILE_MAX)
		AddFavoriteLine(list, line, len, tooLong, maxItems);
}

/****************************************************************************
 * Load / save the list (no HaltParseThread - see header comment)
 ***************************************************************************/
static void EnsureLoaded()
{
	char path[MAXPATHLEN];
	if(!GetFavoritesPath(path, sizeof(path)))
		return; // settings location not known yet - try again later

	{
		MutexLock lock(FavoritesLock());
		// already loaded from this very location?
		if(favoritesLoaded && strcmp(path, favoritesPathLoaded) == 0)
			return;
	}

	// If the device cannot be reached, the list stays "not loaded" and can't be changed. Treating
	// that as an empty list would let the next change overwrite a file that is merely out of reach.
	if(!ChangeInterface(path, SILENT))
		return;

	std::vector<std::string> list;
	FILE * fp = fopen(path, "rb");

	if(fp != NULL)
	{
		ReadFavoritesFile(fp, list, MAX_FAVORITES);
		fclose(fp);
	}
	else
	{
		// No favorites.txt yet is fine - but only if the folder it would be in is really there
		char folder[MAXPATHLEN];
		if(!GetPrefsFolder(folder, sizeof(folder)) || !DirExists(folder))
			return;
	}

	MutexLock lock(FavoritesLock());
	favorites.swap(list);
	RebuildHashes();
	snprintf(favoritesPathLoaded, sizeof(favoritesPathLoaded), "%s", path);
	favoritesLoaded = true;
}

static void EnsureRecentLoaded();

int FavoritesLoadTask(void *)
{
	EnsureLoaded();
	EnsureRecentLoaded();
	return 1;
}

int SaveFavoritesTask(void *)
{
	std::string data;
	{
		MutexLock lock(FavoritesLock());
		if(!favoritesDirty)
			return 1;
		data = pendingSave;
	}

	char path[MAXPATHLEN];
	if(!GetFavoritesPath(path, sizeof(path)))
		return 0;

	if(!ChangeInterface(path, SILENT))
		return 0;

	FILE * fp = fopen(path, "wb");
	if(fp == NULL)
		return 0; // eg. read-only card

	bool ok = fwrite(data.data(), 1, data.size(), fp) == data.size();
	if(fclose(fp) != 0)
		ok = false;

	if(ok)
	{
		MutexLock lock(FavoritesLock());
		if(pendingSave == data) // not changed again while writing
			favoritesDirty = false;
	}
	return ok ? 1 : 0;
}

/****************************************************************************
 * The Recent list: load / save / record
 *
 * Same rules as the favorites: a file that can't be reached is never treated as an empty list
 * (the next change would overwrite it), and every line is checked on its own.
 ***************************************************************************/
static bool GetRecentPath(char * path, size_t pathSize)
{
	char folder[MAXPATHLEN];

	if(!GetPrefsFolder(folder, sizeof(folder)))
		return false;

	return FormatString(path, pathSize, "%s/%s", folder, RECENT_FILE);
}

static void EnsureRecentLoaded()
{
	char path[MAXPATHLEN];
	if(!GetRecentPath(path, sizeof(path)))
		return;

	{
		MutexLock lock(FavoritesLock());
		if(recentsLoaded && strcmp(path, recentsPathLoaded) == 0)
			return;
	}

	if(!ChangeInterface(path, SILENT))
		return;

	std::vector<std::string> list;
	FILE * fp = fopen(path, "rb");

	if(fp != NULL)
	{
		ReadFavoritesFile(fp, list, MAX_RECENT);
		fclose(fp);
	}
	else
	{
		// No recent.txt yet is fine - but only if the folder it would be in is really there
		char folder[MAXPATHLEN];
		if(!GetPrefsFolder(folder, sizeof(folder)) || !DirExists(folder))
			return;
	}

	MutexLock lock(FavoritesLock());
	recents.swap(list);
	snprintf(recentsPathLoaded, sizeof(recentsPathLoaded), "%s", path);
	recentsLoaded = true;
}

// (caller holds favoritesLock)
static void BuildPendingRecentSave()
{
	pendingRecentSave.clear();
	for(size_t i = 0; i < recents.size(); i++)
	{
		pendingRecentSave += recents[i];
		pendingRecentSave += '\n';
	}
	if(pendingRecentSave.empty())
		pendingRecentSave = "\n"; // never write a 0-byte file
	recentsDirty = true;
}

int SaveRecentTask(void *)
{
	std::string data;
	{
		MutexLock lock(FavoritesLock());
		if(!recentsDirty)
			return 1;
		data = pendingRecentSave;
	}

	char path[MAXPATHLEN];
	if(!GetRecentPath(path, sizeof(path)))
		return 0;

	if(!ChangeInterface(path, SILENT))
		return 0;

	FILE * fp = fopen(path, "wb");
	if(fp == NULL)
		return 0; // eg. read-only card

	bool ok = fwrite(data.data(), 1, data.size(), fp) == data.size();
	if(fclose(fp) != 0)
		ok = false;

	if(ok)
	{
		MutexLock lock(FavoritesLock());
		if(pendingRecentSave == data) // not changed again while writing
			recentsDirty = false;
	}
	return ok ? 1 : 0;
}

// BrowserLoadFile() calls this once the ROM is loaded, while the browser still points at it.
// A game inside a 7z is recorded as the 7z (opening it lists what is inside, like Favorites).
void RecordRecentLoad()
{
	if(browser.numEntries <= 0 || browser.selIndex < 0 || browser.selIndex >= browser.numEntries)
		return;

	char real[MAXPATHLEN + 1];
	char stored[MAXJOLIET + 1];

	if(inSz)
	{
		// browser.dir is the archive's own path, with a '/' at the end
		size_t len = strlen(browser.dir);
		if(len < 2 || len >= sizeof(real))
			return;
		memcpy(real, browser.dir, len - 1);
		real[len - 1] = 0;
	}
	else if(!FormatString(real, sizeof(real), "%s%s", browser.dir, browserList[browser.selIndex].filename))
		return;

	if(!ToStoredPath(real, stored, sizeof(stored)))
		return;

	const char * slash = strrchr(stored, '/');
	if(slash == NULL || slash[1] == 0 || !IsGameFileName(slash + 1))
		return;

	MutexLock lock(FavoritesLock());

	// The file was not read (device out of reach): it must not be overwritten
	if(!recentsLoaded)
		return;

	if(RecentPromote(recents, stored, MAX_RECENT))
		BuildPendingRecentSave();
}

/****************************************************************************
 * Browse modes
 ***************************************************************************/
bool InFavoritesView()
{
	return strcmp(browser.dir, FAVORITES_DIR) == 0;
}

bool InRecentView()
{
	return strcmp(browser.dir, RECENT_DIR) == 0;
}

bool InVirtualListView()
{
	return InFavoritesView() || InRecentView();
}

int CurrentBrowseMode()
{
	if(InFavoritesView())
		return BROWSE_MODE_FAVORITES;
	if(InRecentView())
		return BROWSE_MODE_RECENT;
	if(inSz && szOpenedFromList != 0)
		return szOpenedFromList;
	return BROWSE_MODE_FILES;
}

const char * BrowseModeName(int mode)
{
	switch(mode)
	{
		case BROWSE_MODE_FAVORITES: return "Favorites";
		case BROWSE_MODE_RECENT: return "Recent";
		default: return "Browse";
	}
}

static const char * ListDir(int mode)
{
	return mode == BROWSE_MODE_RECENT ? RECENT_DIR : FAVORITES_DIR;
}

struct FavSortItem
{
	std::string display;
	std::string path;
};

static bool FavSortLess(const FavSortItem & a, const FavSortItem & b)
{
	return strcasecmp(a.display.c_str(), b.display.c_str()) < 0;
}

const char * DeviceChipLabel(int device)
{
	switch(device)
	{
		case DEVICE_SD:
		case DEVICE_SD_SLOTA:
		case DEVICE_SD_SLOTB:
		case DEVICE_SD_PORT2:
		case DEVICE_SD_GCLOADER:
			return "SD";
		case DEVICE_USB:
		case DEVICE_USB2:
		case DEVICE_USB3:
			return "USB";
		case DEVICE_SMB:
			return "SMB";
		case DEVICE_DVD:
			return "DVD";
		default:
			return NULL;
	}
}

const char * StoredPathDeviceLabel(const char * stored)
{
	int device;
	size_t rest;

	if(!ParseTag(stored, &device, &rest))
		return NULL;

	return DeviceChipLabel(device);
}

int FavoritesCount()
{
	EnsureLoaded();

	MutexLock lock(FavoritesLock());
	return favoritesLoaded ? (int)favorites.size() : -1;
}

// Number of games in the list of this mode, or -1 if its file is out of reach
static int ListCount(int mode)
{
	if(mode != BROWSE_MODE_RECENT)
		return FavoritesCount();

	EnsureRecentLoaded();

	MutexLock lock(FavoritesLock());
	return recentsLoaded ? (int)recents.size() : -1;
}

static bool IsStoredFavorite(const std::string & path)
{
	MutexLock lock(FavoritesLock());
	return FindFavorite(path.c_str()) >= 0;
}

// Fills the game list with the favorites (A to Z) or the recent games (newest first). There is
// no "Up One Level" row: the modes are tabs, and the lists are always entered with them.
static int ShowList(int mode)
{
	const bool recent = (mode == BROWSE_MODE_RECENT);

	std::vector<std::string> paths;
	if(recent)
		EnsureRecentLoaded();
	else
		EnsureLoaded();

	{
		MutexLock lock(FavoritesLock());
		paths = recent ? recents : favorites;
	}

	HaltParseThread();
	ResetBrowser();
	snprintf(browser.dir, sizeof(browser.dir), "%s", ListDir(mode));
	szOpenedFromList = 0;

	// Remember which list is open: the settings keep "favorites:/" or "recent:/" as the last
	// folder, so after a game or a restart the list opens here again (see OpenFavoritesIfRemembered)
	snprintf(EmuSettings.loadFolder, sizeof(EmuSettings.loadFolder), "%s", ListDir(mode));
	EmuSettings.loadDevice = DEVICE_AUTO;

	std::vector<FavSortItem> items;
	for(size_t i = 0; i < paths.size(); i++)
	{
		char dir[MAXPATHLEN + 1];
		char name[MAXJOLIET + 1];
		char utf8Name[MAXJOLIET + 1];
		char display[MAXJOLIET + 1];

		if(!SplitPath(paths[i].c_str(), dir, sizeof(dir), name, sizeof(name)))
			continue;

		platform->getFileSystem()->nameToDisplay(name, utf8Name, sizeof(utf8Name));
		StripExt(display, utf8Name);

		FavSortItem item;
		item.display = display;
		item.path = paths[i];
		items.push_back(item);
	}

	if(!recent)
		std::sort(items.begin(), items.end(), FavSortLess);

	// The same game can be on two devices: say which is which ("Super Metroid [usb]")
	for(size_t i = 0; i < items.size(); i++)
	{
		bool duplicate = false;
		for(size_t j = 0; j < items.size() && !duplicate; j++)
			duplicate = (j != i) && strcasecmp(items[i].display.c_str(), items[j].display.c_str()) == 0;

		const char * colon = strchr(items[i].path.c_str(), ':');
		if(duplicate && colon != NULL)
			items[i].display += " [" + items[i].path.substr(0, colon - items[i].path.c_str()) + "]";
	}

	for(size_t i = 0; i < items.size(); i++)
	{
		if(!AddBrowserEntry())
			break;
		BROWSERENTRY & e = browserList[browser.size - 1];
		snprintf(e.filename, sizeof(e.filename), "%s", items[i].path.c_str()); // the full path is the "file name"
		snprintf(e.displayname, sizeof(e.displayname), "%s", items[i].display.c_str());
		e.isdir = 0;
		e.icon = ICON_NONE;
		// a star on the rows of the Recent list that are favorites too (every row of the
		// Favorites list is one, so no star there)
		e.favorite = (recent && IsStoredFavorite(items[i].path)) ? 1 : 0;
	}

	// The list may be empty: the game list then shows that, and the other modes are one L/R away
	browser.numEntries = browser.size;
	browser.selIndex = 0;
	browser.pageIndex = 0;

	return browser.numEntries;
}

// Puts the selection on the game with this stored path, if it is in the list
static void SelectListEntry(const char * storedPath)
{
	int found = -1;

	for(int i = 0; i < browser.numEntries && found < 0 && storedPath[0] != 0; i++)
	{
		if(strcmp(browserList[i].filename, storedPath) == 0)
			found = i;
	}

	SelectBrowserEntry(found);
}

// Where Browse is now, so it can be put back
static void SaveBrowseLocation()
{
	snprintf(savedBrowseFolder, sizeof(savedBrowseFolder), "%s", EmuSettings.loadFolder);
	savedBrowseDevice = EmuSettings.loadDevice;
	savedBrowseSelected[0] = 0;

	// Inside a 7z the folder is the archive's own: go back to the folder it is in, with the archive selected
	char * sz = strcasestr(savedBrowseFolder, ".7z");
	if(sz != NULL)
	{
		char * start = sz;
		while(start > savedBrowseFolder && start[-1] != '/')
			start--;
		snprintf(savedBrowseSelected, sizeof(savedBrowseSelected), "%.*s", (int)(sz + 3 - start), start);
		*start = 0;
	}
	else if(IsSelectionValid())
		snprintf(savedBrowseSelected, sizeof(savedBrowseSelected), "%s", browserList[browser.selIndex].filename);
}

// Reopens the folder Browse was in, as OpenGameList() does at startup, with the same game selected
static int RestoreBrowse()
{
	HaltParseThread();
	CloseSzIfOpen();
	ResetBrowser();
	browser.dir[0] = 0;

	// OpenGameList() selects the game named by lastFileLoaded: lend it the one that was selected,
	// then give back the name of the game that was really loaded last
	char loadedLast[MAXPATHLEN];
	snprintf(loadedLast, sizeof(loadedLast), "%s", EmuSettings.lastFileLoaded);

	EmuSettings.loadDevice = savedBrowseDevice;
	snprintf(EmuSettings.loadFolder, sizeof(EmuSettings.loadFolder), "%s", savedBrowseFolder);
	snprintf(EmuSettings.lastFileLoaded, sizeof(EmuSettings.lastFileLoaded), "%s", savedBrowseSelected);
	selectLoadedFile = 1; // wait for the whole folder to be read, so the selection can be found

	int result = OpenGameList();

	snprintf(EmuSettings.lastFileLoaded, sizeof(EmuSettings.lastFileLoaded), "%s", loadedLast);
	return result;
}

int SwitchBrowseMode(int mode)
{
	if(mode < 0 || mode >= BROWSE_MODE_COUNT)
		return browser.numEntries;

	const int current = CurrentBrowseMode();
	if(mode == current && !inSz)
		return browser.numEntries;

	// leave the current mode the way it can be found again
	if(current == BROWSE_MODE_FILES)
		SaveBrowseLocation();
	else if(IsSelectionValid() && !inSz && !browserList[browser.selIndex].isdir)
		snprintf(listSelected[current], sizeof(listSelected[current]), "%s", browserList[browser.selIndex].filename);

	CloseSzIfOpen();
	szOpenedFromList = 0;

	if(mode == BROWSE_MODE_FILES)
		return RestoreBrowse();

	int result = ShowList(mode);
	SelectListEntry(listSelected[mode]);
	return result;
}

// A 7z in the Favorites or Recent list was clicked: list what is inside, like the normal browser
// does. browser.dir becomes the archive's real path, so everything from here on is the normal 7z code.
static int OpenListSz()
{
	const int mode = CurrentBrowseMode();

	char full[MAXPATHLEN + 1];
	if(!ResolveFavoritePath(browserList[browser.selIndex].filename, full, sizeof(full), NULL))
	{
		ErrorPrompt("Device not found!");
		return ShowList(mode);
	}

	RemapUsbPathIfNeeded(full, sizeof(full));

	char dir[MAXPATHLEN + 1];
	if(!FormatString(dir, sizeof(dir), "%s/", full) || !ChangeInterface(dir, NOTSILENT))
		return ShowList(mode); // the user is told why; the list stays as it was

	HaltParseThread();
	ResetBrowser();
	snprintf(browser.dir, sizeof(browser.dir), "%s", dir);

	if(BrowserLoadSz() > 0)
	{
		szOpenedFromList = mode;
		return browser.numEntries;
	}

	return ShowList(mode); // BrowserLoadSz() has shown the error
}

bool FavoritesChangeFolder(int * result)
{
	// Whatever is clicked next, the "7z opened from a list" state is over - unless it is
	// "Up One Level" inside that 7z, which is handled right below.
	const int openedFrom = szOpenedFromList;
	szOpenedFromList = 0;

	if(!IsSelectionValid())
		return false;

	// "Up One Level" inside a 7z that was opened from a list: back to the list
	if(openedFrom != 0 && inSz && browser.selIndex == 0)
	{
		CloseSzIfOpen();
		*result = ShowList(openedFrom);
		return true;
	}

	// click on a 7z (anything else in a list is a ROM, which BrowserLoadFile() handles)
	if(InVirtualListView() && IsSz())
	{
		*result = OpenListSz();
		return true;
	}

	return false;
}

// Puts the selection on the game launched last: exactly that one if it is known (this
// session), else one with the file name that settings.xml remembers.
static void SelectLastLoaded()
{
	int found = -1;

	for(int i = 0; i < browser.numEntries && found < 0 && lastFavoriteLoaded[0] != 0; i++)
	{
		if(strcmp(browserList[i].filename, lastFavoriteLoaded) == 0)
			found = i;
	}

	for(int i = 0; i < browser.numEntries && found < 0 && EmuSettings.lastFileLoaded[0] != 0; i++)
	{
		const char * slash = strrchr(browserList[i].filename, '/');
		if(slash != NULL && strcmp(slash + 1, EmuSettings.lastFileLoaded) == 0)
			found = i;
	}

	SelectBrowserEntry(found);
}

// OpenGameList(): if the Favorites or Recent list was open last time (see ShowList), open it again
bool OpenFavoritesIfRemembered(int * result)
{
	int mode;
	if(strcmp(EmuSettings.loadFolder, FAVORITES_DIR) == 0)
		mode = BROWSE_MODE_FAVORITES;
	else if(strcmp(EmuSettings.loadFolder, RECENT_DIR) == 0)
		mode = BROWSE_MODE_RECENT;
	else
		return false;

	int count = ListCount(mode);

	// Nothing to show: the device listing opens instead
	if(count == 0)
	{
		EmuSettings.loadFolder[0] = 0;
		return false;
	}

	// The list can't be reached right now: show the device listing, but keep the setting so a
	// later start can still open the list (the normal path would clear it)
	if(count < 0)
	{
		HaltParseThread();
		browser.dir[0] = 0;
		ResetBrowser();
		browser.numEntries = AddDeviceListing();
		*result = browser.numEntries;
		return true;
	}

	*result = ShowList(mode);
	SelectLastLoaded();
	return true;
}

/****************************************************************************
 * Loading a game from the Favorites or Recent list
 *
 * BrowserLoadFile() and ROMLoader() work on browser.dir + selected filename,
 * so both are pointed at the real location of the ROM first. On failure
 * (ROM moved or deleted, device not there, ...) the user gets the usual error
 * message, the list is NOT rebuilt (the GUI may be reading it) - the one
 * entry we touched and browser.dir are simply put back, and the user is still
 * in the list.
 ***************************************************************************/
int BrowserLoadFavorite()
{
	if(!IsSelectionValid() || browserList[browser.selIndex].isdir)
		return 0;

	const char * listDir = InRecentView() ? RECENT_DIR : FAVORITES_DIR;
	int sel = browser.selIndex;
	char full[MAXJOLIET + 1];
	char dir[MAXPATHLEN + 1];
	char name[MAXJOLIET + 1];

	snprintf(full, sizeof(full), "%s", browserList[sel].filename);

	// stored path -> this platform's path
	char moved[MAXJOLIET + 1];
	if(!ResolveFavoritePath(full, moved, sizeof(moved), NULL))
	{
		snprintf(browser.dir, sizeof(browser.dir), "%s", listDir);
		ErrorPrompt("Device not found!");
		return 0;
	}

	// A USB drive can be in another slot than when the favorite was added (usb:/ -> usb2:/)
	RemapUsbPathIfNeeded(moved, sizeof(moved));

	if(!SplitPath(moved, dir, sizeof(dir), name, sizeof(name)) || !FormatString(browser.dir, sizeof(browser.dir), "%s", dir))
	{
		snprintf(browser.dir, sizeof(browser.dir), "%s", listDir);
		ErrorPrompt("Invalid favorite entry!");
		return 0;
	}

	int loaded = 0;

	if(ChangeInterface(browser.dir, NOTSILENT))
	{
		snprintf(browserList[sel].filename, sizeof(browserList[sel].filename), "%s", name);
		loaded = BrowserLoadFile(); // browser.dir is no longer the list's dir
	}

	// (On success the list is left as it is: loadFolder still says "favorites:/" or "recent:/", so after
	// the game the same list opens again.)
	if(loaded)
	{
		// the game to select when the list opens again after the game
		snprintf(lastFavoriteLoaded, sizeof(lastFavoriteLoaded), "%s", full);
	}
	else
	{
		snprintf(browserList[sel].filename, sizeof(browserList[sel].filename), "%s", full);
		snprintf(browser.dir, sizeof(browser.dir), "%s", listDir);
	}
	return loaded;
}

/****************************************************************************
 * Toggle favorite state of the selected entry (memory only)
 ***************************************************************************/
int ToggleFavoriteOnSelection()
{
	EnsureLoaded();

	if(!IsSelectionValid())
		return FAVORITE_NOT_USABLE;

	// snapshot - a background directory scan may re-sort browserList under us
	char filename[MAXJOLIET + 1];
	snprintf(filename, sizeof(filename), "%s", browserList[browser.selIndex].filename);
	bool isdir = browserList[browser.selIndex].isdir != 0;

	// favorites view: the button removes the entry. This works for entries that no longer
	// exist or whose device is gone too - they could not be cleaned up otherwise.
	if(InFavoritesView())
	{
		if(isdir)
			return FAVORITE_NOT_USABLE;

		{
			MutexLock lock(FavoritesLock());
			int idx = FindFavorite(filename);
			if(idx < 0)
				return FAVORITE_NOT_USABLE;
			if(!favoritesLoaded)
				return FAVORITE_NO_LOCATION;

			favorites.erase(favorites.begin() + idx);
			RebuildHashes();
			BuildPendingSave();
		}

		int oldSel = browser.selIndex;
		ShowList(BROWSE_MODE_FAVORITES);
		browser.selIndex = (oldSel < browser.numEntries) ? oldSel : browser.numEntries - 1;
		if(browser.selIndex < 0)
			browser.selIndex = 0;
		return FAVORITE_REMOVED;
	}

	// recent list: the entry stays, its star comes and goes. (Its file name is the stored path.)
	if(InRecentView())
	{
		if(isdir)
			return FAVORITE_NOT_USABLE;

		BROWSERENTRY * e = FindBrowserEntry(filename);

		MutexLock lock(FavoritesLock());

		if(!favoritesLoaded)
			return FAVORITE_NO_LOCATION;

		int idx = FindFavorite(filename);

		if(idx >= 0)
		{
			favorites.erase(favorites.begin() + idx);
			RebuildHashes();
			BuildPendingSave();
			if(e != NULL)
				e->favorite = 0;
			return FAVORITE_REMOVED;
		}

		if(favorites.size() >= MAX_FAVORITES)
			return FAVORITE_LIST_FULL;

		favorites.push_back(filename);
		RebuildHashes();
		BuildPendingSave();
		if(e != NULL)
			e->favorite = 1;
		return FAVORITE_ADDED;
	}

	// normal browser: only ROM files (and 7z files) - no folders, nothing inside a 7z, and not
	// on the device listing
	if(inSz || browser.dir[0] == 0 || isdir || !IsGameFileName(filename))
		return FAVORITE_NOT_USABLE;

	char real[MAXPATHLEN + 1];
	char full[MAXJOLIET + 1];
	if(strlen(browser.dir) + strlen(filename) > MAXJOLIET || !FormatString(real, sizeof(real), "%s%s", browser.dir, filename) ||
	   !ToStoredPath(real, full, sizeof(full)))
		return FAVORITE_NOT_USABLE; // would not fit in a browser entry, or not on a known device

	BROWSERENTRY * e = FindBrowserEntry(filename);

	MutexLock lock(FavoritesLock());

	if(!favoritesLoaded)
		return FAVORITE_NO_LOCATION; // the file could not be read, so it must not be overwritten

	int idx = FindFavorite(full);

	if(idx >= 0)
	{
		favorites.erase(favorites.begin() + idx);
		RebuildHashes();
		BuildPendingSave();
		if(e != NULL)
			e->favorite = 0;
		return FAVORITE_REMOVED;
	}

	if(favorites.size() >= MAX_FAVORITES)
		return FAVORITE_LIST_FULL;

	favorites.push_back(full);
	RebuildHashes();
	BuildPendingSave();
	if(e != NULL)
		e->favorite = 1;
	return FAVORITE_ADDED;
}
