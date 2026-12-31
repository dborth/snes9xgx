/****************************************************************************
 * Snes9x GX
 *
 * Daryl Borth 2008-2026
 *
 * menu.cpp
 *
 * Menu flow routines - handles all menu logic
 ***************************************************************************/

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <new>

#ifdef HW_RVL
#include <ogc/ios.h>
#endif

#include "snes9xgx.h"
#include "memmanager.h"
#include "video.h"
#include "bundle.h"
#include "filebrowser.h"
#include "favorites.h"
#include "utils/decompress.h"
#include "fileop.h"
#include "sram.h"
#include "savemode.h"
#include "freeze.h"
#include "preferences.h"
#include "button_mapping.h"
#include "input.h"
#include "menu.h"
#include "drivers/InputController.h"
#include "mappingui.h"
#include "menupopover.h"
#include "modetabs.h"
#include "listcontrols.h"
#include "controllerpicker.h"
#include "filelist.h"
#include "libgui/Gui.h"
#include "widgets/GuiWidgets.h"
#include "coverflow/CoverFlowConfig.h"
#include "menuart.h"
#include "controllerstatus.h"
#include "playerspanel.h"
#include "gameprofile.h"
#include "utils/pngcodec.h"
#include "drivers/Time.h"
#include "drivers/Thread.h"
#include "drivers/Mutex.h"
#include "drivers/Cond.h"
#include "drivers/safestr.h"

#ifdef HW_RVL
#include "drivers/ogc/wii/WiiPlatform.h"
#elif HW_DOL
#include "drivers/ogc/gamecube/GameCubePlatform.h"
#endif

#if defined(HW_RVL) || defined(HW_DOL)
#include "drivers/ogc/videofilters.h"
#endif

#ifdef __SWITCH__
#include "drivers/nx/NxUpscaleFilters.h"
#endif
#ifdef __linux__
#include "drivers/sdl/SdlUpscaleFilters.h"
#endif
#ifdef __WIIU__
#include "drivers/wut/WutInputDriver.h"
#include "drivers/wut/WutUpscaleFilters.h"
#endif

#include "snes9x/port.h"
#include "snes9x/snes9x.h"
#include "snes9x/fxemu.h"
#include "snes9x/memmap.h"
#include "snes9x/apu/apu.h"
#include "snes9x/cheats.h"

extern SCheatData Cheat;
extern void ToggleCheat(uint32);

#define THREAD_SLEEP 100

// Button that toggles "favorite" in the game list.
#define FAVORITE_TOGGLE_BUTTON INPUT_BTN_PLUS

// EmuSettings.browserView (BROWSERVIEW_*) and the widget's GameBrowserView are cast to each other below
static_assert((int)GameBrowserView::List == BROWSERVIEW_LIST && (int)GameBrowserView::CoverFlow == BROWSERVIEW_COVERFLOW &&
	(int)GameBrowserView::Grid == BROWSERVIEW_GRID && BROWSERVIEW_LENGTH == 3, "GameBrowserView and BROWSERVIEW_* must line up");

// The other buttons of the game list - the ones that step through its modes (Browse | Favorites | Recent) and
// its views (rows, Cover Flow, Grid) - differ by controller, and so do the tips that show them. They are
// all in listcontrols.h: read with ListActionPressed(), drawn from ListControls. The three icons at the top
// right of the list's card, and the tabs, can always be clicked.

static GuiImageData * pointer[4];
static GuiImage cursorImg[4];

static GuiTrigger * trigA = nullptr;
static void * gameScreenTexture = nullptr;
static GuiElement * gameScreenImg = nullptr; // blurred game screenshot, or the plain page background
static GuiSound * bgMusic = nullptr;
static GuiSound * enterSound = nullptr;
static GuiSound * exitSound = nullptr;
static GuiText * settingText = nullptr;
static GuiText * settingText2 = nullptr;
static int lastMenu = MENU_NONE;
static int previousMenu = MENU_NONE; // the page that ran just before the current one (MENU_NONE: the game)

static int currentLanguage = -1;

uint8_t * bg_music;
uint32_t bg_music_size;

struct Menu;
static Menu * menu = nullptr;

static volatile int showProgress = 0;

// ProgressSync().idleCond signals when the overlay has been fully torn
// down; ProgressSync().workCond is unused - see ThreadSync in drivers/Thread.h.
static ThreadSync & ProgressSync() { static ThreadSync s; return s; }
static bool progIdle = true; // protected by ProgressSync().mutex - true when no overlay is showing/pending

static char progressTitle[101];
static char progressMsg[201];
static int progressDone = 0;
static int progressTotal = 0;
static void (*progressCancelFn)(void) = nullptr; // protected by ProgressSync().mutex - non-null means the overlay offers a Cancel button

static ThreadId mainThreadId;

static bool IsMainThread()
{
	return ThreadId::current() == mainThreadId;
}

// PromptSync().idleCond signals main -> background: result is ready;
// PromptSync().workCond is unused.
static ThreadSync & PromptSync() { static ThreadSync s; return s; }
static bool promptPending      = false; // protected by PromptSync().mutex
static bool promptResultReady  = false; // protected by PromptSync().mutex
static int     promptResult       = 0;
static const char * promptPendingTitle;
static const char * promptPendingMsg;
static const char * promptPendingBtn1;
static const char * promptPendingBtn2;

/****************************************************************************
 * InitGUIThreads
 *
 * Startup GUI threads
 ***************************************************************************/
void
InitGUIThreads()
{
	mainThreadId = ThreadId::current();

	// Force ProgressSync()/PromptSync()'s function-local statics to
	// construct now rather than on first use from a background thread.
	ProgressSync();
	PromptSync();
}

/****************************************************************************
 * UpdateProgressOverlay
 *
 * Reflects the current progress/action state into the GUI
 ***************************************************************************/
struct ProgressOverlayState {
	GuiWindow progressWindow;
	MenuDialogShape dialogBoxImg;
	MenuProgressBar progressBar;
	MenuSpinner spinner;
	GuiText titleTxt;
	GuiText msgTxt;
	MenuButtonShape cancelImg;
	GuiText cancelTxt;
	GuiButton cancelBtn;
	GuiTrigger cancelTrigB;

	bool cancelShown;
	bool overlayShown;
	bool waitingToShow;
	Ticks pendingStart;
	STATE oldState;
	float angle;
	uint32_t count;

	ProgressOverlayState() :
		progressWindow(448, 288),
		dialogBoxImg(MENU_DIALOG_W, MENU_DIALOG_H, MENU_DIALOG_HEADER_H),
		titleTxt(nullptr, 26, (PixelColor){255, 255, 255, 255}),
		msgTxt(nullptr, 26, (PixelColor){0, 0, 0, 255}),
		cancelImg(MenuButtonShape::NORMAL),
		cancelTxt("Cancel", 22, (PixelColor){0, 0, 0, 255}),
		cancelBtn(MENU_BTN_NORMAL_W, MENU_BTN_NORMAL_H),
		cancelShown(false),
		overlayShown(false), waitingToShow(false), pendingStart(0),
		oldState(STATE::DEFAULT), angle(0), count(0)
	{
		progressWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		progressWindow.setPosition(0, -10);
		progressWindow.append(&dialogBoxImg);

		titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
		titleTxt.setPosition(0, MENU_DIALOG_TITLE_Y);
		progressWindow.append(&titleTxt);

		msgTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
		msgTxt.setPosition(0, 80);
		progressWindow.append(&msgTxt);

		progressBar.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
		progressBar.setPosition((MENU_DIALOG_W - MENU_PROGRESS_W) / 2, 40);

		spinner.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		spinner.setPosition(0, 40);

		cancelBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
		cancelBtn.setPosition(0, -25);
		cancelBtn.setLabel(&cancelTxt);
		cancelBtn.setImage(&cancelImg);
		cancelTrigB.setSecondaryTrigger();
	}

	void update();
};

struct Menu {
	GuiWindow mainWindow;

	MenuBarShape bgTopImg;
	MenuBarShape bgBottomImg;
	GuiImageData logo;
	GuiImage logoImg;
	GuiImageData logoOver;
	GuiImage logoImgOver;
	GuiText logoTxt;
	GuiButton btnLogo;

	ProgressOverlayState progressOverlayState;

	Menu() :
		mainWindow(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight()),
		bgTopImg(MenuBarShape::TOP),
		bgBottomImg(MenuBarShape::BOTTOM),
		logo(logo_png), logoImg(&logo),
		logoOver(logo_over_png), logoImgOver(&logoOver),
		logoTxt(APPVERSION, 18, (PixelColor){255, 255, 255, 255}),
		btnLogo(logoImg.getWidth(), logoImg.getHeight())
	{
		logoTxt.setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP); // just above the art's last letters, ending where they do
		logoTxt.setPosition(1 - MENU_LOGO_INSET, platform->getConfig().assetScale > 1.0f ? MENU_VERSION_Y_HD : MENU_VERSION_Y_SD);

		btnLogo.setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
		btnLogo.setPosition(-MENU_LOGO_RIGHT, listLogoY());
		btnLogo.setImage(&logoImg);
		btnLogo.setImageOver(&logoImgOver);
		btnLogo.setLabel(&logoTxt);
		btnLogo.setTrigger(trigA);

		mainWindow.append(gameScreenImg);
		mainWindow.append(&bgTopImg);
		mainWindow.append(&bgBottomImg);
		mainWindow.append(&btnLogo);
	}

	// The logo's art ends MENU_LOGO_INSET inside its image, in both sets: it is placed so that the art ends level
	// with what shares its line. In HD the top has to stay a multiple of 4 (9 pixels at 1080p) to be drawn pixel
	// for pixel, which the image heights and these two lines do.

	//!Main menu pages: level with the bottom of the game list's Browse / Favorites / Recent bar
	int listLogoY() { return MENU_GAMELIST_TABS_Y + MODE_TABS_H + MENU_LOGO_INSET - logoImg.getHeight(); }

	//!Game menu pages, from the bottom edge (ALIGN_V::BOTTOM): level with the bottom of the Main Menu button's face
	int gameLogoOffsetY() { return MENU_SETTINGS_BTN_Y - MENU_BTN_OUTLINE + MENU_LOGO_INSET; }
};

void ProgressOverlayState::update() {
	if(!menu) return;

	ProgressSync().mutex.lock();
	int progress = showProgress;
	int done = progressDone;
	int total = progressTotal;
	void (*cancelFn)(void) = progressCancelFn;
	char title[101]; snprintf(title, sizeof(title), "%s", progressTitle);
	char msg[201]; snprintf(msg, sizeof(msg), "%s", progressMsg);
	ProgressSync().mutex.unlock();

	if(!progress)
	{
		waitingToShow = false;

		if(overlayShown)
		{
			menu->mainWindow.remove(&progressWindow);
			menu->mainWindow.setState(oldState);
			overlayShown = false;
			cancelShown = false;
		}

		ProgressSync().mutex.lock();
		if(!progIdle)
		{
			progIdle = true;
			ProgressSync().idleCond.signal();
		}
		ProgressSync().mutex.unlock();
	}
	else if(!overlayShown)
	{
		if(!waitingToShow)
		{
			waitingToShow = true;
			pendingStart = SystemTime::now();
		}
		else if(SystemTime::diffMillisecs(pendingStart, SystemTime::now()) >= 400)
		{
			titleTxt.setText(title);
			msgTxt.setText(msg);

			progressWindow.remove(&progressBar);
			progressWindow.remove(&spinner);
			progressWindow.remove(&cancelBtn);
			spinner.setPosition(0, 40);

			if(progress == 1)
			{
				progressBar.setProgress(0);
				progressWindow.append(&progressBar);
			}
			else
			{
				progressWindow.append(&spinner);

				if(cancelFn)
				{
					// Move the throbber up so the button fits below
					spinner.setPosition(0, 15);
					cancelBtn.setTrigger(0, trigA);
					cancelBtn.setTrigger(1, &cancelTrigB);
					cancelBtn.setState(STATE::SELECTED);
					progressWindow.append(&cancelBtn);
					cancelShown = true;
				}
			}

			oldState = menu->mainWindow.getState();
			menu->mainWindow.setState(STATE::DISABLED);
			menu->mainWindow.append(&progressWindow);
			menu->mainWindow.changeFocus(&progressWindow);

			overlayShown = true;
			waitingToShow = false;
			angle = 0;
			count = 0;
		}
	}

	if(overlayShown)
	{
		if(progress == 1 && total > 0)
		{
			progressBar.setProgress((int)(100*done/total));
		}
		else if(progress == 2)
		{
			if(count % 5 == 0)
			{
				angle += 45.0f;
				if(angle >= 360.0f)
					angle = 0;
				spinner.setPhase((int)(angle / 45.0f));
			}
			++count;
		}

		if(cancelShown && cancelBtn.getState() == STATE::CLICKED)
		{
			cancelBtn.resetState();
			progressWindow.remove(&cancelBtn);
			cancelShown = false;
			msgTxt.setText("Cancelling...");

			if(cancelFn)
				cancelFn();
		}
	}
}

// Held while a task runs on the worker thread: nothing on the page reacts to input, but the page is not dimmed
static int guiInputBlocked = 0;

struct GuiInputBlock
{
	GuiInputBlock() { guiInputBlocked++; }
	~GuiInputBlock() { guiInputBlocked--; }
	GuiInputBlock(const GuiInputBlock &) = delete;
	GuiInputBlock & operator=(const GuiInputBlock &) = delete;
};

static void ProcessInputData() {
	platform->getInput()->update();

	// the progress overlay, once it is up, is the one thing that still reacts (its Cancel button)
	if(guiInputBlocked > 0 && !menu->progressOverlayState.overlayShown)
		return;

	for(int i = 3; i >= 0; i--)
		menu->mainWindow.update(controller[i]);
}

static void DrawGui() {
	menu->mainWindow.draw();

	for(int i = 3; i >= 0; i--)
	{
		const InputPadData & pad = controller[i]->getPadData();

		if(pad.validPointer && !pad.isTouch) {
			// The art is cropped to the hand: the point, which it also turns about, is a fifth of its width left of
			// its centre and 5/14 of its height above
			const float angle = pad.cursor_angle * 0.0174532925f;
			const float offsetX = cursorImg[i].getWidth() * 0.2f;
			const float offsetY = cursorImg[i].getHeight() * (5.0f / 14.0f);
			const float centreX = pad.cursor_x + offsetX * cosf(angle) - offsetY * sinf(angle);
			const float centreY = pad.cursor_y + offsetX * sinf(angle) + offsetY * cosf(angle);
			cursorImg[i].setPosition(lroundf(centreX) - cursorImg[i].getWidth() / 2, lroundf(centreY) - cursorImg[i].getHeight() / 2);
			cursorImg[i].setAngle(pad.cursor_angle);
			cursorImg[i].draw();
		}
	}

	platform->getVideo()->renderMenu();
}

/****************************************************************************
 * CreditsWindow
 * Display credits, legal copyright and licence
 *
 * THIS MUST NOT BE REMOVED OR DISABLED IN ANY DERIVATIVE WORK
 ***************************************************************************/

static bool UpdateGui();

static void CreditsWindow()
{
	const MenuPalette& pal = MenuPaletteCurrent();

	// everything in the window; declared before it, so it outlives it
	std::vector<std::unique_ptr<GuiElement>> items;

	GuiWindow creditsWindowBox(MENU_CREDITS_W, MENU_CREDITS_H);
	creditsWindowBox.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

	MenuDialogShape creditsBoxImg(MENU_CREDITS_W, MENU_CREDITS_H, MENU_CREDITS_HEADER_H);
	creditsWindowBox.append(&creditsBoxImg);

	auto add = [&](GuiElement * e) {
		items.emplace_back(e);
		creditsWindowBox.append(e);
	};
	auto shape = [&](int x, int y, int w, int h) -> GuiShape * {
		GuiShape * s = new GuiShape(w, h);
		s->setPosition(x, y);
		add(s);
		return s;
	};
	// x is the left edge, right edge or centre of the text, as `justify` says
	auto makeText = [](const char * str, int size, PixelColor color, int x, int y, uint16_t justify) -> GuiText * {
		GuiText * t = new GuiText(str, size, color);
		t->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		t->setStyle(justify | GUI_TEXT_ALIGN_TOP);	// after setAlignment(), which replaces the style
		t->setMaxWidth(0);
		t->setPosition(x, y);
		return t;
	};
	auto text = [&](const char * str, int size, PixelColor color, int x, int y, uint16_t justify) -> GuiText * {
		GuiText * t = makeText(str, size, color, x, y, justify);
		add(t);
		return t;
	};

	// the title sits on the dialog's chrome band, so it is white; the credits start below the band
	GuiText * title = new GuiText("Credits", 30, (PixelColor){255, 255, 255, 255});
	title->setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	title->setPosition(0, MENU_CREDITS_TITLE_Y);
	add(title);

	// the pill is sized to the (translated) address, and drawn under it
	GuiText * site = makeText("Official Site: https://github.com/dborth/snes9xgx", 16, pal.accentDark,
		MENU_CREDITS_W / 2, MENU_CREDITS_SITE_Y + 8, GUI_TEXT_JUSTIFY_CENTER);
	const int pillW = std::min(site->getTextWidth() + 36, MENU_CREDITS_W - 2 * MENU_CREDITS_SIDE);
	GuiShape * pill = shape((MENU_CREDITS_W - pillW) / 2, MENU_CREDITS_SITE_Y, pillW, MENU_CREDITS_SITE_H);
	pill->setCapsule();
	pill->setPaint(MenuCreditsSitePaint());
	add(site);

	int y = MENU_CREDITS_ROWS_Y;

	// a role (nullptr to carry on the one above) and who filled it
	auto row = [&](const char * role, const char * name) {
		if(role)
		{
			y += MENU_CREDITS_ENTRY_GAP;
			GuiText * t = text(role, 16, pal.textMuted, MENU_CREDITS_ROLE_R, y + 1, GUI_TEXT_JUSTIFY_RIGHT);
			t->setMaxWidth(MENU_CREDITS_ROLE_R - MENU_CREDITS_SIDE / 2);
		}
		GuiText * t = text(name, 17, pal.text, MENU_CREDITS_NAME_X, y, GUI_TEXT_JUSTIFY_LEFT);
		t->setMaxWidth(MENU_CREDITS_W - MENU_CREDITS_NAME_X - MENU_CREDITS_SIDE / 2);
		y += MENU_CREDITS_ROW_H;
	};
	// a hairline between groups
	auto rule = [&]() {
		y += 7;
		shape(3 * MENU_CREDITS_SIDE, y, MENU_CREDITS_W - 6 * MENU_CREDITS_SIDE, 1)->setPaint(GuiPaint().color(pal.outline));
		y += 4;
	};

	row("Coding & menu design", "Tantric");
	row("Additional improvements", "Zopenko, michniewski");
	row(nullptr, "InfiniteBlue, others");
	row("Menu sound", "Peter de Man");
	rule();
	row("Snes9x GX GameCube", "SoftDev, crunchy2,");
	row(nullptr, "eke-eke, others");
	row("Snes9x", "Snes9x Team");
	row("libogc / devkitPPC", "shagkur & WinterMute");

	// footer band, inside the card's outline and rounded with it
	GuiShape * footer = shape(2, MENU_CREDITS_FOOTER_Y, MENU_CREDITS_W - 4, MENU_CREDITS_H - MENU_CREDITS_FOOTER_Y - 2);
	footer->setCorners(GuiCorners(0.0f, 0.0f, MENU_DIALOG_RADIUS - 2.0f, MENU_DIALOG_RADIUS - 2.0f));
	footer->setPaint(MenuCreditsFooterPaint());
	shape(2, MENU_CREDITS_FOOTER_Y, MENU_CREDITS_W - 4, 1)->setPaint(GuiPaint().color(pal.outline));

	char controllerInfo[128] = { 0 };
	snprintf(controllerInfo, sizeof(controllerInfo), "%s", GetUSBControllerInfo());
	if(controllerInfo[0])
		text(controllerInfo, 13, pal.textMuted, MENU_CREDITS_W / 2, MENU_CREDITS_FOOTER_Y + 7, GUI_TEXT_JUSTIFY_CENTER);

	text(nullptr, 13, pal.text, MENU_CREDITS_SIDE, MENU_CREDITS_FOOTER_Y + 26, GUI_TEXT_JUSTIFY_LEFT)
		->setRawText(platform->getConsoleDetails());
	text(nullptr, 13, pal.text, MENU_CREDITS_W - MENU_CREDITS_SIDE, MENU_CREDITS_FOOTER_Y + 26, GUI_TEXT_JUSTIFY_RIGHT)
		->setRawText(platform->getMemoryFreeInfo());

	text("Snes9x - Copyright (c) Snes9x Team 1996 - 2023", 12, pal.textMuted, MENU_CREDITS_W / 2, MENU_CREDITS_H - 48, GUI_TEXT_JUSTIFY_CENTER);
	text("This software is open source and may be copied, distributed, or modified ", 12, pal.textMuted, MENU_CREDITS_W / 2, MENU_CREDITS_H - 34, GUI_TEXT_JUSTIFY_CENTER);
	text("under the terms of the GNU General Public License (GPL) Version 2.", 12, pal.textMuted, MENU_CREDITS_W / 2, MENU_CREDITS_H - 20, GUI_TEXT_JUSTIFY_CENTER);

	STATE oldState = menu->mainWindow.getState();
	menu->mainWindow.setState(STATE::DISABLED);
	menu->mainWindow.append(&creditsWindowBox);
	menu->mainWindow.changeFocus(&creditsWindowBox);

	auto buttonPressed = [&]()-> bool {
		return controller[0]->getPadData().buttons_d || controller[1]->getPadData().buttons_d ||
			   controller[2]->getPadData().buttons_d || controller[3]->getPadData().buttons_d; };

	bool running = true;

	// debounce - wait for button to be unpressed
	while(running && buttonPressed())
		running = UpdateGui();

	// credits open - wait for button to be pressed
	while(running && !buttonPressed())
		running = UpdateGui();

	menu->mainWindow.remove(&creditsWindowBox);

	// credits closed - wait for button to be unpressed (so we don't just reopen credits)
	while(running && buttonPressed())
		running = UpdateGui();

	menu->mainWindow.setState(oldState);
}

static void ServicePendingCreditsWindowRequest() {
	if(menu->btnLogo.getState() == STATE::CLICKED)
	{
		menu->btnLogo.resetState();
		CreditsWindow();
	}
}

/****************************************************************************
 * Cross-thread WindowPrompt() support
 ***************************************************************************/
static int WindowPrompt(const char *, const char *, const char *, const char *);

static void ServicePendingWindowPromptRequest()
{
	PromptSync().mutex.lock();
	bool pending = promptPending;
	const char * title = promptPendingTitle;
	const char * msg = promptPendingMsg;
	const char * btn1 = promptPendingBtn1;
	const char * btn2 = promptPendingBtn2;
	// Reentrant call handling - clear promptPending now, before the blocking WindowPrompt() call below
	if(pending)
		promptPending = false;
	PromptSync().mutex.unlock();

	if(!pending)
		return;

	int result = WindowPrompt(title, msg, btn1, btn2);

	PromptSync().mutex.lock();
	promptResult = result;
	promptResultReady = true;
	PromptSync().idleCond.signal();
	PromptSync().mutex.unlock();
}

/****************************************************************************
 * UpdateGui
 *
 * The single shared frame-step primitive. Performs exactly one frame:
 * scans input for all active controllers, applies that input to the
 * element tree, reflects the progress overlay state, draws the tree, and
 * presents/renders
 *
 * Returns true if the caller should keep looping, or false if the caller
 * must stop immediately and return control up the call stack
 ***************************************************************************/

// Set once the OS has asked the app to quit and the fade-out has played
static volatile bool guiExiting = false;

// A background thread can be parked waiting for the GUI thread to acknowledge
// an overlay (CancelAction) or answer a prompt (WindowPromptRequest)
static void ReleaseBackgroundWaiters()
{
	ProgressSync().mutex.lock();
	ProgressSync().idleCond.signal();
	ProgressSync().mutex.unlock();

	PromptSync().mutex.lock();
	PromptSync().idleCond.signal();
	PromptSync().mutex.unlock();
}

