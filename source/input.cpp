/****************************************************************************
 * Snes9x GX
 *
 * softdev July 2006
 * crunchy2 May-June 2007
 * Michniewski 2008
 * Daryl Borth 2008-2026
 *
 * input.cpp
 ***************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>

#include "snes9x/port.h"
#include "snes9xgx.h"
#include "button_mapping.h"
#include "menu/menu.h"
#include "video.h"
#include "input.h"
#include "playerseats.h"
#include "gameprofile.h"
#include "libgui/Gui.h"

#include "snes9x/snes9x.h"
#include "snes9x/memmap.h"
#include "snes9x/controls.h"
#include "snes9x/ppu.h"

#define ANALOG_SENSITIVITY 30

int playerMapping[4] = {0,1,2,3};

// hold superscope/mouse/justifier cursor positions
static int cursor_x[5] = {0,0,0,0,0};
static int cursor_y[5] = {0,0,0,0,0};

/****************************************************************************
 * Controller Functions
 *
 * The following map the Wii controls to the Snes9x controller system
 ***************************************************************************/
#define ASSIGN_BUTTON_TRUE( keycode, snescmd ) \
	  S9xMapButton( keycode, cmd = S9xGetCommandT(snescmd), true)

#define ASSIGN_BUTTON_FALSE( keycode, snescmd ) \
	  S9xMapButton( keycode, cmd = S9xGetCommandT(snescmd), false)

static int scopeTurbo = 0; // tracks whether superscope turbo is on or off
uint32_t btnmap[CTRL_BTN_MAPPINGS][INPUT_HW_MAX][MAXJP]; // button mapping

