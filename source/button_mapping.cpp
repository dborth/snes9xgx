/****************************************************************************
 * Snes9x GX
 *
 * michniewski August 2008
 * Daryl Borth 2008-2026
 *
 * button_mapping.cpp
 *
 * Controller button mapping
 ***************************************************************************/

#include "drivers/InputData.h"
#include "button_mapping.h"

/****************************************************************************
 * Controller Button Descriptions:
 * used for identifying which buttons have been pressed when configuring
 * and for displaying the name of said button
 ***************************************************************************/

CtrlrMap ctrlr_def[INPUT_HW_MAX] = {
// Gamecube controller btn def
{
	INPUT_HW_GAMECUBE,
	12,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "START"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_TRIGGER_ZR, "Z"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// Wiimote btn def
{
	INPUT_HW_WIIMOTE,
	11,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_1, "1"},
		{INPUT_BTN_2, "2"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_BTN_HOME, "HOME"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// Nunchuk btn def
{
	INPUT_HW_NUNCHUK,
	13,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_1, "1"},
		{INPUT_BTN_2, "2"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_BTN_HOME, "HOME"},
		{INPUT_TRIGGER_ZL, "Z"},
		{INPUT_TRIGGER_L, "C"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// Classic btn def
{
	INPUT_HW_CLASSIC,
	15,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_BTN_HOME, "HOME"},
		{INPUT_TRIGGER_L, "L TRIG"},
		{INPUT_TRIGGER_R, "R TRIG"},
		{INPUT_TRIGGER_ZL, "ZL"},
		{INPUT_TRIGGER_ZR, "ZR"}
	}
},
// Wii U Pro controller
{
	INPUT_HW_WUPC,
	15,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_BTN_HOME, "HOME"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_TRIGGER_ZL, "ZL"},
		{INPUT_TRIGGER_ZR, "ZR"}
	}
},
// Wii U Gamepad btn def
{
	INPUT_HW_DRC,
	15,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_BTN_HOME, "HOME"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_TRIGGER_ZL, "ZL"},
		{INPUT_TRIGGER_ZR, "ZR"}
	}
},
// DualShock 4 btn def
{
	INPUT_HW_DS4,
	15,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "CIRCLE"},
		{INPUT_BTN_B, "CROSS"},
		{INPUT_BTN_X, "TRIANGLE"},
		{INPUT_BTN_Y, "SQUARE"},
		{INPUT_BTN_PLUS, "OPTIONS"},
		{INPUT_BTN_MINUS, "SHARE"},
		{INPUT_BTN_HOME, "PS"},
		{INPUT_TRIGGER_L, "L1"},
		{INPUT_TRIGGER_R, "R1"},
		{INPUT_TRIGGER_ZL, "L2"},
		{INPUT_TRIGGER_ZR, "R2"}
	}
},
// Xbox 360 btn def
{
	INPUT_HW_XBOX360,
	14,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "B"},
		{INPUT_BTN_B, "A"},
		{INPUT_BTN_X, "Y"},
		{INPUT_BTN_Y, "X"},
		{INPUT_BTN_PLUS, "START"},
		{INPUT_BTN_MINUS, "BACK"},
		{INPUT_TRIGGER_L, "LB"},
		{INPUT_TRIGGER_R, "RB"},
		{INPUT_TRIGGER_ZL, "LT"},
		{INPUT_TRIGGER_ZR, "RT"},
		{INPUT_BTN_NONE, ""}
	}
},
// Generic USB btn def (Retrode, Hornet, Mayflash): SNES-style pads
{
	INPUT_HW_GENERIC_USB,
	12,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "START"},
		{INPUT_BTN_MINUS, "SELECT"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// USB mouse btn def
{
	INPUT_HW_USBMOUSE,
	3,
	{
		{INPUT_BTN_A, "LEFT"},
		{INPUT_BTN_B, "RIGHT"},
		{INPUT_BTN_X, "MIDDLE"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// Switch Pro controller, and a pair of Joy-Cons (the same buttons: the console has no HOME to give the app)
{
	INPUT_HW_SWITCH_PRO,
	14,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_TRIGGER_ZL, "ZL"},
		{INPUT_TRIGGER_ZR, "ZR"},
		{INPUT_BTN_NONE, ""}
	}
},
{
	INPUT_HW_SWITCH_JOYCONS,
	14,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_TRIGGER_L, "L"},
		{INPUT_TRIGGER_R, "R"},
		{INPUT_TRIGGER_ZL, "ZL"},
		{INPUT_TRIGGER_ZR, "ZR"},
		{INPUT_BTN_NONE, ""}
	}
},
// A single left Joy-Con, held sideways: the four buttons are named by where they are then
{
	INPUT_HW_SWITCH_JOYCON_L,
	11,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_MINUS, "MINUS"},
		{INPUT_TRIGGER_L, "SL"},
		{INPUT_TRIGGER_R, "SR"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// A single right Joy-Con, held sideways: the four buttons are named by where they are then
{
	INPUT_HW_SWITCH_JOYCON_R,
	11,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "PLUS"},
		{INPUT_TRIGGER_L, "SL"},
		{INPUT_TRIGGER_R, "SR"},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""},
		{INPUT_BTN_NONE, ""}
	}
},
// Any SDL gamepad (Linux): Xbox-style names, since SDL reports every pad in that layout. The buttons are
// named by where they are: A is the bottom one, B the right one, X the left, Y the top
{
	INPUT_HW_GAMEPAD,
	14,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "A"},
		{INPUT_BTN_B, "B"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "START"},
		{INPUT_BTN_MINUS, "BACK"},
		{INPUT_TRIGGER_L, "LB"},
		{INPUT_TRIGGER_R, "RB"},
		{INPUT_TRIGGER_ZL, "LT"},
		{INPUT_TRIGGER_ZR, "RT"},
		{INPUT_BTN_NONE, ""}
	}
},
// Keyboard (Linux): named by the key
{
	INPUT_HW_KEYBOARD,
	14,
	{
		{INPUT_BTN_DOWN, "DOWN"},
		{INPUT_BTN_UP, "UP"},
		{INPUT_BTN_LEFT, "LEFT"},
		{INPUT_BTN_RIGHT, "RIGHT"},
		{INPUT_BTN_A, "ENTER"},
		{INPUT_BTN_B, "ESC"},
		{INPUT_BTN_X, "X"},
		{INPUT_BTN_Y, "Y"},
		{INPUT_BTN_PLUS, "TAB"},
		{INPUT_BTN_MINUS, "SHIFT"},
		{INPUT_TRIGGER_L, "Q"},
		{INPUT_TRIGGER_R, "E"},
		{INPUT_TRIGGER_ZL, "Z"},
		{INPUT_TRIGGER_ZR, "C"},
		{INPUT_BTN_NONE, ""}
	}
}
};
