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

const int kPad = 14;
const int kHeadH = 28;
const int kColumnsH = 22;
const int kRowH = 44;
const int kRowGap = 4;
const int kNoticeH = 50;
const int kFootH = 36;
const int kNameW = 200;
const int kIconW = 48;
const int kFlashFrames = 30;

class PlayersView : public GuiPopover
{
	public:
		PlayersView(const PlayersSetup& s, const std::vector<PlayerController>& list) :
			GuiPopover(GuiPopover::Anchor(), GuiPopover::Insets(8, 8, 16)),
			setup(s), controllers(list), actionChosen(false), keepRow(-1)
		{
			for(int i = 0; i < PlayerSeats::COUNT; i++)
				flash[i] = 0;

			const int screenW = platform->getVideo()->getScreenWidth();
			const int panelW = std::min(screenW - 40, 660);
			const int innerW = panelW - 2 * kPad;
			const int columns = setup.places + 1;	// and "Not playing"
			const int cellW = std::min(110, (innerW - 16 - kIconW - kNameW) / columns);
			const int nameW = innerW - 16 - kIconW - cellW * columns;
			const int rows = (int)controllers.size();
			const int noticeH = setup.notice ? kNoticeH + 6 : 0;
			const int panelH = 2 * kPad + kHeadH + 6 + noticeH + kColumnsH + rows * (kRowH + kRowGap) + 8 + kFootH;

			GuiLayout& content = ui.column().size(innerW, panelH - 2 * kPad);

			GuiLayout& head = ui.row().size(innerW, kHeadH).align(LAYOUT_ALIGN::CENTRE);
			head.add(ui.label("Players").fontSize(22));
			head.addSpace();
			head.add(ui.label(setup.places == 1 ? "1 player" : setup.places == 2 ? "Up to 2 players" : "Up to 4 players")
				.fontSize(UI_FONT_SMALL).muted());
			content.add(head).addGap(6);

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

			GuiLayout& names = ui.row().size(innerW, kColumnsH).pad(8, 0).align(LAYOUT_ALIGN::CENTRE);
			names.add(ui.row().size(kIconW + nameW, kColumnsH));
			static const char * const places[] = { "Player 1", "Player 2", "Player 3", "Player 4" };
			for(int c = 0; c < columns; c++)
			{
				const char * title = c == setup.places ? "Not playing" : (setup.places == 1 ? "Playing" : places[c]);
				GuiLabel& l = ui.label(title).fontSize(UI_FONT_SMALL).muted();
				l.setMaxWidth(cellW - 4);
				names.add(ui.row().size(cellW, kColumnsH).align(LAYOUT_ALIGN::CENTRE).add(l));
			}
			content.add(names);

			for(int r = 0; r < rows; r++)
			{
				const PlayerController& pc = controllers[r];
				Row row;
				row.channel = pc.channel;

				// the icons are white, for the footer: they sit on a colored tile here
				row.tile = &ui.make<GuiShape>(40, 32);
				row.tile->setShape(SHAPE::RECTANGLE);
				GuiCard& icon = ui.card().selectable(false).style(GuiShapeStyle()).size(kIconW, kRowH);
				icon.add(*row.tile);
				if(pc.icon)
					icon.add(ui.make<GuiImage>(pc.icon));

				GuiLayout& about = ui.column().gap(2);
				GuiLabel& name = ui.label(pc.name.c_str()).fontSize(16);
				name.setMaxWidth(nameW - 8);
				about.add(name);
				if(!pc.detail.empty())
					about.add(ui.label(pc.detail.c_str()).fontSize(UI_FONT_SMALL - 2).muted());
				GuiLayout& nameBox = ui.row().size(nameW, kRowH).align(LAYOUT_ALIGN::CENTRE);
				nameBox.add(about);

				GuiLayout& line = ui.row().size(innerW - 16, kRowH).align(LAYOUT_ALIGN::CENTRE);
				line.add(icon).add(nameBox);
				for(int c = 0; c < columns; c++)
				{
					Cell cell;
					cell.pill = &ui.make<GuiShape>(pillWidth(cellW), 26);
					cell.label = &ui.label(" ").fontSize(15);
					cell.box = &ui.card().selectable(false).style(GuiShapeStyle()).size(cellW, kRowH);
					cell.box->add(*cell.pill).add(*cell.label);
					// the arrows of the selected row: left and right move the controller
					cell.left = &ui.make<GuiShape>(7, 12);
					cell.left->setArrow(SHAPE::TRIANGLE_LEFT, MenuPaletteCurrent().accent, MenuPaletteCurrent().accent);
					cell.right = &ui.make<GuiShape>(7, 12);
					cell.right->setArrow(SHAPE::TRIANGLE_RIGHT, MenuPaletteCurrent().accent, MenuPaletteCurrent().accent);
					cell.box->add(*cell.left, GuiItem().at(LAYOUT_ALIGN::START, LAYOUT_ALIGN::CENTRE));
					cell.box->add(*cell.right, GuiItem().at(LAYOUT_ALIGN::END, LAYOUT_ALIGN::CENTRE));
					line.add(*cell.box);
					row.cells.push_back(cell);
				}

				row.card = &ui.card();
				row.card->size(innerW, kRowH).style(MenuRowHighlightStyle()).corners(GuiCorners(10.0f)).pad(8, 0);
				row.card->add(line);
				content.addGap(kRowGap).add(*row.card);
				entries.push_back(row);
			}

			GuiLayout& foot = ui.row().size(innerW, kFootH).gap(10).align(LAYOUT_ALIGN::CENTRE);
			GuiLabel& help = ui.label("Press a button on a controller to find its row.").fontSize(UI_FONT_SMALL - 2).muted();
			help.setMaxWidth(innerW - 240);
			foot.add(help);
			foot.addSpace();
			foot.add(button("Reset", 100, []{ PlayerSeats::Reset(); }));
			foot.add(button("Done", 100, [this]{ dismiss(); }));
			content.addGap(8).add(foot);

			GuiCard& panel = ui.card().selectable(false).style(MenuPopoverStyle()).corners(GuiCorners(14.0f)).pad(kPad, kPad).size(panelW, panelH);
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
			const uint32_t directions = INPUT_BTN_UP | INPUT_BTN_DOWN | INPUT_BTN_LEFT | INPUT_BTN_RIGHT;
			if(chan >= 0 && chan < PlayerSeats::COUNT && (pad.buttons_d & ~directions))
				flash[chan] = kFlashFrames;

			// left and right move the controller of the selected row
			const int step = c->right() ? 1 : c->left() ? -1 : 0;
			for(size_t r = 0; step != 0 && r < entries.size(); r++)
			{
				if(!entries[r].card->isSelected())
					continue;
				const int place = std::max(0, std::min(setup.places, column(entries[r].channel) + step));
				seat(entries[r].channel, place);
				keepRow = (int)r;
				break;
			}

			// a click or tap on a cell puts that row's controller there
			if(pad.validPointer && MenuPrimaryTrigger()->isClicked(c))
				for(size_t r = 0; r < entries.size(); r++)
					for(size_t col = 0; col < entries[r].cells.size(); col++)
						if(entries[r].cells[col].box->isInside(pad.cursor_x, pad.cursor_y))
							seat(entries[r].channel, (int)col);
		}

