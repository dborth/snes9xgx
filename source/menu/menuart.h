/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * menuart.h
 *
 * Code-drawn bars and buttons
 *
 * A MenuButtonShape is used as a GuiButton's image. The button mirrors its
 * state into the shape, which fades between the resting, highlighted and
 * pressed looks
 *
 *   MenuButtonShape img(MenuButtonShape::LONG);
 *   GuiButton btn(MENU_BTN_LONG_W, MENU_BTN_LONG_H);
 *   btn.setImage(&img);
 ***************************************************************************/
#pragma once
#include <algorithm>
#include <math.h>
#include "menustyle.h"

//!A button face. LONG, LARGE, NORMAL, SHORT and SMALL match the sizes of the buttons
//!they replace (see the MENU_BTN_* sizes); NORMAL is the standard 196x52 button and
// The pages are laid out for a 640 wide screen. A wider one shares what it adds among their controls;
// on a 640 wide screen every function here returns the number it was given.
static inline int MenuExtraWidth()
{
	const int extra = platform->getVideo()->getScreenWidth() - 640;
	return extra > 0 ? extra : 0;
}
//!A horizontal offset from the middle of the screen, spread out with the screen
static inline int MenuSpreadX(int x) { return x * (640 + MenuExtraWidth()) / 640; }
//!The width of a page's text button that is baseW wide at 640 (dialog buttons keep their size)
static inline int MenuPageBtnW(int baseW) { return baseW + MenuExtraWidth() / 8; }
static inline int MenuLargeBtnW() { return MENU_BTN_LARGE_W + MenuExtraWidth() / 6; }
//!From the middle of one large tile to the middle of the next in its row. Three across sit at -step, 0
//!and step; two across at -step / 2 and step / 2
static inline int MenuTileStep() { return MenuLargeBtnW() + MENU_TILE_GAP + MenuExtraWidth() / 10; }
static inline int MenuOptionsW() { return MENU_OPTIONS_W + MenuExtraWidth(); }
//!The value column of an option browser, moved over in proportion to the browser's width
static inline int MenuOptionsCol2(int x) { return x * MenuOptionsW() / MENU_OPTIONS_W; }

//!the one used in dialogs.
class MenuButtonShape : public GuiShape
{
	public:
		//!COMPACT is the smaller button of the game list page, with its lighter shadow
		enum Kind { LONG, LARGE, NORMAL, SHORT, SMALL, COMPACT };

		MenuButtonShape(Kind kind) :
			GuiShape(widthOf(kind), heightOf(kind)), kind(kind)
		{
			setCorners(GuiCorners(radiusOf(kind)));
			setStyle(MenuButtonStyle(kind == COMPACT));
		}

		//!A button face of this kind, but narrower or wider than its standard width
		MenuButtonShape(Kind kind, int width) :
			GuiShape(width, heightOf(kind)), kind(kind)
		{
			setCorners(GuiCorners(radiusOf(kind)));
			setStyle(MenuButtonStyle(kind == COMPACT));
		}

		//!A button with this shape stretches to fit its label (see GuiButton::setAutoFit())
		int getLabelInset() override
		{
			switch(kind)
			{
				case LONG: return MENU_BTN_LONG_LABEL_INSET;
				case LARGE: return MENU_BTN_LARGE_LABEL_INSET;
				case SHORT: return MENU_BTN_SHORT_LABEL_INSET;
				case SMALL: return MENU_BTN_SMALL_LABEL_INSET;
				case COMPACT: return MENU_BTN_COMPACT_LABEL_INSET;
				default: return MENU_BTN_NORMAL_LABEL_INSET;
			}
		}

	private:
		friend class MenuButton;
		Kind kind;