static bool UpdateGui()
{
	if(guiExiting)
		return false;

	ProcessInputData();

	menu->progressOverlayState.update();
	ServicePendingWindowPromptRequest();
	ServicePendingCreditsWindowRequest();

	DrawGui();

	if(platform->shouldExit())
	{
		for(int a = 0; a <= 255; a += 15)
		{
			menu->mainWindow.draw();
			platform->getVideo()->getImageRenderer()->drawRectangle(0,0,platform->getVideo()->getScreenWidth(),platform->getVideo()->getScreenHeight(),(PixelColor){0, 0, 0, (uint8_t)a});
			platform->getVideo()->renderMenu();
		}
		guiExiting = true;
		ReleaseBackgroundWaiters();
		return false;
	}

	return true;
}

/****************************************************************************
 * WindowPrompt
 *
 * Displays a prompt window to user, with information, an error message, or
 * presenting a user with a choice.
 ***************************************************************************/
static int WindowPrompt(const char *title, const char *msg, const char *btn1Label, const char *btn2Label)
{
	if(!menu || platform->getStatus() != Status::Running) // no UI without the foreground
		return 0;

	int choice = -1;

	GuiWindow promptWindow(448,288);
	promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	promptWindow.setPosition(0, -10);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	MenuDialogShape dialogBoxImg(MENU_DIALOG_W, MENU_DIALOG_H, MENU_DIALOG_HEADER_H);

	GuiText titleTxt(title, 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	titleTxt.setPosition(0, MENU_DIALOG_TITLE_Y);
	GuiText msgTxt(msg, 26, (PixelColor){0, 0, 0, 255});
	msgTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	msgTxt.setPosition(0,-20);
	msgTxt.setWrap(true, 430);

	GuiText btn1Txt(btn1Label, 22, (PixelColor){0, 0, 0, 255});
	MenuButtonShape btn1Img(MenuButtonShape::NORMAL);
	GuiButton btn1(MENU_BTN_NORMAL_W, MENU_BTN_NORMAL_H);

	if(btn2Label)
	{
		btn1.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
		btn1.setPosition(20, -25);
	}
	else
	{
		btn1.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
		btn1.setPosition(0, -25);
		btn1.setTrigger(&trigB);
	}

	btn1.setLabel(&btn1Txt);
	btn1.setImage(&btn1Img);
	btn1.setTrigger(trigA);
	btn1.setState(STATE::SELECTED);
	btn1.setEffectGrow();

	MenuButton btn2(MenuButtonShape::NORMAL, btn2Label, ALIGN_H::RIGHT, ALIGN_V::BOTTOM, -20, -25);

	promptWindow.append(&dialogBoxImg);
	promptWindow.append(&titleTxt);
	promptWindow.append(&msgTxt);
	promptWindow.append(&btn1);

	if(btn2Label)
	{
		promptWindow.append(&btn2);
		btn2.setTrigger(&trigB);
	}

	promptWindow.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_IN, 50);
	CancelAction();
	menu->mainWindow.setState(STATE::DISABLED);
	menu->mainWindow.appendWithAutoRemove(&promptWindow);
	menu->mainWindow.changeFocus(&promptWindow);
	if(btn2Label)
	{
		btn2.resetState();
		btn1.setState(STATE::SELECTED);
	}

	while(choice == -1)
	{
		if(!UpdateGui()) return 0;

		if(btn1.getState() == STATE::CLICKED)
			choice = 1;
		else if(btn2.getState() == STATE::CLICKED)
			choice = 0;
	}

	promptWindow.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 50);
	while(promptWindow.getEffect() > 0)
	{
		if(!UpdateGui()) return choice;
	}
	menu->mainWindow.setState(STATE::DEFAULT);
	return choice;
}

/****************************************************************************
 * CancelAction
 *
 * Cancels any progress/action overlay currently showing (or about to show),
 * and waits for it to be fully torn down before returning.
 ***************************************************************************/
void CancelAction()
{
	if(!menu) return;

	ProgressSync().mutex.lock();
	showProgress = 0;
	progressCancelFn = nullptr;
	ProgressSync().mutex.unlock();

	if(IsMainThread())
	{
		menu->progressOverlayState.update(); // synchronously reflect showProgress==0 right now
	}
	else
	{
		ProgressSync().mutex.lock();

		while(!progIdle && !guiExiting) // nobody acknowledges once the GUI thread has stopped
			ProgressSync().idleCond.wait(ProgressSync().mutex);

		ProgressSync().mutex.unlock();
	}
}

/****************************************************************************
 * ShowProgress
 *
 * Updates the variables used by the progress window for drawing a progress
 * bar. Safe to call from a background worker thread - see CancelAction().
 ***************************************************************************/
void ShowProgress (const char *msg, int done, int total)
{
	if(!menu)
		return;

	if(total < (256*1024))
		return;
	else if(done > total) // this shouldn't happen
		done = total;

	if(done/total > 0.99)
		done = total;

	if(showProgress != 1)
		CancelAction(); // wait for previous progress window to finish

	ProgressSync().mutex.lock();
	snprintf(progressMsg, 200, "%s", msg);
	sprintf(progressTitle, "Please Wait");
	showProgress = 1;
	progressCancelFn = nullptr;
	progressTotal = total;
	progressDone = done;
	progIdle = false;
	ProgressSync().mutex.unlock();
}

/****************************************************************************
 * ShowAction
 *
 * Shows that an action is underway. Safe to call from a background worker
 * thread - see CancelAction().
 ***************************************************************************/
void ShowAction (const char *msg, void (*onCancel)(void))
{
	if(!menu)
		return;

	if(showProgress != 0)
		CancelAction(); // wait for previous progress window to finish

	ProgressSync().mutex.lock();
	snprintf(progressMsg, 200, "%s", msg);
	sprintf(progressTitle, "Please Wait");
	showProgress = 2;
	progressCancelFn = onCancel;
	progressDone = 0;
	progressTotal = 0;
	progIdle = false;
	ProgressSync().mutex.unlock();
}

static int WindowPromptRequest(const char *title, const char *msg, const char *btn1Label, const char *btn2Label)
{
	if(IsMainThread())
		return WindowPrompt(title, msg, btn1Label, btn2Label);

	if(!menu || guiExiting || platform->getStatus() != Status::Running)
		return 0;

	PromptSync().mutex.lock();
	promptPendingTitle = title;
	promptPendingMsg = msg;
	promptPendingBtn1 = btn1Label;
	promptPendingBtn2 = btn2Label;
	promptResultReady = false;
	promptPending = true;
	while(!promptResultReady && !guiExiting) // nobody answers once the GUI thread has stopped
		PromptSync().idleCond.wait(PromptSync().mutex);
	int result = promptResultReady ? promptResult : 0;
	promptPending = false;
	PromptSync().mutex.unlock();
	return result;
}

void ErrorPrompt(const char *msg)
{
	WindowPromptRequest("Error", msg, "OK", nullptr);
}

int ErrorPromptRetry(const char *msg)
{
	return WindowPromptRequest("Error", msg, "Retry", "Cancel");
}

void InfoPrompt(const char *msg)
{
	WindowPromptRequest("Information", msg, "OK", nullptr);
}

/****************************************************************************
 * OnScreenKeyboard
 *
 * Opens an on-screen keyboard window, with the data entered being stored
 * into the specified variable.
 ***************************************************************************/
static void OnScreenKeyboard(char * var, uint32_t maxlen)
{
	int save = -1;

	GuiKeyboard keyboard(var, maxlen);

	GuiText okBtnTxt("OK", 22, (PixelColor){0, 0, 0, 255});
	MenuButtonShape okBtnImg(MenuButtonShape::NORMAL);
	GuiButton okBtn(MENU_BTN_NORMAL_W, MENU_BTN_NORMAL_H);

	okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
	okBtn.setPosition(25, -25);

	okBtn.setLabel(&okBtnTxt);
	okBtn.setImage(&okBtnImg);
	okBtn.setTrigger(trigA);
	okBtn.setEffectGrow();

	MenuButton cancelBtn(MenuButtonShape::NORMAL, "Cancel", ALIGN_H::RIGHT, ALIGN_V::BOTTOM, -25, -25);

	MenuKeyboardBox keyboardBox;
	keyboard.insert(&keyboardBox, 0);
	keyboard.append(&okBtn);
	keyboard.append(&cancelBtn);

	menu->mainWindow.setState(STATE::DISABLED);
	menu->mainWindow.appendWithAutoRemove(&keyboard);
	menu->mainWindow.changeFocus(&keyboard);

	while(save == -1)
	{
		if(!UpdateGui()) return;

		if(okBtn.getState() == STATE::CLICKED)
			save = 1;
		else if(cancelBtn.getState() == STATE::CLICKED)
			save = 0;
	}

	if(save)
	{
		snprintf(var, maxlen, "%s", keyboard.kbtextstr);
	}

	menu->mainWindow.setState(STATE::DEFAULT);
}

/****************************************************************************
 * SettingWindow
 *
 * Opens a new window, with the specified window element appended. Allows
 * for a customizable prompted setting.
 ***************************************************************************/
