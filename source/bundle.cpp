/****************************************************************************
 * Bundled game (Wii U)
 * Daryl Borth 2026
 * bundle.cpp
 *
 * See bundle.h.
 ***************************************************************************/

#include "bundle.h"

#include <ctype.h>
#include <string.h>

namespace
{
	const char * const MANIFEST_NAME = "autoboot.ini";
	const char * const DEFAULT_SETTINGS = "settings.xml";

	std::string Trim(const std::string & s)
	{
		size_t b = 0, e = s.size();

		while(b < e && isspace((unsigned char)s[b]))
			b++;

		while(e > b && isspace((unsigned char)s[e - 1]))
			e--;

		return s.substr(b, e - b);
	}

	std::string Lower(std::string s)
	{
		for(size_t i = 0; i < s.size(); i++)
			s[i] = (char)tolower((unsigned char)s[i]);

		return s;
	}

	std::string Join(std::string base, const std::string & rel)
	{
		while(!base.empty() && base[base.size() - 1] == '/')
			base.erase(base.size() - 1);

		return base + "/" + rel;
	}

	std::string TrimSlash(std::string p)
	{
		while(p.size() > 1 && p[p.size() - 1] == '/')
			p.erase(p.size() - 1);

		return p;
	}

	// A path the manifest gave, inside the content folder: "/" between names, nothing that
	// leaves the folder or names a device. Cleaned into `out`; false when it is not one.
	bool CleanRelative(const std::string & given, std::string & out)
	{
		std::string p = given;

		for(size_t i = 0; i < p.size(); i++)
			if(p[i] == '\\')
				p[i] = '/';

		out.clear();

		size_t start = 0;

		while(start <= p.size())
		{
			size_t end = p.find('/', start);

			if(end == std::string::npos)
				end = p.size();

			const std::string part = p.substr(start, end - start);

			start = end + 1;

			if(part.empty() || part == ".")
				continue;

			// ".." leaves the folder; a colon is a device ("sd:") - and is not in any name worth having
			if(part == ".." || part.find(':') != std::string::npos)
				return false;

			if(!out.empty())
				out += '/';

			out += part;
		}

		return !out.empty();
	}

	void Fail(BundleGame & game, const std::string & why)
	{
		game.error = why;
		game.romName.clear();
		game.romDir.clear();
	}

	// Sets romDir/romName from a clean relative path "dir/name.ext"
	void SetRom(BundleGame & game, const std::string & rel)
	{
		const size_t slash = rel.rfind('/');

		if(slash == std::string::npos)
		{
			game.romDir = game.folder + "/";
			game.romName = rel;
		}
		else
		{
			game.romDir = Join(game.folder, rel.substr(0, slash)) + "/";
			game.romName = rel.substr(slash + 1);
		}
	}
}

std::vector<std::pair<std::string, std::string> > Bundle_ParseManifest(const std::string & text)
{
	std::vector<std::pair<std::string, std::string> > pairs;
	size_t pos = 0;

	// a byte order mark is not part of the first key
	if(text.compare(0, 3, "\xEF\xBB\xBF") == 0)
		pos = 3;

	while(pos < text.size())
	{
		size_t end = text.find('\n', pos);

		if(end == std::string::npos)
			end = text.size();

		const std::string line = Trim(text.substr(pos, end - pos)); // (also drops a CR)

		pos = end + 1;

		if(line.empty() || line[0] == '#' || line[0] == ';')
			continue;

		const size_t eq = line.find('=');

		if(eq == std::string::npos)
			continue;

		const std::string key = Lower(Trim(line.substr(0, eq)));

		if(key.empty())
			continue;

		pairs.push_back(std::make_pair(key, Trim(line.substr(eq + 1))));
	}

	return pairs;
}

BundleGame Bundle_Find(const std::string & folder, BundleHost & host)
{
	BundleGame game;

	game.folder = TrimSlash(folder);

	std::string rom;			// the ROM's path in the folder, as the manifest gave it
	std::string settings;		// the settings file's, likewise
	bool haveManifest = false;

	const std::string manifestPath = Join(game.folder, MANIFEST_NAME);

	if(host.isFile(manifestPath))
	{
		haveManifest = true;

		std::string text;

		if(!host.readText(manifestPath, text))
		{
			Fail(game, std::string("Can't read ") + MANIFEST_NAME);
			return game;
		}

		const std::vector<std::pair<std::string, std::string> > pairs = Bundle_ParseManifest(text);

		// (the last of a repeated key wins)
		for(size_t i = 0; i < pairs.size(); i++)
		{
			if(pairs[i].first == "title")
				game.title = pairs[i].second;
			else if(pairs[i].first == "rom")
				rom = pairs[i].second;
			else if(pairs[i].first == "settings")
				settings = pairs[i].second;
		}
	}

	if(!rom.empty())
	{
		std::string clean;

		if(!CleanRelative(rom, clean))
		{
			Fail(game, "autoboot.ini: rom must be a path inside the app");
			return game;
		}

		if(!host.isFile(Join(game.folder, clean)))
		{
			Fail(game, "Can't find " + clean + " in the app");
			return game;
		}

		SetRom(game, clean);
	}
	else
	{
		// the only ROM in the folder is the game
		const std::vector<std::string> names = host.namesIn(game.folder);
		std::string found;
		int count = 0;

		for(size_t i = 0; i < names.size(); i++)
		{
			if(!host.isRomName(names[i]) || !host.isFile(Join(game.folder, names[i])))
				continue;

			if(count == 0)
				found = names[i];

			count++;
		}

		if(count == 0)
		{
			// no ROM and nothing asked for: an app with no game. With a manifest, a game was meant
			if(haveManifest)
				Fail(game, "The app has no ROM in it");

			return game;
		}

		if(count > 1)
		{
			Fail(game, "The app has several ROMs: name one in autoboot.ini");
			return game;
		}

		SetRom(game, found);
	}

	// settings: the one named, or settings.xml when it is there
	if(!settings.empty())
	{
		std::string clean;

		if(!CleanRelative(settings, clean) || !host.isFile(Join(game.folder, clean)))
		{
			Fail(game, "Can't find the settings file " + settings + " in the app");
			return game;
		}

		game.settings = Join(game.folder, clean);
	}
	else if(host.isFile(Join(game.folder, DEFAULT_SETTINGS)))
	{
		game.settings = Join(game.folder, DEFAULT_SETTINGS);
	}

	return game;
}

namespace
{
	BundleGame active;
}

bool Bundle_IsPath(const char * path)
{
#ifdef __WIIU__
	const size_t n = strlen(BUNDLE_CONTENT_FOLDER);

	return path != NULL && strncmp(path, BUNDLE_CONTENT_FOLDER, n) == 0 && (path[n] == '/' || path[n] == 0);
#else
	(void)path;
	return false;
#endif
}

void Bundle_SetActive(const BundleGame & game)
{
	active = game;
}

bool Bundle_Active()
{
	return active.found();
}

const char * Bundle_Title()
{
	return active.found() ? active.title.c_str() : "";
}
