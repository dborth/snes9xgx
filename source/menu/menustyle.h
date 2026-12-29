/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * menustyle.h
 *
 * The look of the menus, drawn in code: colors, metrics and shape styles for
 * the header/footer bars, the page background and the buttons, built from the
 * palette in menupalette.h (theme.cpp feeds the same palette to GuiTheme for
 * the shared widgets). Nothing here touches a platform API,
 * so it can be built on a host for previews. The GuiShape wrappers live in
 * menuart.h.
 *
 * The colors that give the app its identity are in menupalette.h.
 ***************************************************************************/
#pragma once
#include "libgui/GuiTheme.h"
#include "menupalette.h"

// design-canvas sizes
#define MENU_BTN_LONG_W		216
#define MENU_BTN_LONG_H		52
// the large tiles: one size and spacing on every page that has them
#define MENU_BTN_LARGE_W	164
#define MENU_BTN_LARGE_H	108
#define MENU_TILE_GAP		24		// between tiles side by side
// the art on a large tile (the size of its icon_*.png, rendered from data/svg), and where it and the label sit
#define MENU_TILE_ICON_W	72
#define MENU_TILE_ICON_H	60
#define MENU_TILE_ICON_Y	10		// from the top of the tile
#define MENU_TILE_LABEL_Y	34		// the label's centre, below the tile's; leaves room for two lines
#define MENU_BAR_TOP_H		96
#define MENU_BAR_BOTTOM_H	112

// The game list page uses shorter bars than the other pages (so the list, its hint row and the
// controls all fit with room between them), and a smaller button. Every control stays inside
// the area TVs that crop the picture still show: MENU_PAGE_MARGIN at the sides, at least
// MENU_LIST_SAFE_BOTTOM above the bottom edge and MENU_LIST_SAFE_TOP below the top edge.
#define MENU_LIST_BAR_TOP_H		84
#define MENU_LIST_BAR_BOTTOM_H	88
#define MENU_LIST_SAFE_TOP		24
#define MENU_LIST_SAFE_BOTTOM	32
#define MENU_BTN_COMPACT_MIN_W	100		// only the default width of the COMPACT shape; MenuCompactButton is sized by its label alone
#define MENU_BTN_COMPACT_FONT	20
#define MENU_BTN_COMPACT_PAD		22		// the space left of the icon and right of the label: always the same, on every button
#define MENU_BTN_COMPACT_ICON_X	MENU_BTN_COMPACT_PAD
#define MENU_BTN_COMPACT_ICON_W	20		// the icon is drawn at its own size (20x20)
#define MENU_BTN_COMPACT_ICON_GAP	12	// the space between the icon and the label: always the same
#define MENU_BTN_COMPACT_LABEL_Y	2		// and sits this far low, so the tops and bottoms of its capitals (not its descenders) are centred
#define MENU_BTN_COMPACT_LABEL_X	(MENU_BTN_COMPACT_ICON_X + MENU_BTN_COMPACT_ICON_W + MENU_BTN_COMPACT_ICON_GAP)	// the label starts here
#define MENU_BTN_COMPACT_TEXT_ROOM	(MENU_BTN_COMPACT_LABEL_X + MENU_BTN_COMPACT_PAD)	// a label's width plus this is the button's width
#define MENU_BTN_OUTLINE		2	// the dark edge around a button: it blends into the bars, the face is what shows
#define MENU_BTN_COMPACT_H		40
#define MENU_BTN_COMPACT_RADIUS	20.0f
#define MENU_BTN_COMPACT_LABEL_INSET	18
// space kept clear at each side of the screen, for TVs that crop the picture
#define MENU_PAGE_MARGIN	44
// shapes that touch the screen edge are drawn this much larger than the screen,
// so their outline and feathered edge are never visible
#define MENU_BAR_BLEED		6

#define MENU_BTN_LONG_RADIUS	26.0f	// capsule
#define MENU_BTN_LARGE_RADIUS	16.0f	// rounded tile

#define MENU_BTN_NORMAL_RADIUS	26.0f
#define MENU_BTN_SHORT_RADIUS	26.0f
#define MENU_BTN_SMALL_RADIUS	20.0f

