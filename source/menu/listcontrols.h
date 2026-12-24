/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * listcontrols.h
 *
 * The buttons of the game list, and what each controller calls them. One place for both halves,
 * so the buttons that work and the buttons the tips show cannot drift apart.
 *
 *   Action        Pads with shoulders        Wiimote             Wiimote + Nunchuk   Wiimote, sideways
 *   -----------   ------------------------   -----------------   -----------------   -----------------
 *   Open          A                          A                   A                   2
 *   Favorite      + (Start on GameCube)      +                   +                   +
 *   Previous mode L                          1                   C                   -
 *   Next mode     R                          -                   -                   -
 *   Next view     Y                          2                   2                   (the icons)
 *
 * "Pads with shoulders" are the GameCube controller, Classic and Pro controllers, the GamePad, and
 * USB pads (DualShock 4, Xbox 360 and the others). The mode and view buttons work on any controller
 * at any time (- also steps to the next mode on a pad, and Wiimote 1 and 2 on one held upright);
 * only the tips depend on the controller: ListControls follows the last one that pressed a button.
 * SDL gamepads (and a handheld's own controls) have Xbox labels, so their mode buttons show as LB and RB.
 * A pointer, touch or mouse needs no button: the tabs and the view icons can be clicked.
 *
 *   ListControls controls;
 *   ...
 *   controls.update();                                    // every frame
 *   ListGlyph g = controls.glyph(ListAction::FAVORITE);   // what to draw; g.kind is ListGlyph::NONE for "no such button"
 *   if(ListActionPressed(ListAction::VIEW)) ...           // the buttons themselves
 ***************************************************************************/
#pragma once

#include <stdint.h>
#include <string.h>
#include "drivers/InputData.h"
#include "drivers/InputController.h"
#include "libgui/GuiGlyph.h"
#include "controllerorder.h"

//!What the game list does with a button. Open and Favorite are here for their tips: A and + are read by the
//!list and the favorite button themselves.
enum class ListAction
{
	OPEN,
	FAVORITE,
	MODE_PREV,
	MODE_NEXT,
	VIEW,
	COUNT
};

//!A controller, as far as the game list's buttons and tips go
enum class ListPad
{
	NONE,				//!< Nothing with buttons to point at: a mouse, a pen, or nothing connected
	FULL,				//!< Classic, Pro, GamePad and USB pads with A B X Y L R
	GAMECUBE,
	WIIMOTE,			//!< Held upright, nothing plugged in
	WIIMOTE_SIDEWAYS,
	NUNCHUK,			//!< A Wiimote with a Nunchuk (always upright)
	DS4,
	XBOX360,
	JOYCON_LEFT,		//!< A single left Joy-Con, sideways: as FULL, but with no +
	SDL_PAD				//!< Any SDL gamepad, or a handheld's own controls: Xbox-style labels
};

//!One tip's icon. kind is NONE when the controller has no button for the action.
struct ListGlyph
{
	static const int NONE = -1;
	int kind;			//!< a GLYPH, or NONE
	const char * letter;

	bool exists() const { return kind != NONE; }
	GLYPH glyphKind() const { return (GLYPH)kind; }
};

//!The buttons that do an action (as the unified INPUT_BTN_ / INPUT_TRIGGER_ bits) on a controller held this way.
//!A sideways Wiimote's 1 and 2 are its B and A, so they never mean anything else there.
inline uint32_t ListActionMask(ListAction action, bool sideways)
{
	const bool oneTwo = !sideways;
	switch(action)
	{
		case ListAction::FAVORITE:  return INPUT_BTN_PLUS;
		case ListAction::MODE_PREV: return INPUT_TRIGGER_L | (oneTwo ? (uint32_t)INPUT_BTN_1 : 0u);
		case ListAction::MODE_NEXT: return INPUT_TRIGGER_R | INPUT_BTN_MINUS;
		case ListAction::VIEW:      return INPUT_BTN_Y | (oneTwo ? (uint32_t)INPUT_BTN_2 : 0u);
		default:                    return 0;
	}
}

//!A single left Joy-Con has no +, so it marks a favorite with X (its top button, sideways). + is read by the
//!favorite button itself; this is the other one.
inline bool ListFavoriteAltPressed()
{
	for(int ch = 0; ch < 4; ch++)
	{
		const InputController * c = controller[ch];
		if(c && (c->getPadData().hw_buttons_d[INPUT_HW_SWITCH_JOYCON_L] & INPUT_BTN_X))
			return true;
	}
	return false;
}

//!Whether any controller pressed the button for an action this frame. Open is the list's own (A / 2).
inline bool ListActionPressed(ListAction action)
{
	for(int ch = 0; ch < 4; ch++)
	{
		const InputController * c = controller[ch];
		if(c && (c->getPadData().buttons_d & ListActionMask(action, c->isSideways())))
			return true;
	}
	return false;
}

//!What a controller shows for an action
inline ListGlyph ListGlyphFor(ListPad pad, ListAction action)
{
	const int B = (int)GLYPH::BUTTON, K = (int)GLYPH::BUMPER, P = (int)GLYPH::PLUS, M = (int)GLYPH::MINUS;
	const ListGlyph none = { ListGlyph::NONE, "" };

	switch(pad)
	{
		case ListPad::FULL:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { P, "" };
				case ListAction::MODE_PREV: return { K, "L" };
				case ListAction::MODE_NEXT: return { K, "R" };
				case ListAction::VIEW:      return { B, "Y" };
				default: break;
			}
			break;
		case ListPad::JOYCON_LEFT:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { B, "X" };
				case ListAction::MODE_PREV: return { K, "L" };
				case ListAction::MODE_NEXT: return { K, "R" };
				case ListAction::VIEW:      return { B, "Y" };
				default: break;
			}
			break;
		case ListPad::GAMECUBE:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { B, "S" };	// Start, as on the mapping screen's drawing
				case ListAction::MODE_PREV: return { K, "L" };
				case ListAction::MODE_NEXT: return { K, "R" };
				case ListAction::VIEW:      return { B, "Y" };
				default: break;
			}
			break;
		case ListPad::WIIMOTE:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { P, "" };
				case ListAction::MODE_PREV: return { B, "1" };
				case ListAction::MODE_NEXT: return { M, "" };
				case ListAction::VIEW:      return { B, "2" };
				default: break;
			}
			break;
		case ListPad::WIIMOTE_SIDEWAYS:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "2" };
				case ListAction::FAVORITE:  return { P, "" };
				case ListAction::MODE_NEXT: return { M, "" };
				default: break;		// no previous mode and no view button: 1 and 2 are B and A
			}
			break;
		case ListPad::NUNCHUK:
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { P, "" };
				case ListAction::MODE_PREV: return { B, "C" };
				case ListAction::MODE_NEXT: return { M, "" };
				case ListAction::VIEW:      return { B, "2" };
				default: break;
			}
			break;
		case ListPad::DS4:
			// The unified A is the circle, B the cross, X the triangle and Y the square
			switch(action)
			{
				case ListAction::OPEN:      return { (int)GLYPH::SYMBOL_CIRCLE, "" };
				case ListAction::FAVORITE:  return { P, "" };	// Options
				case ListAction::MODE_PREV: return { K, "L1" };
				case ListAction::MODE_NEXT: return { K, "R1" };
				case ListAction::VIEW:      return { (int)GLYPH::SYMBOL_SQUARE, "" };
				default: break;
			}
			break;
		case ListPad::XBOX360:
			// The unified A is the pad's B, and the unified Y its X
			switch(action)
			{
				case ListAction::OPEN:      return { B, "B" };
				case ListAction::FAVORITE:  return { P, "" };	// Start
				case ListAction::MODE_PREV: return { K, "LB" };
				case ListAction::MODE_NEXT: return { K, "RB" };
				case ListAction::VIEW:      return { B, "X" };
				default: break;
			}
			break;
		case ListPad::SDL_PAD:
			// SDL names face buttons by position, so the unified A and Y are an Xbox pad's A and Y
			switch(action)
			{
				case ListAction::OPEN:      return { B, "A" };
				case ListAction::FAVORITE:  return { P, "" };	// Menu / Start
				case ListAction::MODE_PREV: return { K, "LB" };
				case ListAction::MODE_NEXT: return { K, "RB" };
				case ListAction::VIEW:      return { B, "Y" };
				default: break;
			}
			break;
		case ListPad::NONE:
		default:
			break;
	}
	return none;
}