void ResetControls(int consoleCtrl, int wiiCtrl)
{
	int i;

	// The guns and mouse set every controller's defaults together: for one controller, set them all and keep its own
	if(consoleCtrl != -1 && consoleCtrl != CTRL_PAD && wiiCtrl != -1)
	{
		uint32_t current[INPUT_HW_MAX][MAXJP];
		memcpy(current, btnmap[consoleCtrl], sizeof(current));
		ResetControls(consoleCtrl);
		memcpy(current[wiiCtrl], btnmap[consoleCtrl][wiiCtrl], sizeof(current[wiiCtrl]));
		memcpy(btnmap[consoleCtrl], current, sizeof(current));
		return;
	}
	/*** Gamecube controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_GAMECUBE))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_ZR; // Z button
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_RIGHT;
	}

	/*** Wiimote Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_WIIMOTE))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_2;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_1;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_NONE;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_NONE;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_RIGHT;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_DOWN;
	}

	/*** Classic Controller Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_CLASSIC))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_CLASSIC][i++] = INPUT_BTN_RIGHT;
	}

	/*** Wii U Pro Controller / Gamepad (DRC) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && (wiiCtrl == INPUT_HW_WUPC || wiiCtrl == INPUT_HW_DRC)))
	{
        int hw = (wiiCtrl == INPUT_HW_WUPC) ? INPUT_HW_WUPC : INPUT_HW_DRC;
		i=0;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][hw][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][hw][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][hw][i++] = INPUT_BTN_RIGHT;
	}

	/*** DualShock 4 Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_DS4))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_DS4][i++] = INPUT_BTN_RIGHT;
	}

	/*** Xbox 360 Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_XBOX360))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_A;      // Xbox B
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_B;      // Xbox A
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_X;      // Xbox Y
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_Y;      // Xbox X
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_TRIGGER_L;  // LB
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_TRIGGER_R;  // RB
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_PLUS;   // Start
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_MINUS;  // Back
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_XBOX360][i++] = INPUT_BTN_RIGHT;
	}

	/*** Generic USB (Retrode / Hornet / Mayflash) Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_GENERIC_USB))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_PLUS;   // Start
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_MINUS;  // Select
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_RIGHT;
	}

		
	/*** Switch Pro Controller ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_SWITCH_PRO))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_RIGHT;
	}

	/*** Switch Joy-Cons (pair or handheld) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_SWITCH_JOYCONS))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_RIGHT;
	}

	// A single Joy-Con is held sideways, its buttons named by position. Its stick is its D-pad (the driver also reports it
	// as direction buttons), and the stick click and SL/SR stand in for the Start or Select the other half would have

	/*** Switch left Joy-Con (sideways) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_SWITCH_JOYCON_L))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_THUMB_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_RIGHT;
	}

	/*** Switch right Joy-Con (sideways) ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_SWITCH_JOYCON_R))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_THUMB_L;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_RIGHT;
	}

	/*** SDL gamepad Padmap (Linux). SDL names the face buttons by position, where the Switch names them by label, so
	     the SNES A (right) is B here, B (bottom) is A, X (top) is Y and Y (left) is X: the same places as on the Switch Pro ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_GAMEPAD))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_RIGHT;
	}

	/*** Keyboard Padmap (Linux): X is SNES A, Z is B, Y is X and C is Y, Q and E the shoulders, Tab Start, Shift Select ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_KEYBOARD))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_X;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZL;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_Y;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZR;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_L;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_RIGHT;
	}

	/*** Nunchuk + Wiimote Padmap ***/
	if(consoleCtrl == -1 || (consoleCtrl == CTRL_PAD && wiiCtrl == INPUT_HW_NUNCHUK))
	{
		i=0;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_A;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_B;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_TRIGGER_L;  // C mapped to L
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_TRIGGER_ZL; // Z mapped to ZL
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_2;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_1;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_PLUS;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_UP;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_LEFT;
		btnmap[CTRL_PAD][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_RIGHT;
	}

	/*** Superscope (Map identical to generic UI masks) ***/
	if (consoleCtrl == -1 || consoleCtrl == CTRL_SCOPE) {
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_TRIGGER_ZR;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMECUBE][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_UP;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_SCOPE][INPUT_HW_WIIMOTE][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_UP;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_DOWN;
		btnmap[CTRL_SCOPE][INPUT_HW_NUNCHUK][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_CLASSIC][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_WUPC][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_DRC][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_DS4][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_XBOX360][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_GENERIC_USB][i++] = INPUT_BTN_PLUS;
		i=0;
		// USB mouse: left fires, right aims off screen, middle pauses
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_NONE;
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_NONE;
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_NONE;
		btnmap[CTRL_SCOPE][INPUT_HW_USBMOUSE][i++] = INPUT_BTN_X;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_PRO][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCONS][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_L][i++] = INPUT_TRIGGER_L;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_TRIGGER_R;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_SWITCH_JOYCON_R][i++] = INPUT_BTN_PLUS;
		// SDL gamepad (Linux), in the places of the Switch Pro's. The keyboard fires with X, as the mouse does with its left button
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_A;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_B;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_GAMEPAD][i++] = INPUT_BTN_PLUS;
		i=0;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_X;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZL;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_MINUS;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_TRIGGER_ZR;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_Y;
		btnmap[CTRL_SCOPE][INPUT_HW_KEYBOARD][i++] = INPUT_BTN_PLUS;
	}

	/*** Mouse & Justifier Mapping (Simplified identically to masks) ***/
    if (consoleCtrl == -1 || consoleCtrl == CTRL_MOUSE) {
        btnmap[CTRL_MOUSE][INPUT_HW_GAMECUBE][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_GAMECUBE][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_WIIMOTE][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_WIIMOTE][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_NUNCHUK][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_NUNCHUK][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_CLASSIC][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_CLASSIC][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_WUPC][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_WUPC][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_DRC][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_DRC][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_DS4][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_DS4][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_XBOX360][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_XBOX360][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_GENERIC_USB][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_GENERIC_USB][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_USBMOUSE][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_USBMOUSE][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_PRO][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_PRO][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCONS][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCONS][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCON_L][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCON_L][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCON_R][0] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_SWITCH_JOYCON_R][1] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_GAMEPAD][0] = INPUT_BTN_B;
        btnmap[CTRL_MOUSE][INPUT_HW_GAMEPAD][1] = INPUT_BTN_A;
        btnmap[CTRL_MOUSE][INPUT_HW_KEYBOARD][0] = INPUT_BTN_X;
        btnmap[CTRL_MOUSE][INPUT_HW_KEYBOARD][1] = INPUT_TRIGGER_ZL;
    }

    if (consoleCtrl == -1 || consoleCtrl == CTRL_JUST) {
        btnmap[CTRL_JUST][INPUT_HW_GAMECUBE][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_GAMECUBE][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_GAMECUBE][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_WIIMOTE][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_WIIMOTE][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_WIIMOTE][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_NUNCHUK][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_NUNCHUK][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_NUNCHUK][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_CLASSIC][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_CLASSIC][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_CLASSIC][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_WUPC][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_WUPC][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_WUPC][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_DRC][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_DRC][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_DRC][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_DS4][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_DS4][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_DS4][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_XBOX360][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_XBOX360][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_XBOX360][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_GENERIC_USB][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_GENERIC_USB][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_GENERIC_USB][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_USBMOUSE][0] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_USBMOUSE][1] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_USBMOUSE][2] = INPUT_BTN_X;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_PRO][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_PRO][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_PRO][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCONS][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCONS][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCONS][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_L][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_L][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_L][2] = INPUT_BTN_MINUS;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_R][0] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_R][1] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_SWITCH_JOYCON_R][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_GAMEPAD][0] = INPUT_BTN_A;
        btnmap[CTRL_JUST][INPUT_HW_GAMEPAD][1] = INPUT_BTN_B;
        btnmap[CTRL_JUST][INPUT_HW_GAMEPAD][2] = INPUT_BTN_PLUS;
        btnmap[CTRL_JUST][INPUT_HW_KEYBOARD][0] = INPUT_BTN_X;
        btnmap[CTRL_JUST][INPUT_HW_KEYBOARD][1] = INPUT_TRIGGER_ZL;
        btnmap[CTRL_JUST][INPUT_HW_KEYBOARD][2] = INPUT_BTN_PLUS;
    }
}