// how far in from each end of a button its label stays clear (a stretching button's label gets the rest, see
// GuiButton::setAutoFit())
#define MENU_BTN_LONG_LABEL_INSET	20
#define MENU_BTN_LARGE_LABEL_INSET	7
#define MENU_BTN_NORMAL_LABEL_INSET	20
#define MENU_BTN_SHORT_LABEL_INSET	20
#define MENU_BTN_SMALL_LABEL_INSET	16

#define MENU_BTN_NORMAL_W	196
#define MENU_BTN_NORMAL_H	52
#define MENU_BTN_SHORT_W	160
#define MENU_BTN_SHORT_H	52
#define MENU_BTN_SMALL_W	104
#define MENU_BTN_SMALL_H	40

// dialogs: a card with a chrome title band
#define MENU_DIALOG_W			448
#define MENU_DIALOG_H			288
#define MENU_DIALOG_HEADER_H	52
#define MENU_CREDITS_W			580
#define MENU_CREDITS_H			448
#define MENU_CREDITS_HEADER_H	60
// inside the credits: the site pill, then a column of roles facing a column of names, then the footer band
#define MENU_CREDITS_SITE_Y		70
#define MENU_CREDITS_SITE_H		28
#define MENU_CREDITS_ROWS_Y		114
#define MENU_CREDITS_ROW_H		21
#define MENU_CREDITS_ENTRY_GAP	4		// extra space above each role
#define MENU_CREDITS_ROLE_R		264		// roles end here (right justified)
#define MENU_CREDITS_NAME_X		288		// names start here
#define MENU_CREDITS_SIDE		24		// space kept clear at each side of the card
#define MENU_CREDITS_FOOTER_Y	350
#define MENU_DIALOG_RADIUS		14.0f
// title text sits this far down on the band, so its glyphs look centered in it
#define MENU_DIALOG_TITLE_Y		18
#define MENU_CREDITS_TITLE_Y	18

// the on-screen keyboard: a card with a band across the top that holds the text field
#define MENU_KEYBOARD_W			580
#define MENU_KEYBOARD_H			400
#define MENU_KEYBOARD_HEADER_H	60

// the gray stand-in for the screen in the zoom and position windows
#define MENU_SCREEN_W			68
#define MENU_SCREEN_H			64

// page-turning arrows: hit area of the button, and the glyph drawn inside it
#define MENU_ARROW_HIT_LONG		32
#define MENU_ARROW_HIT_SHORT	28
#define MENU_ARROW_LONG			24
#define MENU_ARROW_SHORT		17

// progress bar and spinner inside the progress dialog
#define MENU_PROGRESS_W			398
#define MENU_PROGRESS_H			22
#define MENU_SPINNER_SIZE		72
#define MENU_SPINNER_DOTS		8

// the two cards of the game list page (the list itself is drawn by GuiGameBrowser)
#define MENU_LIST_X			20
#define MENU_LIST_Y			107
#define MENU_LIST_W			330
#define MENU_LIST_H			249
#define MENU_PREVIEW_X		364
#define MENU_PREVIEW_W		248
#define MENU_PREVIEW_H		MENU_LIST_H

// the game list page, with its shorter bars (the list card, the detail card beside it, and the
// hint row under the list; the mode tabs sit in the header)
#define MENU_GAMELIST_X			20
#define MENU_GAMELIST_Y			94
// The widths and MENU_GAMELIST_DETAIL_X are for a 640 wide screen; menu.cpp widens them for a wider one
#define MENU_GAMELIST_W			330
#define MENU_GAMELIST_H			282		// context strip + 8 rows (6 pixels above and below them) + hint bar
#define MENU_GAMELIST_STRIP_H	26
#define MENU_GAMELIST_BAR_H		28		// the hint bar at the bottom of the list card
#define MENU_GAMELIST_DETAIL_X	364
#define MENU_GAMELIST_DETAIL_W	256
#define MENU_GAMELIST_ART_H		(MENU_GAMELIST_H - 30)	// the cover's box: the whole height of the list card less a margin, centred beside it
#define MENU_GAMELIST_ART_MARGIN	36	// detail width the cover box leaves free
// the settings pages (Settings and the pages in it) share the bars and buttons of the game list page; their content
// card takes the game list card's place (same top edge, same height) and the logo ends where it does
#define MENU_SETTINGS_TITLE_X		50
#define MENU_SETTINGS_TITLE_CENTRE_Y	(MENU_GAMELIST_TABS_Y + 19 + 3)	// the middle of the game list's tab track, and a bit more: the line box of a font has room below for descenders
#define MENU_SETTINGS_LIST_Y		MENU_GAMELIST_Y
#define MENU_SETTINGS_LIST_H		MENU_GAMELIST_H
#define MENU_SETTINGS_EDGE			MENU_PAGE_MARGIN	// the card's left and right edges (the options card is 552 wide)
#define MENU_SETTINGS_BTN_Y			(-MENU_LIST_SAFE_BOTTOM - 2)
#define MENU_CLOSE_BTN_Y			28		// a COMPACT button centred on the page title in the header bar