		static int widthOf(Kind k)
		{
			switch(k)
			{
				case LONG: return MENU_BTN_LONG_W;
				case LARGE: return MENU_BTN_LARGE_W;
				case SHORT: return MENU_BTN_SHORT_W;
				case SMALL: return MENU_BTN_SMALL_W;
				case COMPACT: return MENU_BTN_COMPACT_MIN_W;
				default: return MENU_BTN_NORMAL_W;
			}
		}
		static int heightOf(Kind k)
		{
			switch(k)
			{
				case LONG: return MENU_BTN_LONG_H;
				case LARGE: return MENU_BTN_LARGE_H;
				case SHORT: return MENU_BTN_SHORT_H;
				case SMALL: return MENU_BTN_SMALL_H;
				case COMPACT: return MENU_BTN_COMPACT_H;
				default: return MENU_BTN_NORMAL_H;
			}
		}
		static float radiusOf(Kind k)
		{
			switch(k)
			{
				case LONG: return MENU_BTN_LONG_RADIUS;
				case LARGE: return MENU_BTN_LARGE_RADIUS;
				case SHORT: return MENU_BTN_SHORT_RADIUS;
				case SMALL: return MENU_BTN_SMALL_RADIUS;
				case COMPACT: return MENU_BTN_COMPACT_RADIUS;
				default: return MENU_BTN_NORMAL_RADIUS;
			}
		}
};

//!A page-turning arrow: gray, turning to the accent color while its button is
//!highlighted. Use it as the image of a GuiButton of MENU_ARROW_* size; it centers
//!itself in the button.
class MenuArrowImage : public GuiShape
{
	public:
		MenuArrowImage(SHAPE dir) :
			GuiShape((dir == SHAPE::TRIANGLE_LEFT || dir == SHAPE::TRIANGLE_RIGHT) ? MENU_ARROW_SHORT : MENU_ARROW_LONG,
				(dir == SHAPE::TRIANGLE_LEFT || dir == SHAPE::TRIANGLE_RIGHT) ? MENU_ARROW_LONG : MENU_ARROW_SHORT)
		{
			setArrow(dir, MenuArrowRest(), MenuArrowLit());
			setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		}
};

//!The "A" trigger every menu button answers to. The menu sets it once, when it is created, so a MenuButton
//!doesn't need it passed in
inline GuiTrigger *& MenuPrimaryTrigger()
{
	static GuiTrigger * trigger = nullptr;
	return trigger;
}

//!A standard menu button: a MenuButtonShape face with a black label, answering to the primary trigger (and to
//!extra, if given) and growing when highlighted. It owns its label and face, so declaring one is the whole job:
//!
//!   MenuButton backBtn(MenuButtonShape::NORMAL, "Go Back", ALIGN_H::LEFT, ALIGN_V::BOTTOM, 30, -35, &trigB);
//!
//!The label stays reachable as labelTxt (setText(), setColor()) and the face as face.
class MenuButton : public GuiButton
{
	public:
		MenuButton(MenuButtonShape::Kind kind, const char * text, ALIGN_H h, ALIGN_V v, int x, int y,
			GuiTrigger * extra = nullptr, int fontSize = 22, int width = 0) :
			GuiButton(width > 0 ? width : MenuButtonShape::widthOf(kind), MenuButtonShape::heightOf(kind)),
			labelTxt(text, fontSize, (PixelColor){0, 0, 0, 255}), face(kind, width > 0 ? width : MenuButtonShape::widthOf(kind))
		{
			setAlignment(h, v);
			setPosition(x, y);
			setLabel(&labelTxt);
			setImage(&face);
			setTrigger(MenuPrimaryTrigger());
			if(extra)
				setTrigger(extra);
			setEffectGrow();
		}

		//!The button points at its own label and face, so it can't be copied
		MenuButton(const MenuButton&) = delete;
		MenuButton& operator=(const MenuButton&) = delete;

		GuiText labelTxt;
		MenuButtonShape face;
};

//!The smaller button of the game list and settings pages: a COMPACT face with an icon at the left and the
//!label beside it. Exactly as wide as its label needs: the same space left of the icon, between icon and label, and
//!right of the label on every button, so a longer translation gets a wider button and a short one a narrower one.
//!widthFor() says how wide, for placing buttons side by side.
//!
//!   MenuCompactButton backBtn("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::BOTTOM, 44, MENU_SETTINGS_BTN_Y, &trigB);
class MenuCompactButton : public GuiButton
{
	public:
		static int widthFor(const char * text, int minWidth = 0)
		{
			GuiText measure(text, MENU_BTN_COMPACT_FONT, (PixelColor){0, 0, 0, 255});
			return std::max(minWidth, (int)measure.getTextWidth() + MENU_BTN_COMPACT_TEXT_ROOM);
		}