/****************************************************************************
 * UpdateCursorPosition
 *
 * Updates X/Y coordinates for Superscope/mouse/justifier position
 ***************************************************************************/
static void UpdateCursorPosition(int chan, int &pos_x, int &pos_y)
{
	if (!controller[chan]) return;
	const InputPadData& pad = controller[chan]->getPadData();
	const int cursorHeight = PPU.ScreenHeight > 0 ? PPU.ScreenHeight : SNES_HEIGHT;

	EmulatorVideoDriver* emuVideo = platform->getVideo()->getEmulatorVideo();

	// A finger on the touch screen aims where it is, whether it taps or drags: this reads the touch itself, not the
	// menu's pointer (which a drag hides). Otherwise an IR pointer or a mouse does.
	const TouchGesture& touch = controller[chan]->touch();
	const bool touching = touch.active || touch.ended;
	const float ptrX = touching ? touch.x : pad.cursor_x;
	const float ptrY = touching ? touch.y : pad.cursor_y;
	const bool ptrTouch = touching ? true : pad.isTouch;

	if (touching || pad.validPointer)
	{
		int cursorX, cursorY;

		// The video driver maps through the game's real on-screen placement (aspect correction, zoom, shift)
		if (emuVideo && emuVideo->mapPointerToFrame(ptrX, ptrY, ptrTouch, &cursorX, &cursorY))
		{
			pos_x = cursorX;
			pos_y = cursorY;
		}
		else
		{
			// No driver mapping: assume the frame fills the whole canvas
			pos_x = (int)((ptrX * SNES_WIDTH) / platform->getVideo()->getScreenWidth());
			pos_y = (int)((ptrY * cursorHeight) / platform->getVideo()->getScreenHeight());
		}
	}
	else
	{
		float sensitivity = (float)ANALOG_SENSITIVITY / 128.0f;
		if (std::abs(pad.stickX) > sensitivity) pos_x += (int)(pad.stickX * 6.4f);
		if (std::abs(pad.stickY) > sensitivity) pos_y -= (int)(pad.stickY * 6.4f);
	}

	// Clamp to the frame the game actually draws
	if (pos_x > SNES_WIDTH - 1) pos_x = SNES_WIDTH - 1;
	if (pos_x < 0) pos_x = 0;
	if (pos_y > cursorHeight - 1) pos_y = cursorHeight - 1;
	if (pos_y < 0) pos_y = 0;
}

static uint32_t StickToVirtualButtons(float stickX, float stickY, float substickX, float substickY)
{
	const float sensitivity = (float)ANALOG_SENSITIVITY / 128.0f;
	uint32_t buttons = 0;

	if (stickY > sensitivity) buttons |= INPUT_BTN_UP;
	else if (stickY < -sensitivity) buttons |= INPUT_BTN_DOWN;
	if (stickX < -sensitivity) buttons |= INPUT_BTN_LEFT;
	else if (stickX > sensitivity) buttons |= INPUT_BTN_RIGHT;

	if (EmuSettings.mapAbxyRightStick)
	{
		if (substickY > sensitivity) buttons |= INPUT_BTN_X;
		else if (substickY < -sensitivity) buttons |= INPUT_BTN_B;
		if (substickX < -sensitivity) buttons |= INPUT_BTN_Y;
		else if (substickX > sensitivity) buttons |= INPUT_BTN_A;
	}

	return buttons;
}