//!Which kind of controller a hardware profile is, on a channel where `pad` is what is connected
inline ListPad ListPadFor(const InputPadData& pad, int hardware, bool sideways)
{
	switch(hardware)
	{
		case INPUT_HW_GAMECUBE:
			return ListPad::GAMECUBE;
		case INPUT_HW_WIIMOTE:
			if(pad.hw_connected[INPUT_HW_NUNCHUK])
				return ListPad::NUNCHUK;
			return sideways ? ListPad::WIIMOTE_SIDEWAYS : ListPad::WIIMOTE;
		case INPUT_HW_NUNCHUK:
			return ListPad::NUNCHUK;
		case INPUT_HW_CLASSIC:
		case INPUT_HW_WUPC:
		case INPUT_HW_DRC:
		case INPUT_HW_GENERIC_USB:
		case INPUT_HW_SWITCH_PRO:
		case INPUT_HW_SWITCH_JOYCONS:
		case INPUT_HW_SWITCH_JOYCON_R:
			return ListPad::FULL;
		case INPUT_HW_SWITCH_JOYCON_L:
			return ListPad::JOYCON_LEFT;
		case INPUT_HW_GAMEPAD:
			return ListPad::SDL_PAD;
		case INPUT_HW_DS4:
			return ListPad::DS4;
		case INPUT_HW_XBOX360:
			return ListPad::XBOX360;
		default:
			return ListPad::NONE;	// INPUT_HW_USBMOUSE, INPUT_HW_KEYBOARD, or nothing
	}
}