		//!\param width 0: as wide as the label needs
		MenuCompactButton(const char * text, GuiImageData * iconData, ALIGN_H h, ALIGN_V v, int x, int y,
			GuiTrigger * extra = nullptr, int width = 0) :
			GuiButton(width > 0 ? width : widthFor(text), MENU_BTN_COMPACT_H),
			labelTxt(text, MENU_BTN_COMPACT_FONT, (PixelColor){0, 0, 0, 255}), face(MenuButtonShape::COMPACT), iconImg(iconData)
		{
			// sized here, from the label alone: auto-fit would shrink the font to make a pair of these fit side by side
			setAutoFit(false);
			face.setSize(getWidth(), MENU_BTN_COMPACT_H);
			iconImg.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
			iconImg.setPosition(MENU_BTN_COMPACT_ICON_X, 0);
			labelTxt.setAlignment(ALIGN_H::LEFT, ALIGN_V::MIDDLE);
			labelTxt.setPosition(MENU_BTN_COMPACT_LABEL_X, MENU_BTN_COMPACT_LABEL_Y);

			setAlignment(h, v);
			setPosition(x, y);
			setLabel(&labelTxt);
			setIcon(&iconImg);
			setImage(&face);
			setTrigger(MenuPrimaryTrigger());
			if(extra)
				setTrigger(extra);
			setEffectGrow();
		}

		//!The button points at its own label, face and icon, so it can't be copied
		MenuCompactButton(const MenuCompactButton&) = delete;
		MenuCompactButton& operator=(const MenuCompactButton&) = delete;

		GuiText labelTxt;
		MenuButtonShape face;
		GuiImage iconImg;
};

//!Places the art of a large tile: centred, near its top
static inline void MenuPlaceTileIcon(GuiElement & icon)
{
	icon.setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
	icon.setPosition(0, MENU_TILE_ICON_Y);
}

//!A large tile button: art above its label (which wraps to a second line if it must), centred at the top of
//!its window, placed by x (see MenuTileStep()) and y.
//!
//!   MenuLargeButton videoBtn("Video", &iconVideo, MenuTileStep() / 2, 108);
class MenuLargeButton : public GuiButton
{
	public:
		MenuLargeButton(const char * text, GuiImageData * iconData, int x, int y) :
			GuiButton(MenuLargeBtnW(), MENU_BTN_LARGE_H),
			labelTxt(text, 18, (PixelColor){0, 0, 0, 255}), face(MenuButtonShape::LARGE, MenuLargeBtnW()), iconImg(iconData)
		{
			labelTxt.setWrap(true, MenuLargeBtnW() - 2 * MENU_BTN_LARGE_LABEL_INSET);
			labelTxt.setLineSpacing(-2);
			labelTxt.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
			labelTxt.setPosition(0, MENU_TILE_LABEL_Y);
			MenuPlaceTileIcon(iconImg);
			setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
			setPosition(x, y);
			setLabel(&labelTxt);
			setImage(&face);
			setIcon(&iconImg);
			setTrigger(MenuPrimaryTrigger());
			setEffectGrow();
		}

		//!The button points at its own label, face and icon, so it can't be copied
		MenuLargeButton(const MenuLargeButton&) = delete;
		MenuLargeButton& operator=(const MenuLargeButton&) = delete;

		GuiText labelTxt;
		MenuButtonShape face;
		GuiImage iconImg;
};

//!A page-turning arrow button. The arrow points in dir and the button answers to that direction on the pad
//!whenever it has focus, as well as to a click; onClick runs when the button is updated. It plays no sounds
//!and can't be selected.
//!
//!   MenuArrowButton arrowLeftBtn(SHAPE::TRIANGLE_LEFT, ALIGN_H::CENTRE, ALIGN_V::MIDDLE, 50, 0, ScreenZoomWindowLeftClick);
class MenuArrowButton : public GuiButton
{
	public:
		MenuArrowButton(SHAPE dir, ALIGN_H h, ALIGN_V v, int x, int y, UpdateCallback onClick) :
			GuiButton(isHorizontal(dir) ? MENU_ARROW_HIT_SHORT : MENU_ARROW_HIT_LONG,
				isHorizontal(dir) ? MENU_ARROW_HIT_LONG : MENU_ARROW_HIT_SHORT),
			face(dir)
		{
			setSoundOver(nullptr);
			setSoundClick(nullptr);
			setImage(&face);
			setAlignment(h, v);
			setPosition(x, y);
			setTrigger(MenuPrimaryTrigger());
			key.setButtonOnlyInFocusTrigger(-1, padButton(dir));
			setTrigger(&key);
			setSelectable(false);
			setUpdateCallback(onClick);
		}