/****************************************************************************
 * TouchFiring
 *
 * A tap on the touch screen fires the Super Scope and the Justifier (and clicks the Mouse), where it
 * landed. A tap is over in a frame, so the trigger is held for a few, as a button press would be.
 * Call once per frame, from controller 0's turn.
 ***************************************************************************/
static const int TOUCH_FIRE_FRAMES = 3;
static int touchFireFrames = 0;

static void UpdateTouchFiring()
{
	if (controller[0] && controller[0]->touch().tapped)
		touchFireFrames = TOUCH_FIRE_FRAMES;
	else if (touchFireFrames > 0)
		touchFireFrames--;
}

/****************************************************************************
 * decodepad
 *
 * Reads the changes (buttons pressed, etc) from a controller and reports
 * these changes to Snes9x
 ***************************************************************************/
static void decodepad (int emuChan, int places)
{
	// The hardware playing as this player, as a bit per profile on each channel. The pointer (and the stick that
	// stands in for it) is read from the first of those channels that is pointing, else the first of them
	uint32_t source[PlayerSeats::COUNT] = {};
	int chan = -1;
	bool pointing = false;
	for (int c = 0; c < PlayerSeats::COUNT; c++)
	{
		if (!controller[c]) continue;
		const InputPadData& data = controller[c]->getPadData();
		for (uint32_t hw = 0; hw < INPUT_HW_MAX; hw++)
			if (data.hw_connected[hw] && PlayerSeats::PlayerFor(c, hw == INPUT_HW_DRC, places) == emuChan)
				source[c] |= 1u << hw;
		if (!source[c]) continue;
		const bool points = data.validPointer || controller[c]->touch().active || controller[c]->touch().ended;
		if (chan < 0 || (points && !pointing))
			chan = c;
		pointing = pointing || points;
	}

	const int offsetPad = (emuChan + 1) << 4;
	if (chan < 0)
	{
		// nobody is this player: let go of whatever was last held
		for (int button = 0; button < 12; button++)
			S9xReportButton(offsetPad + button, false);
		// and of a gun or mouse of their own. With the mouse in port 2, the second one is Player 1's
		if (Settings.MouseMaster && emuChan < 2 && EmuSettings.controller != CTRL_MOUSE_PORT2)
			for (int button = 0; button < 2; button++)
				S9xReportButton(0x60 + (2 * emuChan) + button, false);
		if (Settings.JustifierMaster && emuChan < 2)
			for (int button = 0; button < 3; button++)
				S9xReportButton(0x70 + (3 * emuChan) + button, false);
		return;
	}
	const InputPadData& pad = controller[chan]->getPadData();
	int i, offset;

	//!Whether any of this player's hardware has the button its own mapping gives entry i of `type`
	auto held = [&source](int type, int button)
	{
		for (int c = 0; c < PlayerSeats::COUNT; c++)
			for (uint32_t hw = 0; source[c] && hw < INPUT_HW_MAX; hw++)
			{
				if (!(source[c] & (1u << hw))) continue;
				if (hw == INPUT_HW_WIIMOTE && (source[c] & (1u << INPUT_HW_NUNCHUK))) continue;
				if (MappingProfileButtons(controller[c]->getPadData().hw_buttons_h, hw) & btnmap[type][hw][button])
					return true;
			}
		return false;
	};

	// With the mouse in port 2, player 1 keeps the pad in port 1 and works the mouse too
	const bool soloMouse = Settings.MouseMaster && EmuSettings.controller == CTRL_MOUSE_PORT2 && emuChan == 0;
	// Without a pointer the left stick moves that mouse, so the pad is left the d-pad
	const bool stickIsMouse = soloMouse && !pad.validPointer &&
		!controller[chan]->touch().active && !controller[chan]->touch().ended;

	const bool touchFiring = touchFireFrames > 0 && emuChan == 0;

	/*** Report pressed buttons (gamepads) ***/
	// Each piece of hardware turns its own sticks into directions (and, optionally, ABXY), which are then
	// looked up in its own mapping. Using one merged stick for all of them would let, say, a Nunchuk stick
	// press whatever the Wiimote's mapping has on that direction.
	for (i = 0; i < 12; i++)
	{
		bool button_pressed = held(CTRL_PAD, i);
		for (int c = 0; c < PlayerSeats::COUNT && !button_pressed; c++)
		{
			for (uint32_t hw = 0; source[c] && hw < INPUT_HW_MAX; hw++)
			{
				if (!(source[c] & (1u << hw))) continue;
				const InputPadData& data = controller[c]->getPadData();
				const bool mouse = stickIsMouse && c == chan;
				if (StickToVirtualButtons(mouse ? 0.0f : data.hw_stickX[hw], mouse ? 0.0f : data.hw_stickY[hw],
					data.hw_substickX[hw], data.hw_substickY[hw]) & btnmap[CTRL_PAD][hw][i])
					button_pressed = true;
			}
		}
		S9xReportButton(offsetPad + i, button_pressed);
	}

	/*** Superscope ***/
	if (Settings.SuperScopeMaster && emuChan == 0) // report only once
	{
		offset = 0x50;
		for (i = 0; i < 6; i++)
		{
			bool button_pressed = held(CTRL_SCOPE, i);

			if (i == 0 && touchFiring) button_pressed = true; // Fire

			if (button_pressed)
			{
				if(i == 3 || i == 4) // turbo
				{
					if((i == 3 && scopeTurbo == 1) || (i == 4 && scopeTurbo == 0)) {
						S9xReportButton(offset + i, false);
					} else {
						scopeTurbo = 4-i;
						S9xReportButton(offset + i, true);
					}
				}
				else S9xReportButton(offset + i, true);
			}
			else S9xReportButton(offset + i, false);
		}
		offset = 0x80;
		UpdateCursorPosition(chan, cursor_x[0], cursor_y[0]);
		S9xReportPointer(offset, (uint16_t) cursor_x[0], (uint16_t) cursor_y[0]);
	}
	/*** Mouse ***/
	else if (Settings.MouseMaster && emuChan < 2 && (EmuSettings.controller != CTRL_MOUSE_PORT2 || soloMouse))
	{
		const int mouse = soloMouse ? 1 : emuChan; // the core's Mouse2 is the one in port 2
		offset = 0x60 + (2 * mouse);
		for (i = 0; i < 2; i++)
		{
			bool button_pressed = held(CTRL_MOUSE, i);
			if (i == 0 && touchFiring) button_pressed = true; // Left button
			S9xReportButton(offset + i, button_pressed);
		}
		offset = 0x81;
		UpdateCursorPosition(chan, cursor_x[1 + mouse], cursor_y[1 + mouse]);
		S9xReportPointer(offset + mouse, (uint16_t) cursor_x[1 + mouse], (uint16_t) cursor_y[1 + mouse]);
	}
	/*** Justifier ***/
	else if (Settings.JustifierMaster && emuChan < 2)
	{
		offset = 0x70 + (3 * emuChan);
		for (i = 0; i < 3; i++)
		{
			bool button_pressed = held(CTRL_JUST, i);
			if (i == 0 && touchFiring) button_pressed = true; // Trigger
			S9xReportButton(offset + i, button_pressed);
		}
		offset = 0x83;
		UpdateCursorPosition(chan, cursor_x[3 + emuChan], cursor_y[3 + emuChan]);
		S9xReportPointer(offset + emuChan, (uint16_t) cursor_x[3 + emuChan], (uint16_t) cursor_y[3 + emuChan]);
	}
}

