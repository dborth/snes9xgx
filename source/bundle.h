/****************************************************************************
 * Bundled game (Wii U)
 * Daryl Borth 2026
 * bundle.h
 *
 * A game bundled with the app: a .wuhb whose content folder holds the ROM, so
 * the app starts straight into that game and has no game list. The Wii U has no
 * launch arguments (the Wii's WiiFlow and Homebrew Channel autoload, see main()),
 * so the game travels inside the app. Aroma shows a .wuhb's content folder to the
 * app as fs:/vol/content, read-only.
 *
 * What is in the content folder (everything but the ROM is optional):
 *
 *   <game>.<ext>     the ROM (or a .zip of it). With no autoboot.ini, the only
 *                    ROM in the folder is the game
 *   autoboot.ini     names the game, see below
 *   settings.xml     settings for this game, applied over the SD card's settings
 *
 * autoboot.ini is "key = value" lines; "#" or ";" starts a comment. Keys, any
 * case:
 *
 *   title      the name the Game page shows. Default: the ROM's file name
 *              without its extension
 *   rom        the ROM's path in the content folder, "/" between folders.
 *              Default: the only ROM in the content folder
 *   settings   the settings file's path. Default: settings.xml, when there is one
 *
 * Plain C++ with no libgui or driver types, so the host tests can run it. The
 * file system and what counts as a ROM come in through BundleHost.
 *
 * Save files (Cartridge Save, Snapshots) are not part of the bundle: the content
 * folder is read-only. They go where the emulator keeps them for any game, on the
 * SD card, named after the ROM's file name.
 ***************************************************************************/

#ifndef _BUNDLE_H_
#define _BUNDLE_H_

#include <string>
#include <utility>
#include <vector>

//! Where Aroma mounts a .wuhb's content folder (no trailing slash)
#define BUNDLE_CONTENT_FOLDER "fs:/vol/content"

//! The file system and the emulator's idea of a ROM, as Bundle_Find() needs them
class BundleHost
{
	public:
		virtual ~BundleHost() {}

		virtual bool isFile(const std::string & path) = 0;

		//! File names (not paths) in a folder. Folders may be left in
		virtual std::vector<std::string> namesIn(const std::string & folder) = 0;

		//! The whole file as text; false when it cannot be read
		virtual bool readText(const std::string & path, std::string & text) = 0;

		//! True when a file of this name (no folder) is a game for this emulator
		virtual bool isRomName(const std::string & name) = 0;
};

struct BundleGame
{
	std::string folder;		//!< The content folder that holds the game (no trailing slash)
	std::string romDir;		//!< The folder of the ROM, with a trailing slash ("fs:/vol/content/")
	std::string romName;	//!< The ROM's file name
	std::string title;		//!< autoboot.ini's title; empty when it has none
	std::string settings;	//!< Full path of the settings file; empty when there is none
	std::string error;		//!< Why a game that was asked for cannot be used; empty when all is well

	//! True when there is a game to start
	bool found() const { return !romName.empty() && error.empty(); }

	//! True when the folder holds a game (or asks for one) but it cannot be used
	bool failed() const { return !error.empty(); }
};

//! Looks for a game in `folder` (BUNDLE_CONTENT_FOLDER; no trailing slash).
//! Neither found() nor failed() when the folder has no game, as in the app
//! when it was not started as a .wuhb with one.
BundleGame Bundle_Find(const std::string & folder, BundleHost & host);

//! autoboot.ini's text as a list of key/value pairs, keys lower-cased, in order.
//! Exposed for the tests.
std::vector<std::pair<std::string, std::string> > Bundle_ParseManifest(const std::string & text);

//! True when `path` is inside the bundle's content folder (always false off the Wii U).
//! Such a path is not on a storage device: there is nothing to find, mount or wait for.
bool Bundle_IsPath(const char * path);

//! The game the app started with, as Bundle_Find() found it. Set once by the app.
void Bundle_SetActive(const BundleGame & game);

//! True when the app was started into a bundled game, which it stays in
bool Bundle_Active();

//! The title to show for the game: autoboot.ini's, or "" to show the ROM's file name
const char * Bundle_Title();

#endif