static int
SettingWindow(const char * title, GuiWindow * w)
{
	int save = -1;

	GuiWindow promptWindow(448,288);
	promptWindow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

	MenuDialogShape dialogBoxImg(MENU_DIALOG_W, MENU_DIALOG_H, MENU_DIALOG_HEADER_H);

	GuiText titleTxt(title, 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	titleTxt.setPosition(0, MENU_DIALOG_TITLE_Y);

	GuiText okBtnTxt("OK", 22, (PixelColor){0, 0, 0, 255});
	MenuButtonShape okBtnImg(MenuButtonShape::NORMAL);
	GuiButton okBtn(MENU_BTN_NORMAL_W, MENU_BTN_NORMAL_H);

	okBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
	okBtn.setPosition(20, -25);

	okBtn.setLabel(&okBtnTxt);
	okBtn.setImage(&okBtnImg);
	okBtn.setTrigger(trigA);
	okBtn.setEffectGrow();

	MenuButton cancelBtn(MenuButtonShape::NORMAL, "Cancel", ALIGN_H::RIGHT, ALIGN_V::BOTTOM, -20, -25);

	promptWindow.append(&dialogBoxImg);
	promptWindow.append(&titleTxt);
	promptWindow.append(&okBtn);
	promptWindow.append(&cancelBtn);

	menu->mainWindow.setState(STATE::DISABLED);
	menu->mainWindow.appendWithAutoRemove(&promptWindow);
	menu->mainWindow.appendWithAutoRemove(w);
	menu->mainWindow.changeFocus(w);

	while(save == -1)
	{
		if(!UpdateGui()) return 0;

		if(okBtn.getState() == STATE::CLICKED)
			save = 1;
		else if(cancelBtn.getState() == STATE::CLICKED)
			save = 0;
	}
	menu->mainWindow.setState(STATE::DEFAULT);
	return save;
}

/****************************************************************************
 * MenuGameSelection
 *
 * Displays a list of games on the specified load device, and allows the user
 * to browse and select from this list.
 ***************************************************************************/
static char* getImageFolder()
{
	switch(EmuSettings.previewImage)
	{
		case PREVIEWIMAGE_SCREENSHOT : return EmuSettings.screenshotsFolder;
		case PREVIEWIMAGE_COVER : return EmuSettings.coverFolder;
		case PREVIEWIMAGE_ARTWORK : return EmuSettings.artworkFolder;
		default : return EmuSettings.coverFolder;
	}
}

static bool ResolvePreviewImagePath(void *, int index, char * outPath, size_t outPathSize)
{
	if(InVirtualListView())
	{
		// favorites and recent games live on different devices: each entry's filename is its stored path
		// (these lists have no "Up One Level" row, so index 0 is a game)
		if(browser.numEntries <= 0 || index < 0 || index >= browser.numEntries || browserList[index].isdir)
			return false;

		char full[MAXJOLIET + 1];
		int device;
		if(!ResolveFavoritePath(browserList[index].filename, full, sizeof(full), &device))
			return false;

		const char * slash = strrchr(full, '/');
		if(slash == nullptr)
			return false;

		char imageBase[MAXJOLIET + 1];
		StripExt(imageBase, slash + 1);

		char imageFile[MAXJOLIET + 16];
		snprintf(imageFile, sizeof(imageFile), "%s.png", imageBase);
		return platform->getFileSystem()->getPath(outPath, outPathSize, device, getImageFolder(), imageFile);
	}

	if(browser.dir[0] == 0 || EmuSettings.loadDevice <= 0 ||
	   browser.numEntries <= 0 || index <= 0 || index >= browser.numEntries)
		return false;

	char imageBase[MAXJOLIET + 1];
	if(browserList[index].isdir)
		snprintf(imageBase, sizeof(imageBase), "%s", browserList[index].filename);
	else
		StripExt(imageBase, browserList[index].filename);

	char imageFile[MAXJOLIET + 16];
	snprintf(imageFile, sizeof(imageFile), "%s.png", imageBase);
	// no image to show when the path to it does not fit
	return platform->getFileSystem()->getPath(outPath, outPathSize, EmuSettings.loadDevice, getImageFolder(), imageFile);
}

// The game list page is laid out for a 640 wide screen (menustyle.h). A wider one shares what it
// adds between the list and the cover beside it
static int GameListExtraWidth() { return platform->getVideo()->getScreenWidth() - 640; }
static int GameListWidth() { return MENU_GAMELIST_W + GameListExtraWidth() / 2; }
static int GameDetailX() { return MENU_GAMELIST_DETAIL_X + GameListExtraWidth() / 2; }
static int GameDetailWidth() { return MENU_GAMELIST_DETAIL_W + GameListExtraWidth() - GameListExtraWidth() / 2; }
static int GameArtWidth() { return GameDetailWidth() - MENU_GAMELIST_ART_MARGIN; }
static int GameCoverCardWidth() { return platform->getVideo()->getScreenWidth() - 2 * MENU_GAMELIST_X; }

// Fits the preview image inside its card (with a margin) and sizes the shadow behind it to match
static void OnPreviewImageChanged(void * context, GuiImage * target, bool isDefault)
{
	MenuCoverShadow * shadow = (MenuCoverShadow *)context;
	int w = 0, h = 0;

	if(target->getWidth() > 0 && target->getHeight() > 0)
	{
		const float scale = std::min((float)GameArtWidth() / target->getWidth(), (float)MENU_GAMELIST_ART_H / target->getHeight());
		target->setScale(scale);
		w = (int)(target->getWidth() * scale + 0.5f);
		h = (int)(target->getHeight() * scale + 0.5f);
	}
	shadow->fit(isDefault ? 0 : w, isDefault ? 0 : h); // the default image has no drop shadow
}

static int BrowserLoadFileTask(void *) { return BrowserLoadFile(); }
static int BrowserChangeFolderTask(void *) { return BrowserChangeFolder(); }

struct ChangeInterfaceArgs
{
	int device;
	bool silent;
};

static int ChangeInterfaceTask(void * arg) {
	ChangeInterfaceArgs * a = (ChangeInterfaceArgs *)arg;
	return ChangeInterface(a->device, a->silent) ? 1 : 0;
}

static int OpenGameListTask(void *) { FavoritesLoadTask(nullptr); return OpenGameList(); }

static int browseModeToSwitchTo = BROWSE_MODE_FILES; // for BrowseModeTask(), which has no argument of its own
static int BrowseModeTask(void *) { return SwitchBrowseMode(browseModeToSwitchTo); }

static int AutoDetectDevicesTask(void *) { AutoDetectDevices(); return 0; }

/****************************************************************************
 * RunWithGuiUpdates
 * Runs a task on the worker thread while the GUI keeps drawing (and the main
 * window ignores input).
 * If the app is asked to quit while waiting the task may still be running, so
 * anything it uses through arg must outlive the caller's stack frame (static
 * or heap storage).
 * \return false if the app was asked to quit while waiting.
 ***************************************************************************/
static bool RunWithGuiUpdates(BgTaskFn task, int * result = nullptr, void * arg = nullptr)
{
	GuiInputBlock block;

	int r;
	if(RunOnWorkerThread(task, arg))
	{
		while(!IsWorkerThreadFinished())
		{
			if(!UpdateGui()) return false;
		}
		r = GetWorkerThreadResult();
	}
	else
	{
		r = task(arg);
	}

	if(result)
		*result = r;

	return true;
}

/****************************************************************************
 * WaitForQueuedTasks
 * Lets queued background work (eg. the auto-save of the game that was just
 * left) finish before something that reads the files it writes. The GUI keeps
 * drawing meanwhile, and it returns straight away when nothing is queued.
 * \return false if the app was asked to quit while waiting.
 ***************************************************************************/
static bool WaitForQueuedTasks()
{
	GuiInputBlock block;

	while(!BackgroundTasksIdle())
	{
		if(!UpdateGui()) return false;
	}
	return true;
}

/****************************************************************************
 * AutoSaveLeavingGame
 *
 * What the Save Mode saves when the game is replaced by another: the
 * Snapshot, Cartridge Save, or nothing. (Quitting is AutoSaveOnQuit's.)
 *
 * Returning from the game to the menu saves nothing: whoever dies and goes
 * to the menu to load the Auto Snapshot wants the moment they started from,
 * not the one they died at. The game is only left for good when another is
 * chosen, or the app quits - or when the Saves screen is asked to update the
 * autosave.
 *
 * Nothing is asked: a Snapshot goes to the game's auto slot (slot 0), never to
 * a numbered one, so it can't overwrite anything the user saved by hand. And
 * nothing is written for a game that has not changed since it was last saved.
 *
 * Everything that has to happen while the game is still loaded - capturing
 * the Cartridge Save or Snapshot - is done right here on the main thread. Writing it to the
 * storage device is then queued as a silent background task, so the menu
 * never waits on the device and nothing on screen is disabled or covered
 * while it happens.
 * \return false if the app was asked to quit
 ***************************************************************************/
struct AutoSaveJob
{
	SRAMSnapshot * sram;
	StateSnapshot * state;
};

// Runs on the worker thread, and owns the job
static int AutoSaveTask(void * arg)
{
	AutoSaveJob * job = (AutoSaveJob *)arg;

	if(job->sram)
		WriteSRAMSnapshot(job->sram, SILENT);
	if(job->state)
		WriteStateSnapshot(job->state, SILENT);

	FreeSRAMSnapshot(job->sram);
	FreeStateSnapshot(job->state);
	delete job;
	return 0;
}

static bool AutoSaveLeavingGame()
{
	// no game loaded, nothing that saves on its own, or nothing changed since it was saved
	if(SNESROMSize == 0 || EmuSettings.saveMode == SAVEMODE_MANUAL || !LiveStateChanged())
		return true;

	// Capture everything now - the worker may not get to it until the user has
	// already loaded another game
	AutoSaveJob * job = new (std::nothrow) AutoSaveJob();

	if(!job)
		return true;

	job->sram = EmuSettings.saveMode == SAVEMODE_GAMESAVE ? SnapshotSRAMAuto() : nullptr;
	// in the menu, the screenshot is right unless something was loaded or reset there
	job->state = EmuSettings.saveMode == SAVEMODE_SNAPSHOT ? SnapshotStateAuto(ScreenshotIsCurrent()) : nullptr;

	if(!job->sram && !job->state)
	{
		delete job;
		return true;
	}

	// what is captured is what the file is about to hold
	if(job->state)
		AutoSnapshotWritten();
	if(job->sram)
		CartridgeSaveWritten();

	if(QueueBackgroundTask(AutoSaveTask, job))
		return true;

	// Worker unavailable or its queue is full (unlikely) - don't lose the save,
	// wait for it instead
	return RunWithGuiUpdates(AutoSaveTask, nullptr, job);
}

static void BuildListContext(char * text, size_t textSize, int * position, int * total)
{
	*position = 0;
	*total = 0;

	const int mode = CurrentBrowseMode();

	// (Inside a folder the first row is "Up One Level": it is not one of the games, so it is not counted)
	const int upRow = (mode == BROWSE_MODE_FILES && (browser.dir[0] != 0 || inSz)) ? 1 : 0;
	if(browser.numEntries > upRow && browser.selIndex >= upRow && browser.selIndex < browser.numEntries)
	{
		*position = browser.selIndex + 1 - upRow;
		*total = browser.numEntries - upRow;
	}

	if(inSz)
	{
		snprintf(text, textSize, "%s", szname);
		return;
	}
	if(mode == BROWSE_MODE_FAVORITES || mode == BROWSE_MODE_RECENT)
	{
		const int n = browser.numEntries;
		// (one message each for 1 and for more: the plural is not always the singular and an s)
		if(n == 0)
			snprintf(text, textSize, "%s", Tr("Nothing here yet"));
		else if(mode == BROWSE_MODE_FAVORITES && n == 1)
			snprintf(text, textSize, "%s", Tr("1 game, A to Z"));
		else if(mode == BROWSE_MODE_FAVORITES)
			snprintf(text, textSize, "%s", TrFormat("%d games, A to Z", n).c_str());
		else
			snprintf(text, textSize, "%s", Tr("Last played first"));
		return;
	}
	if(browser.dir[0] == 0)
	{
		snprintf(text, textSize, "%s", Tr("Choose a location"));
		return;
	}

	int device;
	if(!FindDevice(browser.dir, &device))
	{
		snprintf(text, textSize, "%s", browser.dir);
		return;
	}

	const char * prefix = platform->getFileSystem()->getDevicePrefix(device);
	const char * rest = browser.dir + ((prefix != nullptr && strncmp(browser.dir, prefix, strlen(prefix)) == 0) ? strlen(prefix) : 0);
	const char * name = DeviceChipLabel(device);

	// the folders below the device, as (start, length) pairs
	const char * start[48];
	int length[48];
	int count = 0;
	while(*rest && count < 48)
	{
		while(*rest == '/') rest++;
		const char * end = rest;
		while(*end && *end != '/') end++;
		if(end > rest) { start[count] = rest; length[count] = (int)(end - rest); count++; }
		rest = end;
	}

	snprintf(text, textSize, "%s", name ? Tr(name) : (prefix ? prefix : ""));
	if(count > 2)
		snprintf(text + strlen(text), textSize - strlen(text), " / ..");
	for(int i = (count > 2 ? count - 2 : 0); i < count; i++)
		snprintf(text + strlen(text), textSize - strlen(text), " / %.*s", length[i], start[i]);
}

// The game list page and the settings pages have shorter bars than the others (see MENU_LIST_BAR_TOP_H); this puts
// them, and the logo with them, back as they were when the page ends, however it ends.
struct ListPageLayout
{
	//!\param logoRight How far the logo's right edge is from the screen's: where the page's content ends
	ListPageLayout(int logoRight = MENU_LOGO_RIGHT)
	{
		menu->bgTopImg.setBarHeight(MENU_LIST_BAR_TOP_H, true);
		menu->bgBottomImg.setBarHeight(MENU_LIST_BAR_BOTTOM_H, true);
		menu->btnLogo.setPosition(-logoRight, menu->listLogoY());
	}

	~ListPageLayout()
	{
		if(!menu) return;
		menu->bgTopImg.setBarHeight(MENU_BAR_TOP_H, false);
		menu->bgBottomImg.setBarHeight(MENU_BAR_BOTTOM_H, false);
		menu->btnLogo.setPosition(-MENU_LOGO_RIGHT, menu->listLogoY());
	}
};

static int MenuGameSelection()
{
	int selection = MENU_NONE;
	bool res;
	int i;

	ListPageLayout listPageLayout;

	const int sw = platform->getVideo()->getScreenWidth();
	const int sh = platform->getVideo()->getScreenHeight();

	GuiImageData iconExit(icon_exit_png);
	GuiImageData iconSettings(icon_settings_png);

	GuiTrigger trigHome;
	trigHome.setButtonOnlyTrigger(-1, INPUT_BTN_HOME);

	// The smaller buttons of this page, each as wide as its own label needs: one at each end, as on the settings pages
	MenuCompactButton settingsBtn("Settings", &iconSettings, ALIGN_H::LEFT, ALIGN_V::BOTTOM,
		MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y);
	MenuCompactButton exitBtn("Exit", &iconExit, ALIGN_H::RIGHT, ALIGN_V::BOTTOM,
		-MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y);

	#if defined(HW_RVL) || defined(HW_DOL)
	exitBtn.setTrigger(&trigHome);
	#endif

	GuiWindow buttonWindow(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	buttonWindow.append(&settingsBtn);
	buttonWindow.append(&exitBtn);

	GuiTrigger trigFavorite;
	trigFavorite.setButtonOnlyTrigger(-1, FAVORITE_TOGGLE_BUTTON);
	GuiButton favoriteBtn;
	favoriteBtn.setSoundOver(nullptr);
	favoriteBtn.setSoundClick(nullptr);
	favoriteBtn.setTrigger(&trigFavorite);
	favoriteBtn.setSelectable(false);
	buttonWindow.append(&favoriteBtn);

	// The mode and view buttons are read in the loop below (ListActionPressed()): they depend on the controller,
	// and a sideways Wiimote's 1 and 2 are its B and A. The controller whose buttons the tips show:
	ListControls listControls;

	#ifdef __WIIU__
	GuiButton hiddenHomeBtn;
	hiddenHomeBtn.setSoundOver(nullptr);
	hiddenHomeBtn.setSoundClick(nullptr);
	hiddenHomeBtn.setTrigger(&trigHome);
	hiddenHomeBtn.setSelectable(false);
	buttonWindow.append(&hiddenHomeBtn);
	#endif

	DeviceCheckingScope deviceChecking;

	GuiGameBrowser gameBrowser(GameListWidth(), MENU_GAMELIST_H, MENU_GAMELIST_STRIP_H, MENU_GAMELIST_BAR_H);
	gameBrowser.setPosition(MENU_GAMELIST_X, MENU_GAMELIST_Y);
	gameBrowser.setCoverCardWidth(GameCoverCardWidth());
	ResetBrowser();

	// The game's cover, beside the list, on the page itself: centred in the space beside the list and as large
	// as it fits. Positions here are from the screen's centre.
	const int detailCenterX = GameDetailX() + GameDetailWidth() / 2 - sw / 2;
	const int artCenterY = MENU_GAMELIST_Y + MENU_GAMELIST_H / 2 - sh / 2;

	MenuCoverShadow previewShadow;
	previewShadow.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	previewShadow.setPosition(detailCenterX, artCenterY);

	GuiImage preview;
	preview.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	preview.setPosition(detailCenterX, artCenterY);

	UiScope ui;

	// The hints go in the bar across the bottom of the list card, the way the context strip is across
	// the top: what the list is above, what the buttons do below. Gray, so they read as a label.
	const GuiTheme& listTheme = GuiTheme::current();
	GuiGlyph& glyphOpen = ui.glyph(GLYPH::BUTTON, "A");
	GuiLabel& labelOpen = ui.label("Open").fontSize(15).textColor(listTheme.textMuted).nudgeY(1);
	GuiLayout& hintOpen = ui.row().gap(7).align(LAYOUT_ALIGN::CENTRE);
	hintOpen.add(glyphOpen).add(labelOpen);
	GuiGlyph& glyphFavorite = ui.glyph(GLYPH::PLUS);
	GuiLabel& labelFavorite = ui.label("Favorite").fontSize(15).textColor(listTheme.textMuted).nudgeY(1);
	GuiLayout& hintFavorite = ui.row().gap(7).align(LAYOUT_ALIGN::CENTRE);
	hintFavorite.add(glyphFavorite).add(labelFavorite);
	GuiGlyph& glyphView = ui.glyph(GLYPH::BUTTON, "Y");
	GuiLabel& labelView = ui.label("Change View").fontSize(15).textColor(listTheme.textMuted).nudgeY(1);
	GuiLayout& hintView = ui.row().gap(7).align(LAYOUT_ALIGN::CENTRE);
	hintView.add(glyphView).add(labelView);
	GuiLayout& hintRow = ui.row().size(GameListWidth(), MENU_GAMELIST_BAR_H).gap(22).align(LAYOUT_ALIGN::CENTRE)
		.justifyContent(LAYOUT_JUSTIFY::CENTRE);
	hintRow.add(hintOpen).add(hintFavorite).add(hintView);
	hintRow.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	hintRow.setPosition(MENU_GAMELIST_X, MENU_GAMELIST_Y + MENU_GAMELIST_H - MENU_GAMELIST_BAR_H);

	// what the list says while it has nothing in it
	GuiLabel& emptyFavTitle = ui.label("No favorites yet").fontSize(20);
	GuiLabel& emptyFavLine1 = ui.label("Highlight a game in Browse").fontSize(15).muted();
	GuiLabel& emptyFavLine2 = ui.label("and press + to add it here.").fontSize(15).muted();
	GuiLayout& emptyFavorites = ui.column().size(GameListWidth(), 0).gap(6).align(LAYOUT_ALIGN::CENTRE);
	emptyFavorites.add(emptyFavTitle).add(emptyFavLine1).add(emptyFavLine2);
	GuiLabel& emptyRecentTitle = ui.label("No recent games yet").fontSize(20);
	GuiLabel& emptyRecentLine = ui.label("The games you play show up here.").fontSize(15).muted();
	GuiLayout& emptyRecent = ui.column().size(GameListWidth(), 0).gap(6).align(LAYOUT_ALIGN::CENTRE);
	emptyRecent.add(emptyRecentTitle).add(emptyRecentLine);
	for(GuiLayout * empty : { &emptyFavorites, &emptyRecent })
	{
		empty->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		empty->setPosition(MENU_GAMELIST_X, MENU_GAMELIST_Y + MENU_GAMELIST_STRIP_H + 44);
		empty->setVisible(false);
	}

	static const char * const modeNames[MODE_TAB_COUNT] = { "Browse", "Favorites", "Recent" };
	// These layouts are windows, and a window takes part in the focus change (B) unless told it cannot
	for(GuiLayout * layout : { &hintRow, &emptyFavorites, &emptyRecent })
		layout->setFocus(-1);

	GuiModeTabs tabs(modeNames);
	tabs.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	tabs.setPosition(MENU_GAMELIST_TABS_X, MENU_GAMELIST_TABS_Y);

#if defined(HW_RVL) || defined(HW_DOL)
	gameBrowser.setPreviewImage(&preview, ResolvePreviewImagePath, nullptr, 1, 0, 640, 480, OnPreviewImageChanged, &previewShadow);
#else
	gameBrowser.setPreviewImage(&preview, ResolvePreviewImagePath, nullptr, 6, 2, 640, 480, OnPreviewImageChanged, &previewShadow);
#endif

	menu->btnLogo.setAlignment(ALIGN_H::RIGHT, ALIGN_V::TOP);
	menu->btnLogo.setPosition(-MENU_LOGO_RIGHT, menu->listLogoY());
	menu->mainWindow.appendWithAutoRemove(&tabs);
	menu->mainWindow.appendWithAutoRemove(&gameBrowser);
	menu->mainWindow.appendWithAutoRemove(&emptyFavorites);
	menu->mainWindow.appendWithAutoRemove(&emptyRecent);
	menu->mainWindow.appendWithAutoRemove(&previewShadow);
	menu->mainWindow.appendWithAutoRemove(&preview);
	menu->mainWindow.appendWithAutoRemove(&hintRow);
	menu->mainWindow.appendWithAutoRemove(&buttonWindow);

	// Brings everything that depends on the list up to date: the tabs, the strip, the detail card, the
	// hints and the empty message. Called when the signature (what they depend on) changes.
	unsigned uiSignatureLast = 0;
	bool uiSignatureValid = false;
	auto uiSignature = [&]() -> unsigned
	{
		unsigned h = (unsigned)CurrentBrowseMode() * 31u + (unsigned)browser.selIndex * 131u + (unsigned)browser.numEntries * 7919u + (inSz ? 1u : 0u)
			+ (unsigned)listControls.kind() * 104729u; // the tips are the controller's
		for(const char * c = browser.dir; *c; c++)
			h = h * 33u + (unsigned char)*c;
		if(browser.numEntries > 0 && browser.selIndex >= 0 && browser.selIndex < browser.numEntries)
			h = h * 5u + (browserList[browser.selIndex].favorite ? 1u : 0u) + (browserList[browser.selIndex].isdir ? 2u : 0u);
		return h;
	};
	auto refreshListUi = [&]()
	{
		const int mode = CurrentBrowseMode();
		const bool haveEntry = browser.numEntries > 0 && browser.selIndex >= 0 && browser.selIndex < browser.numEntries;

		tabs.setMode(mode);

		char text[MAXPATHLEN + 16];
		int position, total;
		BuildListContext(text, sizeof(text), &position, &total);
		gameBrowser.setContext(text, position, total);

		emptyFavorites.setVisible(browser.numEntries == 0 && mode == BROWSE_MODE_FAVORITES);
		emptyRecent.setVisible(browser.numEntries == 0 && mode == BROWSE_MODE_RECENT);

		bool isGame = false;
		bool isFavorite = false;
		if(haveEntry)
		{
			const BROWSERENTRY & e = browserList[browser.selIndex];
			isGame = !e.isdir && !(inSz && browser.selIndex == 0);
			isFavorite = e.favorite != 0;
		}

		// + : only on a game that can be a favorite (or, in Favorites, taken off the list)
		bool canFavorite = false;
		if(haveEntry && isGame)
			canFavorite = (mode != BROWSE_MODE_FILES) || (!inSz && browser.dir[0] != 0 && IsGameFileName(browserList[browser.selIndex].filename));
		labelFavorite.setText(mode == BROWSE_MODE_FAVORITES ? "Remove" : (isFavorite ? "Unfavorite" : "Favorite"));

		// What the controller in use calls each button; a controller without that button, or with no buttons
		// at all (a mouse), has no tip for it
		const ListGlyph gOpen = listControls.glyph(ListAction::OPEN);
		const ListGlyph gFavorite = listControls.glyph(ListAction::FAVORITE);
		const ListGlyph gView = listControls.glyph(ListAction::VIEW);
		if(gOpen.exists()) glyphOpen.set(gOpen.glyphKind(), gOpen.letter);
		if(gFavorite.exists()) glyphFavorite.set(gFavorite.glyphKind(), gFavorite.letter);
		if(gView.exists()) glyphView.set(gView.glyphKind(), gView.letter);
		hintFavorite.setVisible(canFavorite && gFavorite.exists());
		hintOpen.setVisible(haveEntry && gOpen.exists()); // an empty list has nothing to open
		hintView.setVisible(gView.exists());
		tabs.setGlyphs(listControls.glyph(ListAction::MODE_PREV), listControls.glyph(ListAction::MODE_NEXT));

		uiSignatureLast = uiSignature();
		uiSignatureValid = true;
	};

	// populate initial directory listing
	selectLoadedFile = 1;
	if(!RunWithGuiUpdates(OpenGameListTask)) return MENU_EXIT;

	gameBrowser.resetState();
	gameBrowser.fileList[0]->setState(STATE::SELECTED);
	gameBrowser.triggerUpdate();
	listControls.update();
	refreshListUi();

	// Shows the list as rows or covers. The cover views take the whole width, so the detail card
	// (the cover beside the list) goes while they are up and the hints and empty messages widen.
	// If the covers cannot be shown (not enough memory) the rows stay.
	auto applyBrowserView = [&](int wanted)
	{
		GameBrowserView v = GameBrowserView::List;
		if(wanted == BROWSERVIEW_COVERFLOW) v = GameBrowserView::CoverFlow;
		else if(wanted == BROWSERVIEW_GRID) v = GameBrowserView::Grid;

		if(!gameBrowser.setView(v))
			gameBrowser.setView(GameBrowserView::List);

		const bool covers = gameBrowser.getView() != GameBrowserView::List;
		preview.setVisible(!covers);
		if(covers)
			previewShadow.setVisible(false); // back in the rows, the preview callback shows it again
		const int cardW = covers ? GameCoverCardWidth() : GameListWidth();
		hintRow.size(cardW, MENU_GAMELIST_BAR_H);
		emptyFavorites.size(cardW, 0);
		emptyRecent.size(cardW, 0);
		uiSignatureValid = false; // the strip is the covers' own: set it again
	};
	applyBrowserView(EmuSettings.browserView);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		listControls.update(); // which controller the tips are for
		if(!uiSignatureValid || uiSignature() != uiSignatureLast)
			refreshListUi();

		deviceChecking.update(); // starts device checking once its delay has elapsed

		// A device the currently-open folder lives on just disappeared - the cached browserList is stale
		const uint32_t removedMask = __atomic_exchange_n(&removedDeviceMask, 0, __ATOMIC_RELAXED);
		if(removedMask != 0)
		{
			// (The Favorites and Recent lists are not on one device. A game on a device that is gone just
			// says "Device not found" when it is launched.)
			if(browser.dir[0] != 0 && !InVirtualListView())
			{
				int currentDevice;
				if(!FindDevice(browser.dir, &currentDevice) || (removedMask & (1u << currentDevice)))
				{
					browser.dir[0] = 0;
					browserDeviceListChanged = true;
				}
			}
		}

		// A device appeared/disappeared since the last check  - refresh the device listing
		if(browserDeviceListChanged)
		{
			browserDeviceListChanged = false;

			if(browser.dir[0] == 0)
			{
				ResetBrowser();
				browser.numEntries = AddDeviceListing();
				gameBrowser.resetState();
				if(browser.numEntries > 0)
					gameBrowser.fileList[0]->setState(STATE::SELECTED);
				gameBrowser.triggerUpdate();
			}
		}

		if(selectLoadedFile == 2)
		{
			selectLoadedFile = 0;
			menu->mainWindow.changeFocus(&gameBrowser);
			gameBrowser.triggerUpdate();
		}

		// update gameWindow based on arrow buttons
		// set MENU_EXIT if A button pressed on a game
		for(i=0; i < FILE_PAGESIZE; i++)
		{
			if(gameBrowser.fileList[i]->getState() == STATE::CLICKED)
			{
				gameBrowser.fileList[i]->resetState();
				
				// check corresponding browser entry
				if(browserList[browser.selIndex].isdir || IsSz())
				{
					gameBrowser.setState(STATE::DISABLED);

					if(!RunOnWorkerThread(BrowserChangeFolderTask))
					{
						gameBrowser.setState(STATE::DEFAULT);
						continue;
					}

					while(!IsWorkerThreadFinished())
					{
						if(!UpdateGui()) return MENU_EXIT;
						gameBrowser.setState(STATE::DISABLED);
					}

					res = GetWorkerThreadResult() != 0;

					if(res)
					{
						gameBrowser.resetState();
						gameBrowser.fileList[0]->setState(STATE::SELECTED);
						gameBrowser.triggerUpdate();
					}
					else
					{
						selection = MENU_GAMESELECTION;
						break;
					}

				}
				else
				{
					menu->mainWindow.setState(STATE::DISABLED);

					// the game being replaced is left for good: its autosave is written first
					deviceChecking.beginLeave(); // the device thread winds down while the auto-save below runs
					if(!AutoSaveLeavingGame()) return MENU_EXIT;
					if(!WaitForQueuedTasks()) return MENU_EXIT; // for that write, and any other

					deviceChecking.leave();

					if(RunOnWorkerThread(BrowserLoadFileTask))
					{
						while(!IsWorkerThreadFinished())
						{
							if(!UpdateGui()) return MENU_EXIT;
						}

						if(GetWorkerThreadResult())
						{
							// the game just loaded is first in the Recent list now: write it out
							if(!RunWithGuiUpdates(SaveRecentTask)) return MENU_EXIT;
							selection = MENU_EXIT;
						}
						else
							menu->mainWindow.setState(STATE::DEFAULT);
					}
					else
					{
						menu->mainWindow.setState(STATE::DEFAULT);
					}
				}
			}
		}

		// The mode buttons step through the modes from anywhere on the page (wrapping: next on Recent goes to Browse)
		int modeStep = 0;
		if(ListActionPressed(ListAction::MODE_PREV))
			modeStep = BROWSE_MODE_COUNT - 1;
		else if(ListActionPressed(ListAction::MODE_NEXT))
			modeStep = 1;

		const int clickedTab = tabs.takeClickedTab(); // a pointer or touch on a tab
		if(modeStep != 0 || clickedTab >= 0)
		{
			browseModeToSwitchTo = (clickedTab >= 0) ? clickedTab : (CurrentBrowseMode() + modeStep) % BROWSE_MODE_COUNT;
			gameBrowser.setState(STATE::DISABLED);

			if(RunOnWorkerThread(BrowseModeTask))
			{
				while(!IsWorkerThreadFinished())
				{
					if(!UpdateGui()) return MENU_EXIT;
					gameBrowser.setState(STATE::DISABLED);
				}
				GetWorkerThreadResult();

				// the list is another one: forget the rows, drop cached previews, show the remembered row
				gameBrowser.resetState();
				gameBrowser.refreshPreview();
				gameBrowser.triggerUpdate(); // takes browser.selIndex / pageIndex, as set by the switch
				if(browser.numEntries > 0 && browser.selIndex - browser.pageIndex >= 0 && browser.selIndex - browser.pageIndex < FILE_PAGESIZE)
					gameBrowser.fileList[browser.selIndex - browser.pageIndex]->setState(STATE::SELECTED);
			}
			else
				gameBrowser.setState(STATE::DEFAULT);
		}

		GameBrowserView asked;
		if(gameBrowser.takeViewRequest(asked)) // an icon at the top of the card was clicked
		{
			EmuSettings.browserView = (int)asked; // the enums line up
			applyBrowserView(EmuSettings.browserView);
		}

		if(ListActionPressed(ListAction::VIEW)) // rows -> Cover Flow -> Grid -> rows
		{
			EmuSettings.browserView = ((int)gameBrowser.getView() + 1) % BROWSERVIEW_LENGTH;
			applyBrowserView(EmuSettings.browserView);
		}

		if(favoriteBtn.getState() == STATE::CLICKED)
		{
			favoriteBtn.resetState();

			int favResult = ToggleFavoriteOnSelection();

			if(favResult == FAVORITE_ADDED || favResult == FAVORITE_REMOVED)
			{
				int saved = 0;
				if(!RunWithGuiUpdates(SaveFavoritesTask, &saved)) return MENU_EXIT;
				if(!saved) favResult = FAVORITE_SAVE_ERROR;

				// Removing inside the favorites view rebuilds the list: keep the selected row
				// visible, and drop cached preview images (indices now mean other files).
				if(InFavoritesView())
				{
					if(browser.selIndex < browser.pageIndex)
						browser.pageIndex = browser.selIndex;
					else if(browser.selIndex >= browser.pageIndex + FILE_PAGESIZE)
						browser.pageIndex = browser.selIndex - FILE_PAGESIZE + 1;
					gameBrowser.refreshPreview();
				}

				// re-reads the display names and the selection (browser.selIndex / pageIndex)
				gameBrowser.triggerUpdate();
			}

			if(favResult == FAVORITE_LIST_FULL)
				ErrorPrompt("Favorites list is full!");
			else if(favResult == FAVORITE_NO_LOCATION)
				ErrorPrompt("Favorites can't be used: settings location not available!");
			else if(favResult == FAVORITE_SAVE_ERROR)
				ErrorPrompt("Could not save favorites!");
		}

		if(settingsBtn.getState() == STATE::CLICKED) {
			selection = MENU_SETTINGS;
		}
		else if(exitBtn.getState() == STATE::CLICKED) {
			platform->getInput()->haltRumble();
			deviceChecking.beginLeave();
			platform->triggerExit();
		}

		#ifdef __WIIU__
		if(hiddenHomeBtn.getState() == STATE::CLICKED) {
			hiddenHomeBtn.resetState();
			static_cast<WutInputDriver*>(platform->getInput())->openHomeButtonOverlay();
		}
		#endif
	}

	HaltParseThread(); // halt parsing
	ResetBrowser();
	return selection;
}

/****************************************************************************
 * FlushEmulatorAudio
 *
 * Whatever is queued for the speakers belongs to the game as it was. After a
 * reset or a loaded snapshot it must not play ahead of the new state, so the
 * queue is emptied (as when loading a new game). Only for use while in the
 * menu, when emulator audio is stopped.
 ***************************************************************************/
static void FlushEmulatorAudio()
{
	EmulatorAudioDriver * audio = platform->getAudio()->getEmulatorAudio();
	if(audio)
		audio->resetAudio();
}

/****************************************************************************
 * SelectButton
 *
 * Puts the highlight on one button of a page. A page highlights its top-most
 * button when it first gets focus (usually Close), and a prompt on top of it
 * clears the highlight, so a page that wants a particular button highlighted
 * - when it opens, or after a prompt is cancelled - does it with this.
 ***************************************************************************/
static void SelectButton(GuiWindow & page, GuiElement & button)
{
	menu->mainWindow.changeFocus(&page); // lets the page pick its default first...
	page.resetState();                   // ...which is then replaced
	button.setState(STATE::SELECTED);
}

enum { SAVES_READY, SAVES_UNAVAILABLE, SAVES_QUIT };
static int PrepareSaves();

/****************************************************************************
 * MenuGame
 *
 * Menu displayed when returning to the menu from in-game.
 ***************************************************************************/
static int MenuGame()
{
	int selection = MENU_NONE;

	if(lastMenu == MENU_NONE) // coming from the game
	{
		enterSound->play();
		menu->btnLogo.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
		menu->btnLogo.setPosition(-MENU_LOGO_RIGHT, menu->gameLogoOffsetY());
		menu->bgTopImg.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_IN, 35);
		menu->bgBottomImg.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_IN, 35);
		menu->btnLogo.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_IN, 35);
	}

	char romTitle[512];
	if(Bundle_Title()[0]) // a bundled game is known by the name its app gives it
		snprintf(romTitle, sizeof(romTitle), "%s", Bundle_Title());
	else
		platform->getFileSystem()->nameToDisplay(Memory.ROMFilename, romTitle, sizeof(romTitle)); // raw name -> UTF-8 for display only
	GuiText titleTxt(nullptr, 22, (PixelColor){255, 255, 255, 255});
	titleTxt.setRawText(romTitle);
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,40);

	GuiImageData iconMappings(icon_settings_mappings_png);
	GuiImageData iconSave(icon_game_save_png);
	GuiImageData iconReset(icon_game_reset_png);

	GuiTrigger trigHome;
	GuiTrigger trigB;
	trigHome.setButtonOnlyTrigger(-1, INPUT_BTN_HOME);
	trigB.setSecondaryTrigger();
	
	MenuLargeButton mappingBtn("Button Mappings", &iconMappings, -MenuTileStep(), 142);

	MenuLargeButton saveBtn("Saves", &iconSave, 0, 142);

	MenuLargeButton resetBtn("Reset", &iconReset, MenuTileStep(), 142);

	// Second row: the controller chip (a popover) and Game Settings, centred as a pair
	UiScope ui;
	bool controllerRequest = false;
	GuiCard& controllerChip = MenuPopover_Chip(ui, MenuLargeBtnW(), "CONTROLLER", [](UiText& t){ t.set(ControllerChipValue()); });
	controllerChip.onClick([&controllerRequest]{ controllerRequest = true; });
	controllerChip.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);

	// (the pair is centred by the two widths: Game Settings is as wide as its translation needs)
	const int gameSettingsW = MenuCompactButton::widthFor("Game Settings");
	controllerChip.setPosition(-(gameSettingsW + MENU_TILE_GAP) / 2, 280);

	GuiImageData iconGameSettings(icon_game_settings_png);
	MenuCompactButton gameSettingsBtn("Game Settings", &iconGameSettings, ALIGN_H::CENTRE, ALIGN_V::TOP,
		(MenuLargeBtnW() + MENU_TILE_GAP) / 2, 280);

	GuiImageData iconMainMenu(EmuSettings.autoloadGame ? icon_exit_png : icon_home_png);
	#ifdef HW_DOL
	const int mainmenuX = 0; // no controller strip to make way for
	#else
	// on a 4:3 screen it makes way for the controller strip and its arrows
	const int mainmenuX = platform->getVideo()->getScreenWidth() < 700 ? 16 : 0;
	#endif
	MenuCompactButton mainmenuBtn(EmuSettings.autoloadGame ? "Exit" : "Main Menu", &iconMainMenu, ALIGN_H::CENTRE, ALIGN_V::BOTTOM, mainmenuX, MENU_SETTINGS_BTN_Y);

	GuiImageData iconClose(icon_close_png);
	MenuCompactButton closeBtn("Close", &iconClose, ALIGN_H::RIGHT, ALIGN_V::TOP, -MENU_SETTINGS_EDGE, MENU_CLOSE_BTN_Y, &trigHome);
	closeBtn.setTrigger(&trigB);
	closeBtn.setSoundClick(nullptr);

	#ifndef HW_DOL
	ControllerStatus controllerStatus(trigA);
	#endif

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&titleTxt);
	w.append(&saveBtn);
	w.append(&mappingBtn);
	w.append(&resetBtn);
	w.append(&controllerChip);
	w.append(&gameSettingsBtn);

	#ifndef HW_DOL
	controllerStatus.setSetup(GameProfile_PlayersSetup());
	controllerStatus.update();
	controllerStatus.appendTo(w);
	#endif

	w.append(&mainmenuBtn);
	w.append(&closeBtn);

	ui.attachTo(w);

	menu->btnLogo.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
	menu->btnLogo.setPosition(-MENU_LOGO_RIGHT, menu->gameLogoOffsetY());
	menu->mainWindow.appendWithAutoRemove(&w);

	// Opening from the game: Saves, the usual reason to open this menu. Coming back from one of its pages:
	// the button that opened it.
	switch(previousMenu)
	{
		case MENU_GAMESETTINGS_MAPPINGS:
			SelectButton(w, mappingBtn);
			break;
		case MENU_GAMESETTINGS:
			SelectButton(w, gameSettingsBtn);
			break;
		default:
			SelectButton(w, saveBtn);
			break;
	}

	if(lastMenu == MENU_NONE)
	{
		closeBtn.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_IN, 35);
		titleTxt.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_IN, 35);
		mainmenuBtn.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_IN, 35);
		#ifndef HW_DOL
		controllerStatus.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_IN, 35);
		#endif

		w.setEffect(EFFECT::FADE, 15);
	}

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		#ifndef HW_DOL
		controllerStatus.setSetup(GameProfile_PlayersSetup());
		controllerStatus.update();
		#endif

		if(saveBtn.getState() == STATE::CLICKED)
		{
			const int prepared = PrepareSaves();
			if(prepared == SAVES_QUIT)
				return MENU_EXIT;
			else if(prepared == SAVES_READY)
				selection = MENU_GAME_SAVE;
			else
				SelectButton(w, saveBtn); // it could not be opened: the reason was shown, and this page carries on
		}
		else if(mappingBtn.getState() == STATE::CLICKED)
		{
			MappingScreenOpenedBy(mappingBtn.getStateChan());
			selection = MENU_GAMESETTINGS_MAPPINGS;
		}
		else if(controllerRequest)
		{
			controllerRequest = false;
			// a popover beside the chip, over this screen, which stays drawn (dimmed) where it is
			{
				MenuPageDisabled pageDisabled;
				ChooseController(GuiPopover::Anchor(controllerChip));
			}
			menu->mainWindow.changeFocus(&w);
			w.resetState();
			controllerChip.select();
		}
		else if(resetBtn.getState() == STATE::CLICKED)
		{
			if (WindowPrompt("Reset Game", "Are you sure that you want to reset this game? Any unsaved progress will be lost.", "OK", "Cancel"))
			{
				S9xSoftReset ();
				MarkLiveStateChanged();
				FlushEmulatorAudio();
				selection = MENU_EXIT;
			}
			else
			{
				SelectButton(w, resetBtn);
			}
		}
		else if(gameSettingsBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS;
		}