//! Whether this controller has both stick clicks
static bool HasStickClicks(const InputPadData& pad)
{
#if defined(HW_RVL) || defined(HW_DOL)
	(void)pad;
	return false; // the GameCube / Wii input driver reports no stick clicks
#else
	return pad.hw_connected[INPUT_HW_WUPC] || pad.hw_connected[INPUT_HW_DRC] || pad.hw_connected[INPUT_HW_SWITCH_PRO] ||
		pad.hw_connected[INPUT_HW_SWITCH_JOYCONS] || pad.hw_connected[INPUT_HW_GAMEPAD];
#endif
}

//! Whether this controller has both ZL and ZR. A single Joy-Con does not
static bool HasZLAndZR(const InputPadData& pad)
{
	return pad.hw_connected[INPUT_HW_SWITCH_PRO] || pad.hw_connected[INPUT_HW_SWITCH_JOYCONS] ||
		pad.hw_connected[INPUT_HW_CLASSIC] || pad.hw_connected[INPUT_HW_WUPC] ||
		pad.hw_connected[INPUT_HW_DRC] || pad.hw_connected[INPUT_HW_GAMEPAD];
}

//! Whether this controller has both Plus and Minus (Start and Select)
static bool HasPlusAndMinus(const InputPadData& pad)
{
	return pad.hw_connected[INPUT_HW_WIIMOTE] || pad.hw_connected[INPUT_HW_CLASSIC] || HasStickClicks(pad) ||
		pad.hw_connected[INPUT_HW_WUPC] || pad.hw_connected[INPUT_HW_DRC];
}

