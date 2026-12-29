/****************************************************************************
 * Snes9x GX
 * Daryl Borth 2026
 * mappingui.cpp
 *
 * See mappingui.h.
 ***************************************************************************/

#include <string>
#include <vector>
#include <algorithm>
#include <string.h>

#include "libgui/Gui.h"
#include "drivers/InputController.h"
#include "mappingui.h"
#include "menuart.h"
#include "filelist.h"
#include "mappingmodel.h"
#include "mappingchooser.h"
#include "controllerorder.h"
#include "controllerview.h"
#include "menupopover.h"
#include "menustyle.h"
#include "menu.h"
#include "input.h"
#include "button_mapping.h"
#include "snes9xgx.h"

namespace {

// What is being mapped. Coming from Game Settings starts from the device the game is set to and the controller in
// use; coming back from General Mappings keeps what was picked.
int mapSnesCtrl = CTRL_PAD;
int mapHardware = -1;
bool keepSelection = false;

const int kBaseSideW = 172;			// a column of rows beside the drawing, on a 640 wide screen
const int kRowGap = 1;
const int kCardPad = 8;

const InputPadData * PadData()
{
	return controller[0] ? &controller[0]->getPadData() : nullptr;
}

bool Contains(const std::vector<int>& v, int x)
{
	return std::find(v.begin(), v.end(), x) != v.end();
}

// The hardware that can be mapped for an emulated device: as the old hardware screen offered it. The pad
// can be any controller (a USB or GamePad one only while it is connected); the other devices point, so
// only the GameCube pad and the Wiimote.
std::vector<int> HardwareList(int ctrl)
{
	(void)ctrl;	// only the pad has more than the GameCube pad and Wiimote (and on GameCube, only the GameCube pad)
	std::vector<int> v;
#ifdef __SWITCH__
	// Only the Switch's own controllers (a mouse needs none)
	v.push_back(INPUT_HW_SWITCH_PRO);
	v.push_back(INPUT_HW_SWITCH_JOYCONS);
	v.push_back(INPUT_HW_SWITCH_JOYCON_L);
	v.push_back(INPUT_HW_SWITCH_JOYCON_R);
	return v;
#endif
#ifdef __linux__
	// Only gamepads: the keyboard and mouse keep their default mapping
	v.push_back(INPUT_HW_GAMEPAD);
	return v;
#endif
#ifndef __WIIU__
	v.push_back(INPUT_HW_GAMECUBE);
#endif
#ifndef HW_DOL
	v.push_back(INPUT_HW_WIIMOTE);
	if(ctrl == CTRL_PAD)
	{
		v.push_back(INPUT_HW_NUNCHUK);
		v.push_back(INPUT_HW_CLASSIC);
		v.push_back(INPUT_HW_WUPC);
		const InputPadData * pad = PadData();
		static const int optional[] = { INPUT_HW_DRC, INPUT_HW_DS4, INPUT_HW_XBOX360, INPUT_HW_GENERIC_USB };
		for(size_t i = 0; i < sizeof(optional) / sizeof(optional[0]); i++)
			if(pad && pad->hw_connected[optional[i]])
				v.push_back(optional[i]);
	}
#endif
	return v;
}

// The device the game is set to, as one of the four this screen lists (the two- and four-player settings and the
// mouse in port 2 or both ports use the same buttons as the single ones)
int KindForSetting(int setting)
{
	switch(setting)
	{
		case CTRL_SCOPE: return CTRL_SCOPE;
		case CTRL_JUST: return CTRL_JUST;
		case CTRL_MOUSE:
		case CTRL_MOUSE_PORT2:
		case CTRL_MOUSE_BOTH_PORTS: return CTRL_MOUSE;
		default: return CTRL_PAD;
	}
}

// The hardware that opened the screen (the controller whose A pressed Button Mappings), or -1 when not known
int openedHardware = -1;

// The controller being used on a channel: the one that is pressing buttons. A Wiimote's own buttons are shared by what is
// plugged into it, so with a Nunchuk, Classic Controller or Pro Controller on it that is the one (see controllerorder.h).
// -1 when nothing on the channel is pressing anything.
int HardwareInUse(int channel)
{
	if(channel < 0 || channel >= 4 || !controller[channel])
		channel = 0;
	if(!controller[channel])
		return -1;
	const InputPadData& pad = controller[channel]->getPadData();
#ifdef __SWITCH__
	static const int pressing[] = { INPUT_HW_SWITCH_PRO, INPUT_HW_SWITCH_JOYCONS, INPUT_HW_SWITCH_JOYCON_L, INPUT_HW_SWITCH_JOYCON_R };
#elif defined(__linux__)
	static const int pressing[] = { INPUT_HW_GAMEPAD, INPUT_HW_KEYBOARD };
#else
	static const int pressing[] = { INPUT_HW_DS4, INPUT_HW_XBOX360, INPUT_HW_GENERIC_USB, INPUT_HW_DRC, INPUT_HW_WUPC, INPUT_HW_CLASSIC, INPUT_HW_GAMECUBE, INPUT_HW_WIIMOTE };
#endif
	for(size_t i = 0; i < sizeof(pressing) / sizeof(pressing[0]); i++)
	{
		const int hw = pressing[i];
		if(!pad.hw_connected[hw] || (pad.hw_buttons_d[hw] | pad.hw_buttons_h[hw] | pad.hw_buttons_r[hw]) == 0)
			continue;
		if(hw == INPUT_HW_WIIMOTE)
		{
			const int console = ControllerOrder::ConsoleHardware(pad);
			return console == INPUT_HW_MAX ? hw : console;
		}
		return hw;
	}
	return -1;
}

// The hardware to start on: the controller that opened the screen; failing that, the controller in use on channel 0,
// chosen the way the controller strip chooses its icon (see controllerorder.h)
int DefaultHardware(const std::vector<int>& list)
{
	if(openedHardware >= 0 && Contains(list, openedHardware))
		return openedHardware;
	const InputPadData * pad = PadData();
	if(pad)
	{
		const int hw = ControllerOrder::InUse(*pad);
		if(Contains(list, hw))
			return hw;
		// not one this device can use (a USB or Classic controller pointing the Super Scope): the Wiimote it rides on
		if(Contains(list, INPUT_HW_WIIMOTE) && pad->hw_connected[INPUT_HW_WIIMOTE])
			return INPUT_HW_WIIMOTE;
	}
	return list[0];
}

void ResolveHardware()
{
	const std::vector<int> list = HardwareList(mapSnesCtrl);
	if(mapHardware < 0 || !Contains(list, mapHardware))
		mapHardware = DefaultHardware(list);
}

GLYPH GlyphFor(MAP_ICON icon, const char *& letter)
{
	letter = "";
	switch(icon)
	{
		case MAP_ICON::A: letter = "A"; return GLYPH::BUTTON;
		case MAP_ICON::B: letter = "B"; return GLYPH::BUTTON;
		case MAP_ICON::X: letter = "X"; return GLYPH::BUTTON;
		case MAP_ICON::Y: letter = "Y"; return GLYPH::BUTTON;
		case MAP_ICON::L: letter = "L"; return GLYPH::BUMPER;
		case MAP_ICON::R: letter = "R"; return GLYPH::BUMPER;
		case MAP_ICON::START: return GLYPH::PLUS;
		case MAP_ICON::SELECT: return GLYPH::MINUS;
		case MAP_ICON::UP: return GLYPH::UP;
		case MAP_ICON::DOWN: return GLYPH::DOWN;
		case MAP_ICON::LEFT: return GLYPH::LEFT;
		case MAP_ICON::RIGHT: return GLYPH::RIGHT;
		case MAP_ICON::NONE: break;
	}
	return GLYPH::BUTTON;
}

// The row of a device that has this btnmap index
const MapRow * FindRow(int ctrl, int index)
{
	const MapProfile& p = MappingProfile(ctrl);
	for(int side = 0; side < 2; side++)
	{
		const std::vector<MapGroup>& groups = side ? p.right : p.left;
		for(size_t g = 0; g < groups.size(); g++)
			for(size_t i = 0; i < groups[g].rows.size(); i++)
				if(groups[g].rows[i].index == index)
					return &groups[g].rows[i];
	}
	return nullptr;
}

// What a row uses by default. Defaults are only set by ResetControls (all of a controller's rows at once, and for the
// Wii U Pro controller and the GamePad together), so this has it set them and puts everything back.
uint32_t DefaultButton(int ctrl, int hw, int index)
{
	static uint32_t saved[CTRL_BTN_MAPPINGS][INPUT_HW_MAX][MAXJP];
	memcpy(saved, btnmap, sizeof(saved));
	ResetControls(ctrl, hw);
	const uint32_t value = btnmap[ctrl][hw][index];
	memcpy(btnmap, saved, sizeof(saved));
	return value;
}

// What a row says it is mapped to
const char * ValueText(int ctrl, int hw, int index)
{
	const char * name = MappingButtonName(hw, btnmap[ctrl][hw][index]);
	return name ? name : Tr("None");
}

} // namespace