#ifndef HW_DOL
		else if(controllerStatus.clicked())
		{
			if(RunPlayersPanel(GameProfile_PlayersSetup(), controllerStatus))
				GameProfile_ApplyAction();
			controllerStatus.setSetup(GameProfile_PlayersSetup());
			SelectButton(w, controllerStatus.button());
		}
#endif
		else if(mainmenuBtn.getState() == STATE::CLICKED)
		{
			if (WindowPrompt("Quit Game", "Quit this game? Any unsaved progress will be lost.", "OK", "Cancel"))
			{
				// The game is left for good: its autosave is written now, with its screenshot - which is
				// cleared just below, and would be gone by the time another game is chosen
				if(!AutoSaveLeavingGame()) return MENU_EXIT;

				menu->mainWindow.remove(gameScreenImg);
				delete gameScreenImg;
				if(gameScreenTexture != nullptr) {
					platform->getVideo()->getImageRenderer()->destroyTexture(gameScreenTexture);
					gameScreenTexture = nullptr;
				}
				ClearScreenshot();
				if(EmuSettings.autoloadGame) {
					ExitApp();
				}
				else {
					gameScreenImg = new MenuBackgroundShape();
					menu->mainWindow.insert(gameScreenImg, 0);
					bgMusic->play();
					selection = MENU_GAMESELECTION;
				}
			}
			else
			{
				SelectButton(w, mainmenuBtn);
			}
		}
		else if(closeBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_EXIT;

			exitSound->play();
			menu->bgTopImg.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			closeBtn.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			titleTxt.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			mainmenuBtn.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->bgBottomImg.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->btnLogo.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			#ifndef HW_DOL
			controllerStatus.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			#endif

			w.setEffect(EFFECT::FADE, -15);

			while(w.getEffect() > 0)
			{
				if(!UpdateGui()) return MENU_EXIT;
			}
		}
	}


	return selection;
}

/****************************************************************************
 * FindGameSaveNum
 *
 * Determines the save file number of the given file name
 * Returns -1 if none is found
 ***************************************************************************/
static int FindGameSaveNum(char * savefile, bool exactIsAuto = false)
{
	int n = -1;
	int romlen = strlen(Memory.ROMFilename);
	int savelen = strlen(savefile);

	int diff = savelen-romlen;

	if(strncmp(savefile, Memory.ROMFilename, romlen) != 0)
		return -1;

	// The auto slot has no "Auto" in its name when the setting for that is off, and a game's save file may have
	// always been named that way. Only the caller knows whether that name is the auto slot.
	if(diff == 0)
		return exactIsAuto ? 0 : -1;

	if(savefile[romlen] == ' ')
	{
		if(diff == 5 && strncmp(&savefile[romlen+1], "Auto", 4) == 0)
			n = 0; // found Auto save
		else if(diff == 2 || diff == 3)
			n = atoi(&savefile[romlen+1]);
	}

	if(n >= 0 && n < MAX_SAVES)
		return n;
	else
		return -1;
}

/****************************************************************************
 * SaveScreenData / SaveListTask
 *
 * Finds this game's save files and decodes their screenshots on the worker
 * thread. Every save costs several requests to the storage device, and that
 * is slow on some platforms. Turning the decoded screenshots into
 * textures has to wait until we are back on the main thread.
 ***************************************************************************/
struct SaveScreenData
{
	SaveList saves{};
	GuiImageData::DecodedImage thumbs[MAX_SAVES + 1];
};

static int SaveListTask(void * arg)
{
	SaveScreenData * data = (SaveScreenData *)arg;
	SaveList & saves = data->saves;
	char filepath[1024];
	char scrfile[1024];
	char tmp[MAXJOLIET+1];
	struct stat filestat;
	struct tm * timeinfo;
	int i, n, type, len2;
	int j = 0;

	int len = strlen(Memory.ROMFilename);

	if(!platform->getFileSystem()->getPath(browser.dir, EmuSettings.saveDevice, EmuSettings.saveFolder))
	{
		saves.length = 0; // the save folder's path does not fit: there is nothing to list
		return 0;
	}
	ParseDirectory(true, false, Memory.ROMFilename); // only this game's files - the folder holds every game's saves

	// find matching files
	AllocSaveBuffer();

	for(i=0; i < browser.numEntries && j <= MAX_SAVES; i++)
	{
		len2 = strlen(browserList[i].filename);

		if(len2 < 6 || len2-len < 4)
			continue;

		if(strncmp(&browserList[i].filename[len2-4], ".srm", 4) == 0)
			type = FILE_SRAM;
		else if(strncmp(&browserList[i].filename[len2-4], ".frz", 4) == 0)
			type = FILE_STATE;
		else
			continue;

		strcpy(tmp, browserList[i].filename);
		tmp[len2-4] = 0;
		n = FindGameSaveNum(tmp, type == FILE_SRAM);

		if(n >= 0)
		{
			saves.type[j] = type;
			saves.files[saves.type[j]][n] = 1;
			strcpy(saves.filename[j], browserList[i].filename);

			if(saves.type[j] == FILE_STATE)
			{
				char scrname[MAXJOLIET+1];
				snprintf(scrname, sizeof(scrname), "%s.png", tmp);
				if(platform->getFileSystem()->getPath(scrfile, EmuSettings.saveDevice, EmuSettings.saveFolder, scrname))
				{
					memset(savebuffer, 0, SAVEBUFFERSIZE);
					if(LoadFile(scrfile, SILENT))
						data->thumbs[j] = GuiImageData::decodeToRgba(savebuffer, 64, 48);
				}
			}
			if (platform->getFileSystem()->getPath(filepath, EmuSettings.saveDevice, EmuSettings.saveFolder, saves.filename[j])
				&& stat(filepath, &filestat) == 0)
			{
				timeinfo = localtime(&filestat.st_mtime);
				strftime(saves.date[j], 20, "%a %b %d", timeinfo);
				strftime(saves.time[j], 10, "%I:%M %p", timeinfo);
			}
			j++;
		}
	}

	FreeSaveBuffer();
	saves.length = j;
	return j;
}

/****************************************************************************
 * SaveOpTask
 *
 * Loads, saves or deletes a single save file from the saves screen, on the
 * worker thread.
 ***************************************************************************/
enum { SAVEOP_LOAD, SAVEOP_SAVE, SAVEOP_DELETE };

struct SaveOpArgs
{
	int op;
	int type; // FILE_SRAM / FILE_STATE
	bool silent; // saving only: no "Save successful" box - the screen shows its own note
	char filepath[1024];
};
static SaveOpArgs saveOpArgs; // static: the worker may still be running if the app exits mid-operation

static int SaveOpTask(void * arg)
{
	SaveOpArgs * a = (SaveOpArgs *)arg;
	char deletepath[1024];
	int result = 0;

	switch(a->op)
	{
		case SAVEOP_LOAD:
			if(a->type == FILE_SRAM)
				result = LoadSRAM(a->filepath, NOTSILENT);
			else if(a->type == FILE_STATE)
				result = LoadSnapshot(a->filepath, NOTSILENT);
			break;

		case SAVEOP_SAVE:
			if(a->type == FILE_SRAM)
				result = SaveSRAM(a->filepath, a->silent);
			else if(a->type == FILE_STATE)
				result = SaveSnapshot(a->filepath, a->silent);
			break;

		case SAVEOP_DELETE:
			if(a->type == FILE_SRAM)
			{
				snprintf(deletepath, sizeof(deletepath), "%s", a->filepath);
				deletepath[strlen(deletepath)-4] = 0;
				strcat(deletepath, ".srm");
				remove(deletepath); // Delete the *.srm file (Cartridge Save)
			}
			else if(a->type == FILE_STATE)
			{
				snprintf(deletepath, sizeof(deletepath), "%s", a->filepath);
				deletepath[strlen(deletepath)-4] = 0;
				strcat(deletepath, ".png");
				remove(deletepath); // Delete the *.png file (Screenshot file)
				snprintf(deletepath, sizeof(deletepath), "%s", a->filepath);
				deletepath[strlen(deletepath)-4] = 0;
				strcat(deletepath, ".frz");
				remove(deletepath); // Delete the *.frz file (Snapshot file)
			}
			break;
	}
	return result;
}

// \return false if the app was asked to quit
static bool RunSaveOp(int op, int type, const char * filepath, int * result, bool silent = false)
{
	if(!WaitForQueuedTasks()) return false;

	saveOpArgs.op = op;
	saveOpArgs.type = type;
	saveOpArgs.silent = silent;
	snprintf(saveOpArgs.filepath, sizeof(saveOpArgs.filepath), "%s", filepath);
	return RunWithGuiUpdates(SaveOpTask, result, &saveOpArgs);
}

/****************************************************************************
 * LoadSaveScreenData / PrepareSaves
 *
 * LoadSaveScreenData fetches what the Saves screen shows, on the worker thread, while the GUI keeps drawing
 * whatever page is up. `out` is replaced only on success.
 * \return false if the app was asked to quit while waiting.
 ***************************************************************************/
static bool LoadSaveScreenData(std::unique_ptr<SaveScreenData> & out)
{
	// an autosave still being written has to be on the device before it is listed
	if(!WaitForQueuedTasks()) return false;

	std::unique_ptr<SaveScreenData> fresh(new SaveScreenData);

	if(!RunWithGuiUpdates(SaveListTask, nullptr, fresh.get()))
	{
		fresh.release(); // deliberately leaked - the worker may still be writing to it
		return false;
	}

	// create the screenshot textures (main thread only)
	for(int i = 0; i < fresh->saves.length; i++)
	{
		if(fresh->thumbs[i].valid())
		{
			auto thumb = std::make_unique<GuiImageData>();
			if(thumb->uploadDecoded(std::move(fresh->thumbs[i])))
				fresh->saves.previewImg[i] = std::move(thumb);
		}
	}
	out = std::move(fresh);
	return true;
}

static std::unique_ptr<SaveScreenData> preparedSaves;

static int PrepareSaves()
{
	// static: the task may still be using it if the app is asked to quit
	static ChangeInterfaceArgs ciArgs;
	ciArgs.device = EmuSettings.saveDevice;
	ciArgs.silent = NOTSILENT;

	int changeOk = 0;
	if(!RunWithGuiUpdates(ChangeInterfaceTask, &changeOk, &ciArgs))
		return SAVES_QUIT;
	if(!changeOk)
		return SAVES_UNAVAILABLE;
	if(!LoadSaveScreenData(preparedSaves))
		return SAVES_QUIT;
	return SAVES_READY;
}

/****************************************************************************
 * MenuGameSaves
 *
 * One screen for everything saved: a grid of snapshots (the whole game at
 * one moment) and under it the game's own save, the Cartridge Save, which
 * a game with no battery doesn't have. Choosing a card opens a popover
 * beside it with what can be done with that card, so the D-pad, the pointer
 * and touch all work the same way. The snapshot the game was started from
 * (or last saved to) is pinned first and tagged, and is what "Update" offers
 * to overwrite. The save file's backups are one step further: its popover
 * has a Backups row that opens a list of them.
 ***************************************************************************/
enum { SAVEACT_LOAD, SAVEACT_UPDATE, SAVEACT_DELETE, SAVEACT_SAVENOW, SAVEACT_BACKUP, SAVEACT_BACKUPS, SAVEACT_RESTORE };

#define SAVE_LIST_Y		116		// the grid's top, under the header bar
#define SAVE_LIST_W		(540 + MenuExtraWidth())
#define SAVE_CARD_W		(250 + MenuExtraWidth() / 2)	// a card of the browser, and the pitch from one column to the next: both are the
#define SAVE_CARD_H		72	// browser's, repeated here for the note that stands in the empty column
#define SAVE_COL_PITCH	(SAVE_CARD_W + 8)
#define SAVE_POPOVER_W	240	// the card popovers: the longest hint ("Make a copy of the save") needs about this
#define SAVE_MAX_BACKUPS	6	// the most the Backups list shows: a popover doesn't scroll
#define SAVE_TOAST_W	224
#define SAVE_TOAST_H	30
#define SAVE_TOAST_PAD_L	40	// the toast's left edge to its words: the check mark is in between
#define SAVE_TOAST_PAD_R	16
#define SAVE_TOAST_FRAMES	120

// What a card stands for
struct SaveCard
{
	int save;		// index into the SaveList; -1 when there is no file yet (a "new" card)
	int type;		// FILE_STATE / FILE_SRAM
	int slot;		// the number in the file's name; 0 is the auto slot; -1 for a new snapshot
	bool main;		// the game's own save file (slot 0 of the save file kind)
	bool playing;	// the snapshot the game was started from
	bool autoSnap = false;	// the Auto Snapshot (slot 0), or the place it will be: never overwritten by hand
};

// The slot number in a save file's name (0 for the auto slot), or -1
static int SaveSlotOf(const char * filename, int type)
{
	char tmp[MAXJOLIET+1];
	const int len = strlen(filename);

	if(len < 5 || len > MAXJOLIET)
		return -1;

	snprintf(tmp, sizeof(tmp), "%s", filename);
	tmp[len-4] = 0; // the extension
	return FindGameSaveNum(tmp, type == FILE_SRAM);
}

static std::string SaveWhen(SaveList & saves, int i)
{
	std::string when = saves.date[i];
	if(saves.time[i][0])
		when += (when.empty() ? "" : ", ") + std::string(saves.time[i]);
	return when;
}

// The files of one kind, the auto slot first and then the numbered ones, newest slot first
static void SortSaveFiles(SaveList & saves, int type, std::vector<int> & found)
{
	std::sort(found.begin(), found.end(), [&saves, type](int a, int b)
	{
		const int sa = SaveSlotOf(saves.filename[a], type);
		const int sb = SaveSlotOf(saves.filename[b], type);
		if((sa == 0) != (sb == 0))
			return sa == 0;
		return sa > sb;
	});
}

// The game's own save file, then its backups, as indexes into the SaveList
static void FindSramFiles(SaveList & saves, std::vector<int> & found)
{
	found.clear();
	for(int i = 0; i < saves.length; i++)
		if(saves.type[i] == FILE_SRAM && SaveSlotOf(saves.filename[i], FILE_SRAM) >= 0)
			found.push_back(i);

	// a save file from before the slots, named for the game itself, is the game's save: other slot 0 files are not
	const size_t romLen = strlen(Memory.ROMFilename);
	bool legacy = false;
	for(size_t k = 0; k < found.size(); k++)
		legacy = legacy || (SaveSlotOf(saves.filename[found[k]], FILE_SRAM) == 0 && strlen(saves.filename[found[k]]) - 4 == romLen);
	if(legacy)
		found.erase(std::remove_if(found.begin(), found.end(), [&saves, romLen](int i)
		{
			return SaveSlotOf(saves.filename[i], FILE_SRAM) == 0 && strlen(saves.filename[i]) - 4 != romLen;
		}), found.end());

	SortSaveFiles(saves, FILE_SRAM, found);
}

// The cards. The Auto Snapshot is first, always: live (AUTO, tagged "Autosave") in Snapshot mode, and "Paused"
// otherwise - or, in Snapshot mode before there is one, a note that it will be made. Then a New Snapshot card, the
// snapshot we started from, and the numbered ones newest first. When the game has a save of its own, its pinned card
// is last, and says how it is looked after: a card in Cartridge Save and Manual mode, a note in Snapshot mode (it is
// inside the snapshots there, nothing to manage). A game without one gets a note, in Cartridge Save mode, that
// nothing is saved on its own. The backups of the save file are not cards: they are listed in `backups` (indexes
// into the SaveList), for its popover.
static void BuildSaveCards(SaveList & saves, bool gameSave, std::vector<SaveEntry> & entries, std::vector<SaveCard> & cards, std::vector<int> & backups)
{
	entries.clear();
	cards.clear();
	backups.clear();

	const int mode = EmuSettings.saveMode;
	const bool autoLive = (mode == SAVEMODE_SNAPSHOT);
	const char * playing = GetPlayingFrom();
	char path[1024];
	std::vector<int> found;
	int playingIdx = -1;
	int autoIdx = -1;
	bool autoPlaying = false;	// the game was started from the Auto Snapshot (the usual case in Snapshot mode)

	for(int i = 0; i < saves.length; i++)
	{
		if(saves.type[i] != FILE_STATE)
			continue;

		const int slot = SaveSlotOf(saves.filename[i], FILE_STATE);
		if(slot < 0)
			continue;

		if(slot == 0)
		{
			autoIdx = i;
			autoPlaying = playing[0] && MakeFilePath(path, FILE_STATE, saves.filename[i]) && strcmp(path, playing) == 0;
		}
		else if(playing[0] && MakeFilePath(path, FILE_STATE, saves.filename[i]) && strcmp(path, playing) == 0)
			playingIdx = i;
		else
			found.push_back(i);
	}
	SortSaveFiles(saves, FILE_STATE, found);

	auto addSnapshot = [&](int i, bool isPlaying)
	{
		SaveEntry e;
		SaveCard c;
		c.save = i;
		c.type = FILE_STATE;
		c.slot = SaveSlotOf(saves.filename[i], FILE_STATE);
		c.main = false;
		c.playing = isPlaying;
		c.autoSnap = (c.slot == 0);
		e.kind = SaveEntry::SAVE;
		e.subtitle = SaveWhen(saves, i);
		e.preview = saves.previewImg[i].get();
		e.placeholder = "No image";
		e.id = i;
		if(c.autoSnap)
		{
			e.title = "Auto Snapshot";
			e.badge = autoLive ? SaveEntry::BADGE_AUTO : SaveEntry::BADGE_AUTO_PAUSED;
			e.tag = autoLive ? SaveEntry::TAG_AUTOSAVE : SaveEntry::TAG_PAUSED;
			e.dimPreview = !autoLive;	// nothing is updating it in this Save Mode
		}
		else
		{
			e.title = TrFormat("Snapshot %d", c.slot);
			e.badge = c.slot;
			e.tag = isPlaying ? SaveEntry::TAG_PLAYING : SaveEntry::TAG_NONE;
		}
		entries.push_back(e);
		cards.push_back(c);
	};

	if(autoIdx >= 0)
		addSnapshot(autoIdx, autoPlaying);
	else if(autoLive)
	{
		// it will be made when you leave the game: say so, in a note
		SaveEntry e;
		SaveCard c;
		e.kind = SaveEntry::NEW;
		e.info = true;
		e.title = "Auto Snapshot";
		e.subtitle = "Empty until you play";
		e.placeholder = "Empty";
		e.badge = SaveEntry::BADGE_AUTO;
		c.save = -1; c.type = FILE_STATE; c.slot = 0; c.main = false; c.playing = false; c.autoSnap = true;
		entries.push_back(e);
		cards.push_back(c);
	}

	{
		// With Snapshot mode on you need do nothing: this is an extra, and says so
		SaveEntry e;
		SaveCard c;
		e.kind = SaveEntry::NEW;
		e.title = autoLive ? "Manual Snapshot" : "New Snapshot";
		e.subtitle = autoLive ? "Optional save point" : "Save this moment";
		e.placeholder = "New";
		c.save = -1; c.type = FILE_STATE; c.slot = -1; c.main = false; c.playing = false;
		entries.push_back(e);
		cards.push_back(c);
	}

	if(playingIdx >= 0)
		addSnapshot(playingIdx, true);

	for(size_t k = 0; k < found.size(); k++)
		addSnapshot(found[k], false);

	SaveEntry e;
	SaveCard c;
	c.save = -1; c.type = FILE_SRAM; c.slot = 0; c.main = true; c.playing = false;
	e.pinned = true;

	if(!gameSave)
	{
		// no battery: there is no save file. Snapshots are all there is, and in Cartridge Save mode that needs saying
		if(mode != SAVEMODE_GAMESAVE)
			return;

		e.kind = SaveEntry::NEW;
		e.info = true;
		e.noBattery = true;
		e.title = "No game save file";
		e.subtitle = "This game doesn't have its own save feature. Use snapshots to save.";
		c.slot = -1;
		entries.push_back(e);
		cards.push_back(c);
		return;
	}

	std::vector<int> sram;
	FindSramFiles(saves, sram);
	const bool haveMain = !sram.empty() && SaveSlotOf(saves.filename[sram[0]], FILE_SRAM) == 0;

	e.kind = haveMain ? SaveEntry::SAVE : SaveEntry::NEW;	// with no file yet it is a card for writing it the first time
	e.title = "Cartridge Save";
	e.id = haveMain ? sram[0] : -1;
	c.save = e.id;

	if(mode == SAVEMODE_SNAPSHOT)
	{
		// the save file is part of every snapshot: nothing to manage, so a note. (A file left on disk from another
		// Save Mode is not mentioned: it is not being updated, and its date would only mislead.)
		e.info = true;
		e.subtitle = "Saved inside your snapshots";
		e.chip = "Autosave";
		e.chipOn = true;
	}
	else if(mode == SAVEMODE_GAMESAVE)
	{
		e.subtitle = haveMain ? TrFormat("Saved %s", SaveWhen(saves, sram[0]).c_str()) : std::string("Empty until you play");
		e.chip = "Autosave";
		e.chipOn = true;
	}
	else
	{
		e.subtitle = haveMain ? TrFormat("Saved %s", SaveWhen(saves, sram[0]).c_str()) : std::string("Not saved yet");
		e.chip = "Saves when you do";
		e.chipOn = false;
	}

	entries.push_back(e);
	cards.push_back(c);

	for(size_t k = haveMain ? 1 : 0; k < sram.size(); k++)
		backups.push_back(sram[k]);
}

static SaveCard BackupCard(SaveList & saves, int index)
{
	SaveCard c;
	c.save = index;
	c.type = FILE_SRAM;
	c.slot = SaveSlotOf(saves.filename[index], FILE_SRAM);
	c.main = false;
	c.playing = false;
	return c;
}

