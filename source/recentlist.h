/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2026
 *
 * recentlist.h
 *
 * The list operations of the Recent games list, with no platform dependencies so they
 * can be built (and tested) on a host. favorites.cpp keeps the list and the file.
 ***************************************************************************/

#ifndef _RECENTLIST_H_
#define _RECENTLIST_H_

#include <string.h>
#include <strings.h>
#include <string>
#include <vector>

// Moves path to the front of list (adding it if it is not there; names compare like FAT does,
// without regard to case) and keeps at most maxItems, dropping the oldest. The list is newest
// first. Returns false if nothing changed (the path was already first).
static inline bool RecentPromote(std::vector<std::string> & list, const std::string & path, size_t maxItems)
{
	if(maxItems == 0 || path.empty())
		return false;

	if(!list.empty() && strcasecmp(list[0].c_str(), path.c_str()) == 0 && list.size() <= maxItems)
	{
		// same game again: keep the stored spelling's case as it is, nothing to write
		return false;
	}

	for(size_t i = 0; i < list.size(); i++)
	{
		if(strcasecmp(list[i].c_str(), path.c_str()) == 0)
		{
			list.erase(list.begin() + i);
			break;
		}
	}

	list.insert(list.begin(), path);

	if(list.size() > maxItems)
		list.resize(maxItems);

	return true;
}

#endif