		//!The button points at its own face and trigger, so it can't be copied
		MenuArrowButton(const MenuArrowButton&) = delete;
		MenuArrowButton& operator=(const MenuArrowButton&) = delete;

	private:
		static bool isHorizontal(SHAPE dir) { return dir == SHAPE::TRIANGLE_LEFT || dir == SHAPE::TRIANGLE_RIGHT; }
		static int padButton(SHAPE dir)
		{
			switch(dir)
			{
				case SHAPE::TRIANGLE_LEFT: return INPUT_BTN_LEFT;
				case SHAPE::TRIANGLE_RIGHT: return INPUT_BTN_RIGHT;
				case SHAPE::TRIANGLE_UP: return INPUT_BTN_UP;
				default: return INPUT_BTN_DOWN;
			}
		}

		MenuArrowImage face;
		GuiTrigger key;
};

//!The header (top) or footer (bottom) bar
class MenuBarShape : public GuiShape
{
	public:
		enum Edge { TOP, BOTTOM };

		MenuBarShape(Edge edge) :
			GuiShape(platform->getVideo()->getScreenWidth() + 2 * MENU_BAR_BLEED,
					(edge == TOP ? MENU_BAR_TOP_H : MENU_BAR_BOTTOM_H) + MENU_BAR_BLEED),
			edge(edge)
		{
			setPaint(edge == TOP ? MenuBarTopPaint() : MenuBarBottomPaint());
			if(edge == TOP)
			{
				setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
				setPosition(-MENU_BAR_BLEED, -MENU_BAR_BLEED);
			}
			else
			{
				setAlignment(ALIGN_H::LEFT, ALIGN_V::BOTTOM);
				setPosition(-MENU_BAR_BLEED, MENU_BAR_BLEED);
			}
		}

		//!Makes the bar this tall on screen (the part that bleeds off the edge is extra). A page that
		//!sets a different height must put the standard one back when it ends. compact: the lighter shadow.
		void setBarHeight(int h, bool compact)
		{
			setSize(platform->getVideo()->getScreenWidth() + 2 * MENU_BAR_BLEED, h + MENU_BAR_BLEED);
			setPaint(edge == TOP ? MenuBarTopPaint(compact) : MenuBarBottomPaint(compact));
		}

	private:
		Edge edge;
};

//!The page behind everything: a vertical gradient over the whole screen
class MenuBackgroundShape : public GuiShape
{
	public:
		MenuBackgroundShape() :
			GuiShape(platform->getVideo()->getScreenWidth() + 2 * MENU_BAR_BLEED,
					platform->getVideo()->getScreenHeight() + 2 * MENU_BAR_BLEED)
		{
			setPaint(MenuBackgroundPaint());
			setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
			setPosition(-MENU_BAR_BLEED, -MENU_BAR_BLEED);
		}
};

//!A card: the rounded, softly shadowed panel the game list and its preview sit on
class MenuCardShape : public GuiShape
{
	public:
		MenuCardShape(int w, int h) : GuiShape(w, h)
		{
			setCorners(GuiCorners(GuiTheme::current().radius));
			setStyle(GuiTheme::current().cardStyle());
		}
};

//!A soft shadow cast by the preview image onto its card. Draw it just behind the
//!image and call fit() with the image's displayed size.
class MenuCoverShadow : public GuiShape
{
	public:
		MenuCoverShadow()
		{
			setCorners(GuiCorners(3.0f));
			setPaint(GuiPaint().shadow(14.0f, MenuRGBA(0, 0, 0, 110), 0.0f, 4.0f));
			setVisible(false);
		}

		//!Sizes the shadow to the image, or hides it when there is no image (w or h is 0)
		void fit(int w, int h)
		{
			setVisible(w > 0 && h > 0);
			setSize(w, h);
		}
};