//!Follows the controller that pressed a button last, for the tips. Until a button is pressed it is the
//!controller in use on the first channel that has one (see ControllerOrder::InUse).
class ListControls
{
	public:
		ListControls() : pad(ListPad::NONE), channel(-1), hardware(INPUT_HW_MAX) {}

		//!Reads the controllers; cheap. \return true if the controller the tips are for changed
		bool update()
		{
			int newChannel = channel, newHardware = hardware;

			for(int ch = 0; ch < 4; ch++)
			{
				const InputController * c = controller[ch];
				if(!c)
					continue;
				const InputPadData& data = c->getPadData();
				for(int hw = 0; hw < (int)INPUT_HW_MAX; hw++)
				{
					if(data.hw_connected[hw] && data.hw_buttons_d[hw] != 0)
					{
						newChannel = ch;
						newHardware = hw;
					}
				}
			}

			// nothing pressed yet, or what was last used has been unplugged
			if(newChannel < 0 || !connected(newChannel, newHardware))
			{
				newChannel = -1;
				newHardware = INPUT_HW_MAX;
				for(int ch = 0; ch < 4 && newChannel < 0; ch++)
				{
					if(!controller[ch])
						continue;
					const int hw = ControllerOrder::InUse(controller[ch]->getPadData());
					if(hw != INPUT_HW_MAX)
					{
						newChannel = ch;
						newHardware = hw;
					}
				}
			}

			ListPad newPad = ListPad::NONE;
			if(newChannel >= 0)
				newPad = ListPadFor(controller[newChannel]->getPadData(), newHardware, controller[newChannel]->isSideways());

			const bool changed = (newPad != pad);
			pad = newPad;
			channel = newChannel;
			hardware = newHardware;
			return changed;
		}

		ListPad kind() const { return pad; }
		ListGlyph glyph(ListAction action) const { return ListGlyphFor(pad, action); }

	private:
		static bool connected(int ch, int hw)
		{
			return ch >= 0 && ch < 4 && controller[ch] && hw >= 0 && hw < (int)INPUT_HW_MAX && controller[ch]->getPadData().hw_connected[hw];
		}

		ListPad pad;
		int channel, hardware;
};