// What can be done with a card: the rows of its popover and, for each, the action it stands for - and a footnote
// for what the rows leave out. The row the cursor starts on is the likeliest and never the destructive one, except
// Update on the snapshot we started from. What is automatic cannot be overwritten by hand: the Auto Snapshot has no
// Update, and the Cartridge Save has no Save Now while Cartridge Save mode saves it itself. The Cartridge Save can
// never be deleted (it is small and harmless); its backups, and the Auto Snapshot, can.
static void SaveCardMenu(const SaveCard & card, int backupCount, std::vector<PickerItem> & items, std::vector<int> & acts, std::string & footnote)
{
	items.clear();
	acts.clear();
	footnote.clear();
	const int mode = EmuSettings.saveMode;

	auto add = [&items, &acts](int act, const char * name, const std::string & about, bool preferred, bool divider)
	{
		PickerItem it;
		it.name = name;
		it.hint = about;
		it.current = false;
		it.preferred = preferred;
		it.divider = divider;
		items.push_back(it);
		acts.push_back(act);
	};

	// The Auto Snapshot, while Snapshot mode keeps it, is written when the game is left for good - not when
	// you go to the menu - so it can be updated on request: after getting past the hard part, say. Paused
	// (the Save Mode is another), nothing is updating it, and nothing here should.
	const bool autoLive = card.type == FILE_STATE && card.autoSnap && mode == SAVEMODE_SNAPSHOT;

	if(card.type == FILE_STATE && card.autoSnap && !autoLive)
	{
		add(SAVEACT_LOAD, "Load", "Jump to this moment", true, true);
		add(SAVEACT_DELETE, "Delete", "Remove this snapshot", false, false);
		items.back().danger = true;
		footnote = (mode == SAVEMODE_GAMESAVE ? "Not updated while Save Mode is Cartridge Save."
											: "Not updated while Save Mode is Manual.");
	}
	else if(card.type == FILE_STATE)
	{
		// Update leads for the snapshot we started from - except the Auto Snapshot, whose likeliest use after a
		// trip to the menu is to go back to it, and where Update, as the first row, would overwrite the place you
		// started from with the one you died at
		if(card.playing && !card.autoSnap)
		{
			add(SAVEACT_UPDATE, "Update", "Replace with your progress now", true, false);
			add(SAVEACT_LOAD, "Load", "Jump back to this moment", false, true);
		}
		else if(card.playing)
		{
			add(SAVEACT_LOAD, "Load", "Go back to where you left off", true, false);
			add(SAVEACT_UPDATE, "Update", "Replace with your progress now", false, true);
		}
		else
		{
			add(SAVEACT_LOAD, "Load", "Jump to this moment", true, false);
			add(SAVEACT_UPDATE, "Replace", "Overwrite with your progress", false, true);
		}
		add(SAVEACT_DELETE, "Delete", autoLive ? "Start fresh next time" : "Remove this snapshot", false, false);
		items.back().danger = true;
		if(autoLive)
			footnote = "Saved when you leave the game, or when you update it.";
	}
	else if(card.main)
	{
		if(mode == SAVEMODE_MANUAL)
		{
			add(SAVEACT_SAVENOW, "Save Now", "Write the save to its file", true, false);
			if(card.save >= 0)
				add(SAVEACT_LOAD, "Load", "Use the saved file in the game", false, false);
			items.back().divider = true;
		}
		else
		{
			// saved when the game is left for good, not when you go to the menu: so it can be saved on request too
			add(SAVEACT_SAVENOW, "Save Now", "Write the save to its file", true, true);
			footnote = "Saved when you leave the game, or when you save it.";
		}

		// Make Backup is inside, with the backups, so this list stays short enough to fit above the card
		add(SAVEACT_BACKUPS, "Backups", backupCount > 0 ? TrFormat("Copy, or restore one of %d", backupCount) : std::string("Make a copy of the save"), false, false);
		items.back().chevron = true;
	}
	else
	{
		add(SAVEACT_RESTORE, "Restore", "Use this as the cartridge's save", true, true);
		add(SAVEACT_DELETE, "Delete", "Remove this backup", false, false);
		items.back().danger = true;
	}
}

static int MenuGameSaves()
{
	int selection = MENU_NONE;
	char filepath[1024];

	// A game with no battery has no save file of its own: then there is nothing under the snapshots,
	// and they get the room
	const bool gameSave = GetSRAMSaveSize() > 0;

	const MenuPalette & pal = MenuPaletteCurrent();
	const PixelColor white = (PixelColor){255, 255, 255, 255};

	char romTitle[512];
	if(Bundle_Title()[0]) // a bundled game is known by the name its app gives it
		snprintf(romTitle, sizeof(romTitle), "%s", Bundle_Title());
	else
		platform->getFileSystem()->nameToDisplay(Memory.ROMFilename, romTitle, sizeof(romTitle)); // raw name -> UTF-8 for display only

	GuiText titleTxt("Saves", 26, white);
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,24);

	GuiText gameTxt(nullptr, 20, white);
	gameTxt.setRawText(romTitle);
	gameTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	gameTxt.setPosition(50,60);

	GuiTrigger trigHome;
	trigHome.setButtonOnlyTrigger(-1, INPUT_BTN_HOME);

	// Go Back, Save Mode and Close are as wide as their words need, so a longer translation gets a wider button rather
	// than a cut-off label. Go Back and Save Mode share the footer with the logo, so
	// together they stop short of it.
	const int footerRoom = 390 + MenuExtraWidth();	// the left margin to the logo, less a gap
	GuiImageData iconBack(icon_back_png);
	GuiImageData iconClose(icon_close_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y);
	const int backBtnW = backBtn.getWidth();
	MenuCompactButton closeBtn("Close", &iconClose, ALIGN_H::RIGHT, ALIGN_V::TOP, -MENU_SETTINGS_EDGE, MENU_CLOSE_BTN_Y, &trigHome);
	closeBtn.setSoundClick(nullptr);

	// Save Mode: what is saved and loaded on its own. A button as tall as Go Back, beside it, that opens a list of
	// the three modes. It says which one is on.
	static const char * const modeNames[SAVEMODE_LENGTH] = { "Snapshot", "Cartridge Save", "Manual" };
	static const char * const modeHelps[SAVEMODE_LENGTH] = {
		"Picks up exactly where you left off, as if you never turned the console off.",
		"Like a real console: the game's own save is kept for you, and the game starts fresh each time.",
		"Nothing is saved or loaded unless you do it yourself." };
	GuiText modeLabelTxt("SAVE MODE", 11, (PixelColor){90, 90, 90, 255});
	modeLabelTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
	modeLabelTxt.setPosition(22, -8);
	GuiText modeValueTxt(modeNames[EmuSettings.saveMode], 16, (PixelColor){0, 0, 0, 255});
	modeValueTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
	modeValueTxt.setPosition(22, 8);

	// wide enough for the label and the longest of the three values, so the button does not change size with the mode
	// (the words, the chevron's gap and both edges take 70)
	int modeTextW = modeLabelTxt.getTextWidth();
	for(int k = 0; k < SAVEMODE_LENGTH; k++)
	{
		GuiText probe(modeNames[k], 16, (PixelColor){0, 0, 0, 255});
		if(probe.getTextWidth() > modeTextW)
			modeTextW = probe.getTextWidth();
	}
	const int modeBtnRoom = (footerRoom - 16 - backBtnW) > 120 ? (footerRoom - 16 - backBtnW) : 120;
	int modeBtnW = modeTextW + 70;
	if(modeBtnW < 176)
		modeBtnW = 176;
	if(modeBtnW > modeBtnRoom)
	{
		modeBtnW = modeBtnRoom;
		modeLabelTxt.setMaxWidth(modeBtnW - 70);
		modeValueTxt.setMaxWidth(modeBtnW - 70);
	}
	GuiShape modeChevron(12, 8);
	modeChevron.setArrow(SHAPE::TRIANGLE_UP, pal.accent, pal.accent);	// it opens upward
	modeChevron.setAlignment(ALIGN_H::RIGHT, ALIGN_V::MIDDLE);
	modeChevron.setPosition(-22, 0);
	MenuButtonShape modeBtnImg(MenuButtonShape::COMPACT, modeBtnW);
	GuiButton modeBtn(modeBtnW, MENU_BTN_COMPACT_H);
	modeBtn.setAutoFit(false);	// sized above, with the buttons beside it placed from that
	modeBtn.setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
	modeBtn.setPosition(MENU_SETTINGS_EDGE + backBtnW + 16, MENU_SETTINGS_BTN_Y);
	modeBtn.setLabel(&modeLabelTxt, 0);
	modeBtn.setLabel(&modeValueTxt, 1);
	modeBtn.setImage(&modeBtnImg);
	modeBtn.setIcon(&modeChevron);
	modeBtn.setTrigger(trigA);
	modeBtn.setEffectGrow();

	// Shown beside a lone "New Snapshot" card, in the grid's second column. It is a card of its own - dark and
	// translucent, the size of the cards, not clickable - so the words read over any picture, and it looks
	// like a note next to the white cards you can choose.
	const int emptyX = (platform->getVideo()->getScreenWidth() - SAVE_LIST_W) / 2 + SAVE_COL_PITCH;
	GuiShape emptyCard(SAVE_CARD_W, SAVE_CARD_H);
	emptyCard.setCorners(GuiCorners(GuiTheme::current().radius));
	emptyCard.setPaint(GuiPaint().color(MenuRGBA(0, 0, 0, 150)).stroke(1.5f, MenuRGBA(255, 255, 255, 80)));
	emptyCard.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	emptyCard.setPosition(emptyX, SAVE_LIST_Y);
	emptyCard.setVisible(false);
	GuiText emptyTitle("No snapshots yet", 16, white);
	GuiText emptyLine0("Remembers the exact moment, so you", 13, white);
	GuiText emptyLine1("can jump back to it any time.", 13, white);
	GuiText * emptyTexts[3] = { &emptyTitle, &emptyLine0, &emptyLine1 };
	const int emptyTextY[3] = { 11, 35, 52 };
	for(int k = 0; k < 3; k++)
	{
		emptyTexts[k]->setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
		emptyTexts[k]->setPosition(emptyX + 16, SAVE_LIST_Y + emptyTextY[k]);
		emptyTexts[k]->setVisible(false);
	}

	// the note that says what a save did, over the bottom of the list
	GuiText toastTxt(nullptr, 16, white);
	toastTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	toastTxt.setPosition(14, 0);
	MenuCheckIcon toastCheck(20, white, pal.accentDark);
	toastCheck.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
	toastCheck.setPosition(10, 0);
	GuiShape toastShape(SAVE_TOAST_W, SAVE_TOAST_H);
	toastShape.setCorners(GuiCorners(SAVE_TOAST_H / 2.0f));
	toastShape.setStyle(GuiShapeStyle(GuiPaint().gradient(pal.accent, pal.accentDark).stroke(2.0f, pal.glow)));
	GuiButton toastBtn(SAVE_TOAST_W, SAVE_TOAST_H);
	toastBtn.setAlignment(ALIGN_H::CENTRE, ALIGN_V::BOTTOM);
	toastBtn.setPosition(0, -(MENU_BAR_BOTTOM_H + 4));
	toastBtn.setLabel(&toastTxt);
	toastBtn.setImage(&toastShape);
	toastBtn.setIcon(&toastCheck);
	toastBtn.setSelectable(false);
	toastBtn.setVisible(false);
	int toastFrames = 0;

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	w.append(&modeBtn);
	w.append(&closeBtn);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);
	menu->mainWindow.appendWithAutoRemove(&gameTxt);
	menu->mainWindow.appendWithAutoRemove(&emptyCard);
	for(int k = 0; k < 3; k++)
		menu->mainWindow.appendWithAutoRemove(emptyTexts[k]);

	// two rows of snapshots with the save file (or a note about it) under them, or three rows with nothing under them
	GuiSaveBrowser saveBrowser(SAVE_LIST_W, 2);
	saveBrowser.setPosition(0, SAVE_LIST_Y);
	saveBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	menu->mainWindow.appendWithAutoRemove(&saveBrowser);
	menu->mainWindow.appendWithAutoRemove(&toastBtn);

	std::unique_ptr<SaveScreenData> data = std::move(preparedSaves);
	auto loadSaves = [&data]() -> bool { return LoadSaveScreenData(data); };

	std::vector<SaveEntry> entries;
	std::vector<SaveCard> cards;
	std::vector<int> backups;

	// Shows the cards, with the cursor on the card of kind `selType` (FILE_STATE / FILE_SRAM) and slot `selSlot`, or with
	// `selType` -1 on the card at `selPos` (or the last one of the grid, when that is gone)
	auto showCards = [&](int selType, int selSlot, int selPos)
	{
		BuildSaveCards(data->saves, gameSave, entries, cards, backups);
		saveBrowser.setRows((!entries.empty() && entries.back().pinned) ? 2 : 3);

		const int gridCount = (int)entries.size() - ((!entries.empty() && entries.back().pinned) ? 1 : 0);
		int select = selPos;
		for(size_t k = 0; selType >= 0 && k < cards.size(); k++)
			if(cards[k].type == selType && cards[k].slot == selSlot)
				select = (int)k;
		if(selType < 0 && select >= gridCount)
			select = gridCount - 1;
		if(select >= (int)entries.size())
			select = (int)entries.size() - 1;
		if(select < 0)
			select = 0;

		saveBrowser.setEntries(entries, select);

		const bool onlyNew = (gridCount == 1);
		emptyCard.setVisible(onlyNew);
		for(int k = 0; k < 3; k++)
			emptyTexts[k]->setVisible(onlyNew);

		menu->mainWindow.changeFocus(&saveBrowser);
	};

	auto showToast = [&](const std::string & text)
	{
		// as wide as the words need (a translation can be much longer than English), within the screen's margins
		toastTxt.setMaxWidth(0);
		toastTxt.setRawText(text.c_str());
		int toastW = toastTxt.getTextWidth() + SAVE_TOAST_PAD_L + SAVE_TOAST_PAD_R;
		if(toastW < SAVE_TOAST_W)
			toastW = SAVE_TOAST_W;
		const int toastMaxW = platform->getVideo()->getScreenWidth() - 2 * MENU_PAGE_MARGIN;
		if(toastW > toastMaxW)
		{
			toastW = toastMaxW;
			toastTxt.setMaxWidth(toastMaxW - SAVE_TOAST_PAD_L - SAVE_TOAST_PAD_R);
		}
		toastShape.setSize(toastW, SAVE_TOAST_H);
		toastBtn.setSize(toastW, SAVE_TOAST_H);
		toastTxt.setPosition((SAVE_TOAST_PAD_L - SAVE_TOAST_PAD_R) / 2, 0);
		toastBtn.setVisible(true);
		toastFrames = SAVE_TOAST_FRAMES;
	};

	// the first free slot (1-99) of a kind of file, or -1
	auto freeSlot = [&](int type) -> int
	{
		for(int s = 1; s < 100; s++)
			if(data->saves.files[type][s] == 0)
				return s;
		return -1;
	};

	// What to do with a card, asked in popovers beside it. The save file's popover leads on to its backups: a list
	// of them, then what to do with the one picked (which then becomes `card`). B steps back to the one before.
	// The action chosen (a SAVEACT_*), or -1.
	auto askAction = [&](SaveCard & card, SaveEntry & entry, const GuiPopover::Anchor & anchor) -> int
	{
		PickerOptions narrow;
		narrow.width = SAVE_POPOVER_W;
		std::vector<PickerItem> items;
		std::vector<int> acts;

		while(true)
		{
			std::string footnote;
			SaveCardMenu(card, (int)backups.size(), items, acts, footnote);
			PickerOptions note;
			note.width = SAVE_POPOVER_W;
			note.footnote = Tr(footnote.c_str());
			const int chosen = MenuPopover_Pick("", items, anchor, nullptr, nullptr, &note);
			if(chosen < 0 || (size_t)chosen >= acts.size())
				return -1;
			if(acts[(size_t)chosen] != SAVEACT_BACKUPS)
				return acts[(size_t)chosen];

			while(true)
			{
				std::vector<PickerItem> list;
				const size_t shown = std::min(backups.size(), (size_t)SAVE_MAX_BACKUPS);

				// Make Backup first, then the ones there are
				PickerItem make;
				make.name = "Make Backup";
				make.hint = "Copy the cartridge's save now";
				make.current = false;
				make.preferred = true;
				make.divider = shown > 0;
				list.push_back(make);

				for(size_t k = 0; k < shown; k++)
				{
					PickerItem it;
					it.name = TrFormat("Backup %d", SaveSlotOf(data->saves.filename[backups[k]], FILE_SRAM));
					it.hint = SaveWhen(data->saves, backups[k]);
					it.current = false;
					list.push_back(it);
				}

				const int picked = MenuPopover_Pick("", list, anchor, nullptr, nullptr, &narrow);
				if(picked < 0 || (size_t)picked > shown)
					break;	// back to the save file's popover
				if(picked == 0)
					return SAVEACT_BACKUP;

				const SaveCard backup = BackupCard(data->saves, backups[(size_t)picked - 1]);
				std::vector<PickerItem> what;
				std::vector<int> whatActs;
				std::string noNote;
				SaveCardMenu(backup, 0, what, whatActs, noNote);
				const int doing = MenuPopover_Pick("", what, anchor, nullptr, nullptr, &narrow);
				if(doing < 0 || (size_t)doing >= whatActs.size())
					continue;	// back to the list of backups

				card = backup;
				entry.title = TrFormat("Backup %d", backup.slot);
				return whatActs[(size_t)doing];
			}
		}
	};

	if(!data)
		return MENU_GAME; // not prepared: there is nothing to show

	showCards(-1, -1, 0);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		if(toastFrames > 0 && --toastFrames == 0)
			toastBtn.setVisible(false);

		const int pos = saveBrowser.getClickedSave();

		if(pos >= 0 && pos < (int)cards.size())
		{
			SaveCard card = cards[(size_t)pos];
			SaveEntry entry = entries[(size_t)pos];
			int act = -1;

			if(entry.info)
			{
				// a note, not a card: the browser does not let it be chosen, so this is only a safeguard
			}
			else if(card.type == FILE_STATE && card.save < 0)
			{
				act = SAVEACT_UPDATE; // New Snapshot: it only ever adds one, so there is nothing to ask
			}
			else
			{
				// popovers beside the card, over this screen, which keeps the card highlighted but takes no input
				{
					MenuPageDisabled pageDisabled;
					act = askAction(card, entry, saveBrowser.getEntryAnchor(pos));
				}
				saveBrowser.resetState();
				menu->mainWindow.changeFocus(&saveBrowser);
			}

			if(act >= 0)
			{
				int result = 0;
				int newSlot = -1;
				bool changed = false;	// the list of files changed: look again
				const char * saved = nullptr;

				if(card.save >= 0)
					MakeFilePath(filepath, card.type, data->saves.filename[card.save]);

				switch(act)
				{
					case SAVEACT_LOAD:
					case SAVEACT_RESTORE:
						if(!RunSaveOp(SAVEOP_LOAD, card.type, filepath, &result))
							return MENU_EXIT;
						if(result && card.type == FILE_STATE)
							FlushEmulatorAudio(); // the loaded Snapshot replaces what was playing
						if(result)
							selection = MENU_EXIT;	// back to the game
						break;

					case SAVEACT_UPDATE: // Update / Replace / a New Snapshot
					{
						if(card.save < 0)
						{
							newSlot = freeSlot(FILE_STATE);
							if(newSlot < 0)
							{
								ErrorPrompt("All 99 snapshot slots are in use. Delete one to make room.");
								break;
							}
							MakeFilePath(filepath, FILE_STATE, Memory.ROMFilename, newSlot);
						}
						else if(!card.playing && !WindowPrompt(TrMessage<>("Replace %s?", Tr(entry.title.c_str())),
							"It will be overwritten with your progress right now.", "Replace", "Cancel"))
							break;

						if(!RunSaveOp(SAVEOP_SAVE, FILE_STATE, filepath, &result, true))
							return MENU_EXIT;

						if(result)
						{
							changed = true;
							if(newSlot >= 0)
							{
								saved = "%s saved";
							}
							else
							{
								newSlot = card.slot;
								saved = "%s updated";
							}

							if(card.autoSnap)
								AutoSnapshotWritten();	// asked for by hand, but it is the autosave all the same
						}
						else
							ErrorPrompt("Save failed!");
						break;
					}

					case SAVEACT_SAVENOW:
					case SAVEACT_BACKUP:
					{
						int slot = 0;
						if(act == SAVEACT_BACKUP)
						{
							slot = freeSlot(FILE_SRAM);
							if(slot < 0 || (int)backups.size() >= SAVE_MAX_BACKUPS)
							{
								ErrorPrompt(TrMessage<>("All %d backup slots are in use. Delete one to make room.", SAVE_MAX_BACKUPS));
								break;
							}
						}
						if(act == SAVEACT_BACKUP || card.save < 0)	// Save Now on a file that exists writes that very file
							MakeFilePath(filepath, FILE_SRAM, Memory.ROMFilename, slot);

						if(!RunSaveOp(SAVEOP_SAVE, FILE_SRAM, filepath, &result, true))
							return MENU_EXIT;

						if(result)
						{
							changed = true;
							newSlot = slot;
							saved = (act == SAVEACT_BACKUP) ? "%s saved" : "%s updated";

							if(act == SAVEACT_SAVENOW)
								CartridgeSaveWritten();
						}
						else
							ErrorPrompt("Save failed!");
						break;
					}

					case SAVEACT_DELETE:
					{
						std::string question = TrFormat("Delete %s?", Tr(entry.title.c_str()));
						const char * detail = "This can't be undone.";
						if(card.autoSnap && EmuSettings.saveMode == SAVEMODE_SNAPSHOT)
							detail = "Next time you open this game it starts from its Cartridge Save, or from the beginning. This can't be undone.";
						else if(card.autoSnap)
							detail = "It is not being updated in the current Save Mode. This can't be undone.";
						else if(card.playing)
							detail = "This is the snapshot you started from. This can't be undone.";

						if(!WindowPrompt(question.c_str(), detail, "Delete", "Cancel"))
							break;

						if(!RunSaveOp(SAVEOP_DELETE, card.type, filepath, &result))
							return MENU_EXIT;

						if(card.type == FILE_STATE && strcmp(filepath, GetPlayingFrom()) == 0)
							ClearPlayingFrom(); // or the next snapshot to take this slot would look like the one we started from

						changed = true;
						break;
					}
				}

				if(changed && selection == MENU_NONE)
				{
					if(!loadSaves())
						return MENU_EXIT;

					// the cursor stays where it was: on the save file for anything done to it or its backups, on the
					// snapshot just written, or where a deleted snapshot was
					if(card.type == FILE_SRAM)
						showCards(FILE_SRAM, 0, pos);
					else if(act == SAVEACT_DELETE)
						showCards(-1, -1, pos);
					else
						showCards(FILE_STATE, newSlot, pos);

					if(saved)
					{
						std::string what = (card.type == FILE_SRAM)
							? (newSlot == 0 ? Tr("Cartridge Save") : TrFormat("Backup %d", newSlot))
							: (newSlot == 0 ? Tr("Auto Snapshot") : TrFormat("Snapshot %d", newSlot));
						showToast(TrFormat(saved, what.c_str()));
					}
				}
			}
		}

		if(modeBtn.getState() == STATE::CLICKED)
		{
			modeBtn.resetState();

			std::vector<PickerItem> modes;
			for(int k = 0; k < SAVEMODE_LENGTH; k++)
			{
				PickerItem it;
				it.name = Tr(modeNames[k]);
				it.hint = Tr(modeHelps[k]);
				it.current = (k == EmuSettings.saveMode);
				it.preferred = it.current;
				it.divider = false;
				modes.push_back(it);
			}
			PickerOptions wide;
			wide.width = 340;	// the longest help wraps to two lines at this width

			int chosen;
			{
				MenuPageDisabled pageDisabled;
				chosen = MenuPopover_Pick("Save Mode", modes, GuiPopover::Anchor(modeBtn), nullptr, nullptr, &wide);
			}
			saveBrowser.resetState();

			if(chosen >= 0 && chosen < SAVEMODE_LENGTH && chosen != EmuSettings.saveMode)
			{
				EmuSettings.saveMode = chosen;
				modeValueTxt.setText(modeNames[chosen]);
				const int was = saveBrowser.getSelectedPosition();
				if(was >= 0 && was < (int)cards.size())
					showCards(cards[(size_t)was].type, cards[(size_t)was].slot, 0);
				else
					showCards(-1, -1, 0);
				showToast(TrFormat("Save Mode: %s", Tr(modeNames[chosen])));
			}
			else
				menu->mainWindow.changeFocus(&saveBrowser);
		}
		else if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAME;
		}
		else if(closeBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_EXIT;

			exitSound->play();
			menu->bgTopImg.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			closeBtn.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			titleTxt.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			backBtn.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->bgBottomImg.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->btnLogo.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);

			w.setEffect(EFFECT::FADE, -15);

			while(w.getEffect() > 0)
			{
				if(!UpdateGui()) return MENU_EXIT;
			}
		}
	}

	ResetBrowser();
	return selection;
}