/****************************************************************************
 * The screen
 ***************************************************************************/

namespace {

class MappingView : public GuiOverlay
{
	public:
		enum class Pick { NONE, EMULATING, USING };

		MappingView(int ctrl, int hw);

		MenuCompactButton& backButton() { return *backBtn; }
		GuiTextButton& resetButton() { return *resetBtn; }
		MenuCompactButton& generalButton() { return *generalBtn; }
		//!Whether a row was clicked since the last call; `index` is its btnmap index
		bool takeRow(int& index)
		{
			if(!rowRequested)
				return false;
			rowRequested = false;
			index = requestedRow;
			return true;
		}
		Pick takePick() { const Pick p = pickRequest; pickRequest = Pick::NONE; return p; }
		GuiPopover::Anchor anchorFor(Pick which) { return GuiPopover::Anchor(which == Pick::EMULATING ? *emulatingChip : *usingChip); }
		GuiPopover::Anchor anchorForRow(int index);
		void selectRow(int index);
		void selectChip(Pick which) { (which == Pick::EMULATING ? emulatingChip : usingChip)->select(); }

	private:
		GuiCard& bindingRow(const MapRow& r, bool onLeft, int width);

		UiScope ui;
		int snes;
		int hardware;
		ControllerView * view;
		std::string status;
		std::vector<std::pair<int, GuiCard*>> rows;		// btnmap index, row
		std::vector<bool> rowOnLeft;
		MenuCompactButton * backBtn;
		GuiTextButton * resetBtn;
		MenuCompactButton * generalBtn;
		GuiCard * emulatingChip;
		GuiCard * usingChip;
		bool rowRequested;
		int requestedRow;
		Pick pickRequest;
};

GuiCard& MappingView::bindingRow(const MapRow& r, bool onLeft, int width)
{
	const int padX = 8;
	const int ctrl = snes;
	const int hw = hardware;
	const int index = r.index;
	const char * name = r.name;

	GuiLabel& value = ui.label().fontSize(UI_FONT_SMALL + 1).nudgeY(2).accent().bind([ctrl, hw, index](UiText& t){ t.set(ValueText(ctrl, hw, index)); });
	GuiLabel& label = ui.label(Tr(name)).fontSize(UI_FONT_SMALL + 2).nudgeY(2);

	GuiLayout& content = ui.row().size(width - 2 * padX, 0).gap(6).align(LAYOUT_ALIGN::CENTRE);
	if(r.icon != MAP_ICON::NONE)
	{
		const char * letter;
		const GLYPH kind = GlyphFor(r.icon, letter);
		content.add(ui.glyph(kind, letter));
	}
	// long names are cut rather than spilling into the value
	label.setMaxWidth(width - 2 * padX - (r.icon != MAP_ICON::NONE ? 30 : 0) - 60);
	value.setMaxWidth(60);
	content.add(label).addSpace().add(value);

	GuiCard& row = ui.card();
	row.size(width, 0).style(MenuRowHighlightStyle()).pad(padX, 4).corners(GuiCorners(9.0f));
	row.onFocus([this, name]{ status = TrFormat("A changes what %s does", Tr(name)); });
	row.onClick([this, index]{ requestedRow = index; rowRequested = true; });
	row.add(content);
	rows.push_back(std::make_pair(index, &row));
	rowOnLeft.push_back(onLeft);
	return row;
}

MappingView::MappingView(int ctrl, int hw) :
	snes(ctrl), hardware(hw), view(nullptr), status("Move over a button to see what it uses"),
	backBtn(nullptr), resetBtn(nullptr), generalBtn(nullptr), emulatingChip(nullptr), usingChip(nullptr),
	rowRequested(false), requestedRow(0), pickRequest(Pick::NONE)
{
	const int sw = platform->getVideo()->getScreenWidth();
	const int sh = platform->getVideo()->getScreenHeight();
	const int margin = MENU_PAGE_MARGIN;
	setFixedSize(sw, sh);
	// a wider screen gives the card all it adds: a third to each column of rows, the rest to the drawing
	const int kBodyW = sw - 2 * margin;
	const int kContentW = kBodyW - 2 * kCardPad;
	const int kSideW = kBaseSideW + MenuExtraWidth() / 3;

	GuiTrigger& cancel = ui.own<GuiTrigger>();
	cancel.setSecondaryTrigger();

	// ---- header: the page name with the hint under it, and the two chips
	GuiLabel& title = ui.label(Tr("Button Mappings")).fontSize(UI_FONT_TITLE - 2).textColor(MenuChromeText());
	// a long translation is set smaller rather than run under the chips
	const int titleW = 176 + MenuExtraWidth() / 2;
	for(int px = UI_FONT_TITLE - 3; px >= 18 && title.getTextWidth() > titleW; px--)
		title.fontSize(px);
	GuiLabel& hint = ui.label().fontSize(UI_FONT_SMALL + 2).textColor(MenuChromeTextMuted()).bind([this](UiText& t){ t.set(status.c_str()); });
	hint.setMaxWidth(176 + MenuExtraWidth() / 2);
	hint.setScroll(SCROLL::HORIZONTAL);
	GuiLayout& titleBlock = ui.column().gap(4).size(176 + MenuExtraWidth() / 2, 0).add(title).add(hint);

	const int s = snes;
	const int h = hardware;
	GuiCard& emulating = MenuPopover_Chip(ui, MenuPageBtnW(150), "EMULATING", [s](UiText& t){ t.set(Tr(ctrlName[s])); });
	emulating.onClick([this]{ pickRequest = Pick::EMULATING; });
	emulating.onFocus([this]{ status = "A chooses the device being emulated"; });
	emulatingChip = &emulating;

	GuiCard& usingChipCard = MenuPopover_Chip(ui, MenuPageBtnW(196), "USING", [h](UiText& t){ t.set(Tr(ctrlrName[h])); });
	usingChipCard.onClick([this]{ pickRequest = Pick::USING; });
	usingChipCard.onFocus([this]{ status = "A chooses the controller to map"; });
	usingChip = &usingChipCard;

	GuiLayout& header = ui.row().size(sw, MENU_BAR_TOP_H).pad(margin, 0).gap(14).align(LAYOUT_ALIGN::CENTRE)
		.add(titleBlock).addSpace().add(emulating).add(usingChipCard);

	// ---- body: one card with the rows either side of the drawing
	const MapProfile& profile = MappingProfile(snes);
	const bool sideways = EmuSettings.wiimoteOrientation == WIIMOTE_ORIENTATION_HORIZONTAL;
	const ControllerLayout& layout = MappingLayout(hardware, sideways);
	const int bodyH = sh - MENU_BAR_TOP_H - MENU_BAR_BOTTOM_H - 8;
	const int stageH = bodyH - 2 * kCardPad;
	const int drawW = kContentW - 2 * kSideW - 2 * 6;
	const float scale = MappingScale(layout, (float)drawW, (float)stageH - 24.0f);
	view = &ui.make<ControllerView>(layout, scale);
	// no text on the drawing: the rows name each control
	view->setLabelFilter([](int){ return false; });
	// lit while held, so pressing a button on the controller shows which control it is
	view->setLit([hw](int id){
		const InputPadData * pad = PadData();
		if(!pad || id <= 0)
			return false;
		uint32_t mask = (uint32_t)id;
		// a single Joy-Con's stick lights when pushed, being its D-pad
		if(id == INPUT_THUMB_L && (hw == INPUT_HW_SWITCH_JOYCON_L || hw == INPUT_HW_SWITCH_JOYCON_R))
			mask |= INPUT_BTN_UP | INPUT_BTN_DOWN | INPUT_BTN_LEFT | INPUT_BTN_RIGHT;
		return (pad->hw_buttons_h[hw] & mask) != 0;
	});

	const auto column = [this, kSideW](const std::vector<MapGroup>& groups, bool onLeft) -> GuiLayout& {
		GuiLayout& col = ui.column().gap(kRowGap).align(onLeft ? LAYOUT_ALIGN::END : LAYOUT_ALIGN::START);
		for(size_t g = 0; g < groups.size(); g++)
		{
			GuiLayout& heading = ui.row().size(kSideW, 0).pad(8, 5, 0, 1)
				.add(ui.label(Tr(groups[g].title)).fontSize(UI_FONT_SMALL - 2).muted());
			col.add(heading);
			for(size_t i = 0; i < groups[g].rows.size(); i++)
				col.add(bindingRow(groups[g].rows[i], onLeft, kSideW));
		}
		return col;
	};
	GuiLayout& left = column(profile.left, true);
	GuiLayout& right = column(profile.right, false);

	// the drawing marks the control the selected row is mapped to, with a line to it
	const int ctrlNow = snes;
	ui.bind([this, ctrlNow, h, &layout]{
		GuiCard * selected = nullptr;
		bool onLeft = true;
		int index = 0;
		for(size_t i = 0; i < rows.size(); i++)
			if(rows[i].second->isSelected())
			{
				selected = rows[i].second;
				index = rows[i].first;
				onLeft = rowOnLeft[i];
			}
		if(!selected)
		{
			if(!view->getHighlight().empty())
			{
				view->setHighlight(0);
				view->setLeader(false);
			}
			return;
		}
		const int id = MappingSpotFor(layout, btnmap[ctrlNow][h][index]);
		view->setHighlight(id);
		const float midY = (float)(selected->getTop() + selected->getHeight() / 2);
		const float edgeX = (float)(onLeft ? selected->getLeft() + selected->getWidth() : selected->getLeft());
		view->setLeader(id != 0, edgeX, midY);
	});

	GuiLayout& stage = ui.row().size(kContentW, stageH).gap(6).align(LAYOUT_ALIGN::CENTRE).justifyContent(LAYOUT_JUSTIFY::CENTRE)
		.add(left).add(*view).add(right);

	GuiTextButton& reset = ui.button(Tr("Reset")).size(48, 22).fitText(48, 9, 150).fontSize(UI_FONT_SMALL - 1).style(MenuKeycapStyle())
		.rounded(8.0f).litTextColor(MenuPaletteCurrent().text)
		.onFocus([this]{ status = "A puts these buttons back to their defaults"; });
	resetBtn = &reset;
	GuiLayout& content = ui.overlay().size(kContentW, stageH);
	content.add(reset, GuiItem().at(LAYOUT_ALIGN::END, LAYOUT_ALIGN::START));
	content.add(stage, GuiItem().at(LAYOUT_ALIGN::START, LAYOUT_ALIGN::END));
	GuiCard& panel = ui.card().selectable(false).style(MenuPageCardStyle()).pad(kCardPad, kCardPad).size(kBodyW, 0);
	panel.add(content);
	GuiLayout& body = ui.column().size(sw, sh).pad(margin, MENU_BAR_TOP_H + 4, margin, MENU_BAR_BOTTOM_H + 4)
		.align(LAYOUT_ALIGN::CENTRE).justifyContent(LAYOUT_JUSTIFY::CENTRE);
	body.add(panel);

	// ---- footer: Back and the General Mappings page at the left (the logo is at the right)
	GuiImageData& iconBack = ui.own<GuiImageData>(icon_back_png);
	MenuCompactButton& back = ui.make<MenuCompactButton>("Go Back", &iconBack, ALIGN_H::LEFT, ALIGN_V::TOP, 0, 0, &cancel);
	backBtn = &back;
	GuiImageData& iconGeneral = ui.own<GuiImageData>(icon_mappings_general_png);
	MenuCompactButton& general = ui.make<MenuCompactButton>("General Mappings", &iconGeneral, ALIGN_H::LEFT, ALIGN_V::TOP, 0, 0);
	ui.bind([this, &general]{
		if(general.getState() == STATE::SELECTED)
			status = "Turbo mode, the menu toggle and ABXY on the right stick";
	});
	generalBtn = &general;
	GuiLayout& footer = ui.row().size(sw, MENU_BAR_BOTTOM_H).pad(margin, 0).gap(14).align(LAYOUT_ALIGN::CENTRE)
		.add(back).add(general);

	add(body, GuiItem().at(LAYOUT_ALIGN::START, LAYOUT_ALIGN::START));
	add(header, GuiItem().at(LAYOUT_ALIGN::START, LAYOUT_ALIGN::START));
	add(footer, GuiItem().at(LAYOUT_ALIGN::START, LAYOUT_ALIGN::END));
	setAlignment(ALIGN_H::LEFT, ALIGN_V::TOP);
	setPosition(0, 0);

	ui.attachTo(*this);
	// taking the focus steps the selection down from what is selected; starting at the chip lands on a row
	emulating.select();
}

GuiPopover::Anchor MappingView::anchorForRow(int index)
{
	// the panel lines up with the side margin of the column the row is in, so it leaves the other side of the screen clear
	for(size_t i = 0; i < rows.size(); i++)
		if(rows[i].first == index)
			return GuiPopover::Anchor(*rows[i].second, rowOnLeft[i] ? GuiPopover::Anchor::LEFT_MARGIN : GuiPopover::Anchor::RIGHT_MARGIN);
	return GuiPopover::Anchor();
}

void MappingView::selectRow(int index)
{
	for(size_t i = 0; i < rows.size(); i++)
		if(rows[i].first == index)
		{
			rows[i].second->select();
			return;
		}
}

// ---- the pickers

std::vector<PickerItem> EmulatingItems()
{
	static const int kinds[] = { CTRL_PAD, CTRL_SCOPE, CTRL_MOUSE, CTRL_JUST };
	std::vector<PickerItem> items;
	for(size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		PickerItem it;
		it.name = Tr(ctrlName[kinds[i]]);
		it.current = kinds[i] == mapSnesCtrl;
		items.push_back(it);
	}
	return items;
}

std::vector<PickerItem> HardwareItems(const std::vector<int>& list)
{
	std::vector<PickerItem> items;
	for(size_t i = 0; i < list.size(); i++)
	{
		PickerItem it;
		it.name = Tr(ctrlrName[list[i]]);
		it.current = list[i] == mapHardware;
		items.push_back(it);
	}
	return items;
}

} // namespace