bool isMenuRequested()
{
	for(int i=0; i<4; i++)
	{
		if (!controller[i]) continue;
		const InputPadData& pad = controller[i]->getPadData();

		bool rightStickLeft = (pad.substickX < -0.55f);
		bool homePressed = (pad.buttons_h & INPUT_BTN_HOME);

		// The keyboard can't make the gamepad combinations, so its menu keys work whatever the setting
		if (pad.hw_connected[INPUT_HW_KEYBOARD] &&
			(pad.hw_buttons_h[INPUT_HW_KEYBOARD] & (INPUT_BTN_ESCAPE | INPUT_BTN_HOME)))
			return true;

		bool lPlusRPlusStart = (pad.buttons_h & INPUT_TRIGGER_L) && (pad.buttons_h & INPUT_TRIGGER_R) && (pad.buttons_h & INPUT_BTN_PLUS);

		// A left Joy-Con on its own has Minus where the others have Plus
		const uint32_t leftJoyConMenu = INPUT_TRIGGER_L | INPUT_TRIGGER_R | INPUT_BTN_MINUS;
		if (pad.hw_connected[INPUT_HW_SWITCH_JOYCON_L] &&
			(pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_L] & leftJoyConMenu) == leftJoyConMenu)
			lPlusRPlusStart = true;
		bool oneTwoPlus = (pad.buttons_h & INPUT_BTN_1) && (pad.buttons_h & INPUT_BTN_2) && (pad.buttons_h & INPUT_BTN_PLUS);

		const uint32_t sticks = INPUT_THUMB_L | INPUT_THUMB_R;
		const uint32_t startSelect = INPUT_BTN_PLUS | INPUT_BTN_MINUS;
		const bool l3PlusR3 = (pad.buttons_h & sticks) == sticks;
		const bool plusMinus = (pad.buttons_h & startSelect) == startSelect;
		const uint32_t zTriggers = INPUT_TRIGGER_ZL | INPUT_TRIGGER_ZR;
		const bool zlPlusZr = (pad.buttons_h & zTriggers) == zTriggers;

		// A combination chosen on its own must not lock out a controller that can't make it
		int toggle = EmuSettings.gamepadMenuToggle;
		if ((toggle == GAMEPAD_MENU_TOGGLE_L3R3 && !HasStickClicks(pad)) ||
			(toggle == GAMEPAD_MENU_TOGGLE_PLUSMINUS && !HasPlusAndMinus(pad)) ||
			(toggle == GAMEPAD_MENU_TOGGLE_ZLZR && !HasZLAndZR(pad)))
			toggle = GAMEPAD_MENU_TOGGLE_DEFAULT;

		if (toggle == GAMEPAD_MENU_TOGGLE_HOME_RIGHTSTICK)
		{
			if (rightStickLeft || homePressed) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_LRSTART_12PLUS)
		{
			if (lPlusRPlusStart || oneTwoPlus) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_L3R3)
		{
			if (l3PlusR3) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_PLUSMINUS)
		{
			if (plusMinus) return true;
		}
		else if (toggle == GAMEPAD_MENU_TOGGLE_ZLZR)
		{
			if (zlPlusZr) return true;
		}
		else // All toggle options enabled (Plus+Minus and ZL+ZR are opt-in: games can use them)
		{
			if (rightStickLeft || homePressed || lPlusRPlusStart || oneTwoPlus || l3PlusR3) return true;
		}
	}
	return false;
}