//! Steps a zero-based setting one way or the other, wrapping around
template<typename T>
static void StepSetting(T & value, int dir, int count)
{
	value = static_cast<T>((static_cast<int>(value) + dir + count) % count);
}

//! The turbo buttons that the platform's controllers have
static bool TurboButtonAvailable(int button)
{
	switch(button)
	{
		case TURBO_BUTTON_Z:
		case TURBO_BUTTON_C:
		case TURBO_BUTTON_1:
		case TURBO_BUTTON_2:
#if defined(__SWITCH__) || defined(__linux__)
			return false;
#else
			return true;
#endif
		case TURBO_BUTTON_L3:
		case TURBO_BUTTON_R3:
#if defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
			return true;
#else
			return false;
#endif
		default:
			return true;
	}
}

static bool MenuToggleAvailable(int toggle)
{
	(void)toggle; // every choice is available on some platforms
#if !defined(__WIIU__) && !defined(__SWITCH__) && !defined(__linux__)
	if(toggle == GAMEPAD_MENU_TOGGLE_L3R3)
		return false;
#endif
#ifdef HW_DOL
	if(toggle == GAMEPAD_MENU_TOGGLE_PLUSMINUS || toggle == GAMEPAD_MENU_TOGGLE_ZLZR)
		return false;
#endif
	return true;
}

/****************************************************************************
 * MenuGameSettings
 ***************************************************************************/
static int MenuGameSettings()
{
	int selection = MENU_NONE;
	char filepath[1024];

	GuiText titleTxt("Game Settings", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,50);

	GuiImageData iconVideo(icon_settings_video_png);
	GuiImageData iconEmulation(icon_settings_emulation_png);
	GuiImageData iconCheats(icon_game_cheats_png);
	GuiImageData iconScreenshot(icon_settings_screenshot_png);

	GuiTrigger trigHome;
	GuiTrigger trigB;
	trigHome.setButtonOnlyTrigger(-1, INPUT_BTN_HOME);
	trigB.setSecondaryTrigger();

	MenuLargeButton emulationBtn("Emulation", &iconEmulation, -MenuTileStep() / 2, 112);
	
	MenuLargeButton videoBtn("Video", &iconVideo, MenuTileStep() / 2, 112);

	MenuLargeButton screenshotBtn("Screenshot", &iconScreenshot, -MenuTileStep() / 2, 244);
	
	// With no cheats loaded the button says so (it can still be clicked, and explains)
	const bool haveCheats = Cheat.g.size() > 0;
	MenuLargeButton cheatsBtn(haveCheats ? "Cheats" : "Cheats (none)", &iconCheats, MenuTileStep() / 2, 244);
	if(!haveCheats)
	{
		cheatsBtn.labelTxt.setColor((PixelColor){110, 110, 110, 255});
		cheatsBtn.iconImg.setAlpha(90);
	}

	GuiImageData iconClose(icon_close_png);
	MenuCompactButton closeBtn("Close", &iconClose, ALIGN_H::RIGHT, ALIGN_V::TOP, -MENU_SETTINGS_EDGE, MENU_CLOSE_BTN_Y, &trigHome);
	closeBtn.setSoundClick(nullptr);

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&titleTxt);
	w.append(&videoBtn);
	w.append(&emulationBtn);
	w.append(&screenshotBtn);
	w.append(&cheatsBtn);
	w.append(&closeBtn);
	w.append(&backBtn);
	
	menu->mainWindow.appendWithAutoRemove(&w);

	// Opening from the game menu: the first button. Coming back from one of its pages: the button that opened it.
	switch(previousMenu)
	{
		case MENU_GAMESETTINGS_VIDEO:
			SelectButton(w, videoBtn);
			break;
		case MENU_GAMESETTINGS_CHEATS:
			SelectButton(w, cheatsBtn);
			break;
		default:
			SelectButton(w, emulationBtn);
			break;
	}


	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		if(videoBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS_VIDEO;
		}
		else if(emulationBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS_EMULATION;
		}
		else if(cheatsBtn.getState() == STATE::CLICKED)
		{
			cheatsBtn.resetState();

			if(Cheat.g.size() > 0) {
				selection = MENU_GAMESETTINGS_CHEATS;
			}
			else {
				InfoPrompt("Cheats file not found!");
				SelectButton(w, cheatsBtn);
			}
		}
		else if(screenshotBtn.getState() == STATE::CLICKED)
		{
			if (WindowPrompt("Preview Screenshot", "Save a new Preview Screenshot? Current Screenshot image will be overwritten.", "OK", "Cancel"))
			{
				if(platform->getFileSystem()->getPath(filepath, EmuSettings.loadDevice, EmuSettings.screenshotsFolder, Memory.ROMFilename))
					SavePreviewImg(filepath, NOTSILENT);
				else
					ErrorPrompt("Maximum filepath length reached!");
			}
			SelectButton(w, screenshotBtn);
		}
		else if(closeBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_EXIT;

			exitSound->play();
			menu->bgTopImg.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			closeBtn.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			titleTxt.setEffect(EFFECT::SLIDE_TOP | EFFECT::SLIDE_OUT, 15);
			backBtn.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->bgBottomImg.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);
			menu->btnLogo.setEffect(EFFECT::SLIDE_BOTTOM | EFFECT::SLIDE_OUT, 15);

			w.setEffect(EFFECT::FADE, -15);

			while(w.getEffect() > 0)
			{
				if(!UpdateGui()) return MENU_EXIT;
			}
		}
		else if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAME;
		}
	}

	return selection;
}

/****************************************************************************
 * MenuGameCheats
 *
 * Displays a list of cheats available, and allows the user to enable/disable
 * them.
 ***************************************************************************/
static int MenuGameCheats()
{
	int selection = MENU_NONE;
	int ret;
	int step;
	uint16_t i = 0;
	OptionList options;

	for(i=0; i < Cheat.g.size(); i++)
	{
		snprintf (options.name[i], 50, "%s", Cheat.g[i].name);
		sprintf (options.value[i], "%s", Cheat.g[i].enabled == true ? "On" : "Off");
	}

	options.length = i;

	GuiText titleTxt("Game Settings - Cheats", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,50);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_OPTIONS_H, &options);
	optionBrowser.setPosition(0, MENU_LIST_Y);
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	optionBrowser.setCol2Position(MenuOptionsCol2(475));

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);

		if(ret >= 0)
		{
			ToggleCheat(ret);
			sprintf (options.value[ret], "%s", Cheat.g[ret].enabled == true ? "On" : "Off");
			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS;
		}
	}
	return selection;
}

/****************************************************************************
 * What screens built outside this file need of the menu (see menu.h)
 ***************************************************************************/
GuiWindow& MenuMainWindow()
{
	return menu->mainWindow;
}

bool MenuUpdateGui()
{
	return UpdateGui();
}

bool MenuConfirm(const char * title, const char * msg, const char * yes, const char * no)
{
	return WindowPrompt(title, msg, yes, no) == 1;
}

/****************************************************************************
 * Aspect Ratio
 ***************************************************************************/
//! The choice in effect, which can differ from the stored one on GameCube / Wii
static int ShownAspectRatio()
{
	const int value = EmuSettings.videoAspectRatioCorrection;
#if defined(HW_RVL) || defined(HW_DOL)
	// 240p only has the original picture or a stretched one
	if (EmuSettings.videoMode == VIDEOMODE_ORIGINAL_240P)
		return value == VIDEO_ASPECT_RATIO_STRETCH ? value : VIDEO_ASPECT_RATIO_4_3;
#endif
	return value;
}

static void StepAspectRatio(int dir)
{
	// The order the choices are offered in, which is not the order of their stored values
#if defined(HW_RVL) || defined(HW_DOL)
	static const int order[] = { VIDEO_ASPECT_RATIO_STRETCH, VIDEO_ASPECT_RATIO_4_3,
		VIDEO_ASPECT_RATIO_4_3_2X, VIDEO_ASPECT_RATIO_SQUARE };
	const int count = EmuSettings.videoMode == VIDEOMODE_ORIGINAL_240P ? 2 : 4;
#else
	static const int order[] = { VIDEO_ASPECT_RATIO_STRETCH, VIDEO_ASPECT_RATIO_4_3,
		VIDEO_ASPECT_RATIO_SQUARE, VIDEO_ASPECT_RATIO_PIXEL_PERFECT };
	const int count = 4;
#endif

	int index = 0;
	while (index < count - 1 && order[index] != ShownAspectRatio())
		++index;

	StepSetting(index, dir, count);
	EmuSettings.videoAspectRatioCorrection = order[index];
}

/****************************************************************************
 * MenuSettingsVideo
 ***************************************************************************/

static void ScreenZoomWindowUpdate(void * ptr, float h, float v)
{
	GuiButton * b = (GuiButton *)ptr;
	if(b->getState() == STATE::CLICKED)
	{
		EmuSettings.videoZoomHor += h;
		EmuSettings.videoZoomVert += v;

		char zoom[10];
		sprintf(zoom, "%.2f%%", EmuSettings.videoZoomHor*100);
		settingText->setRawText(zoom);
		sprintf(zoom, "%.2f%%", EmuSettings.videoZoomVert*100);
		settingText2->setRawText(zoom);
		b->resetState();
	}
}

static void ScreenZoomWindowLeftClick(void * ptr) { ScreenZoomWindowUpdate(ptr, -0.01, 0); }
static void ScreenZoomWindowRightClick(void * ptr) { ScreenZoomWindowUpdate(ptr, +0.01, 0); }
static void ScreenZoomWindowUpClick(void * ptr) { ScreenZoomWindowUpdate(ptr, 0, +0.01); }
static void ScreenZoomWindowDownClick(void * ptr) { ScreenZoomWindowUpdate(ptr, 0, -0.01); }

static void ScreenZoomWindow()
{
	GuiWindow * w = new GuiWindow(200,200);
	w->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

	MenuArrowButton arrowLeftBtn(SHAPE::TRIANGLE_LEFT, ALIGN_H::CENTRE, ALIGN_V::MIDDLE, 50, 0, ScreenZoomWindowLeftClick);

	MenuArrowButton arrowRightBtn(SHAPE::TRIANGLE_RIGHT, ALIGN_H::CENTRE, ALIGN_V::MIDDLE, 164, 0, ScreenZoomWindowRightClick);

	MenuArrowButton arrowUpBtn(SHAPE::TRIANGLE_UP, ALIGN_H::CENTRE, ALIGN_V::MIDDLE, -76, -27, ScreenZoomWindowUpClick);

	MenuArrowButton arrowDownBtn(SHAPE::TRIANGLE_DOWN, ALIGN_H::CENTRE, ALIGN_V::MIDDLE, -76, 27, ScreenZoomWindowDownClick);

	MenuScreenShape screenPositionImg;
	screenPositionImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	screenPositionImg.setPosition(0, 0);

	settingText = new GuiText(nullptr, 20, (PixelColor){0, 0, 0, 255});
	settingText2 = new GuiText(nullptr, 20, (PixelColor){0, 0, 0, 255});
	char zoom[10];
	sprintf(zoom, "%.2f%%", EmuSettings.videoZoomHor*100);
	settingText->setRawText(zoom);
	settingText->setPosition(108, 0);
	sprintf(zoom, "%.2f%%", EmuSettings.videoZoomVert*100);
	settingText2->setRawText(zoom);
	settingText2->setPosition(-76, 0);

	float currentZoomHor = EmuSettings.videoZoomHor;
	float currentZoomVert = EmuSettings.videoZoomVert;

	w->append(&arrowLeftBtn);
	w->append(&arrowRightBtn);
	w->append(&arrowUpBtn);
	w->append(&arrowDownBtn);
	w->append(&screenPositionImg);
	w->append(settingText);
	w->append(settingText2);

	if(!SettingWindow("Screen Zoom",w))
	{
		// undo changes
		EmuSettings.videoZoomHor = currentZoomHor;
		EmuSettings.videoZoomVert = currentZoomVert;
	}

	delete(w);
	delete(settingText);
	delete(settingText2);
}

static void ScreenPositionWindowUpdate(void * ptr, int x, int y)
{
	GuiButton * b = (GuiButton *)ptr;
	if(b->getState() == STATE::CLICKED)
	{
		EmuSettings.videoXshift += x;
		EmuSettings.videoYshift += y;

		if(!(EmuSettings.videoXshift > -50 && EmuSettings.videoXshift < 50))
			EmuSettings.videoXshift = 0;
		if(!(EmuSettings.videoYshift > -50 && EmuSettings.videoYshift < 50))
			EmuSettings.videoYshift = 0;

		char shift[10];
		sprintf(shift, "%hd, %hd", EmuSettings.videoXshift, EmuSettings.videoYshift);
		settingText->setRawText(shift);
		b->resetState();
	}
}

static void ScreenPositionWindowLeftClick(void * ptr) { ScreenPositionWindowUpdate(ptr, -1, 0); }
static void ScreenPositionWindowRightClick(void * ptr) { ScreenPositionWindowUpdate(ptr, +1, 0); }
static void ScreenPositionWindowUpClick(void * ptr) { ScreenPositionWindowUpdate(ptr, 0, -1); }
static void ScreenPositionWindowDownClick(void * ptr) { ScreenPositionWindowUpdate(ptr, 0, +1); }

static void ScreenPositionWindow()
{
	GuiWindow * w = new GuiWindow(150,150);
	w->setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
	w->setPosition(0, -10);

	MenuArrowButton arrowLeftBtn(SHAPE::TRIANGLE_LEFT, ALIGN_H::LEFT, ALIGN_V::MIDDLE, 0, 0, ScreenPositionWindowLeftClick);

	MenuArrowButton arrowRightBtn(SHAPE::TRIANGLE_RIGHT, ALIGN_H::RIGHT, ALIGN_V::MIDDLE, 0, 0, ScreenPositionWindowRightClick);

	MenuArrowButton arrowUpBtn(SHAPE::TRIANGLE_UP, ALIGN_H::CENTRE, ALIGN_V::TOP, 0, 0, ScreenPositionWindowUpClick);

	MenuArrowButton arrowDownBtn(SHAPE::TRIANGLE_DOWN, ALIGN_H::CENTRE, ALIGN_V::BOTTOM, 0, 0, ScreenPositionWindowDownClick);

	MenuScreenShape screenPositionImg;
	screenPositionImg.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);

	settingText = new GuiText(nullptr, 20, (PixelColor){0, 0, 0, 255});
	char shift[10];
	sprintf(shift, "%i, %i", EmuSettings.videoXshift, EmuSettings.videoYshift);
	settingText->setRawText(shift);

	int currentX = EmuSettings.videoXshift;
	int currentY = EmuSettings.videoYshift;

	w->append(&arrowLeftBtn);
	w->append(&arrowRightBtn);
	w->append(&arrowUpBtn);
	w->append(&arrowDownBtn);
	w->append(&screenPositionImg);
	w->append(settingText);

	if(!SettingWindow("Screen Position",w))
	{
		// undo changes
		EmuSettings.videoXshift = currentX;
		EmuSettings.videoYshift = currentY;
	}

	delete(w);
	delete(settingText);
}

static int MenuSettingsGeneralMappings()
{
	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;

	sprintf(options.name[i++], "Turbo Mode");
	sprintf(options.name[i++], "Turbo Mode Button");
	sprintf(options.name[i++], "Menu Toggle");
	sprintf(options.name[i++], "Map ABXY to Right Stick");

	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	UiScope ui;
	GuiLabel& title = ui.label("General Mappings").fontSize(UI_FONT_TITLE - 2).textColor(MenuChromeText());
	GuiLabel& hint = ui.label("Turbo mode, the menu toggle and ABXY on the right stick").fontSize(UI_FONT_SMALL + 2).textColor(MenuChromeTextMuted());
	hint.setMaxWidth(176);
	hint.setScroll(SCROLL::HORIZONTAL);
	GuiLayout& titleBlock = ui.column().gap(4).size(176, 0).add(title).add(hint);
	GuiLayout& header = ui.row().size(platform->getVideo()->getScreenWidth(), MENU_BAR_TOP_H).pad(MENU_PAGE_MARGIN, 0)
		.align(LAYOUT_ALIGN::CENTRE).add(titleBlock);
	header.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	header.setPosition(0, 0);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_OPTIONS_H, &options);
	optionBrowser.setPosition(0, MENU_LIST_Y);
	optionBrowser.setCol2Position(MenuOptionsCol2(240));
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&header);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);
		const int dir = step ? step : 1;

		switch (ret)
		{
			case 0:
				EmuSettings.turboModeEnabled = !EmuSettings.turboModeEnabled;
				break;

			case 1:
				do {
					StepSetting(EmuSettings.turboModeButton, dir, TURBO_BUTTON_LENGTH);
				} while(!TurboButtonAvailable(EmuSettings.turboModeButton));
				break;

			case 2:
				do {
					StepSetting(EmuSettings.gamepadMenuToggle, dir, GAMEPAD_MENU_TOGGLE_LENGTH);
				} while(!MenuToggleAvailable(EmuSettings.gamepadMenuToggle));
				break;

			case 3:
				EmuSettings.mapAbxyRightStick = !EmuSettings.mapAbxyRightStick;
				break;
		}

		if(ret >= 0 || firstRun)
		{
			firstRun = false;
			sprintf (options.value[0], "%s", EmuSettings.turboModeEnabled ? "On" : "Off");
			
			switch(EmuSettings.turboModeButton)
			{
				case 0:
#ifdef __SWITCH__
					sprintf (options.value[1], "Default (Right Stick / Joy-Con Stick Click)"); break;
#else
					sprintf (options.value[1], "Default (Right Stick)"); break;
#endif
				case 1:
					sprintf (options.value[1], "A"); break;
				case 2:
					sprintf (options.value[1], "B"); break;
				case 3:
					sprintf (options.value[1], "X"); break;
				case 4:
					sprintf (options.value[1], "Y"); break;
				case 5:
					sprintf (options.value[1], "L"); break;
				case 6:
					sprintf (options.value[1], "R"); break;
				case 7:
					sprintf (options.value[1], "ZL"); break;
				case 8:
					sprintf (options.value[1], "ZR"); break;
				case 9:
					sprintf (options.value[1], "Z"); break;
				case 10:
					sprintf (options.value[1], "C"); break;
				case 11:
					sprintf (options.value[1], "1"); break;
				case 12:
					sprintf (options.value[1], "2"); break;
				case 13:
					sprintf (options.value[1], "Plus"); break;
				case 14:
					sprintf (options.value[1], "Minus"); break;
				case TURBO_BUTTON_L3:
					sprintf (options.value[1], "L3"); break;
				case TURBO_BUTTON_R3:
					sprintf (options.value[1], "R3"); break;
			}

			switch(EmuSettings.gamepadMenuToggle)
			{
				case GAMEPAD_MENU_TOGGLE_DEFAULT:
					sprintf (options.value[2], "Default (All Enabled)"); break;
				case GAMEPAD_MENU_TOGGLE_HOME_RIGHTSTICK:
#ifdef __SWITCH__
					sprintf (options.value[2], "Right Stick"); break; // the Switch has no Home to give
#else
					sprintf (options.value[2], "Home / Right Stick"); break;
#endif
				case GAMEPAD_MENU_TOGGLE_LRSTART_12PLUS:
#ifdef __SWITCH__
					sprintf (options.value[2], "L+R+Plus"); break;
#else
					sprintf (options.value[2], "L+R+Start / 1+2+Plus"); break;
#endif
				case GAMEPAD_MENU_TOGGLE_L3R3:
					sprintf (options.value[2], "L3+R3"); break;
				case GAMEPAD_MENU_TOGGLE_PLUSMINUS:
#ifdef __linux__
					sprintf (options.value[2], "Start+Select"); break;
#else
					sprintf (options.value[2], "Plus+Minus"); break;
#endif
				case GAMEPAD_MENU_TOGGLE_ZLZR:
#ifdef __linux__
					sprintf (options.value[2], "L2+R2"); break;
#else
					sprintf (options.value[2], "ZL+ZR"); break;
#endif
			}

			sprintf (options.value[3], "%s", EmuSettings.mapAbxyRightStick ? "On" : "Off");

			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS_MAPPINGS;
		}
	}
	return selection;
}

static int MenuSettingsVideo()
{
	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;
#if defined(HW_RVL) || defined(HW_DOL)
	sprintf(options.name[i++], "Output Mode");
#else
	options.name[i++][0] = 0; // Output Mode is GameCube / Wii only
#endif
	sprintf(options.name[i++], "Aspect Ratio");
#ifdef HW_DOL
	sprintf(options.name[i++], "TV Shape");
#else
	options.name[i++][0] = 0; // TV Shape is GameCube only
#endif
	sprintf(options.name[i++], "Bilinear Filtering");
#if defined(HW_RVL) || defined(HW_DOL)
	sprintf(options.name[i++], "Hardware Softening");
#else
	options.name[i++][0] = 0; // Hardware Softening is GameCube / Wii only
#endif
#if defined(HW_RVL) || defined(HW_DOL) || defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
	sprintf(options.name[i++], "Upscaling");
#else
	options.name[i++][0] = 0; // upscaling filters not available on this platform
#endif
	sprintf(options.name[i++], "Scanline Overlay");
	sprintf(options.name[i++], "Screen Zoom");
	sprintf(options.name[i++], "Screen Position");
	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	GuiText titleTxt("Game Settings - Video", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,50);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_OPTIONS_H, &options);
	optionBrowser.setPosition(0, MENU_LIST_Y);
	optionBrowser.setCol2Position(MenuOptionsCol2(240));
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);
		const int dir = step ? step : 1;

		switch (ret)
		{
			case 0:
				StepSetting(EmuSettings.videoMode, dir, VIDEOMODE_LENGTH);
				break;

			case 1:
				StepAspectRatio(dir);
				break;

#ifdef HW_DOL
			case 2:
				StepSetting(EmuSettings.tvShape, dir, TV_SHAPE_LENGTH);
				break;
#endif

			case 3:
				EmuSettings.videoBilinearFilter = !EmuSettings.videoBilinearFilter;
				break;

			case 4:
				StepSetting(EmuSettings.videoHardwareSoften, dir, VIDEO_HW_SOFTEN_LENGTH);
				break;

#if defined(HW_RVL) || defined(HW_DOL) || defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
			case 5:
				StepSetting(EmuSettings.videoUpscalingFilter, dir, NUM_UPSCALE_FILTERS);
				break;
#endif

			case 6:
				EmuSettings.videoScanlines = !EmuSettings.videoScanlines;
				break;

			case 7:
				if(!step) ScreenZoomWindow();
				break;

			case 8:
				if(!step) ScreenPositionWindow();
				break;
		}

		if(ret >= 0 || firstRun)
		{
			firstRun = false;

			switch(EmuSettings.videoMode)
			{
				case VIDEOMODE_AUTO:
					sprintf (options.value[0], "Automatic (Recommended)"); break;
				case VIDEOMODE_NTSC:
					sprintf (options.value[0], "NTSC (480i)"); break;
				case VIDEOMODE_PROGRESSIVE:
					sprintf (options.value[0], "Progressive (480p)"); break;
				case VIDEOMODE_PAL:
					sprintf (options.value[0], "PAL (50Hz)"); break;
				case VIDEOMODE_PAL60:
					sprintf (options.value[0], "PAL (60Hz)"); break;
				case VIDEOMODE_PROGRESSIVE_576P:
					sprintf (options.value[0], "Progressive (576p)"); break;
				case VIDEOMODE_ORIGINAL_240P:
					sprintf (options.value[0], "Original (240p)"); break;
			}

			switch(ShownAspectRatio())
			{
				case VIDEO_ASPECT_RATIO_STRETCH:
					sprintf (options.value[1], "Stretch to Fit"); break;
				case VIDEO_ASPECT_RATIO_4_3:
#if defined(HW_RVL) || defined(HW_DOL)
					// The 240p modes keep the original console's own shape
					if (EmuSettings.videoMode == VIDEOMODE_ORIGINAL_240P)
						sprintf (options.value[1], "Original");
					else
#endif
					sprintf (options.value[1], "4:3");
					break;
				case VIDEO_ASPECT_RATIO_SQUARE:
					sprintf (options.value[1], "Square Pixels"); break;
				case VIDEO_ASPECT_RATIO_PIXEL_PERFECT:
#if defined(HW_RVL) || defined(HW_DOL)
					sprintf (options.value[1], "4:3 (2x)"); break;
#else
					sprintf (options.value[1], "Pixel Perfect"); break;
#endif
			}

#ifdef HW_DOL
			sprintf (options.value[2], "%s", EmuSettings.tvShape == TV_SHAPE_16_9 ? "16:9" : "4:3");
#endif

#if defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
			if (EmuSettings.videoUpscalingFilter == UPSCALE_SHARP_BILINEAR)
				sprintf (options.value[3], "N/A"); // Sharp Bilinear does its own filtering
			else
#endif
			sprintf (options.value[3], "%s", EmuSettings.videoBilinearFilter ? "On" : "Off");

			switch(EmuSettings.videoHardwareSoften)
			{
				case VIDEO_HW_SOFTEN_OFF:
					sprintf (options.value[4], "Off"); break;
				case VIDEO_HW_SOFTEN_AUTO:
					sprintf (options.value[4], "Auto"); break;
				case VIDEO_HW_SOFTEN_SHARP:
					sprintf (options.value[4], "Sharp"); break;
				case VIDEO_HW_SOFTEN_SOFT:
					sprintf (options.value[4], "Soft"); break;
			}

#if defined(HW_RVL) || defined(HW_DOL) || defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
			sprintf (options.value[5], "%s", GetUpscaleFilterName(EmuSettings.videoUpscalingFilter));
#endif
			sprintf (options.value[6], "%s", EmuSettings.videoScanlines ? "On" : "Off");
			sprintf (options.value[7], "%.2f%%, %.2f%%", EmuSettings.videoZoomHor*100, EmuSettings.videoZoomVert*100);
			sprintf (options.value[8], "%d, %d", EmuSettings.videoXshift, EmuSettings.videoYshift);

			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS;
		}
	}
	return selection;
}