		//!Once a frame, after the screen has updated
		void refresh()
		{
			// The window also steps the selection on left and right, off the end of a row to the next one: put it back
			if(keepRow >= 0)
			{
				for(size_t r = 0; r < entries.size(); r++)
					entries[r].card->deselect();
				entries[(size_t)keepRow].card->select();
				keepRow = -1;
			}

			const MenuPalette& pal = MenuPaletteCurrent();
			for(size_t r = 0; r < entries.size(); r++)
			{
				Row& row = entries[r];
				const bool selected = row.card->isSelected();
				const int now = column(row.channel);
				row.tile->setPaint(GuiPaint().color(flash[row.channel] > 0 ? pal.accent : pal.accentDark));
				for(int col = 0; col < (int)row.cells.size(); col++)
				{
					Cell& cell = row.cells[(size_t)col];
					const bool here = col == now;
					const bool out = col == setup.places;
					cell.pill->setPaint(GuiPaint().color(!here ? MenuRGBA(0, 0, 0, 30) : out ? MenuRGBA(96, 96, 96) : pal.accent));
					cell.pill->setSize(here ? pillWidth(cell.box->getWidth()) : 8, here ? 26 : 8);
					cell.pill->setShape(here ? SHAPE::RECTANGLE : SHAPE::ELLIPSE);
					cell.pill->setCorners(GuiCorners(13.0f));
					cell.left->setVisible(here && selected && col > 0);
					cell.right->setVisible(here && selected && col < setup.places);
					static const char * const tags[] = { "P1", "P2", "P3", "P4" };
					std::string text;
					if(here)
					{
						text = out ? Tr("Off") : (setup.places == 1 ? Tr("On") : tags[col]);
					}
					cell.label->setRawText(text.c_str());
					cell.label->setColor(MenuRGBA(255, 255, 255));
				}
			}
			for(int i = 0; i < PlayerSeats::COUNT; i++)
				if(flash[i] > 0)
					flash[i]--;
		}

		bool choseAction() const { return actionChosen; }
		void selectFirst() { if(!entries.empty()) entries[0].card->select(); }

	private:
		struct Cell { GuiCard * box; GuiShape * pill; GuiLabel * label; GuiShape * left; GuiShape * right; };
		struct Row { int channel; GuiCard * card; GuiShape * tile; std::vector<Cell> cells; };

		static int pillWidth(int cellW) { return std::min(cellW - 20, 72); }

		//!The column a channel is in; the last is "Not playing"
		int column(int channel) const
		{
			const int p = playerMapping[channel];
			return (p >= 0 && p < setup.places) ? p : setup.places;
		}
		void seat(int channel, int col)
		{
			if(col != column(channel))
				PlayerSeats::Move(channel, col < setup.places ? col : -1);
		}
		GuiCard& button(const char * text, int w, std::function<void()> fn)
		{
			GuiCard& card = ui.card();
			card.size(w, 34).style(MenuChipStyle()).corners(GuiCorners(17.0f));
			card.add(ui.label(text).fontSize(17));
			card.onClick(fn);
			return card;
		}

		PlayersSetup setup;
		std::vector<PlayerController> controllers;
		std::vector<Row> entries;
		bool actionChosen;
		int keepRow;
		int flash[PlayerSeats::COUNT];
};

//!Changes whenever the rows would
std::string Signature(const std::vector<PlayerController>& list)
{
	std::string s;
	for(size_t i = 0; i < list.size(); i++)
		s += std::to_string(list[i].channel) + list[i].name + list[i].detail + ";";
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

		PlayersView view(setup, list);
		MenuScreenWindow screen(view);
		if(!MenuUpdateGui())
			return false;
		MenuMainWindow().changeFocus(&screen.window());
		view.selectFirst();

		while(true)
		{
			if(!MenuUpdateGui())
				return false;	// the app is exiting
			view.refresh();
			status.update();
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