static bool IsTurboPressedOn(const InputPadData& pad)
{
	switch(EmuSettings.turboModeButton)
	{
		case TURBO_BUTTON_RSTICK:
			if (pad.substickX > 0.55f)
				return true;
			// A single Joy-Con has no right stick: its stick click stands in
			return (pad.hw_connected[INPUT_HW_SWITCH_JOYCON_L] && (pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_L] & INPUT_THUMB_L)) ||
				(pad.hw_connected[INPUT_HW_SWITCH_JOYCON_R] && (pad.hw_buttons_h[INPUT_HW_SWITCH_JOYCON_R] & INPUT_THUMB_L));
		case TURBO_BUTTON_A:
			return (pad.buttons_h & INPUT_BTN_A);
		case TURBO_BUTTON_B:
			return (pad.buttons_h & INPUT_BTN_B);
		case TURBO_BUTTON_X:
			return (pad.buttons_h & INPUT_BTN_X);
		case TURBO_BUTTON_Y:
			return (pad.buttons_h & INPUT_BTN_Y);
		case TURBO_BUTTON_L:
			return (pad.buttons_h & INPUT_TRIGGER_L);
		case TURBO_BUTTON_R:
			return (pad.buttons_h & INPUT_TRIGGER_R);
		case TURBO_BUTTON_ZL:
			return (pad.buttons_h & INPUT_TRIGGER_ZL);
		case TURBO_BUTTON_ZR:
			return (pad.buttons_h & INPUT_TRIGGER_ZR);
		case TURBO_BUTTON_Z: // GC Z (reported as ZR by the generic mapping)
			return (pad.buttons_h & INPUT_TRIGGER_ZR);
		case TURBO_BUTTON_C: // Nunchuk C (reported as L by the generic mapping)
			return (pad.buttons_h & INPUT_TRIGGER_L);
		case TURBO_BUTTON_1:
			return (pad.buttons_h & INPUT_BTN_1);
		case TURBO_BUTTON_2:
			return (pad.buttons_h & INPUT_BTN_2);
		case TURBO_BUTTON_PLUS:
			return (pad.buttons_h & INPUT_BTN_PLUS);
		case TURBO_BUTTON_MINUS:
			return (pad.buttons_h & INPUT_BTN_MINUS);
		case TURBO_BUTTON_L3:
			return (pad.buttons_h & INPUT_THUMB_L);
		case TURBO_BUTTON_R3:
			return (pad.buttons_h & INPUT_THUMB_R);
		default:
			return false;
	}
}

bool IsTurboModeInputPressed()
{
	const int places = GameProfile_PlayersSetup().places;
	for (int c = 0; c < PlayerSeats::COUNT; c++)
	{
		if (!controller[c]) continue;
		const InputPadData& pad = controller[c]->getPadData();
		if (PlayerSeats::PlayerFor(c, false, places) == 0)
		{
			if (IsTurboPressedOn(pad)) return true;
		}
		else if (pad.hw_connected[INPUT_HW_DRC])
		{
			// the GamePad is still Player 1 when the controller beside it is not
			InputPadData drc;
			drc.buttons_h = pad.hw_buttons_h[INPUT_HW_DRC];
			drc.substickX = pad.hw_substickX[INPUT_HW_DRC];
			if (IsTurboPressedOn(drc)) return true;
		}
	}
	return false;
}

static bool buttonsReported = false;

void ClearButtonsReported () {
	buttonsReported = false;
}

/****************************************************************************
 * ReportButtons
 *
 * Called on each rendered frame
 * Our way of putting controller input into Snes9x
 ***************************************************************************/
void ReportButtons ()
{
	if(buttonsReported)
		return;

	buttonsReported = true;

	int i;

	platform->getInput()->update();

	if (EmuSettings.turboModeEnabled)
	{
		Settings.TurboMode = IsTurboModeInputPressed();
	}
	
	if(Settings.TurboMode) {
		Settings.SoundSync = false;
	}
	else {
		Settings.SoundSync = true;
	}

	/* Check for menu:
	 * CStick left
	 * OR "L+R+START" (eg. Homebrew/Adapted SNES controllers)
	 * OR "Home" on the wiimote or classic controller
	 * OR Left on classic right analog stick
	 */
	if(isMenuRequested())
	{
		appRequest = AppRequest::MENU;
		return;
	}

	int numControllers = (Settings.MultiPlayer5Master == true ? 4 : 2);

	UpdateTouchFiring();

	const int places = GameProfile_PlayersSetup().places;
	for (i = 0; i < 4; i++) {
		if(i < numControllers) {
			decodepad (i, places);
		}
		else {
			for (int button = 0; button < 12; button++)
				S9xReportButton(((i + 1) << 4) + button, false);
		}
	}
}