/****************************************************************************
 * MenuSettingsEmulation
 ***************************************************************************/
static int MenuSettingsEmulation()
{
	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;

	sprintf(options.name[i++], "SNES Hi-Res Mode");
	sprintf(options.name[i++], "Sprites Per-Line Limit");
	sprintf(options.name[i++], "SuperFX Overclock");
	sprintf(options.name[i++], "Audio Interpolation");
	sprintf(options.name[i++], "Mute Game Audio");
	sprintf(options.name[i++], "Frame Skipping");
	sprintf(options.name[i++], "Crosshair");
	sprintf(options.name[i++], "Show Framerate");
	sprintf(options.name[i++], "Show Local Time");
	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	GuiText titleTxt("Game Settings - Emulation", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	titleTxt.setPosition(50,50);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_OPTIONS_H, &options);
	optionBrowser.setPosition(0, MENU_LIST_Y);
	optionBrowser.setCol2Position(MenuOptionsCol2(200));
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);
	
	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;
		ret = optionBrowser.getChangedOption(step);
		const int dir = step ? step : 1;
		
		switch (ret)
		{
			case 0:
				EmuSettings.hiResolution = !EmuSettings.hiResolution;
				break;

			case 1:
				EmuSettings.spriteLimit = !EmuSettings.spriteLimit;
				break;

			case 2:
				#ifndef HW_DOL
				StepSetting(EmuSettings.sfxOverclock, dir, SFXOVERCLOCK_LENGTH);
				#else
				StepSetting(EmuSettings.sfxOverclock, dir, SFXOVERCLOCK_60MHZ + 1);
				#endif
				switch(EmuSettings.sfxOverclock)
				{
					case SFXOVERCLOCK_OFF: Settings.SuperFXSpeedPerLine = 5823405; break;
					case SFXOVERCLOCK_20MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 20.5e6; break;
					case SFXOVERCLOCK_40MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 40.5e6; break;
					case SFXOVERCLOCK_60MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 60.5e6; break;
					case SFXOVERCLOCK_80MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 80.5e6; break;
					case SFXOVERCLOCK_100MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 100.5e6; break;
					case SFXOVERCLOCK_120MHZ: Settings.SuperFXSpeedPerLine = 0.417 * 120.5e6; break;
				}
				S9xResetSuperFX();
				S9xReset();
				break;

			case 3:
				StepSetting(EmuSettings.interpolation, dir, 5);
				switch(EmuSettings.interpolation)
				{
					case 0: Settings.InterpolationMethod = DSP_INTERPOLATION_GAUSSIAN; break;
					case 1: Settings.InterpolationMethod = DSP_INTERPOLATION_LINEAR; break;
					case 2: Settings.InterpolationMethod = DSP_INTERPOLATION_CUBIC; break;
					case 3: Settings.InterpolationMethod = DSP_INTERPOLATION_SINC; break;
					case 4: Settings.InterpolationMethod = DSP_INTERPOLATION_NONE; break;
				}
				S9xReset();
				break;

			case 4:
				EmuSettings.muteAudio = !EmuSettings.muteAudio;
				break;

			case 5:
				EmuSettings.frameSkip = !EmuSettings.frameSkip;
				break;

			case 6:
				EmuSettings.crosshair = !EmuSettings.crosshair;
				break;

			case 7:
				Settings.DisplayFrameRate = !Settings.DisplayFrameRate;
				break;

			case 8:
				Settings.DisplayTime = !Settings.DisplayTime;
				break;
		}
		
	if(ret >= 0 || firstRun)
		{
			firstRun = false;

			sprintf (options.value[0], "%s", EmuSettings.hiResolution ? "On" : "Off");
			sprintf (options.value[1], "%s", EmuSettings.spriteLimit ? "On" : "Off");
			
			switch(EmuSettings.sfxOverclock)
			{
				case SFXOVERCLOCK_OFF:
					sprintf (options.value[2], "Default"); break;
				case SFXOVERCLOCK_20MHZ:
					sprintf (options.value[2], "20 MHz"); break;
				case SFXOVERCLOCK_40MHZ:
					sprintf (options.value[2], "40 MHz"); break;
				case SFXOVERCLOCK_60MHZ:
					sprintf (options.value[2], "60 MHz"); break;
				case SFXOVERCLOCK_80MHZ:
					sprintf (options.value[2], "80 MHz"); break;
				case SFXOVERCLOCK_100MHZ:
					sprintf (options.value[2], "100 MHz"); break;
				case SFXOVERCLOCK_120MHZ:
					sprintf (options.value[2], "120 MHz"); break;
			}

			switch(EmuSettings.interpolation)
			{
				case 0:
					sprintf (options.value[3], "Gaussian (Accurate)"); break;
				case 1:
					sprintf (options.value[3], "Linear"); break;
				case 2:
					sprintf (options.value[3], "Cubic"); break;
				case 3:
					sprintf (options.value[3], "Sinc"); break;
				case 4:
					sprintf (options.value[3], "None"); break;
			}

			sprintf (options.value[4], "%s", EmuSettings.muteAudio ? "On" : "Off");
			sprintf (options.value[5], "%s", EmuSettings.frameSkip ? "On" : "Off");
			sprintf (options.value[6], "%s", EmuSettings.crosshair ? "On" : "Off");
			sprintf (options.value[7], "%s", Settings.DisplayFrameRate ? "On" : "Off");
			sprintf (options.value[8], "%s", Settings.DisplayTime ? "On" : "Off");

			optionBrowser.triggerUpdate();
		}
		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESETTINGS;
		}
	}
	return selection;
}

/****************************************************************************
 * MenuSettings
 ***************************************************************************/
static int MenuSettings()
{
	ListPageLayout pageLayout; // the bars and the logo of the game list page

	int selection = MENU_NONE;

	GuiText titleTxt("Settings", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE); // on the line the game list's tabs are centred on
	titleTxt.setPosition(MENU_SETTINGS_TITLE_X, MENU_SETTINGS_TITLE_CENTRE_Y - platform->getVideo()->getScreenHeight() / 2);

	GuiImageData iconFile(icon_settings_file_png);
	GuiImageData iconMenu(icon_settings_menu_png);
	GuiImageData iconNetwork(icon_settings_network_png);
	GuiImageData iconCredits(icon_credits_png);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	MenuLargeButton storageBtn("Storage", &iconFile, -MenuTileStep() / 2, 112);

	MenuLargeButton menuBtn("Menu", &iconMenu, MenuTileStep() / 2, 112);

	MenuLargeButton networkBtn("Network Share", &iconNetwork, -MenuTileStep() / 2, 244);

	MenuLargeButton creditsBtn("Credits", &iconCredits, MenuTileStep() / 2, 244);

	GuiImageData iconBack(icon_back_png);
	GuiImageData iconReset(icon_reset_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	MenuCompactButton resetBtn("Reset Settings", &iconReset, ALIGN_H::RIGHT, ALIGN_V::BOTTOM, -MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y);

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&titleTxt);
	w.append(&storageBtn);
	w.append(&menuBtn);
	w.append(&networkBtn);
	w.append(&creditsBtn);
	w.append(&backBtn);
	w.append(&resetBtn);

	menu->mainWindow.appendWithAutoRemove(&w);

	// Coming back from one of its pages: the button that opened it
	switch(previousMenu)
	{
		case MENU_SETTINGS_STORAGE:
			SelectButton(w, storageBtn);
			break;
		case MENU_SETTINGS_MENU:
			SelectButton(w, menuBtn);
			break;
		case MENU_SETTINGS_NETWORK:
			SelectButton(w, networkBtn);
			break;
		default:
			break;
	}


	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		if(storageBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS_STORAGE;
		}
		else if(menuBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS_MENU;
		}
		else if(networkBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS_NETWORK;
		}
		else if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_GAMESELECTION;
		}
		else if(resetBtn.getState() == STATE::CLICKED)
		{
			resetBtn.resetState();

			int choice = WindowPrompt(
				"Reset Settings",
				"Are you sure that you want to reset your settings?",
				"Yes",
				"No");

			if(choice == 1) {
				DefaultSettings();
				ApplySettings();
				SetStickPointerEnabled(EmuSettings.stickPointer);
				RunWithGuiUpdates(AutoDetectDevicesTask);
				#ifdef HW_DOL
				selection = MENU_SETTINGS; // built again, in case TV Shape changed
				#endif
			}
		}
		else if(creditsBtn.getState() == STATE::CLICKED)
		{
			creditsBtn.resetState();
			CreditsWindow();
		}
	}

	return selection;
}

/****************************************************************************
 * MenuSettingsStorage
 ***************************************************************************/

static int MenuSettingsStorage()
{
	ListPageLayout pageLayout; // the bars and the logo of the game list page

	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;
	sprintf(options.name[i++], "Load Device");
	sprintf(options.name[i++], "Save Device");
	sprintf(options.name[i++], "Load Folder");
	sprintf(options.name[i++], "Save Folder");
	sprintf(options.name[i++], "Cheats Folder");
	sprintf(options.name[i++], "Screenshots Folder");
	sprintf(options.name[i++], "Covers Folder");
	sprintf(options.name[i++], "Artwork Folder");
	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	GuiText titleTxt("Settings - Storage", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE); // on the line the game list's tabs are centred on
	titleTxt.setPosition(MENU_SETTINGS_TITLE_X, MENU_SETTINGS_TITLE_CENTRE_Y - platform->getVideo()->getScreenHeight() / 2);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_SETTINGS_LIST_H, &options);
	optionBrowser.setPosition(0, MENU_SETTINGS_LIST_Y);
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	optionBrowser.setCol2Position(MenuOptionsCol2(215));

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);
		const int dir = step ? step : 1;

		switch (ret)
		{
			case 0:
				EmuSettings.loadDevice = getNextLoadDevice(EmuSettings.loadDevice, dir);
				break;

			case 1:
				EmuSettings.saveDevice = getNextSaveDevice(EmuSettings.saveDevice, dir);
				break;

			case 2:
				if(!step) OnScreenKeyboard(EmuSettings.loadFolder, MAXPATHLEN);
				break;

			case 3:
				if(!step) OnScreenKeyboard(EmuSettings.saveFolder, MAXPATHLEN);
				break;

			case 4:
				if(!step) OnScreenKeyboard(EmuSettings.cheatFolder, MAXPATHLEN);
				break;
				
			case 5:
				if(!step) OnScreenKeyboard(EmuSettings.screenshotsFolder, MAXPATHLEN);
				break;
				
			case 6:
				if(!step) OnScreenKeyboard(EmuSettings.coverFolder, MAXPATHLEN);
				break;

			case 7:
				if(!step) OnScreenKeyboard(EmuSettings.artworkFolder, MAXPATHLEN);
				break;
		}

		if(ret >= 0 || firstRun)
		{
			firstRun = false;

			if (EmuSettings.loadDevice == DEVICE_AUTO) sprintf (options.value[0],"Auto Detect");
			else if (EmuSettings.loadDevice == DEVICE_SD) sprintf (options.value[0],"SD");
			else if (EmuSettings.loadDevice == DEVICE_HOME_DIR) sprintf (options.value[0],"Home Folder");
			else if (EmuSettings.loadDevice == DEVICE_USB) sprintf (options.value[0],"USB");
			else if (EmuSettings.loadDevice == DEVICE_DVD) sprintf (options.value[0],"DVD");
			else if (EmuSettings.loadDevice == DEVICE_SMB) sprintf (options.value[0],"Network Share");
			else if (EmuSettings.loadDevice == DEVICE_SD_SLOTA) sprintf (options.value[0],"SD Gecko Slot A");
			else if (EmuSettings.loadDevice == DEVICE_SD_SLOTB) sprintf (options.value[0],"SD Gecko Slot B");
			else if (EmuSettings.loadDevice == DEVICE_SD_PORT2) sprintf (options.value[0],"SD in SP2");
			else if (EmuSettings.loadDevice == DEVICE_SD_GCLOADER) sprintf (options.value[0],"GC Loader");

			if (EmuSettings.saveDevice == DEVICE_AUTO) sprintf (options.value[1],"Auto Detect");
			else if (EmuSettings.saveDevice == DEVICE_SD) sprintf (options.value[1],"SD");
			else if (EmuSettings.saveDevice == DEVICE_HOME_DIR) sprintf (options.value[1],"Home Folder");
			else if (EmuSettings.saveDevice == DEVICE_USB) sprintf (options.value[1],"USB");
			else if (EmuSettings.saveDevice == DEVICE_SMB) sprintf (options.value[1],"Network Share");
			else if (EmuSettings.saveDevice == DEVICE_SD_SLOTA) sprintf (options.value[1],"SD Gecko Slot A");
			else if (EmuSettings.saveDevice == DEVICE_SD_SLOTB) sprintf (options.value[1],"SD Gecko Slot B");
			else if (EmuSettings.saveDevice == DEVICE_SD_PORT2) sprintf (options.value[1],"SD in SP2");
			else if (EmuSettings.saveDevice == DEVICE_SD_GCLOADER) sprintf (options.value[1],"GC Loader");

			CopyString(options.value[2], 35, EmuSettings.loadFolder);
			CopyString(options.value[3], 35, EmuSettings.saveFolder);
			CopyString(options.value[4], 35, EmuSettings.cheatFolder);
			CopyString(options.value[5], 35, EmuSettings.screenshotsFolder);
			CopyString(options.value[6], 35, EmuSettings.coverFolder);
			CopyString(options.value[7], 35, EmuSettings.artworkFolder);

			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS;
			RunWithGuiUpdates(AutoDetectDevicesTask);
		}
	}
	return selection;
}

static bool LoadLanguage()
{
	const uint8_t *buffer;
	size_t size;

	switch(EmuSettings.language)
	{
		case LANG_JAPANESE: buffer = jp_mo; size = jp_mo_size; break;
		case LANG_ENGLISH: textTranslator->clear(); return true; // English is the text in the program
		case LANG_GERMAN: buffer = de_mo; size = de_mo_size; break;
		case LANG_FRENCH: buffer = fr_mo; size = fr_mo_size; break;
		case LANG_SPANISH: buffer = es_mo; size = es_mo_size; break;
		case LANG_ITALIAN: buffer = it_mo; size = it_mo_size; break;
		case LANG_DUTCH: buffer = nl_mo; size = nl_mo_size; break;
		case LANG_SIMP_CHINESE:
		case LANG_TRAD_CHINESE: buffer = zh_mo; size = zh_mo_size; break;
		case LANG_KOREAN: buffer = ko_mo; size = ko_mo_size; break;
		case LANG_PORTUGUESE: buffer = pt_mo; size = pt_mo_size; break;
		case LANG_BRAZILIAN_PORTUGUESE: buffer = pt_br_mo; size = pt_br_mo_size; break;
		case LANG_CATALAN: buffer = ca_mo; size = ca_mo_size; break;
		case LANG_TURKISH: buffer = tr_mo; size = tr_mo_size; break;
		case LANG_SWEDISH: buffer = sv_mo; size = sv_mo_size; break;
		default: return false;
	}

	textTranslator->loadLanguage(buffer, size);
	return true;
}

static void ResetText()
{
	LoadLanguage();

	if(menu)
	{
		menu->mainWindow.resetText();
	}
}

#ifndef HW_DOL
static void GetFontFilePath(char *filepath, size_t size, const char *fontName)
{
	snprintf(filepath, size, "%s/%s", appPath, fontName);
#if defined(__WIIU__) || defined(__SWITCH__) || defined(__linux__)
	struct stat st;
	if(appPath[0] != 0 && stat(filepath, &st) == 0)
		return;

#if defined(__SWITCH__) || defined(__linux__)
	static const char * const folders[] = { APPFOLDER };
#else
	static const char * const folders[] = { "wiiu/apps/" APPFOLDER, APPFOLDER };
#endif

	for(const char * folder : folders)
	{
		char candidate[MAXPATHLEN];
		if(!platform->getFileSystem()->getPath(candidate, platform->getFileSystem()->getAppDevice(), folder, fontName))
			continue;

		if(stat(candidate, &st) == 0)
		{
			snprintf(filepath, size, "%s", candidate);
			return;
		}
	}
#endif
}
#endif

void ChangeLanguage() {
	if(currentLanguage == EmuSettings.language) {
		return;
	}

	if(EmuSettings.language == LANG_JAPANESE || EmuSettings.language == LANG_KOREAN || EmuSettings.language == LANG_SIMP_CHINESE) {
#ifndef HW_DOL
		char filepath[MAXPATHLEN];

		switch(EmuSettings.language) {
			case LANG_KOREAN:
				GetFontFilePath(filepath, sizeof(filepath), "ko.ttf");
				break;
			case LANG_JAPANESE:
				GetFontFilePath(filepath, sizeof(filepath), "jp.ttf");
				break;
			case LANG_SIMP_CHINESE:
				GetFontFilePath(filepath, sizeof(filepath), "zh.ttf");
				break;
		}

		size_t fileSize = LoadFont(filepath);

		if(fileSize > 0) {
			if(fontSystem) delete fontSystem;
			fontSystem = new GuiTextRenderer(ext_font_ttf, fileSize, platform->getVideo()->getGlyphRenderer(), platform->getVideo()->getTextScaleX(), platform->getVideo()->getTextScaleY());
		}
		else {
			EmuSettings.language = (currentLanguage >= 0) ? currentLanguage : LANG_ENGLISH;
		}
#else
	EmuSettings.language = (currentLanguage >= 0) ? currentLanguage : LANG_ENGLISH;
	ErrorPrompt("Unsupported language!");
#endif
	}
#ifndef HW_DOL
	else {
		if(ext_font_ttf != nullptr) {
			if(fontSystem) delete fontSystem;
			extmem_free(ext_font_ttf);
			ext_font_ttf = nullptr;
			fontSystem = new GuiTextRenderer(font_ttf, font_ttf_size, platform->getVideo()->getGlyphRenderer(), platform->getVideo()->getTextScaleX(), platform->getVideo()->getTextScaleY());
		}
	}
#endif
	ResetText();
	currentLanguage = EmuSettings.language;
}

/****************************************************************************
 * MenuSettingsMenu
 ***************************************************************************/

static int MenuSettingsMenu()
{
	ListPageLayout pageLayout; // the bars and the logo of the game list page

	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;
	currentLanguage = EmuSettings.language;

#if defined(HW_RVL) || defined(HW_DOL)
	sprintf(options.name[i++], "Exit Action");
#else
	options.name[i++][0] = 0; // Exit Action not available on this platform
#endif

#if defined(HW_DOL) || defined(__SWITCH__) || defined(__linux__)
	options.name[i++][0] = 0; // Wiimote Orientation: there are no Wiimotes on this platform
#else
	sprintf(options.name[i++], "Wiimote Orientation");
#endif
#ifdef HW_DOL
	options.name[i++][0] = 0; // Music Volume: the GameCube has no menu music
	options.name[i++][0] = 0; // Sound Effects Volume: nor sound effects
#else
	sprintf(options.name[i++], "Music Volume");
	sprintf(options.name[i++], "Sound Effects Volume");
#endif
	sprintf(options.name[i++], "Rumble");
	sprintf(options.name[i++], "Language");
	sprintf(options.name[i++], "Preview Image");
	sprintf(options.name[i++], "Game List View");
	sprintf(options.name[i++], "Left Stick Pointer");
#ifdef HW_DOL
	sprintf(options.name[i++], "TV Shape");
#else
	options.name[i++][0] = 0; // TV Shape is GameCube only
#endif
	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	GuiText titleTxt("Settings - Menu", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE); // on the line the game list's tabs are centred on
	titleTxt.setPosition(MENU_SETTINGS_TITLE_X, MENU_SETTINGS_TITLE_CENTRE_Y - platform->getVideo()->getScreenHeight() / 2);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_SETTINGS_LIST_H, &options);
	optionBrowser.setPosition(0, MENU_SETTINGS_LIST_Y);
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	optionBrowser.setCol2Position(MenuOptionsCol2(275));

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);
		const int dir = step ? step : 1;

		switch (ret)
		{
#ifdef HW_DOL
			case 9:
				StepSetting(EmuSettings.tvShape, dir, TV_SHAPE_LENGTH);
				break;
#endif
			case 0:
				#ifdef HW_RVL
				StepSetting(EmuSettings.exitAction, dir, EXITACTION_WII_LENGTH);
				#elif HW_DOL
				StepSetting(EmuSettings.exitAction, dir, EXITACTION_GC_LENGTH);
				#endif
				break;
			case 1:
				StepSetting(EmuSettings.wiimoteOrientation, dir, WIIMOTE_ORIENTATION_LENGTH);
				platform->getInput()->setWiimoteOrientation(EmuSettings.wiimoteOrientation);
				break;
			case 2:
				EmuSettings.musicVolume += 10 * dir;
				if(EmuSettings.musicVolume > 100)
					EmuSettings.musicVolume = 0;
				else if(EmuSettings.musicVolume < 0)
					EmuSettings.musicVolume = 100;
				GuiSound::setDefaultVolume(VOLUME_TYPE::MUSIC, EmuSettings.musicVolume);
				break;
			case 3:
				EmuSettings.sfxVolume += 10 * dir;
				if(EmuSettings.sfxVolume > 100)
					EmuSettings.sfxVolume = 0;
				else if(EmuSettings.sfxVolume < 0)
					EmuSettings.sfxVolume = 100;
				GuiSound::setDefaultVolume(VOLUME_TYPE::SFX, EmuSettings.sfxVolume);
				break;
			case 4:
				EmuSettings.rumble = !EmuSettings.rumble;
				platform->getInput()->setRumbleEnabled(EmuSettings.rumble);
				break;
			case 5:
				do {
					StepSetting(EmuSettings.language, dir, LANG_LENGTH);
				} while(EmuSettings.language == LANG_TRAD_CHINESE); // not supported
				break;
			case 6:
				StepSetting(EmuSettings.previewImage, dir, PREVIEWIMAGE_LENGTH);
				break;
			case 7:
				StepSetting(EmuSettings.browserView, dir, BROWSERVIEW_LENGTH);
				break;
			case 8:
				EmuSettings.stickPointer = !EmuSettings.stickPointer;
				SetStickPointerEnabled(EmuSettings.stickPointer);
				break;
		}

		if(ret >= 0 || firstRun)
		{
			firstRun = false;

			#ifdef HW_RVL
			if (EmuSettings.exitAction == EXITACTION_WII_RETURN_TO_MENU)
				sprintf (options.value[0], "Return to Wii Menu");
			else if (EmuSettings.exitAction == EXITACTION_WII_POWER_OFF)
				sprintf (options.value[0], "Power Off Wii");
			else if (EmuSettings.exitAction == EXITACTION_WII_RETURN_TO_LOADER)
				sprintf (options.value[0], "Return to Loader");
			else
				sprintf (options.value[0], "Auto");
			#elif HW_DOL // GameCube
			if (EmuSettings.exitAction == EXITACTION_GC_RETURN_TO_LOADER)
				sprintf (options.value[0], "Return to Loader");
			else
				sprintf (options.value[0], "Reboot");
			#endif

			if (EmuSettings.wiimoteOrientation == WIIMOTE_ORIENTATION_HORIZONTAL)
				sprintf (options.value[1], "Horizontal");
			else
				sprintf (options.value[1], "Vertical");

			if(EmuSettings.musicVolume > 0)
				sprintf(options.value[2], "%d%%", EmuSettings.musicVolume);
			else
				sprintf(options.value[2], "Mute");

			if(EmuSettings.sfxVolume > 0)
				sprintf(options.value[3], "%d%%", EmuSettings.sfxVolume);
			else
				sprintf(options.value[3], "Mute");

			if (EmuSettings.rumble)
				sprintf (options.value[4], "Enabled");
			else
				sprintf (options.value[4], "Disabled");
			
			switch(EmuSettings.language)
			{
				case LANG_JAPANESE:		sprintf(options.value[5], "Japanese"); break;
				case LANG_ENGLISH:		sprintf(options.value[5], "English"); break;
				case LANG_GERMAN:		sprintf(options.value[5], "German"); break;
				case LANG_FRENCH:		sprintf(options.value[5], "French"); break;
				case LANG_SPANISH:		sprintf(options.value[5], "Spanish"); break;
				case LANG_ITALIAN:		sprintf(options.value[5], "Italian"); break;
				case LANG_DUTCH:		sprintf(options.value[5], "Dutch"); break;
				case LANG_SIMP_CHINESE:	sprintf(options.value[5], "Chinese (Simplified)"); break;
				case LANG_TRAD_CHINESE:	sprintf(options.value[5], "Chinese (Traditional)"); break;
				case LANG_KOREAN:		sprintf(options.value[5], "Korean"); break;
				case LANG_PORTUGUESE:	sprintf(options.value[5], "Portuguese"); break;
				case LANG_BRAZILIAN_PORTUGUESE: sprintf(options.value[5], "Brazilian Portuguese"); break;
				case LANG_CATALAN:		sprintf(options.value[5], "Catalan"); break;
				case LANG_TURKISH:		sprintf(options.value[5], "Turkish"); break;
				case LANG_SWEDISH:		sprintf(options.value[5], "Swedish"); break;
			}
			
			switch(EmuSettings.previewImage)
			{
				case 0:	
					sprintf(options.value[6], "Screenshots");
					break; 
				case 1:	
					sprintf(options.value[6], "Covers");
					break; 
				case 2:	
					sprintf(options.value[6], "Artwork");
					break; 
			}

			switch(EmuSettings.browserView)
			{
				case BROWSERVIEW_COVERFLOW: sprintf(options.value[7], "Cover Flow"); break;
				case BROWSERVIEW_GRID: sprintf(options.value[7], "Grid"); break;
				default: sprintf(options.value[7], "List"); break;
			}
			
			sprintf (options.value[8], "%s", EmuSettings.stickPointer ? "On" : "Off");

#ifdef HW_DOL
			sprintf (options.value[9], "%s", EmuSettings.tvShape == TV_SHAPE_16_9 ? "16:9" : "4:3");
#endif

			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS;
		}
	}
	ChangeLanguage();
	return selection;
}