//!The window behind a dialog or the credits: a card with a chrome title band across
//!the top. Append it first, and put the (white) title text on the band.
class MenuDialogShape : public GuiElement
{
	public:
		MenuDialogShape(int w, int h, int headerHeight) : body(w, h), header(w, headerHeight)
		{
			width = w;
			height = h;
			body.setParent(this);
			body.setCorners(GuiCorners(MENU_DIALOG_RADIUS));
			body.setPaint(MenuDialogBodyPaint());
			header.setParent(this);
			header.setCorners(GuiCorners(MENU_DIALOG_RADIUS, MENU_DIALOG_RADIUS, 0.0f, 0.0f));
			header.setPaint(MenuDialogHeaderPaint());
		}

		void draw() override
		{
			if(!this->isVisible())
				return;
			body.draw();
			header.draw();
			this->updateEffects();
		}

	private:
		GuiShape body;
		GuiShape header;
};

//!A progress bar: a rounded track with a fill that grows from the left
class MenuProgressBar : public GuiElement
{
	public:
		MenuProgressBar() : track(MENU_PROGRESS_W, MENU_PROGRESS_H), fill(0, MENU_PROGRESS_H - 2 * FILL_INSET)
		{
			width = MENU_PROGRESS_W;
			height = MENU_PROGRESS_H;
			track.setParent(this);
			track.setCorners(GuiCorners(MENU_PROGRESS_H / 2.0f));
			track.setPaint(MenuProgressTrackPaint());
			fill.setParent(this);
			fill.setCorners(GuiCorners((MENU_PROGRESS_H - 2 * FILL_INSET) / 2.0f));
			fill.setPaint(MenuProgressFillPaint());
			fill.setPosition(FILL_INSET, FILL_INSET);
			fill.setVisible(false);
		}

		//!\param percent 0 to 100
		void setProgress(int percent)
		{
			if(percent < 0) percent = 0;
			if(percent > 100) percent = 100;
			const int full = MENU_PROGRESS_W - 2 * FILL_INSET;
			const int minimum = MENU_PROGRESS_H - 2 * FILL_INSET; // a full circle: the smallest the fill can be drawn
			fill.setVisible(percent > 0);
			fill.setSize(std::max(minimum, full * percent / 100), minimum);
		}

		void draw() override
		{
			if(!this->isVisible())
				return;
			track.draw();
			fill.draw();
			this->updateEffects();
		}

	private:
		enum { FILL_INSET = 2 };
		GuiShape track;
		GuiShape fill;
};

//!A busy spinner: a ring of dots with a bold head and a fading tail. Advance it by
//!calling setPhase() with a growing number; each step moves the head one dot clockwise.
class MenuSpinner : public GuiElement
{
	public:
		MenuSpinner() : phase(0)
		{
			width = MENU_SPINNER_SIZE;
			height = MENU_SPINNER_SIZE;
			const float radius = MENU_SPINNER_SIZE / 2.0f - 10.0f;
			for(int i = 0; i < MENU_SPINNER_DOTS; i++)
			{
				const float a = (-90.0f + 360.0f * i / MENU_SPINNER_DOTS) * 3.14159265f / 180.0f;
				dots[i].setParent(this);
				dots[i].setShape(SHAPE::ELLIPSE);
				dots[i].setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
				dots[i].setPosition((int)(radius * cosf(a) + (cosf(a) < 0 ? -0.5f : 0.5f)),
									(int)(radius * sinf(a) + (sinf(a) < 0 ? -0.5f : 0.5f)));
			}
			setPhase(0);
		}

		void setPhase(int p)
		{
			phase = ((p % MENU_SPINNER_DOTS) + MENU_SPINNER_DOTS) % MENU_SPINNER_DOTS;
			for(int i = 0; i < MENU_SPINNER_DOTS; i++)
			{
				const int level = (phase - i + MENU_SPINNER_DOTS) % MENU_SPINNER_DOTS;
				const int d = (int)(MenuSpinnerDotSize(level) + 0.5f);
				dots[i].setSize(d, d);
				dots[i].setPaint(MenuSpinnerDotPaint(level));
			}
		}

		void draw() override
		{
			if(!this->isVisible())
				return;
			for(int i = 0; i < MENU_SPINNER_DOTS; i++)
				dots[i].draw();
			this->updateEffects();
		}

	private:
		int phase;
		GuiShape dots[MENU_SPINNER_DOTS];
};