void SetControllers()
{
	if (Settings.MultiPlayer5Master == true)
	{
		S9xSetController (0, CTL_JOYPAD, 0, 0, 0, 0);
		S9xSetController (1, CTL_MP5, 1, 2, 3, -1);
	}
	else if (Settings.SuperScopeMaster == true)
	{
		S9xSetController (0, CTL_JOYPAD, 0, 0, 0, 0);
		S9xSetController (1, CTL_SUPERSCOPE, 0, 0, 0, 0);
	}
	else if (Settings.MouseMaster == true)
	{
		if (EmuSettings.controller == CTRL_MOUSE)
		{
			S9xSetController (0, CTL_MOUSE, 0, 0, 0, 0);
			S9xSetController (1, CTL_JOYPAD, 1, 0, 0, 0);
		}
		else if (EmuSettings.controller == CTRL_MOUSE_PORT2)
		{
			S9xSetController (0, CTL_JOYPAD, 0, 0, 0, 0);
			S9xSetController (1, CTL_MOUSE, 1, 0, 0, 0);
		}
		else if (EmuSettings.controller == CTRL_MOUSE_BOTH_PORTS)
		{
			S9xSetController (0, CTL_MOUSE, 0, 0, 0, 0);
			S9xSetController (1, CTL_MOUSE, 1, 0, 0, 0);
		}	
	}
	else if (Settings.JustifierMaster == true)
	{
		S9xSetController (0, CTL_JOYPAD, 0, 0, 0, 0);
		S9xSetController(1, CTL_JUSTIFIER, 1, 0, 0, 0);
	}
	else
	{
		// Plugin 2 Joypads by default
		S9xSetController (0, CTL_JOYPAD, 0, 0, 0, 0);
		S9xSetController (1, CTL_JOYPAD, 1, 0, 0, 0);
	}
}

/****************************************************************************
 * Set the default mapping
 ***************************************************************************/
void SetDefaultButtonMap ()
{
	int maxcode = 0x10;
	s9xcommand_t cmd;

	/*** Joypad 1 ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 A");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 B");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 X");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Y");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 R");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Start");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Select");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Up");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Down");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Left");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad1 Right");

	maxcode = 0x20;
	/*** Joypad 2 ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 A");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 B");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 X");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Y");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 R");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Start");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Select");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Up");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Down");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Left");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad2 Right");

	maxcode = 0x30;
	/*** Joypad 3 ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 A");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 B");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 X");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Y");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 R");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Start");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Select");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Up");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Down");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Left");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad3 Right");

	maxcode = 0x40;
	/*** Joypad 4 ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 A");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 B");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 X");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Y");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 R");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Start");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Select");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Up");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Down");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Left");
	ASSIGN_BUTTON_FALSE (maxcode++, "Joypad4 Right");

	maxcode = 0x50;
	/*** Superscope ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope Fire");
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope AimOffscreen");
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope Cursor");
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope ToggleTurbo");
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope ToggleTurbo");
	ASSIGN_BUTTON_FALSE (maxcode++, "Superscope Pause");

	maxcode = 0x60;
	/*** Mouse ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Mouse1 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Mouse1 R");
	ASSIGN_BUTTON_FALSE (maxcode++, "Mouse2 L");
	ASSIGN_BUTTON_FALSE (maxcode++, "Mouse2 R");

	maxcode = 0x70;
	/*** Justifier ***/
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier1 Trigger");
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier1 AimOffscreen");
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier1 Start");
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier2 Trigger");
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier2 AimOffscreen");
	ASSIGN_BUTTON_FALSE (maxcode++, "Justifier2 Start");

	maxcode = 0x80;
	S9xMapPointer(maxcode++, S9xGetCommandT("Pointer Superscope"), false);
	S9xMapPointer(maxcode++, S9xGetCommandT("Pointer Mouse1"), false);
	S9xMapPointer(maxcode++, S9xGetCommandT("Pointer Mouse2"), false);
	S9xMapPointer(maxcode++, S9xGetCommandT("Pointer Justifier1"), false);
	S9xMapPointer(maxcode++, S9xGetCommandT("Pointer Justifier2"), false);

	maxcode = 0x90;
	//ASSIGN_BUTTON_FALSE (maxcode++, "Screenshot");

	SetControllers();
}

const char* GetUSBControllerInfo()
{
    return platform->getInput()->getUsbControllerInfo();
}
