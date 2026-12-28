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

const int kPad = 16;
const int kHeadH = 30;
const int kNoticeH = 50;
const int kTitleH = 26;
const int kTileH = 108;
const int kGap = 10;

class PlayersView : public GuiPopover
{
	public:
		PlayersView(const PlayersSetup& setup, const std::vector<PlayerController>& list, ControllerStatus& s) :
			GuiPopover(GuiPopover::Anchor(), GuiPopover::Insets(8, 8, 16)),
			status(s), actionChosen(false), moveChannel(-1), moveDir(0), done(nullptr)
		{
			const int screenW = platform->getVideo()->getScreenWidth();
			const int places = setup.places;
			const int cardW = places > 2 ? 136 : 170;
			const int cardsW = places * cardW + (places - 1) * kGap;
			const int innerW = std::max(cardsW, 440 - 2 * kPad);
			const int panelW = std::min(screenW - 20, innerW + 2 * kPad);
			const int noticeH = setup.notice ? kNoticeH + 6 : 0;
			const int cardH = kTitleH + kTileH + 16;
			const int panelH = 2 * kPad + kHeadH + 8 + noticeH + cardH + 8 + 20 + 8 + 38;

			GuiLayout& content = ui.column().size(innerW, panelH - 2 * kPad);
			GuiLayout& head = ui.row().size(innerW, kHeadH).align(LAYOUT_ALIGN::CENTRE);
			head.add(ui.label("Players").fontSize(24));
			head.addSpace();
			content.add(head).addGap(8);

			if(setup.notice)
			{
				const int buttonW = setup.action ? 150 : 0;
				std::vector<std::string> lines;
				MenuPopover_Wrap(lines, Tr(setup.notice), MenuPopover_HintChars(innerW - buttonW - 24));
				GuiLayout& text = ui.column().gap(2);
				for(size_t i = 0; i < lines.size() && i < 3; i++)
					text.add(ui.label(lines[i].c_str()).fontSize(UI_FONT_SMALL));
				GuiLayout& line = ui.row().size(innerW, kNoticeH).pad(8, 0).align(LAYOUT_ALIGN::CENTRE);
				line.add(text);
				line.addSpace();
				if(setup.action)
					line.add(button(setup.action, buttonW, [this]{ actionChosen = true; }));
				content.add(line).addGap(6);
			}

			static const char * const names[] = { "Player 1", "Player 2", "Player 3", "Player 4" };
			GuiLayout& cards = ui.row().size(innerW, cardH).gap(kGap);
			if(innerW > cardsW)
				cards.addSpace();
			for(int p = 0; p < places; p++)
			{
				GuiCard& card = ui.card().selectable(false).style(MenuChipStyle()).corners(GuiCorners(12.0f)).pad(8, 8).size(cardW, cardH);
				GuiLayout& column = ui.column().size(cardW - 16, cardH - 16).align(LAYOUT_ALIGN::CENTRE);
				column.add(ui.label(names[p]).fontSize(17));

				for(const PlayerController& pc : list)
				{
					if(playerMapping[pc.channel] != p)
						continue;
					Tile tile;
					tile.channel = pc.channel;
					tile.pressed = pc.pressed;
					tile.back = &ui.make<GuiShape>(cardW - 16, kTileH);
					tile.back->setCorners(GuiCorners(10.0f));
					tile.back->setShape(SHAPE::RECTANGLE);
					GuiCard& box = ui.card().selectable(false).style(GuiShapeStyle()).size(cardW - 16, kTileH);
					box.add(*tile.back);

					GuiLayout& about = ui.column().gap(3).align(LAYOUT_ALIGN::CENTRE);
					if(pc.icon)
						about.add(ui.make<GuiImage>(pc.icon));
					GuiLabel& name = ui.label(pc.name.c_str()).fontSize(15);
					name.setMaxWidth(cardW - 22);
					name.setColor(MenuRGBA(255, 255, 255));
					about.add(name);
					if(!pc.detail.empty())
					{
						GuiLabel& detail = ui.label(pc.detail.c_str()).fontSize(UI_FONT_SMALL - 2);
						detail.setColor(MenuRGBA(255, 255, 255));
						about.add(detail);
					}
#ifndef __linux__
					// the lights on the controller itself
					GuiLayout& lights = ui.row().gap(5);
					for(int l = 0; l < PlayerSeats::COUNT; l++)
					{
						GuiShape& dot = ui.make<GuiShape>(7, 7);
						dot.setShape(SHAPE::ELLIPSE);
						dot.setPaint(GuiPaint().color(MenuRGBA(255, 255, 255, l == pc.channel ? 255 : 80)));
						lights.add(dot);
					}
					about.add(lights);
#endif
					box.add(about, GuiItem().at(LAYOUT_ALIGN::CENTRE, LAYOUT_ALIGN::CENTRE));

					for(int dir = -1; dir <= 1; dir += 2)
					{
						if(status.stepTarget(pc.channel, dir) < 0)
							continue;
						GuiShape& tri = ui.make<GuiShape>(10, 18);
						tri.setShape(dir < 0 ? SHAPE::TRIANGLE_LEFT : SHAPE::TRIANGLE_RIGHT);
						tri.setPaint(GuiPaint().color(MenuRGBA(255, 255, 255)));
						GuiCard& arrow = ui.card().selectable(false).style(GuiShapeStyle()).size(28, 44);
						arrow.add(tri);
						box.add(arrow, GuiItem().at(dir < 0 ? LAYOUT_ALIGN::START : LAYOUT_ALIGN::END, LAYOUT_ALIGN::START));
						arrows.push_back({ &arrow, pc.channel, dir });
					}
					column.add(box);
					tiles.push_back(tile);
				}
				card.add(column);
				cards.add(card);
			}
			content.add(cards).addGap(8);

			GuiLayout& help = ui.row().size(innerW, 20).align(LAYOUT_ALIGN::CENTRE);
			help.addSpace();
			help.add(ui.label("Press left or right to change player.").fontSize(UI_FONT_SMALL).muted());
			help.addSpace();
			content.add(help).addGap(8);

			GuiLayout& foot = ui.row().size(innerW, 38).align(LAYOUT_ALIGN::CENTRE);
			foot.addSpace();
			done = &button("Done", 120, [this]{ dismiss(); });
			foot.add(*done);
			content.add(foot);

			GuiCard& panel = ui.card().selectable(false).style(MenuPopoverStyle()).corners(GuiCorners(16.0f)).pad(kPad, kPad).size(panelW, panelH);
			panel.add(content);
			setPanel(panel, MenuPaletteCurrent().surfaceRaised);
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
			const MenuPalette& pal = MenuPaletteCurrent();
			for(const Tile& t : tiles)
				t.back->setPaint(GuiPaint().color(t.pressed ? pal.accent : pal.accentDark));
			const int to = moveChannel < 0 ? -1 : status.stepTarget(moveChannel, moveDir);
			if(to >= 0)
				PlayerSeats::Move(moveChannel, to);
			moveChannel = -1;
			return to >= 0;
		}

		bool choseAction() const { return actionChosen; }
		void selectDone() { done->select(); }

	private:
		struct Tile { int channel; bool pressed; GuiShape * back; };
		struct Arrow { GuiCard * box; int channel; int dir; };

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
		bool actionChosen;
		int moveChannel, moveDir;
		GuiCard * done;
};

//!Changes whenever the rows would
std::string Signature(const std::vector<PlayerController>& list)
{
	std::string s;
	for(size_t i = 0; i < list.size(); i++)
		s += std::to_string(list[i].channel) + list[i].name + list[i].detail + std::to_string(list[i].pressed) + ";";
	return s;
}

}

bool RunPlayersPanel(const PlayersSetup& setup, ControllerStatus& status)
{
	MenuPageDisabled pageDisabled;
	while(true)
	{
		status.update();
		const std::vector<PlayerController> list = status.roster();
		const std::string signature = Signature(list);

		PlayersView view(setup, list, status);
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