#define MENU_GAMELIST_TABS_X	MENU_GAMELIST_X	// the tabs start where the list does
// the logo (see Menu in menu.cpp). Its art ends MENU_LOGO_INSET inside the image at the right and at the bottom
#define MENU_LOGO_INSET				4
#define MENU_LOGO_RIGHT				(MENU_SETTINGS_EDGE - MENU_LOGO_INSET)	// the art ends where the Close and Exit buttons do
#define MENU_VERSION_Y_SD			4	// the version number, from the top of the logo: a little clear of the art under it
#define MENU_VERSION_Y_HD			8
#define MENU_GAMELIST_TABS_Y	26

// option browser
#define MENU_OPTIONS_W		552
#define MENU_OPTIONS_H		MENU_LIST_H

//!Blends a toward b (t = 0 gives a, t = 1 gives b); alpha is kept from a
static inline PixelColor MenuMix(PixelColor a, PixelColor b, float t)
{
	PixelColor c = a;
	c.r = (uint8_t)(a.r + (b.r - a.r) * t + 0.5f);
	c.g = (uint8_t)(a.g + (b.g - a.g) * t + 0.5f);
	c.b = (uint8_t)(a.b + (b.b - a.b) * t + 0.5f);
	return c;
}

//!The highlighted look shared by the button styles: a light, blue-tinged face, an accent outline
//!and a pale glow that reads on the chrome as well as on the page. Labels stay dark on it.
static inline GuiPaint MenuButtonLitPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(p.surfaceRaised, MenuMix(p.surfaceRaised, p.accentTint, 0.9f))
		.stroke(3.0f, p.accent)
		.glow(14.0f, p.glow, 1.0f);
}

//!The pressed look shared by the button styles
static inline GuiPaint MenuButtonPressedPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(MenuMix(p.accentTint, p.outlineStrong, 0.25f), MenuMix(p.accentTint, p.outlineStrong, 0.5f))
		.stroke(2.0f, p.chromeDark)
		.shadow(4.0f, MenuRGBA(0, 0, 0, 80), 0.0f, 1.0f);
}

//!Resting, highlighted and pressed looks shared by the long and large buttons.
//!Highlight: warmer face, accent outline and a pale glow that reads on the chrome
//!as well as on the page.
static inline GuiShapeStyle MenuButtonStyle(bool compact = false)
{
	const MenuPalette& p = MenuPaletteCurrent();

	GuiPaint rest = GuiPaint()
		.gradient(p.surfaceRaised, MenuMix(p.surface, p.outline, 0.45f))
		.stroke(MENU_BTN_OUTLINE, p.chromeDark)
		.shadow(compact ? 4.0f : 8.0f, MenuRGBA(0, 0, 0, compact ? 80 : 100), 0.0f, compact ? 1.0f : 2.0f);

	return GuiShapeStyle(rest).onFocus(MenuButtonLitPaint()).onPress(MenuButtonPressedPaint());
}

//!The header bar: light at the top darkening downward, a fine light edge and a soft
//!shadow onto the page below.
static inline GuiPaint MenuBarTopPaint(bool compact = false)
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(p.chromeLight, p.chromeDark)
		.stroke(1.5f, p.chromeEdge)
		.shadow(compact ? 8.0f : 18.0f, MenuRGBA(0, 0, 0, compact ? 90 : 150), 0.0f, compact ? 2.0f : 4.0f);
}

