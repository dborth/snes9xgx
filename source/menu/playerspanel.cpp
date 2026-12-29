/****************************************************************************
 * playerspanel.cpp
 *
 * See playerspanel.h. The same file in all three emulators.
 ***************************************************************************/
#ifndef HW_DOL

#include <algorithm>
#include <string>
#include <vector>

#include "libgui/Gui.h"
#include "filelist.h"
#include "menustyle.h"
#include "menuart.h"
#include "controllerstatus.h"
#include "menupopover.h"
#include "playerspanel.h"
#include "playerseats.h"

namespace {

const int kPad = 12;
const int kHeadH = 64;
const int kNoticeH = 50;
const int kColW = 144;
const int kColH = 164;
const int kSparePad = 8;
const int kSpareGap = 6;	// icon to lights
const int kLightsW = 42;
#ifdef __linux__
const int kLightsH = 16;	// a number
#else
const int kLightsH = 6;		// four dots
#endif
const int kSpareH = 40 + kSpareGap + kLightsH + 2 * kSparePad;	// 40: the tallest icon
const int kBenchH = kSpareH + 2 * kSparePad;

//!The colors of the four pointer hands
PixelColor PlayerColor(int p, int a = 255)
{
	static const uint8_t c[4][3] = { {0, 140, 255}, {255, 56, 56}, {16, 189, 13}, {255, 156, 0} };
	return MenuRGBA(c[p][0], c[p][1], c[p][2], a);
}

//!A "<" or ">" with a 3 unit stroke: one anti-aliased outline, mitred at the tip and round at the ends
class Chevron : public GuiElement
{
	public:
		Chevron(int d) : dir(d), meshFeather(-1.0f) { width = 10; height = 20; }
		void draw() override
		{
			if(!isVisible())
				return;
			const float scale = platform->getVideo()->getUIScale();
			const float feather = scale > 0.0f ? 1.0f / scale : 1.0f;
			if(feather != meshFeather)
				build(feather);

			const float ox = getLeft(), oy = getTop();
			const int a = getAlpha();
			scratch = mesh.vertices();
			for(MeshVertex& v : scratch)
			{
				v.x += ox;
				v.y += oy;
				v.c.a = (uint8_t)((v.c.a * a + 127) / 255);
			}
			platform->getVideo()->getImageRenderer()->drawMesh(scratch.data(), scratch.size());
			updateEffects();
		}
	private:
		void build(float feather)
		{
			const float half = 1.6f, endX = 1.5f, tipX = 8.5f, top = 1.5f, mid = 10.0f, bottom = 18.5f;
			const float run = tipX - endX, rise = mid - top;
			const float len = sqrtf(run * run + rise * rise);
			const float out = atan2f(-run / len, rise / len);	// the upper arm's outer normal
			const float miter = half * len / rise;				// from the tip to the outline's two corners
			const float pi = 3.14159265f;
			const int steps = 8;

			std::vector<GuiPoint> pts;
			for(int k = 0; k <= steps; k++)	// round cap on the upper end
			{
				const float t = out - pi + pi * k / steps;
				pts.push_back(GuiPoint{ endX + half * cosf(t), top + half * sinf(t) });
			}
			pts.push_back(GuiPoint{ tipX + miter, mid });
			for(int k = 0; k <= steps; k++)	// and on the lower end
			{
				const float t = -out + pi * k / steps;
				pts.push_back(GuiPoint{ endX + half * cosf(t), bottom + half * sinf(t) });
			}
			pts.push_back(GuiPoint{ tipX - miter, mid });
			if(dir < 0)
				for(GuiPoint& p : pts)
					p.x = width - p.x;

			mesh = GuiMesh(feather);
			mesh.addPolygon(pts, GuiFill::solid(MenuRGBA(0, 0, 0)));
			meshFeather = feather;
		}

