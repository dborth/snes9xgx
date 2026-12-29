/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * controllerpicker.cpp
 ***************************************************************************/
#include <string>
#include <vector>

#include "libgui/Gui.h"
#include "controllerpicker.h"
#include "gameprofile.h"
#include "menupopover.h"
#include "menu.h"
#include "snes9xgx.h"

namespace {

// The controllers preferences.cpp accepts (CTRL_SCOPE..CTRL_PAD4), gamepads first, then the light guns, then the mice
struct Kind {
	int ctrl;
	const char * detail;
	bool divider;	// a rule after it
};

const Kind kinds[] = {
	{ CTRL_PAD2,				"Two controllers, for one or two players.",	false },
	{ CTRL_PAD4,				"Multitap: up to four players.",			true },
	{ CTRL_SCOPE,				"Super Scope light gun.",					false },
	{ CTRL_JUST,				"Justifier light gun.",						true },
	{ CTRL_MOUSE,				"SNES Mouse in controller port 1.",			false },
	{ CTRL_MOUSE_PORT2,			"SNES Mouse in controller port 2.",			false },
	{ CTRL_MOUSE_BOTH_PORTS,	"A SNES Mouse in each controller port.",	false },
};

const size_t kindCount = sizeof(kinds) / sizeof(kinds[0]);

} // namespace

const char * ControllerChipValue()
{
	return Tr(ctrlName[EmuSettings.controller]);
}

bool ChooseController(const GuiPopover::Anchor& anchor)
{
	std::vector<PickerItem> items;

	// The first row: follow the game
	PickerItem automatic;
	char name[128];
	snprintf(name, sizeof(name), Tr("Automatic: %s"), Tr(ctrlName[GameProfile_DetectedController()]));
	automatic.name = name;
	MenuPopover_Wrap(automatic.lines, Tr("Follows the game that is loaded."), 44);
	automatic.current = !GameProfile_IsOverridden();
	automatic.divider = true;
	items.push_back(automatic);

	for(size_t i = 0; i < kindCount; i++)
	{
		PickerItem it;
		it.name = Tr(ctrlName[kinds[i].ctrl]);
		MenuPopover_Wrap(it.lines, Tr(kinds[i].detail), 44);
		it.current = GameProfile_IsOverridden() && kinds[i].ctrl == EmuSettings.controller;
		it.divider = kinds[i].divider;
		items.push_back(it);
	}

	PickerOptions options;
	options.width = 320;	// "Automatic: SNES Controllers (4)" is much longer in some languages
	const int chosen = MenuPopover_Pick(Tr("Which controller is being emulated?"), items, anchor, nullptr, nullptr, &options);
	if(chosen < 0 || (size_t)chosen > kindCount)
		return false;

	if(chosen == 0)
		GameProfile_UseDetected();
	else
		GameProfile_SetController(kinds[chosen - 1].ctrl);
	return true;
}