//!The footer bar: same chrome, shadow cast upward.
static inline GuiPaint MenuBarBottomPaint(bool compact = false)
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(MenuMix(p.chromeLight, p.chromeDark, 0.15f), MenuMix(p.chromeDark, p.chromeLight, 0.05f))
		.stroke(1.5f, p.chromeEdge)
		.shadow(compact ? 8.0f : 18.0f, MenuRGBA(0, 0, 0, compact ? 90 : 150), 0.0f, compact ? -2.0f : -4.0f);
}

//!The page behind everything: a quiet vertical gradient. (It replaces the striped
//!flat color; stripes beat against the bars' shadows.)
static inline GuiPaint MenuBackgroundPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint().gradient(p.backgroundTop, p.backgroundBottom);
}

//!The body of a dialog or the credits window: a light card with a firm chrome outline
//!and a deep shadow that lifts it off the page.
static inline GuiPaint MenuDialogBodyPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(p.surfaceRaised, p.surface)
		.stroke(2.0f, p.chromeDark)
		.shadow(26.0f, MenuRGBA(0, 0, 0, 150), 0.0f, 8.0f);
}

//!The title band across the top of a dialog (the title text on it is white)
static inline GuiPaint MenuDialogHeaderPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(p.chromeLight, p.chromeDark)
		.stroke(2.0f, p.chromeDark);
}

//!The pill holding the web address in the credits
static inline GuiPaint MenuCreditsSitePaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.color(p.accentTint)
		.stroke(1.0f, MenuRGBA(p.accent.r, p.accent.g, p.accent.b, 90));
}

//!The band across the bottom of the credits, holding the system details and licence
static inline GuiPaint MenuCreditsFooterPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint().color(MenuRGBA(p.outline.r, p.outline.g, p.outline.b, 120));
}

//!The empty part of a progress bar
static inline GuiPaint MenuProgressTrackPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint().color(p.outline).stroke(1.5f, p.outlineStrong);
}

//!The filled part of a progress bar
static inline GuiPaint MenuProgressFillPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint().gradient(MenuMix(p.accent, MenuRGBA(255, 255, 255), 0.3f), p.accent);
}

//!One dot of the busy spinner. level 0 is the head (bold, accent colored); higher
//!levels trail off smaller and paler.
static inline GuiPaint MenuSpinnerDotPaint(int level)
{
	const MenuPalette& p = MenuPaletteCurrent();
	const float t = (float)level / (float)(MENU_SPINNER_DOTS - 1);
	return GuiPaint().color(MenuMix(p.accent, p.outline, t));
}

//!Diameter of the spinner dot at a trail level
static inline float MenuSpinnerDotSize(int level)
{
	return 14.0f - 6.0f * (float)level / (float)(MENU_SPINNER_DOTS - 1);
}

//!Resting and lit colors of the page-turning arrows (gray, turning to the accent)
static inline PixelColor MenuArrowRest() { return MenuPaletteCurrent().outlineStrong; }
static inline PixelColor MenuArrowLit() { return MenuPaletteCurrent().accent; }

// ---- the controller screens' looks (shared with the DOSBox Wii menu; they follow the palette)

enum {
	UI_FONT_TITLE = 26,
	UI_FONT_HEADING = 20,
	UI_FONT_BODY = 16,
	UI_FONT_SMALL = 13
};

//!The one button look for the controller screens (and the bars): white and outlined at rest like the home
//!screen's, and the same light blue-tinged face, accent outline and glow as every other button when highlighted
//!(the label stays dark; see GuiTextButton::litTextColor).
//!`marked` outlines a resting button in the accent color: the choice a control has now.
static inline GuiShapeStyle MenuBarButtonStyle(bool marked = false)
{
	const MenuPalette& p = MenuPaletteCurrent();

	GuiPaint rest = GuiPaint()
		.gradient(p.surfaceRaised, MenuMix(p.surface, p.outline, 0.45f))
		.stroke(marked ? 3.5f : 2.0f, marked ? p.accent : p.chromeDark)
		.shadow(6.0f, MenuRGBA(0, 0, 0, 110), 0.0f, 2.0f);

	return GuiShapeStyle(rest).onFocus(MenuButtonLitPaint()).onPress(MenuButtonPressedPaint());
}