		int dir;
		float meshFeather;
		GuiMesh mesh;
		std::vector<MeshVertex> scratch;
};

class PlayersView : public GuiPopover
{
	public:
		PlayersView(const PlayersSetup& setup, const std::vector<PlayerController>& list, ControllerStatus& s, int lastMoved) :
			GuiPopover(GuiPopover::Anchor(), GuiPopover::Insets(8, 8, 16)),
			status(s), iconCharging(controller_charging_black_png), last(lastMoved), actionChosen(false), moveChannel(-1), moveDir(0), done(nullptr)
		{
			const int screenW = platform->getVideo()->getScreenWidth();
			const int places = setup.places;
			const int panelW = std::min(screenW - 20, std::max(places * kColW + 2 * kPad, 440));
			const int noticeH = setup.notice ? kNoticeH + 6 : 0;
			std::vector<const PlayerController *> spares;
			for(const PlayerController& c : list)
				if(playerMapping[c.channel] >= places)
					spares.push_back(&c);
			const int benchH = spares.empty() ? 0 : kBenchH;
			const int panelH = kHeadH + noticeH + kColH + 2 * kPad + benchH;
			const MenuPalette& pal = MenuPaletteCurrent();

			GuiLayout& content = ui.column().size(panelW, panelH).align(LAYOUT_ALIGN::CENTRE);

			GuiShape& band = ui.make<GuiShape>(panelW, kHeadH);
			band.setShape(SHAPE::RECTANGLE);
			band.setCorners(GuiCorners(16.0f, 16.0f, 0.0f, 0.0f));
			band.setPaint(GuiPaint().gradient(pal.chromeLight, pal.chromeDark));
			GuiCard& head = ui.card().selectable(false).style(GuiShapeStyle()).size(panelW, kHeadH);
			head.add(band);
			GuiLabel& title = ui.label("Players").fontSize(24);
			title.setColor(MenuRGBA(255, 255, 255));
			GuiLayout& bar = ui.row().size(panelW, kHeadH).pad(20, 0).align(LAYOUT_ALIGN::CENTRE);
			// centred on the capital, not on the descender of the "y": the gap moves it down by half
			GuiLayout& heading = ui.column();
			heading.addGap(4).add(title);
			bar.add(heading);
			bar.addSpace();
			done = &button("Done", 120, [this]{ dismiss(); });
			bar.add(*done);
			head.add(bar);
			content.add(head);

			if(setup.notice)
			{
				const int buttonW = setup.action ? 150 : 0;
				std::vector<std::string> lines;
				MenuPopover_Wrap(lines, Tr(setup.notice), MenuPopover_HintChars(panelW - buttonW - 48));
				GuiLayout& text = ui.column().gap(2);
				for(size_t i = 0; i < lines.size() && i < 3; i++)
					text.add(ui.label(lines[i].c_str()).fontSize(UI_FONT_SMALL));
				GuiLayout& line = ui.row().size(panelW, kNoticeH).pad(20, 0).align(LAYOUT_ALIGN::CENTRE);
				line.add(text);
				line.addSpace();
				if(setup.action)
					line.add(button(setup.action, buttonW, [this]{ actionChosen = true; }));
				content.addGap(6).add(line);
			}

			static const char * const names[] = { "Player 1", "Player 2", "Player 3", "Player 4" };
			GuiLayout& cols = ui.row().size(places * kColW, kColH);
			for(int p = 0; p < places; p++)
			{
				GuiCard& col = ui.card().selectable(false).style(GuiShapeStyle()).size(kColW, kColH);
				const PlayerController * pc = nullptr;
				for(const PlayerController& c : list)
					if(playerMapping[c.channel] == p)
						pc = &c;

				if(pc)
				{
					GuiShape& tint = ui.make<GuiShape>(kColW, kColH);
					tint.setShape(SHAPE::RECTANGLE);
					tint.setCorners(GuiCorners(10.0f));
					col.add(tint);
					tiles.push_back({ &tint, pc->channel, p, pc->pressed });
				}

				GuiLayout& top = ui.column().size(kColW, 34).gap(3).align(LAYOUT_ALIGN::CENTRE);
				top.add(ui.label(names[p]).fontSize(17));
				GuiShape& underline = ui.make<GuiShape>(28, 4);
				underline.setShape(SHAPE::RECTANGLE);
				underline.setCorners(GuiCorners(2.0f));
				underline.setPaint(GuiPaint().color(PlayerColor(p)));
				top.add(underline);
				col.add(top, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::START));

				GuiLayout& body = ui.column().size(kColW, 98).gap(9).align(LAYOUT_ALIGN::CENTRE);
				if(!pc)
				{
					GuiShape& ring = ui.make<GuiShape>(12, 12);
					ring.setShape(SHAPE::ELLIPSE);
					ring.setPaint(GuiPaint().stroke(1.5f, pal.outlineStrong));
					body.addGap(34).add(ring);
				}
				else
				{
					GuiCard& icon = ui.card().selectable(false).style(GuiShapeStyle()).size(64, 42);
					if(pc->icon)
						icon.add(ui.make<GuiImage>(pc->icon), GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
					body.add(icon);

					body.add(battery(*pc));
					body.add(lights(pc->channel, PlayerColor(p)));
				}
				col.add(body, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::END));

				for(int dir = -1; pc && dir <= 1; dir += 2)
				{
					if(status.stepTarget(pc->channel, dir) < 0)
						continue;
					GuiCard& arrow = ui.card().selectable(false).style(GuiShapeStyle()).size(36, 100);
					arrow.add(ui.make<Chevron>(dir), GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
					col.add(arrow, GuiItem().at(dir < 0 ? LAYOUT_ALIGN::START : LAYOUT_ALIGN::END, LAYOUT_ALIGN::CENTRE));
					arrows.push_back({ &arrow, pc->channel, dir });
				}
				cols.add(col);
			}
			content.addGap(kPad).add(cols);

			if(benchH)
			{
				GuiShape& fill = ui.make<GuiShape>(panelW, kBenchH);
				fill.setShape(SHAPE::RECTANGLE);
				fill.setCorners(GuiCorners(0.0f, 0.0f, 16.0f, 16.0f));
				fill.setPaint(GuiPaint().color(MenuRGBA(242, 242, 242)));
				GuiShape& rule = ui.make<GuiShape>(panelW, 1);
				rule.setPaint(GuiPaint().color(pal.outline));
				GuiCard& bench = ui.card().selectable(false).style(GuiShapeStyle()).pad(0, 0).size(panelW, kBenchH);
				bench.add(fill);
				bench.add(rule, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::START));

				GuiLayout& row = ui.row().size(panelW, kBenchH).pad(20, 0).gap(8).align(LAYOUT_ALIGN::CENTRE);
				row.add(ui.label("Not playing").fontSize(UI_FONT_SMALL).muted());
				row.addSpace();
				for(const PlayerController * pc : spares)
					row.add(spare(*pc));
				bench.add(row, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
				content.addGap(kPad).add(bench);
			}

			GuiCard& panel = ui.card().selectable(false).style(MenuPopoverStyle()).corners(GuiCorners(16.0f)).pad(0, 0).size(panelW, panelH);
			panel.add(content);
			setPanel(panel, pal.surfaceRaised);
			refresh();
		}