//!A check mark in a disc, for a note that says something was done. The mark is a line of small dots
//!(there is no line shape), one every pixel.
class MenuCheckIcon : public GuiElement
{
	public:
		MenuCheckIcon(int size, PixelColor discColor, PixelColor markColor) : disc(size, size), mark(markColor), meshFeather(-1.0f)
		{
			width = size;
			height = size;
			disc.setParent(this);
			disc.setShape(SHAPE::ELLIPSE);
			disc.setPaint(GuiPaint().color(discColor));
			disc.setAlignment(ALIGN_H::CENTRE, ALIGN_V::MIDDLE);
		}

		void draw() override
		{
			if(!this->isVisible())
				return;
			disc.draw();

			const float scale = platform->getVideo()->getUIScale();
			const float feather = scale > 0.0f ? 1.0f / scale : 1.0f;
			if(feather != meshFeather)
				build(feather);

			const float cx = this->getLeft() + width / 2.0f, cy = this->getTop() + height / 2.0f;
			const int a = this->getAlpha();
			scratch = mesh.vertices();
			for(MeshVertex& v : scratch)
			{
				v.x += cx;
				v.y += cy;
				v.c.a = (uint8_t)((v.c.a * a + 127) / 255);
			}
			platform->getVideo()->getImageRenderer()->drawMesh(scratch.data(), scratch.size());
			this->updateEffects();
		}

	private:
		//!The mark as one anti-aliased outline around the disc's center: round at the ends and at the outside of the bend
		void build(float feather)
		{
			// drawn for a 20 pixel disc and scaled to this one
			const float s = width / 20.0f, half = 1.5f * s;
			const GuiPoint a = { -4.5f * s, 0.5f * s }, b = { -1.5f * s, 3.5f * s }, c = { 5.0f * s, -3.5f * s };
			const float first = atan2f(b.y - a.y, b.x - a.x), second = atan2f(c.y - b.y, c.x - b.x);
			const float pi = 3.14159265f, quarter = pi / 2.0f;

			std::vector<GuiPoint> pts;
			auto arc = [&](GuiPoint o, float from, float to)
			{
				const int steps = 8;
				for(int k = 0; k <= steps; k++)
				{
					const float t = from + (to - from) * k / steps;
					pts.push_back(GuiPoint{ o.x + half * cosf(t), o.y + half * sinf(t) });
				}
			};
			arc(a, first - quarter, first - 3.0f * quarter);	// the short end
			arc(b, first + quarter, second + quarter);			// the outside of the bend
			arc(c, second + quarter, second - quarter);			// the long end

			// the inside of the bend: where the two inner edges meet
			const float ax = cosf(first + quarter), ay = sinf(first + quarter);
			const float bx = cosf(second + quarter), by = sinf(second + quarter);
			const float miter = half / (1.0f + ax * bx + ay * by);
			pts.push_back(GuiPoint{ b.x - (ax + bx) * miter, b.y - (ay + by) * miter });

			mesh = GuiMesh(feather);
			mesh.addPolygon(pts, GuiFill::solid(mark));
			meshFeather = feather;
		}

		GuiShape disc;
		PixelColor mark;
		float meshFeather;
		GuiMesh mesh;
		std::vector<MeshVertex> scratch;
};

//!The window behind the on-screen keyboard: a card with a chrome band holding the text
//!field. Insert it as the keyboard's first element: keyboard.insert(&box, 0). It is
//!wider than the keyboard itself so the keys keep a margin from the card's edge.
class MenuKeyboardBox : public MenuDialogShape
{
	public:
		MenuKeyboardBox() : MenuDialogShape(MENU_KEYBOARD_W, MENU_KEYBOARD_H, MENU_KEYBOARD_HEADER_H)
		{
			setAlignment(ALIGN_H::CENTRE, ALIGN_V::TOP);
		}
};

//!A gray rounded tile standing in for the screen in the zoom and position windows
class MenuScreenShape : public GuiShape
{
	public:
		MenuScreenShape() : GuiShape(MENU_SCREEN_W, MENU_SCREEN_H)
		{
			const GuiTheme& theme = GuiTheme::current();
			setCorners(GuiCorners(12.0f));
			setPaint(GuiPaint().gradient(theme.outline, theme.outlineStrong).stroke(1.5f, theme.outlineStrong));
		}
};