//!The one card behind a page's content: opaque, so the game picture never shows through the controls
static inline GuiShapeStyle MenuPageCardStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiShapeStyle(GuiPaint()
		.gradient(p.surfaceRaised, p.surface)
		.stroke(1.5f, p.outline)
		.shadow(14.0f, MenuRGBA(0, 0, 0, 140), 0.0f, 4.0f));
}

//!A popover: one flat light panel with a fine outline and a soft shadow, lifting it off the dimmed screen under it
static inline GuiShapeStyle MenuPopoverStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiShapeStyle(GuiPaint()
		.color(p.surfaceRaised)
		.stroke(1.5f, p.outlineStrong)
		.shadow(22.0f, MenuRGBA(0, 0, 0, 120), 0.0f, 6.0f));
}

//!A key on the key picker: a flat, light cap with a fine edge and a hint of a shadow, so a grid of them reads as a keyboard.
//!The key in use has a darker edge; the one under the cursor takes the row highlight.
static inline GuiShapeStyle MenuKeycapStyle(bool inUse = false)
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiPaint rest = GuiPaint().color(p.surface).stroke(inUse ? 2.0f : 1.0f, inUse ? p.accent : p.outline)
		.shadow(3.0f, MenuRGBA(0, 0, 0, 60), 0.0f, 1.5f);
	GuiPaint lit = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.14f)).stroke(2.0f, p.mark);
	GuiPaint pressed = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.30f)).stroke(2.0f, p.mark);
	return GuiShapeStyle(rest).onFocus(lit).onPress(pressed);
}

//!A flat tinted area that groups things on a card (a player, a section of buttons)
static inline GuiShapeStyle MenuSectionStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiShapeStyle(GuiPaint().color(MenuMix(p.surface, p.outline, 0.5f)));
}

//!A light tile on a section that can be selected (outline when highlighted)
static inline GuiShapeStyle MenuTileStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiPaint rest = GuiPaint().color(p.surfaceRaised).stroke(1.5f, p.outline);
	GuiPaint lit = GuiPaint().color(p.surfaceRaised).stroke(3.0f, p.accent).glow(8.0f, p.glow, 0.6f);
	GuiPaint pressed = GuiPaint().color(MenuMix(p.accentTint, p.surfaceRaised, 0.5f)).stroke(3.0f, p.accent);
	return GuiShapeStyle(rest).onFocus(lit).onPress(pressed);
}

//!A selectable row on a section: no look at rest; highlighted, a warm tint with a slim outline in the same hue.
//!The fill carries the selection (the outline alone read as a hairline box crowding its neighbours), so rows
//!need a few pixels of air between them rather than a thick border.
static inline GuiShapeStyle MenuRowHighlightStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiPaint lit = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.14f)).stroke(1.5f, MenuMix(p.surfaceRaised, p.mark, 0.8f));
	GuiPaint pressed = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.30f)).stroke(1.5f, p.mark);
	return GuiShapeStyle(GuiPaint()).onFocus(lit).onPress(pressed);
}

//!The capsule a toggle pill's segments sit in (MenuToggle): a white, finely outlined track
static inline GuiShapeStyle MenuToggleCapsuleStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiShapeStyle(GuiPaint().color(p.surfaceRaised).stroke(1.5f, p.outlineStrong).shadow(4.0f, MenuRGBA(0, 0, 0, 70), 0.0f, 1.5f));
}

//!One segment of a toggle pill: the one that is on has a dark face (its label is white); the others are bare until the cursor
//!is on them, when they take the row highlight. A segment that is on keeps its dark face under the cursor, with an accent outline.
static inline GuiShapeStyle MenuToggleSegmentStyle(bool on)
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiShapeStyle s = MenuRowHighlightStyle();
	if(on)
	{
		s.normal = GuiPaint().gradient(p.chromeLight, p.chromeDark);
		s.focused = GuiPaint().gradient(p.chromeLight, p.chromeDark).stroke(2.5f, p.accent).glow(10.0f, p.glow, 1.0f);
		s.pressed = GuiPaint().gradient(p.chromeDark, p.chromeDark).stroke(2.5f, p.accent);
	}
	return s;
}

//!A chip that opens a popover (Preset, In DOS, Setup): a flat light face with a fine edge, the row highlight when the cursor is on it
static inline GuiShapeStyle MenuChipStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiShapeStyle s = MenuRowHighlightStyle();
	s.normal = GuiPaint().color(p.surfaceRaised).stroke(1.0f, p.outline).shadow(4.0f, MenuRGBA(0, 0, 0, 70), 0.0f, 1.5f);
	return s;
}