		void update(InputController * c) override
		{
			GuiPopover::update(c);
			if(!c || getState() == STATE::DISABLED)
				return;

			const InputPadData& pad = c->getPadData();
			const int chan = c->getChannel();
			const int step = c->right() ? 1 : c->left() ? -1 : 0;
			if(step && chan >= 0 && chan < PlayerSeats::COUNT)
			{
				// left and right move the controller that pressed them. The GamePad never moves: it
				// moves the one controller there is to move
				moveChannel = chan;
				moveDir = step;
			}
			if(pad.validPointer && MenuPrimaryTrigger()->isClicked(c))
				for(const Arrow& a : arrows)
					if(a.box->isInside(pad.cursor_x, pad.cursor_y))
					{
						moveChannel = a.channel;
						moveDir = a.dir;
					}
		}

		//!Once a frame, after the screen has updated. True if a controller changed player
		bool refresh()
		{
			// tinted: the controller with a button down, or the one that moved last
			for(const Tile& t : tiles)
				t.back->setPaint(GuiPaint().color(t.player < 0 ? MenuRGBA(0, 0, 0, t.pressed || t.channel == last ? 16 : 0) : PlayerColor(t.player, t.pressed || t.channel == last ? 28 : 0)));
			const int to = moveChannel < 0 ? -1 : status.stepTarget(moveChannel, moveDir);
			if(to >= 0)
				{
				PlayerSeats::Move(moveChannel, to);
				last = moveChannel;
			}
			moveChannel = -1;
			return to >= 0;
		}

		int lastMoved() const { return last; }
		bool choseAction() const { return actionChosen; }
		void selectDone() { done->select(); }

	private:
		struct Tile { GuiShape * back; int channel; int player; bool pressed; };
		struct Arrow { GuiCard * box; int channel; int dir; };