/****************************************************************************
 * MenuSettingsNetwork
 ***************************************************************************/

static int MenuSettingsNetwork()
{
	ListPageLayout pageLayout; // the bars and the logo of the game list page

	int selection = MENU_NONE;
	int ret;
	int step;
	int i = 0;
	bool firstRun = true;
	OptionList options;
	sprintf(options.name[i++], "IP");
	sprintf(options.name[i++], "Name");
	sprintf(options.name[i++], "Username");
	sprintf(options.name[i++], "Password");
	options.length = i;

	for(i=0; i < options.length; i++)
		options.value[i][0] = 0;

	GuiText titleTxt("Settings - Network Share", 26, (PixelColor){255, 255, 255, 255});
	titleTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE); // on the line the game list's tabs are centred on
	titleTxt.setPosition(MENU_SETTINGS_TITLE_X, MENU_SETTINGS_TITLE_CENTRE_Y - platform->getVideo()->getScreenHeight() / 2);

	GuiTrigger trigB;
	trigB.setSecondaryTrigger();

	GuiImageData iconBack(icon_back_png);
	MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, MENU_SETTINGS_EDGE, MENU_SETTINGS_BTN_Y, &trigB);

	GuiOptionBrowser optionBrowser(MenuOptionsW(), MENU_SETTINGS_LIST_H, &options);
	optionBrowser.setPosition(0, MENU_SETTINGS_LIST_Y);
	optionBrowser.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	optionBrowser.setCol2Position(MenuOptionsCol2(290));

	GuiWindow w(platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
	w.append(&backBtn);
	menu->mainWindow.appendWithAutoRemove(&optionBrowser);
	menu->mainWindow.appendWithAutoRemove(&w);
	menu->mainWindow.appendWithAutoRemove(&titleTxt);

	while(selection == MENU_NONE)
	{
		if(!UpdateGui()) return MENU_EXIT;

		ret = optionBrowser.getChangedOption(step);

		switch (ret)
		{
			case 0:
				if(!step) OnScreenKeyboard(EmuSettings.smbShare.host, sizeof(EmuSettings.smbShare.host));
				break;

			case 1:
				if(!step) OnScreenKeyboard(EmuSettings.smbShare.share, sizeof(EmuSettings.smbShare.share));
				break;

			case 2:
				if(!step) OnScreenKeyboard(EmuSettings.smbShare.user, sizeof(EmuSettings.smbShare.user));
				break;

			case 3:
				if(!step) OnScreenKeyboard(EmuSettings.smbShare.password, sizeof(EmuSettings.smbShare.password));
				break;
		}

		if(ret >= 0 || firstRun)
		{
			firstRun = false;
			CopyString(options.value[0], 25, EmuSettings.smbShare.host);
			CopyString(options.value[1], 19, EmuSettings.smbShare.share);
			CopyString(options.value[2], 19, EmuSettings.smbShare.user);
			CopyString(options.value[3], 19, EmuSettings.smbShare.password);
			optionBrowser.triggerUpdate();
		}

		if(backBtn.getState() == STATE::CLICKED)
		{
			selection = MENU_SETTINGS;
		}
	}
	CloseShare();
	return selection;
}

// Context passed to BlurredOverlayPixelSource() via fillTexture()'s userdata.
// Holds everything needed to compute the final (post vertical-blur, post
// overlay) color of a single destination pixel, without ever having a
// full-screen plain RGBA8 buffer materialized anywhere.
struct BlurredGameTextureContext {
	const uint8_t * scaledImg; // horizontally-blurred crop, cropWidth x cropHeight, RGBA8
	int cropWidth;
	int cropHeight;
	int drawX;
	int drawY;
	int blurAmount;
	int div;
	PixelColor overlayColor;
	uint8_t bgR, bgG, bgB, bgA; // precomputed flat background (black + overlay)
};

// ImageRenderer::PixelSourceFn implementation: does the vertical blur pass
// and overlay blend for destination pixel (x,y), sourcing from the
// horizontally-blurred crop buffer, or returns the flat background color
// for anything outside the crop/screen bounds.
static void BlurredOverlayPixelSource(int x, int y, PixelColor * outColor, void * userdata)
{
	BlurredGameTextureContext * ctx = (BlurredGameTextureContext *)userdata;

	if (x >= ctx->drawX && x < ctx->drawX + ctx->cropWidth &&
		y >= ctx->drawY && y < ctx->drawY + ctx->cropHeight) {

		int cx = x - ctx->drawX;
		int cy = y - ctx->drawY;

		int sumR = 0, sumG = 0, sumB = 0;
		for (int k = -ctx->blurAmount; k <= ctx->blurAmount; ++k) {
			int ny = cy + k;
			if (ny < 0) ny = 0;
			if (ny >= ctx->cropHeight) ny = ctx->cropHeight - 1;

			int idx = (ny * ctx->cropWidth + cx) * 4;
			sumR += ctx->scaledImg[idx + 0];
			sumG += ctx->scaledImg[idx + 1];
			sumB += ctx->scaledImg[idx + 2];
		}

		uint8_t blurredR = sumR / ctx->div;
		uint8_t blurredG = sumG / ctx->div;
		uint8_t blurredB = sumB / ctx->div;

		int alphaIn = ctx->overlayColor.a;
		int invAlpha = 255 - alphaIn;

		outColor->r = (uint8_t)((blurredR * invAlpha + ctx->overlayColor.r * alphaIn) / 255);
		outColor->g = (uint8_t)((blurredG * invAlpha + ctx->overlayColor.g * alphaIn) / 255);
		outColor->b = (uint8_t)((blurredB * invAlpha + ctx->overlayColor.b * alphaIn) / 255);
		outColor->a = 255;
	} else {
		outColor->r = ctx->bgR;
		outColor->g = ctx->bgG;
		outColor->b = ctx->bgB;
		outColor->a = ctx->bgA;
	}
}

static void * CreateBlurredGameTexture() {
	if(gameScreenPng.size == 0) {
		return nullptr;
	}

	int blurAmount = 4; // blur amount
	PixelColor blurOverlayColor = (PixelColor){50, 50, 50, 160};

	int screenWidth = platform->getVideo()->getScreenWidth();
	int screenHeight = platform->getVideo()->getScreenHeight();

	int scaledWidth = (int)(gameScreenPng.width * gameScreenPng.scaleX);
	int scaledHeight = (int)(gameScreenPng.height * gameScreenPng.scaleY);

	// Failsafe for invalid scale metrics
	if (scaledWidth <= 0 || scaledHeight <= 0) {
		return nullptr;
	}

	// Calculate the absolute top-left starting pixel of the scaled image.
	int targetCenterX = (screenWidth / 2) + gameScreenPng.xoffset;
	int targetCenterY = (screenHeight / 2) + gameScreenPng.yoffset;

	int trueOffsetX = targetCenterX - (scaledWidth / 2);
	int trueOffsetY = targetCenterY - (scaledHeight / 2);

	// --- VIEWABLE AREA CLAMPING LOGIC ---
	// Determine where to start drawing on the screen bounds
	int drawX = trueOffsetX < 0 ? 0 : trueOffsetX;
	int drawY = trueOffsetY < 0 ? 0 : trueOffsetY;

	// Determine the max visible boundaries clipped to screen dimensions
	int endX = (trueOffsetX + scaledWidth > screenWidth) ? screenWidth : (trueOffsetX + scaledWidth);
	int endY = (trueOffsetY + scaledHeight > screenHeight) ? screenHeight : (trueOffsetY + scaledHeight);

	// Calculate the dimensions of the viewable (cropped) area
	int cropWidth = endX - drawX;
	int cropHeight = endY - drawY;

	// Failsafe if the image is pushed entirely off-screen
	if (cropWidth <= 0 || cropHeight <= 0) {
		return nullptr;
	}

	// Determine the starting offset within the theoretical scaled image
	int cropStartX = trueOffsetX < 0 ? -trueOffsetX : 0;
	int cropStartY = trueOffsetY < 0 ? -trueOffsetY : 0;

	// Allocate texture before scratch memory to avoid fragmentation
	void * texture = platform->getVideo()->getImageRenderer()->createTexture(screenWidth, screenHeight);
	if (!texture) {
		return nullptr;
	}

	uint8_t *src = DecodePNGToRGBA8(gameScreenPng.buffer, gameScreenPng.width, gameScreenPng.height);
	if(!src) {
		platform->getVideo()->getImageRenderer()->destroyTexture(texture);
		return nullptr;
	}

	// Allocate scratch space ONLY for the viewable cropped portion
	uint8_t *scaledImg = (uint8_t *)extmem_malloc(cropWidth * cropHeight * 4);
	uint8_t *rowBuf    = (uint8_t *)extmem_malloc(cropWidth * 4);

	if (!scaledImg || !rowBuf) {
		if (scaledImg) extmem_free(scaledImg);
		if (rowBuf) extmem_free(rowBuf);
		extmem_free(src);
		platform->getVideo()->getImageRenderer()->destroyTexture(texture);
		return nullptr;
	}

	// Scale the raw input PNG directly into our viewable cropped buffer
	for (int dy = 0; dy < cropHeight; ++dy) {
		int scaledImgY = cropStartY + dy;
		int sy = (scaledImgY * gameScreenPng.height) / scaledHeight;
		if (sy < 0) sy = 0;
		if (sy >= gameScreenPng.height) sy = gameScreenPng.height - 1;

		for (int dx = 0; dx < cropWidth; ++dx) {
			int scaledImgX = cropStartX + dx;
			int sx = (scaledImgX * gameScreenPng.width) / scaledWidth;
			if (sx < 0) sx = 0;
			if (sx >= gameScreenPng.width) sx = gameScreenPng.width - 1;

			int srcIdx = (sy * gameScreenPng.width + sx) * 4;
			int dstIdx = (dy * cropWidth + dx) * 4;

			scaledImg[dstIdx + 0] = src[srcIdx + 0];
			scaledImg[dstIdx + 1] = src[srcIdx + 1];
			scaledImg[dstIdx + 2] = src[srcIdx + 2];
			scaledImg[dstIdx + 3] = src[srcIdx + 3];
		}
	}

	int div = 2 * blurAmount + 1;

	// Horizontal Box Blur Pass (in-place using the small rowBuf)
	for (int y = 0; y < cropHeight; ++y) {
		memcpy(rowBuf, &scaledImg[y * cropWidth * 4], cropWidth * 4);

		for (int x = 0; x < cropWidth; ++x) {
			int sumR = 0, sumG = 0, sumB = 0;

			for (int k = -blurAmount; k <= blurAmount; ++k) {
				int nx = x + k;
				if (nx < 0) nx = 0;
				if (nx >= cropWidth) nx = cropWidth - 1;

				int idx = nx * 4;
				sumR += rowBuf[idx + 0];
				sumG += rowBuf[idx + 1];
				sumB += rowBuf[idx + 2];
			}

			int dstIdx = (y * cropWidth + x) * 4;
			scaledImg[dstIdx + 0] = sumR / div;
			scaledImg[dstIdx + 1] = sumG / div;
			scaledImg[dstIdx + 2] = sumB / div;
		}
	}

	// The horizontally-blurred crop (scaledImg) and rowBuf are all we need from
	// here on.
	extmem_free(rowBuf);
	extmem_free(src);

	// Precalculate flat background color (Solid Black + Overlay) once, rather
	// than per background pixel.
	int alphaIn = blurOverlayColor.a;
	int invAlpha = 255 - alphaIn;

	BlurredGameTextureContext ctx;
	ctx.scaledImg = scaledImg;
	ctx.cropWidth = cropWidth;
	ctx.cropHeight = cropHeight;
	ctx.drawX = drawX;
	ctx.drawY = drawY;
	ctx.blurAmount = blurAmount;
	ctx.div = div;
	ctx.overlayColor = blurOverlayColor;
	ctx.bgR = (uint8_t)((0 * invAlpha + blurOverlayColor.r * alphaIn) / 255);
	ctx.bgG = (uint8_t)((0 * invAlpha + blurOverlayColor.g * alphaIn) / 255);
	ctx.bgB = (uint8_t)((0 * invAlpha + blurOverlayColor.b * alphaIn) / 255);
	ctx.bgA = 255;

	// Vertical blur + overlay compositing happens here, in platform-agnostic
	// pixel math (BlurredOverlayPixelSource). The platform driver's only job
	// is to place each resulting pixel into its own native texture layout -
	// this function still only ever holds the small cropped scratch buffer,
	// never a full-screen plain RGBA8 intermediate.
	platform->getVideo()->getImageRenderer()->fillTexture(texture, screenWidth, screenHeight, BlurredOverlayPixelSource, &ctx);

	extmem_free(scaledImg);
	return texture;
}

#ifdef HW_DOL
/****************************************************************************
 * FitMenuToTv
 *
 * TV Shape was changed (or has just been loaded): the canvas is a different
 * width, so the text and the menu are built again to suit it
 ***************************************************************************/
static void FitMenuToTv(std::unique_ptr<Menu> & menuInstance)
{
	static int fontWidth = 640; // the font is first made before the settings are read

	const bool wide = EmuSettings.tvShape == TV_SHAPE_16_9;
	if(wide != (platform->getVideo()->getScreenWidth() > 640))
		platform->getVideo()->startMenuVideo();

	const int width = platform->getVideo()->getScreenWidth();
	const int oldWidth = menuInstance->mainWindow.getWidth();

	if(width == oldWidth && width == fontWidth)
		return;

	// the game menu's pages have the logo at the bottom
	const bool logoAtBottom = menuInstance->btnLogo.getTop() > platform->getVideo()->getScreenHeight() / 2;

	menuInstance->mainWindow.remove(gameScreenImg);
	menu = nullptr;
	menuInstance.reset();
	GuiMeshCache::flush();
	delete gameScreenImg;
	gameScreenImg = nullptr;

	delete fontSystem;
	fontSystem = new GuiTextRenderer(font_ttf, font_ttf_size, platform->getVideo()->getGlyphRenderer(),
		platform->getVideo()->getTextScaleX(), platform->getVideo()->getTextScaleY());
	fontWidth = width;

	if(gameScreenTexture != nullptr)
	{
		// the screenshot stays where the game's picture was on the TV
		gameScreenPng.scaleX *= (float)width / oldWidth;
		gameScreenPng.xoffset *= (float)width / oldWidth;
		platform->getVideo()->getImageRenderer()->destroyTexture(gameScreenTexture);
		gameScreenTexture = CreateBlurredGameTexture();
		if(gameScreenTexture != nullptr)
			gameScreenImg = new GuiImage((uint8_t *)gameScreenTexture, width, platform->getVideo()->getScreenHeight());
	}

	if(gameScreenImg == nullptr)
		gameScreenImg = new MenuBackgroundShape();

	menuInstance = std::make_unique<Menu>();
	menu = menuInstance.get();

	if(logoAtBottom)
	{
		menu->btnLogo.setAlignment(ALIGN_H::RIGHT, ALIGN_V::BOTTOM);
		menu->btnLogo.setPosition(-MENU_LOGO_RIGHT, menu->gameLogoOffsetY());
	}
}
#endif

/****************************************************************************
 * MainMenu
 ***************************************************************************/
static int FirstRunTask(void *) {
	AutoDetectDevices();
	CreateMissingDirectories();
	SavePrefs();
	return 0;
}

void MainMenu (int selection)
{
	static bool firstRun = true;
	int currentMenu = selection;
	lastMenu = MENU_NONE;
	previousMenu = MENU_NONE;
	
	if(firstRun)
	{
		pointer[0] = new GuiImageData(player1_point_png);
		pointer[1] = new GuiImageData(player2_point_png);
		pointer[2] = new GuiImageData(player3_point_png);
		pointer[3] = new GuiImageData(player4_point_png);
		for(int i = 0; i < 4; i++)
			cursorImg[i].setImage(pointer[i]);

		trigA = new GuiTrigger;
		trigA->setPrimaryTrigger();
		MenuPrimaryTrigger() = trigA;

		// the sounds every button plays; registered once, so pages don't build their own
		#ifndef HW_DOL
		static GuiSound buttonSoundOver(button_over_pcm, button_over_pcm_size, SOUND::PCM);
		static GuiSound buttonSoundClick(button_click_pcm, button_click_pcm_size, SOUND::PCM);
		GuiSound::setDefaultSounds(&buttonSoundOver, &buttonSoundClick);
		#endif
	}

	if(selection == MENU_GAME)
	{
		gameScreenTexture = CreateBlurredGameTexture();
		if(gameScreenTexture != nullptr) {
			gameScreenImg = new GuiImage((uint8_t *)gameScreenTexture, platform->getVideo()->getScreenWidth(), platform->getVideo()->getScreenHeight());
		}
	}

	if(gameScreenImg == nullptr) {
		gameScreenImg = new MenuBackgroundShape();
	}

	std::unique_ptr<Menu> menuInstance = std::make_unique<Menu>();
	menu = menuInstance.get();

	if(firstRun) {
		firstRun = false;

		LoadPrefs();
		SetStickPointerEnabled(EmuSettings.stickPointer);

		if(RunOnWorkerThread(FirstRunTask)) {
			while(!IsWorkerThreadFinished()) {
				if(!UpdateGui()) break;
			}
		}

		#ifdef HW_RVL
		uint32_t ios = IOS_GetVersion();

		if(!SupportedIOS(ios))
			ErrorPrompt("The current IOS is unsupported. Functionality and/or stability may be adversely affected.");
		else if(!SaneIOS(ios))
			ErrorPrompt("The current IOS has been altered (fake-signed). Functionality and/or stability may be adversely affected.");
		#endif

		#ifdef HW_DOL
		bgMusic = new GuiSound();
		enterSound = new GuiSound();
		exitSound = new GuiSound();
		#else
		bgMusic = new GuiSound(bg_music, bg_music_size, SOUND::OGG);
		bgMusic->setLoop(true);
		enterSound = new GuiSound(enter_ogg, enter_ogg_size, SOUND::OGG);
		exitSound = new GuiSound(exit_ogg, exit_ogg_size, SOUND::OGG);
		#endif
	}

	#ifdef HW_DOL
	FitMenuToTv(menuInstance);
	#endif

	if(currentMenu == MENU_GAMESELECTION)
		bgMusic->play();

	while(currentMenu != MENU_EXIT || SNESROMSize <= 0)
	{
		const int pageRun = currentMenu;
		switch (currentMenu)
		{
			case MENU_GAMESELECTION:
				currentMenu = MenuGameSelection();
				break;
			case MENU_GAME:
				currentMenu = MenuGame();
				break;
			case MENU_GAME_LOAD:
				currentMenu = MenuGameSaves();
				break;
			case MENU_GAME_SAVE:
				currentMenu = MenuGameSaves();
				break;
			case MENU_GAME_DELETE:
				currentMenu = MenuGameSaves();
				break;	
			case MENU_GAMESETTINGS:
				currentMenu = MenuGameSettings();
				break;
			case MENU_GAMESETTINGS_MAPPINGS:
				currentMenu = MappingScreen();
				break;
			case MENU_GAMESETTINGS_VIDEO:
				currentMenu = MenuSettingsVideo();
				break;
			case MENU_GAMESETTINGS_EMULATION:
				currentMenu = MenuSettingsEmulation();
				break;
			case MENU_GAMESETTINGS_CHEATS:
				currentMenu = MenuGameCheats();
				break;
			case MENU_SETTINGS:
				currentMenu = MenuSettings();
				break;
			case MENU_SETTINGS_STORAGE:
				currentMenu = MenuSettingsStorage();
				break;
			case MENU_SETTINGS_MENU:
				currentMenu = MenuSettingsMenu();
				break;
			case MENU_SETTINGS_NETWORK:
				currentMenu = MenuSettingsNetwork();
				break;
			case MENU_GAMESETTINGS_MAPPINGS_GENERAL:
				currentMenu = MenuSettingsGeneralMappings();
				break;
			default: // unrecognized menu
				currentMenu = MenuGameSelection();
				break;
		}
		lastMenu = currentMenu;
		previousMenu = pageRun;

		if(guiExiting)
			break;

		#ifdef HW_DOL
		FitMenuToTv(menuInstance);
		#endif
	}

	CancelAction();

	if(gameScreenImg != nullptr) {
		menuInstance->mainWindow.remove(gameScreenImg);
		delete gameScreenImg;
		gameScreenImg = nullptr;
	}

	if(gameScreenTexture != nullptr) {
		platform->getVideo()->getImageRenderer()->destroyTexture(gameScreenTexture);
		gameScreenTexture = nullptr;
	}

	ClearScreenshot();

	// wait for keys to be depressed - but not when leaving the app
	while(isMenuRequested() && !platform->isExiting())
	{
		platform->getInput()->update();
		usleep(THREAD_SLEEP);
	}
	
	menu = nullptr;

	// Give back the shape meshes the menu cached (including the video backend's copies) before
	// the game runs
	menuInstance.reset();
	GuiMeshCache::flush();
}