//!The kind (or tab) that is showing in a popover: a flat light-gray fill at rest, the same highlight as any row when the cursor is on it
static inline GuiShapeStyle MenuPopoverShownStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiShapeStyle s = MenuRowHighlightStyle();
	s.normal = GuiPaint().color(p.accentTint);
	return s;
}

//!A device tile on the setup screen's rail. Light at every state so the dark icon always reads on it:
//!the device being drawn has a tinted face and a dark outline; a highlighted tile gets the orange of a
//!highlighted row (no glow, so it never spills onto the tile beside it).
static inline GuiShapeStyle MenuRailTileStyle(bool showing)
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiPaint rest = showing ?
		GuiPaint().color(p.surfaceRaised).stroke(2.0f, p.chromeDark) :
		GuiPaint().color(p.surface).stroke(1.5f, p.outline);
	GuiPaint lit = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.14f)).stroke(2.0f, p.mark);
	GuiPaint pressed = GuiPaint().color(MenuMix(p.surfaceRaised, p.mark, 0.30f)).stroke(2.0f, p.mark);
	return GuiShapeStyle(rest).onFocus(lit).onPress(pressed);
}

//!A small round-ish button on the bars (the player stepper): the shared bar look, but the highlight is a
//!dark face with a slim white outline and no glow, so it never touches the button or the title next to it.
static inline GuiShapeStyle MenuStepperStyle()
{
	const MenuPalette& p = MenuPaletteCurrent();
	GuiPaint rest = GuiPaint()
		.gradient(p.surfaceRaised, MenuMix(p.surface, p.outline, 0.45f))
		.stroke(1.5f, p.chromeDark)
		.shadow(4.0f, MenuRGBA(0, 0, 0, 110), 0.0f, 2.0f);
	GuiPaint lit = GuiPaint().gradient(p.accent, p.accentDark).stroke(2.0f, p.surfaceRaised);
	GuiPaint pressed = GuiPaint().color(p.accentDark).stroke(2.0f, p.outlineStrong);
	return GuiShapeStyle(rest).onFocus(lit).onPress(pressed);
}

//!Arrow colors for a button in the bar look: dark on the white resting face, white on the dark highlighted one
static inline PixelColor MenuBarArrowRest() { return MenuRGBA(56, 56, 56); }
static inline PixelColor MenuBarArrowLit() { return MenuRGBA(255, 255, 255); }

//!The track behind the game list's mode tabs
static inline GuiPaint MenuTrackPaint()
{
	// light glass: the dark L and R glyphs on it need a lighter ground than the chrome itself
	return GuiPaint().color(MenuRGBA(255, 255, 255, 42)).stroke(1.0f, MenuRGBA(255, 255, 255, 70));
}

//!The tab that is open: a white pill, like the buttons, with a hint of a shadow
static inline GuiPaint MenuTabActivePaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.gradient(p.surfaceRaised, MenuMix(p.surface, p.outline, 0.3f))
		.shadow(3.0f, MenuRGBA(0, 0, 0, 80), 0.0f, 1.0f);
}

//!A tab the pointer is on
static inline GuiPaint MenuTabHoverPaint() { return GuiPaint().color(MenuRGBA(255, 255, 255, 52)); }

//!A tab at rest: nothing but its label on the track
static inline GuiPaint MenuTabRestPaint() { return GuiPaint().color(MenuRGBA(255, 255, 255, 0)); }

//!The card beside the game list: a quiet translucent panel for the cover and what is known about the game
static inline GuiPaint MenuDetailCardPaint()
{
	const MenuPalette& p = MenuPaletteCurrent();
	return GuiPaint()
		.color(MenuRGBA(255, 255, 255, 140))
		.stroke(1.0f, p.outline)
		.shadow(3.0f, MenuRGBA(0, 0, 0, 50), 0.0f, 1.0f);
}

//!Text on the chrome bars (the page title and the hint line)
static inline PixelColor MenuChromeText() { return MenuRGBA(255, 255, 255); }
static inline PixelColor MenuChromeTextMuted() { return MenuRGBA(206, 206, 206); }