		//!The battery: an empty casing with a bolt while charging, nothing at all without one
		GuiCard& battery(const PlayerController& pc)
		{
			GuiCard& power = ui.card().selectable(false).style(GuiShapeStyle()).size(BatteryGlyph::BODY_W + BatteryGlyph::NUB_W, 14);
			if(pc.charging || pc.segs >= 0)
			{
				BatteryGlyph& glyph = ui.make<BatteryGlyph>();
				glyph.set(pc.charging ? 0 : pc.segs, (!pc.charging && pc.segs <= 1) ? MenuRGBA(217, 138, 0) : MenuRGBA(0, 0, 0));
				power.add(glyph, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
				if(pc.charging)
					power.add(ui.make<GuiImage>(&iconCharging), GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
			}
			return power;
		}

		//!What tells two alike apart: the lights on the controller itself, or on Linux its number
		GuiElement& lights(int channel, PixelColor lit)
		{
#ifdef __linux__
			(void)lit;
			return ui.label(std::to_string(channel + 1).c_str()).fontSize(UI_FONT_SMALL).muted();
#else
			GuiLayout& row = ui.row().gap(6);
			for(int l = 0; l < PlayerSeats::COUNT; l++)
			{
				GuiShape& dot = ui.make<GuiShape>(6, 6);
				dot.setShape(SHAPE::ELLIPSE);
				dot.setPaint(GuiPaint().color(l == channel ? lit : MenuPaletteCurrent().outline));
				row.add(dot);
			}
			return row;
#endif
		}

		//!A controller without a place: its icon over its channel. Left, or a click, joins it
		GuiCard& spare(const PlayerController& pc)
		{
			// the highlight is as far from the icon and lights at the sides as above and below
			GuiImage * image = pc.icon ? &ui.make<GuiImage>(pc.icon) : nullptr;
			const int iconW = image ? image->getWidth() : 0, iconH = image ? image->getHeight() : 40;
			const int contentH = iconH + kSpareGap + kLightsH;
			const int w = std::max(iconW, kLightsW) + kSpareH - contentH, h = kSpareH;

			GuiCard& box = ui.card().selectable(false).style(GuiShapeStyle()).size(w, h);
			GuiShape& tint = ui.make<GuiShape>(w, h);
			tint.setShape(SHAPE::RECTANGLE);
			tint.setCorners(GuiCorners(10.0f));
			box.add(tint);
			tiles.push_back({ &tint, pc.channel, -1, pc.pressed });

			GuiLayout& column = ui.column().size(w, contentH).gap(kSpareGap).align(LAYOUT_ALIGN::CENTRE);
			GuiCard& icon = ui.card().selectable(false).style(GuiShapeStyle()).size(w, iconH);
			if(image)
				icon.add(*image, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
			column.add(icon);
			GuiCard& mark = ui.card().selectable(false).style(GuiShapeStyle()).pad(0, 0).size(w, kLightsH);
			mark.add(lights(pc.channel, MenuRGBA(85, 85, 85)), GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
			column.add(mark);
			box.add(column, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));
			if(status.stepTarget(pc.channel, -1) >= 0)
				arrows.push_back({ &box, pc.channel, -1 });
			return box;
		}

		GuiCard& button(const char * text, int w, std::function<void()> fn)
		{
			GuiCard& card = ui.card();
			card.size(w, 38).style(MenuChipStyle()).corners(GuiCorners(19.0f));
			card.add(ui.label(text).fontSize(17));
			card.onClick(fn);
			return card;
		}

		ControllerStatus& status;
		std::vector<Tile> tiles;
		std::vector<Arrow> arrows;
		GuiImageData iconCharging;
		int last;
		bool actionChosen;
		int moveChannel, moveDir;
		GuiCard * done;
};

//!Changes whenever the rows would
std::string Signature(const std::vector<PlayerController>& list)
{
	std::string s;
	for(size_t i = 0; i < list.size(); i++)
		s += std::to_string(list[i].channel) + list[i].name + std::to_string(list[i].segs) + std::to_string(list[i].charging) + std::to_string(list[i].pressed) + ";";
	return s;
}

}

bool RunPlayersPanel(const PlayersSetup& setup, ControllerStatus& status)
{
	MenuPageDisabled pageDisabled;
	int last = -1;
	while(true)
	{
		status.update();
		const std::vector<PlayerController> list = status.roster();
		const std::string signature = Signature(list);

		PlayersView view(setup, list, status, last);
		MenuScreenWindow screen(view);
		if(!MenuUpdateGui())
			return false;
		MenuMainWindow().changeFocus(&screen.window());
		view.selectDone();

		while(true)
		{
			if(!MenuUpdateGui())
				return false;	// the app is exiting
			const bool moved = view.refresh();
			last = view.lastMoved();
			status.update();
			if(moved)
				break;	// build the cards again
			if(view.choseAction())
				return true;
			if(view.isDismissed())
				return false;
			if(Signature(status.roster()) != signature)
				break;	// a controller came or went: build the rows again
		}
	}
}

#endif