void MappingScreenOpenedBy(int channel)
{
	openedHardware = HardwareInUse(channel);
}

int MappingScreen()
{
	if(!keepSelection)
	{
		mapSnesCtrl = KindForSetting(EmuSettings.controller);
		mapHardware = -1;
	}
	keepSelection = false;
	ResolveHardware();
	openedHardware = -1;

	while(true)
	{
		MappingView view(mapSnesCtrl, mapHardware);
		MenuScreenWindow screen(view);
		bool rebuild = false;

		while(!rebuild)
		{
			if(!MenuUpdateGui())
				return MENU_EXIT;

			if(view.backButton().getState() == STATE::CLICKED)
				return MENU_GAME;

			if(view.generalButton().getState() == STATE::CLICKED)
			{
				keepSelection = true;
				return MENU_GAMESETTINGS_MAPPINGS_GENERAL;
			}

			if(view.resetButton().getState() == STATE::CLICKED)
			{
				view.resetButton().resetState();
				if(MenuConfirm("Reset Mappings", "Are you sure that you want to reset your mappings?", "Yes", "No"))
					ResetControls(mapSnesCtrl, mapHardware);
			}

			int row;
			if(view.takeRow(row))
			{
				// a popover beside the row, over this screen, which stays drawn (dimmed) where it is
				const GuiPopover::Anchor anchor = view.anchorForRow(row);
				const MapRow * mapRow = FindRow(mapSnesCtrl, row);
				uint32_t pressed = 0;
				bool chosen;
				{
					MenuPageDisabled pageDisabled;
					chosen = MappingChoose(mapRow ? mapRow->name : "", mapHardware, btnmap[mapSnesCtrl][mapHardware][row],
						DefaultButton(mapSnesCtrl, mapHardware, row), anchor, pressed);
				}
				if(chosen)
					btnmap[mapSnesCtrl][mapHardware][row] = pressed;
				MenuMainWindow().changeFocus(&screen.window());
				screen.window().resetState();
				view.selectRow(row);
			}

			const MappingView::Pick pick = view.takePick();
			if(pick != MappingView::Pick::NONE)
			{
				// a popover over this screen, which stays drawn (dimmed) where it is
				const GuiPopover::Anchor anchor = view.anchorFor(pick);
				int chosen = -1;
				std::vector<int> list;
				{
					MenuPageDisabled pageDisabled;
					if(pick == MappingView::Pick::EMULATING)
						chosen = MenuPopover_Pick(Tr("Which device is being emulated?"), EmulatingItems(), anchor);
					else
					{
						list = HardwareList(mapSnesCtrl);
						chosen = MenuPopover_Pick(Tr("Which controller is being mapped?"), HardwareItems(list), anchor);
					}
				}
				MenuMainWindow().changeFocus(&screen.window());
				screen.window().resetState();

				if(chosen >= 0)
				{
					if(pick == MappingView::Pick::EMULATING)
					{
						static const int kinds[] = { CTRL_PAD, CTRL_SCOPE, CTRL_MOUSE, CTRL_JUST };
						mapSnesCtrl = kinds[chosen];
						ResolveHardware();
					}
					else if((size_t)chosen < list.size())
						mapHardware = list[(size_t)chosen];
					rebuild = true;
				}
				else
					view.selectChip(pick);
			}
		}
	}
}
