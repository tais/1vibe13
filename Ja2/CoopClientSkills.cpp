#include "CoopClientSkills.h"

#include "CoopClientBook.h"
#include "CoopClientSkillMenu.h"
#include "CoopClientWorldUse.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "Animation Data.h"
#include "DisplayCover.h"
#include "DropDown.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "MercTextBox.h"
#include "Soldier Find.h"
#include "TacticalActorSkills.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "WorldDat.h"
#include "english.h"
#include "himage.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "message.h"
#include "renderworld.h"
#include "soldier profile type.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "worlddef.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;
using namespace CoopClientSkills;

// Stock's words; the table's own header takes no more readers.
extern STR16 gzMercSkillTextNew[];
extern STR16 pTraitSkillsMenuStrings[];
extern STR16 pSkillMenuStrings[];
extern STR16 pEpcMenuStrings[];
extern STR16 szTurncoatText[];
extern STR16 szFortificationText[];
extern STR16 szTacticalCoverDialogString[];
extern STR16 szTacticalCoverDialogPrintString[];
extern STR16 gzDisplayCoverText[];
extern STR16 FaceDirs[8];
// Interface.cpp: the signs of what an enemy is, over their heads.
extern BOOLEAN gDisplayEnemyRoles;
// Stock's help text (sgp/mousesystem.cpp), for lines the engine does not own.
extern INT16 gsFastHelpDelay;
bool isTooltipScalingEnabled();
UINT16 GetScaledFontHeight();
INT16 GetWidthOfString(const STR16 text);
INT16 GetNumberOfLinesInHeight(const STR16 text);
void DisplayHelpTokenizedString(const STR16 text, INT16 x, INT16 y);

namespace
{
CoopClientSkillHands hands;
std::uint64_t world = 0;

void Tell(const wchar_t* text) noexcept
{
	if (hands.tell && text && *text) hands.tell(text);
}
// Stock's yellow line about a display, on this player's screen only.
void Line(const wchar_t* text) noexcept
{
	if (text && *text)
		(void)GetFullEngineCoopClientRuntime().addLocalMessage(FullEngineCoopClientLocalLine(text, FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
}

std::int32_t EventX(const InputAtom& event) noexcept { return static_cast<std::int32_t>(_EvMouseX(&event)); }
std::int32_t EventY(const InputAtom& event) noexcept { return static_cast<std::int32_t>(_EvMouseY(&event)); }

bool GroundAt(std::int32_t x, std::int32_t y, FullEngineCoopClientPresentationClick& click) noexcept
{
	return ResolveFullEngineCoopClientPresentationClick(x, y, click) &&
		click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid;
}

// One order goes at a time: the next one waits for the line, but not for long.
struct
{
	bool set = false;
	std::uint16_t kind = 0;
	CoopBookWriter order;
	std::uint64_t since = 0;
} waiting;
constexpr std::uint64_t OrderWaits = 3000;
constexpr const wchar_t* NotNow = L"That is not possible right now.";

void Order(std::uint16_t kind, const CoopBookWriter& order)
{
	// The one that waits keeps its place: neither of them is lost without a word.
	if (waiting.set) return Tell(NotNow);
	if (SendCoopClientBookOrder(kind, order)) return;
	waiting.set = true;
	waiting.kind = kind;
	waiting.order = order;
	waiting.since = FullEngineCoopClientMessageClock();
}
void ServeOrder()
{
	if (!waiting.set) return;
	// As for the use of the world (CoopClientWorldUse.cpp): one that got too old behind an open
	// page or in the paused game does not go out any more.
	const bool late = FullEngineCoopClientMessageClock() - waiting.since > OrderWaits;
	const bool sent = !late && SendCoopClientBookOrder(waiting.kind, waiting.order);
	if (!sent && !late) return;
	waiting.set = false;
	if (!sent) Tell(NotNow);
}

// ---- pictures ----

struct Picture
{
	std::string file;
	UINT32 object = 0;
	bool loaded = false;

	bool load(const char* name)
	{
		VOBJECT_DESC description{};
		description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		std::snprintf(description.ImageFile, sizeof(description.ImageFile), "%s", name);
		loaded = AddVideoObject(&description, &object) != FALSE;
		file = name;
		return loaded;
	}
	void release() noexcept
	{
		if (loaded) (void)DeleteVideoObjectFromIndex(object);
		loaded = false;
		file.clear();
	}
	void draw(std::uint16_t frame, std::int32_t x, std::int32_t y) const noexcept
	{
		HVOBJECT picture = nullptr;
		if (loaded && GetVideoObject(&picture, object) && picture && frame < picture->usNumberOfObjects)
			(void)BltVideoObject(FRAME_BUFFER, picture, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
};
Picture buttonPicture, arrowPicture, planPicture;

// Stock keeps these for as long as a box is up; here they are read once.
void LoadOnce(Picture& picture, const char* file)
{
	if (picture.file.empty()) (void)picture.load(file);
}

constexpr std::int32_t ButtonWidth = 61, ButtonHeight = 20, ButtonGap = 15; // MessageBoxScreen.cpp

void DrawButton(std::int32_t x, std::int32_t y, const wchar_t* text, bool pressed, UINT8 colour = FONT_MCOLOR_WHITE)
{
	LoadOnce(buttonPicture, "INTERFACE\\popupbuttons.sti");
	buttonPicture.draw(pressed ? 1 : 0, x, y);
	CHAR16 label[64] = {};
	for (std::size_t i = 0; text && text[i] && i + 1 < 64; ++i) label[i] = text[i];
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + ButtonWidth - 3, y + ButtonHeight - 2, FALSE);
	SetFont(FONT12ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(colour);
	SetFontShadow(DEFAULT_SHADOW);
	mprintf(x + 3 + (ButtonWidth - 6 - StringPixLength(label, FONT12ARIAL)) / 2 + pressed,
		y + 1 + (ButtonHeight - GetFontHeight(FONT12ARIAL)) / 2 + pressed, L"%ls", label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

// The frame and the text of DoMessageBox, in the middle of the screen.
struct Frame
{
	std::int32_t box = -1, x = 0, y = 0;
	UINT16 width = 0, height = 0;
	std::wstring text;

	void release() noexcept
	{
		if (box != -1) (void)RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box));
		box = -1;
	}
	bool draw(const std::wstring& words, UINT16 wide, UINT16 room, bool fixedWidth)
	{
		if (box != -1 && text != words) release();
		if (box == -1)
		{
			CHAR16 message[256] = {};
			std::copy_n(words.begin(), (std::min)(words.size(), std::size_t(255)), message);
			box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message, wide, 40, 10,
				static_cast<UINT16>(30 + room), &width, &height, fixedWidth ? TRUE : FALSE);
			if (box == -1) return false;
			text = words;
		}
		x = (static_cast<std::int32_t>(SCREEN_WIDTH) - width) / 2;
		y = (static_cast<std::int32_t>(SCREEN_HEIGHT) - height) / 2;
		// Another screen may have cleared the popup boxes: made again in the next frame.
		if (RenderMercPopUpBoxFromIndex(box, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER)) return true;
		box = -1;
		return false;
	}
};

// DropDownBase::Display and what it draws, on this file's own list.
void Border(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height)
{
	const PIXEL line = Get16BPPColor(FROMRGB(231, 199, 90)), shadow = Get16BPPColor(FROMRGB(33, 24, 8));
	const auto u = [](std::int32_t value) { return static_cast<UINT16>((std::max)(std::int32_t(0), value)); };
	const std::int32_t whole = width + Drop::Arrow;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x, y, x + whole, y + height, Get16BPPColor(FROMRGB(0, 0, 0)));
	Display2Line2ShadowHorizontal(u(x), u(y), u(x + whole - 1), line, shadow);
	Display2Line2ShadowVertical(u(x), u(y + 2), u(y + height - 1), line, shadow);
	Display2Line2ShadowVertical(u(x + width - 4), u(y + 2), u(y + height - 1), line, shadow);
	Display2Line2ShadowHorizontal(u(x), u(y + height - 4), u(x + whole - 1), line, shadow);
	Display2Line2ShadowVertical(u(x + whole - 4), u(y), u(y + height - 3), line, shadow);
}
void DropText(const std::wstring& text, std::int32_t x, std::int32_t y, bool chosen)
{
	CHAR16 line[64] = {};
	std::copy_n(text.begin(), (std::min)(text.size(), std::size_t(63)), line);
	if (chosen) SetFontShadow(NO_SHADOW);
	(void)DrawTextToScreen(line, static_cast<UINT16>(x), static_cast<UINT16>(y), 0, FONT12ARIAL,
		chosen ? FONT_BLACK : 145, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
	SetFontShadow(DEFAULT_SHADOW);
}
void DrawDrop(Drop& drop, std::int32_t x, std::int32_t y)
{
	if (!drop.count()) return;
	std::int32_t width = 0;
	for (const std::wstring& text : drop.lines())
	{
		CHAR16 line[64] = {};
		std::copy_n(text.begin(), (std::min)(text.size(), std::size_t(63)), line);
		width = (std::max)(width, static_cast<std::int32_t>(StringPixLength(line, FONT12ARIAL)));
	}
	const std::int32_t font = GetFontHeight(FONT12ARIAL);
	drop.place(x, y, width + 12, font);
	LoadOnce(arrowPicture, "LAPTOP\\GoldArrows.sti");
	const PIXEL marked = Get16BPPColor(FROMRGB(200, 169, 87));
	Border(x, y, drop.width(), Drop::Header);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 4, y + 4, x + drop.width() - 4, y + font + 8, marked);
	DropText(drop.lines()[static_cast<std::size_t>(drop.chosen())], x + 6, y + 7, true);
	arrowPicture.draw(drop.open() ? 1 : 0, x + drop.width(), y + 2);
	if (!drop.open()) return;
	const std::int32_t top = y + Drop::Header;
	Border(x, top - 4, drop.width(), drop.areaHeight() + 4);
	for (std::int32_t i = 0; i < drop.shown(); ++i)
	{
		const std::int32_t line = drop.first() + i, at = top + i * drop.step();
		if (line == drop.chosen())
			ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 4, (std::max)(at - 3, top), x + drop.width() - 4,
				(std::min)(at + font + 1, top + drop.areaHeight() - 4), marked);
		DropText(drop.lines()[static_cast<std::size_t>(line)], x + 6, at, line == drop.chosen());
	}
	arrowPicture.draw(0, x + drop.width(), y + drop.areaHeight() + 2);
	// The bar beside a list with more lines than it shows.
	const std::int32_t room = drop.areaHeight() - Drop::Header - 4;
	if (drop.count() <= Drop::Shown || room <= 0) return;
	const std::int32_t length = room * drop.shown() / drop.count();
	const std::int32_t from = (std::min)(top + room * drop.first() / drop.count(), top + room - length);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + drop.width(), from, x + drop.width() + Drop::Arrow - 5, from + length, marked);
}

// DisplayFastHelp, for a line of the menu the mouse rests on.
struct
{
	std::wstring text;
	std::int32_t x = 0, y = 0;
	std::uint64_t since = 0;
} help;
void DrawHelp(const wchar_t* text, std::int32_t lineX, std::int32_t lineY)
{
	if (!text || !*text || _LeftButtonDown)
	{
		help.text.clear();
		return;
	}
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (help.text != text || help.x != lineX || help.y != lineY)
	{
		help.text = text;
		help.x = lineX;
		help.y = lineY;
		help.since = now;
	}
	if (now - help.since < static_cast<std::uint64_t>((std::max)(gsFastHelpDelay, INT16(0)))) return;
	const float scale = isTooltipScalingEnabled() ? fTooltipScaleFactor : 1.0f;
	const std::int32_t width = GetWidthOfString(help.text.data()) + static_cast<std::int32_t>(10 * scale);
	const std::int32_t height = GetNumberOfLinesInHeight(help.text.data()) * (GetScaledFontHeight() + 1) + static_cast<std::int32_t>(8 * scale);
	const std::int32_t screenWidth = SCREEN_WIDTH, screenHeight = SCREEN_HEIGHT;
	std::int32_t x = (std::max)(0, lineX + 10), y = (std::max)(0, lineY - height);
	if (x + width >= screenWidth) x = (std::max)(0, screenWidth - width - 4);
	if (y + height >= screenHeight) y = (std::max)(0, screenHeight - height - 15);
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, screenWidth, screenHeight);
	RectangleDraw(TRUE, x + 1, y + 1, x + width - 1, y + height - 1, Get16BPPColor(FROMRGB(65, 57, 15)), buffer);
	RectangleDraw(TRUE, x, y, x + width - 2, y + height - 2, Get16BPPColor(FROMRGB(227, 198, 88)), buffer);
	UnLockVideoSurface(FRAME_BUFFER);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, screenWidth, screenHeight, FALSE);
	DisplayHelpTokenizedString(help.text.data(), static_cast<INT16>(x + 5 * scale), static_cast<INT16>(y + 5 * scale));
}

// ---- the skills menu ----

struct
{
	Menu menu;
	std::array<FullEngineCoopClientMapPopup, 5> popups;
	std::uint32_t wanted = 0; // the server has answered; its page comes with this number
	std::uint64_t wantedAt = 0;
	std::int32_t x = 0, y = 0;
	TacticalEntityId merc;
	bool recruits = false; // asked for the box about winning somebody over, not for the menu
} skills;

std::wstring StructureName(std::uint16_t line)
{
	if (line >= STRUCTURE_MOVEPOSSIBLE_MAX) return {};
	WCHAR name[32] = {};
	(void)MultiByteToWideChar(CP_UTF8, 0, gStructureMovePossible[line].szTileSetDisplayName, -1, name, 32);
	name[31] = 0;
	return name;
}

MenuWords StockWords()
{
	static std::array<const wchar_t*, NUM_WORLD_DIRECTIONS> directions;
	for (std::size_t i = 0; i < directions.size(); ++i) directions[i] = FaceDirs[gOneCDirection[i]];
	MenuWords words;
	words.lists = {gzMercSkillTextNew[RADIO_OPERATOR_NT], gzMercSkillTextNew[INTEL], gzMercSkillTextNew[DISGUISE],
		gzMercSkillTextNew[VARIOUSSKILLS], gzMercSkillTextNew[AUTOBANDAGESKILLS]};
	words.skills = pTraitSkillsMenuStrings;
	// SKILLMENU_MILITIA to SKILLMENU_CORPSES.
	words.militia = pSkillMenuStrings[0];
	words.otherSquads = pSkillMenuStrings[1];
	words.cancel = pSkillMenuStrings[2];
	words.someMilitia = pSkillMenuStrings[3];
	words.allMilitia = pSkillMenuStrings[4];
	words.corpse = pSkillMenuStrings[6];
	words.directions = directions.data();
	words.structure = &StructureName;
	return words;
}

void AskMenu(const CoopClientSkillView& view, std::int32_t tile, std::uint8_t level)
{
	CoopBookWriter order;
	WriteCoopSkillLook(order, {view.selected, tile, level});
	skills.recruits = false;
	Order(CoopSkillOrder::Look, order);
}

void OpenTurncoatBox();

void CloseMenu() noexcept
{
	skills.menu.close();
	skills.wanted = 0;
}

void OpenWantedMenu(const CoopClientSkillView& view)
{
	if (!skills.wanted) return;
	const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Skills, CoopSkillPage::Menu);
	CoopSkillMenu menu;
	if (!page || !ReadCoopSkillMenu(page->bytes, menu) || menu.number < skills.wanted)
	{
		if (FullEngineCoopClientMessageClock() - skills.wantedAt > OrderWaits) skills.wanted = 0;
		return;
	}
	const bool mine = menu.number == skills.wanted && menu.look.merc == view.selected && view.keys;
	skills.wanted = 0;
	if (!mine || TileIsOutOfBounds(menu.look.tile)) return;
	// TraitSelection::Setup: beside the tile, and always whole on the screen.
	INT16 x = 0, y = 0;
	GetGridNoScreenPos(menu.look.tile, menu.look.level, &x, &y);
	const std::int32_t width = SCREEN_WIDTH, height = SCREEN_HEIGHT;
	skills.x = (std::max)(std::int32_t(x), 0) + 30;
	skills.y = (std::max)(std::int32_t(y), 0);
	if (skills.x + 400 > width) skills.x = width - 400;
	if (skills.y + 130 > height) skills.y = height - 190;
	skills.merc = menu.look.merc;
	skills.menu.open(menu, StockWords());
	if (!skills.recruits) return;
	skills.recruits = false;
	OpenTurncoatBox();
	// Its page stays: the box takes the ways from there.
	skills.menu.close();
}

// ---- the coloured tiles ----

struct
{
	CoopDisplayOrder wanted, asked;
	std::uint64_t askedAt = 0;
	std::uint32_t held = 0; // the key that shows it for as long as it is down
	std::uint64_t changes = 0;
	CoopDisplayPage page;
	std::vector<CoopDisplayTile> placed;
	std::int32_t blastTile = -1;
	std::uint64_t next = 0;
	bool again = false;
} display;
constexpr std::uint64_t AskAgainAfter = 4000;
constexpr std::int32_t CoopClientBlastReach = 40; // no blast is wider than the screen

void Show(CoopDisplay what, const wchar_t* text = nullptr)
{
	display.wanted.display = what;
	display.held = 0;
	display.again = true;
	Line(text);
}

const wchar_t* TrapWords(CoopDisplay shown) noexcept
{
	// Stock has these in English only (ToggleTrapNetworkView).
	switch (shown)
	{
		case CoopDisplay::Detector: return L"Display enemy traps";
		case CoopDisplay::Network: return L"Display trap network";
		case CoopDisplay::Colouring: return L"Display trap network colouring";
		case CoopDisplay::NetA: return L"Display trap network A";
		case CoopDisplay::NetB: return L"Display trap network B";
		case CoopDisplay::NetC: return L"Display trap network C";
		case CoopDisplay::NetD: return L"Display trap network D";
		default: return L"Turning off trap display";
	}
}
// SwitchToHostileTrapsView has other words for it than the key that goes through them all.
constexpr const wchar_t* NearbyTraps = L"Display nearby traps";
// DC_MSG__COVER_DRAW_OFF and the two after it.
enum { CoverTextOff = 3, CoverTextMercView = 4, CoverTextEnemyView = 5 };

void ServeDisplayOrder(const CoopClientSkillView& view)
{
	if (display.held && !_KeyDown(display.held))
	{
		const bool traps = display.wanted.display == CoopDisplay::Detector || display.wanted.display == CoopDisplay::Network;
		Show(CoopDisplay::Off, traps ? TrapWords(CoopDisplay::Off) : gzDisplayCoverText[CoverTextOff]);
	}
	// Stock's displays are always about the selected merc.
	if (display.wanted.display == CoopDisplay::Off) display.wanted.merc = {};
	else if (view.selected.valid()) display.wanted.merc = view.selected;
	else return;
	display.wanted.aim = display.wanted.display == CoopDisplay::Shots ? (std::min)(view.aim, MaximumCoopDisplayAim) : std::uint8_t(0);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	const bool same = display.asked.display == display.wanted.display && display.asked.merc == display.wanted.merc &&
		display.asked.aim == display.wanted.aim;
	// A server that started again, or another sector, knows nothing of it any more.
	const bool lost = display.wanted.display != CoopDisplay::Off && !CoopClientBookPage(CoopBookChapter::Skills, CoopSkillPage::Display) &&
		now - display.askedAt > AskAgainAfter;
	if ((same && !lost) || waiting.set) return;
	CoopBookWriter order;
	WriteCoopDisplayOrder(order, display.wanted);
	if (!SendCoopClientBookOrder(CoopSkillOrder::Display, order)) return;
	display.asked = display.wanted;
	display.askedAt = now;
}

void ReadDisplayPage()
{
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Skills);
	if (changes == display.changes) return;
	display.changes = changes;
	display.page = {};
	const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Skills, CoopSkillPage::Display);
	if (page) (void)ReadCoopDisplayPage(page->bytes, display.page);
	display.again = true;
}

std::vector<CoopDisplayTile> MenuRings(const CoopClientSkillView& view)
{
	std::vector<CoopDisplayTile> tiles;
	const TacticalActorSnapshot* const merc = view.snapshot ? view.snapshot->find(skills.merc) : nullptr;
	const std::int32_t target = skills.menu.page().look.tile;
	if (!merc || TileIsOutOfBounds(merc->grid) || TileIsOutOfBounds(target)) return tiles;
	const std::int32_t range = skills.menu.showsSpotterRange() ? gGameExternalOptions.usSpotterRange : 0;
	const auto around = [&](std::int32_t centre, std::int32_t reach, auto&& ring) {
		const std::int32_t row = centre / WORLD_COLS, column = centre % WORLD_COLS;
		for (std::int32_t y = (std::max)(0, row - reach); y <= (std::min)(std::int32_t(WORLD_ROWS) - 1, row + reach); ++y)
			for (std::int32_t x = (std::max)(0, column - reach); x <= (std::min)(std::int32_t(WORLD_COLS) - 1, column + reach); ++x)
			{
				const std::int32_t tile = y * WORLD_COLS + x;
				if (TileIsOutOfBounds(tile)) continue;
				const Ring here = ring(PythSpacesAway(centre, tile));
				if (here != Ring::None) tiles.push_back({tile, std::uint8_t(here == Ring::First ? 5 : 2), IsTheRoofVisible(tile) != FALSE});
			}
	};
	if (range) around(merc->grid, range * 2 + 1, [&](std::int32_t away) { return RingAt(away, 0, range); });
	around(target, 1, [](std::int32_t away) { return RingAt(0, away, 0); });
	return tiles;
}

void Place(std::vector<CoopDisplayTile> tiles)
{
	if (tiles == display.placed) return;
	for (const CoopDisplayTile& tile : display.placed) TakeOverlayTile(tile.tile, tile.colour, tile.roof);
	for (const CoopDisplayTile& tile : tiles) PutOverlayTile(tile.tile, tile.colour, tile.roof);
	display.placed = std::move(tiles);
	SetRenderFlags(RENDER_FLAG_FULL);
}

// The blast at the mouse lies over the chances to hit, as in stock.
void PutBlastOn(std::vector<CoopDisplayTile>& tiles, const CoopClientSkillView& view)
{
	const std::int32_t centre = view.blastTile;
	const std::int32_t reach = static_cast<std::int32_t>((std::min)((std::max)(view.explosion, view.splinters), std::uint32_t(CoopClientBlastReach)));
	if (TileIsOutOfBounds(centre) || reach <= 0) return;
	const auto reached = [&](std::int32_t tile) { return BlastReaches(PythSpacesAway(centre, tile), view.explosion, view.splinters); };
	tiles.erase(std::remove_if(tiles.begin(), tiles.end(),
		[&](const CoopDisplayTile& tile) { return reached(tile.tile) != BlastReach::None; }), tiles.end());
	const std::int32_t row = centre / WORLD_COLS, column = centre % WORLD_COLS;
	for (std::int32_t y = (std::max)(0, row - reach); y <= (std::min)(std::int32_t(WORLD_ROWS) - 1, row + reach); ++y)
		for (std::int32_t x = (std::max)(0, column - reach); x <= (std::min)(std::int32_t(WORLD_COLS) - 1, column + reach); ++x)
		{
			const std::int32_t tile = y * WORLD_COLS + x;
			const BlastReach here = TileIsOutOfBounds(tile) ? BlastReach::None : reached(tile);
			if (here != BlastReach::None)
				tiles.push_back({tile, OverlayColour(here == BlastReach::Explosion ? NO_COVER : MIN_COVER), IsTheRoofVisible(tile) != FALSE});
		}
}

void PlaceDisplay(const CoopClientSkillView& view)
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (display.wanted.display == CoopDisplay::Shots && display.blastTile != view.blastTile) display.again = true;
	display.blastTile = view.blastTile;
	// The roofs come and go with the mercs under them and with the level in view.
	if (!display.again && now < display.next) return;
	display.again = false;
	display.next = now + 300;
	// After a broken line the same sector was read from the disk again, without them.
	if (std::none_of(display.placed.begin(), display.placed.end(),
		[](const CoopDisplayTile& tile) { return OverlayTileLies(tile.tile, tile.colour, tile.roof) != FALSE; }))
		display.placed.clear();
	if (skills.menu.up() && skills.menu.showsTarget()) return Place(MenuRings(view));
	std::vector<CoopDisplayTile> tiles;
	if (display.wanted.display != CoopDisplay::Off && display.page.shown.display == display.wanted.display &&
		display.page.shown.merc == display.wanted.merc)
		for (const CoopDisplayTile& tile : display.page.tiles)
			if (!TileIsOutOfBounds(tile.tile) && (IsTheRoofVisible(tile.tile) != FALSE) == tile.roof) tiles.push_back(tile);
	if (display.wanted.display == CoopDisplay::Shots) PutBlastOn(tiles, view);
	Place(std::move(tiles));
}

// ---- the boxes ----

enum class BoxKind : std::uint8_t { None, Cover, Plan, NoPlan, Turncoat };
struct
{
	BoxKind kind = BoxKind::None;
	Frame frame;
	std::int32_t pressed = -1; // the button held down
	Drop first, second;
	std::vector<std::int16_t> structures, pictures; // what the lines stand for
	std::vector<std::uint8_t> approaches;
	std::wstring text;
} box;

// The part of the plan the next Ctrl+A puts down.
std::int16_t planStructure = -1;
std::uint8_t planIndex = 0;

void CloseBox() noexcept
{
	box.kind = BoxKind::None;
	box.frame.release();
	box.pressed = -1;
	box.first.close();
	box.second.close();
	planPicture.release();
}

std::vector<std::wstring> Texts(const std::vector<std::pair<INT16, STR16>>& rows, std::vector<std::int16_t>& keys)
{
	std::vector<std::wstring> texts;
	keys.clear();
	for (const auto& row : rows)
	{
		keys.push_back(row.first);
		texts.emplace_back(row.second ? row.second : L"");
	}
	return texts;
}
std::int32_t PlaceOf(const std::vector<std::int16_t>& keys, std::int32_t key)
{
	const auto found = std::find(keys.begin(), keys.end(), static_cast<std::int16_t>(key));
	return found == keys.end() ? 0 : static_cast<std::int32_t>(found - keys.begin());
}
// The pictures of the structure that is chosen now (DropDownTemplate<DROPDOWNNR_MSGBOX_1>::SetRefresh).
void ListPlanPictures()
{
	planPicture.release();
	box.pictures.clear();
	if (box.structures.empty()) return box.second.set({}, 0);
	const std::int16_t structure = box.structures[static_cast<std::size_t>(box.first.chosen())];
	std::vector<std::wstring> lines = Texts(GetTileSetIndexVector(structure), box.pictures);
	box.second.set(std::move(lines), PlaceOf(box.pictures, planIndex));
	char file[96];
	std::snprintf(file, sizeof(file), "TILESETS\\%d\\%.20s", static_cast<int>(giCurrentTilesetID), gStructureConstruct[structure].szTileSetName);
	if (planPicture.load(file)) return;
	std::snprintf(file, sizeof(file), "TILESETS\\0\\%.20s", gStructureConstruct[structure].szTileSetName);
	(void)planPicture.load(file);
}

void OpenPlanBox()
{
	CloseBox();
	if (giCurrentTilesetID < 0 || giCurrentTilesetID >= MAX_TILESETS) return;
	std::vector<std::wstring> lines = Texts(GetCurrentSectorAllowedFortificationTileSetVector(giCurrentTilesetID), box.structures);
	box.first.set(std::move(lines), PlaceOf(box.structures, planStructure));
	ListPlanPictures();
	box.kind = box.structures.empty() || box.pictures.empty() ? BoxKind::NoPlan : BoxKind::Plan;
	box.text = FillOne(FillOne(szFortificationText[box.kind == BoxKind::Plan ? 5 : 4], std::to_wstring(int(giCurrentTilesetID))).c_str(),
		gTilesets[giCurrentTilesetID].zName);
}

// Stock's box to win an enemy over (HandleTurncoatAttempt): the ways, each with its chance.
void OpenTurncoatBox()
{
	CloseBox();
	std::vector<std::wstring> lines;
	box.approaches.clear();
	for (const CoopSkillApproach& way : skills.menu.page().approaches)
	{
		const std::wstring chance = std::to_wstring(unsigned(way.chance));
		lines.push_back(way.approach <= 2 ? FillOne(szTurncoatText[2 + way.approach], chance)
			: FillOne(FillOne(szTurncoatText[2 + way.approach], std::to_wstring(unsigned(way.price))).c_str(), chance));
		box.approaches.push_back(way.approach);
	}
	if (lines.empty()) return Tell(L"That is not possible.");
	box.first.set(std::move(lines), 0);
	box.text = szTurncoatText[7];
	box.kind = BoxKind::Turncoat;
}

void OpenCoverBox()
{
	CloseBox();
	box.text = szTacticalCoverDialogString[0];
	box.kind = BoxKind::Cover;
}

struct Spot { std::int32_t x = 0, y = 0; };
std::vector<Spot> ButtonSpots()
{
	std::vector<Spot> spots;
	const Frame& frame = box.frame;
	if (box.kind == BoxKind::None || frame.box == -1) return spots;
	if (box.kind == BoxKind::Cover)
	{
		for (std::int32_t button = 0; button < static_cast<std::int32_t>(CoverButtons); ++button)
			spots.push_back({frame.x + (frame.width - 4 * ButtonWidth) / 2 + (button % 4) * ButtonWidth,
				frame.y + frame.height - 2 * ButtonHeight - 100 + (button / 4 + 1) * (ButtonHeight + 5)});
		return spots;
	}
	const std::int32_t count = box.kind == BoxKind::Turncoat ? 2 : 1;
	for (std::int32_t button = 0; button < count; ++button)
		spots.push_back({frame.x + (frame.width - count * ButtonWidth - (count - 1) * ButtonGap) / 2 + button * (ButtonWidth + ButtonGap),
			frame.y + frame.height - ButtonHeight - 10});
	return spots;
}
std::int32_t ButtonAt(std::int32_t x, std::int32_t y)
{
	const std::vector<Spot> spots = ButtonSpots();
	for (std::size_t i = 0; i < spots.size(); ++i)
		if (x >= spots[i].x && x < spots[i].x + ButtonWidth && y >= spots[i].y && y < spots[i].y + ButtonHeight)
			return static_cast<std::int32_t>(i);
	return -1;
}

void PressCover(std::int32_t button)
{
	CloseBox();
	if (button == CoverButtonRoles) gDisplayEnemyRoles = !gDisplayEnemyRoles;
	else if (CoverButtonDisplay(button) != CoopDisplay::Count) Show(CoverButtonPressed(button, display.wanted.display));
	Line(szTacticalCoverDialogPrintString[button]);
}
void Press(std::int32_t button)
{
	const BoxKind kind = box.kind;
	if (kind == BoxKind::Cover) return PressCover(button);
	if (kind == BoxKind::Plan)
	{
		planStructure = box.structures[static_cast<std::size_t>(box.first.chosen())];
		// A structure this tileset has no picture of leaves the second list empty.
		if (!box.pictures.empty()) planIndex = static_cast<std::uint8_t>(box.pictures[static_cast<std::size_t>(box.second.chosen())]);
	}
	if (kind == BoxKind::Turncoat && button == 0)
	{
		CoopBookWriter order;
		WriteCoopSkillUse(order, skills.menu.recruit(box.approaches[static_cast<std::size_t>(box.first.chosen())]));
		Order(CoopSkillOrder::Use, order);
	}
	CloseBox();
}

void HoverBox()
{
	if (box.first.open() && box.first.hover(gusMouseXPos, gusMouseYPos) && box.kind == BoxKind::Plan) ListPlanPictures();
	if (box.second.open()) (void)box.second.hover(gusMouseXPos, gusMouseYPos);
}

void BoxInput(const InputAtom& event)
{
	if (event.usEvent == KEY_DOWN)
	{
		const UINT32 key = event.usParam;
		const bool ok = box.kind == BoxKind::Plan || box.kind == BoxKind::NoPlan;
		if (ok && (key == ESC || key == ENTER || key == 'o' || key == 'n')) Press(0);
		// Stock's box of two named buttons has no keys at all.
		else if (box.kind == BoxKind::Cover && (key == ESC || key == 'n')) CloseBox();
		return;
	}
	const std::int32_t x = EventX(event), y = EventY(event);
	if (event.usEvent == LEFT_BUTTON_DOWN)
	{
		box.pressed = box.first.open() || box.second.open() ? -1 : ButtonAt(x, y);
		return;
	}
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const std::int32_t pressed = box.pressed;
	box.pressed = -1;
	if (box.second.open())
	{
		(void)box.second.click(x, y);
		return;
	}
	const std::int32_t before = box.first.chosen();
	if (box.first.click(x, y))
	{
		if (box.kind == BoxKind::Plan && box.first.chosen() != before) ListPlanPictures();
		return;
	}
	if (box.second.click(x, y)) return;
	if (pressed >= 0 && ButtonAt(x, y) == pressed) Press(pressed);
}

void DrawBox()
{
	const bool cover = box.kind == BoxKind::Cover;
	const UINT16 room = cover ? 90 : box.kind == BoxKind::NoPlan ? 0 : 130;
	if (!box.frame.draw(box.text, cover ? 4 * ButtonWidth : 300, room, cover)) return;
	HoverBox();
	const std::int32_t x = box.frame.x, y = box.frame.y;
	const std::vector<Spot> spots = ButtonSpots();
	const std::int32_t under = box.first.open() || box.second.open() ? -1 : ButtonAt(gusMouseXPos, gusMouseYPos);
	for (std::int32_t i = 0; i < static_cast<std::int32_t>(spots.size()); ++i)
	{
		const wchar_t* text = hands.ok;
		UINT8 colour = FONT_MCOLOR_WHITE;
		if (cover)
		{
			text = szTacticalCoverDialogString[i + 1];
			const CoopDisplay shows = CoverButtonDisplay(i);
			const bool on = i == CoverButtonRoles ? gDisplayEnemyRoles != FALSE : shows == display.wanted.display;
			if (i == CoverButtonRoles || (shows != CoopDisplay::Off && shows != CoopDisplay::Count))
				colour = on ? FONT_MCOLOR_LTGREEN : FONT_LTRED;
		}
		else if (box.kind == BoxKind::Turncoat) text = i ? pEpcMenuStrings[4] : szTurncoatText[8];
		DrawButton(spots[static_cast<std::size_t>(i)].x, spots[static_cast<std::size_t>(i)].y, text,
			box.pressed == i && under == i && _LeftButtonDown, colour);
	}
	if (box.kind == BoxKind::Plan)
	{
		if (!box.pictures.empty())
			planPicture.draw(static_cast<std::uint16_t>(box.pictures[static_cast<std::size_t>(box.second.chosen())]), x + 70, y + 90);
		DrawDrop(box.second, x + 15, y + 66);
	}
	// An open list last: it lies over what is below it.
	if (box.kind == BoxKind::Plan || box.kind == BoxKind::Turncoat) DrawDrop(box.first, x + 15, y + 35);
	if (box.kind == BoxKind::Plan && box.second.open()) DrawDrop(box.second, x + 15, y + 66);
}

// ---- the menu's own mouse and picture ----

void Choose(std::int32_t line)
{
	switch (skills.menu.choose(line))
	{
		case Chosen::Use:
		{
			CoopBookWriter order;
			WriteCoopSkillUse(order, skills.menu.use());
			Order(CoopSkillOrder::Use, order);
			break;
		}
		case Chosen::Bandage:
			if (hands.bandage) hands.bandage();
			break;
		case Chosen::Recruit: OpenTurncoatBox(); break;
		case Chosen::Nothing:
		case Chosen::Opened:
		case Chosen::Closed: break;
	}
}

void MenuInput(const InputAtom& event)
{
	display.again = true;
	const std::size_t last = skills.menu.boxes().size() - 1;
	if (event.usEvent == KEY_DOWN && event.usParam == ESC) return skills.menu.closeLast();
	if (event.usEvent != LEFT_BUTTON_UP && event.usEvent != RIGHT_BUTTON_UP) return;
	if (last >= skills.popups.size()) return CloseMenu();
	const FullEngineCoopClientMapPopup& popup = skills.popups[last];
	const FullEngineCoopClientMapPopupDrawn& drawn = popup.drawn();
	const std::int32_t x = EventX(event), y = EventY(event);
	// A click of the frame that opened the box was meant for the one before it.
	if (!drawn.shown) return;
	// Stock's screen mask: a click beside the last box closes that one.
	if (x < drawn.x || x >= drawn.x + drawn.width || y < drawn.y || y >= drawn.y + drawn.height) return skills.menu.closeLast();
	if (event.usEvent == LEFT_BUTTON_UP) Choose(popup.lineAt(x, y));
}

bool DrawMenu()
{
	const std::vector<Box>& boxes = skills.menu.boxes();
	const bool up = !boxes.empty() && FullEngineCoopClientMapBoxesReady();
	const wchar_t* explained = nullptr;
	std::int32_t helpX = 0, helpY = 0, x = skills.x;
	for (std::size_t i = 0; i < skills.popups.size(); ++i)
	{
		FullEngineCoopClientMapPopup& popup = skills.popups[i];
		if (!up || i >= boxes.size())
		{
			popup.render(nullptr);
			continue;
		}
		std::vector<const wchar_t*> lines;
		for (const std::wstring& line : boxes[i].lines) lines.push_back(line.c_str());
		FullEngineCoopClientMapPopupView view;
		view.lines = lines.data();
		view.lineCount = lines.size();
		view.shaded = boxes[i].shaded;
		view.x = x;
		view.y = skills.y;
		const std::int32_t line = i + 1 == boxes.size() ? popup.lineAt(gusMouseXPos, gusMouseYPos) : -1;
		if (line >= 0 && line < static_cast<std::int32_t>(lines.size()) && !((view.shaded >> line) & 1u)) view.highlight = line;
		popup.render(&view);
		const FullEngineCoopClientMapPopupDrawn& drawn = popup.drawn();
		x = drawn.x + drawn.width;
		const CoopSkill skill = skills.menu.skillAt(i, line);
		if (skill == CoopSkill::Count) continue;
		explained = TacticalActorSkills::explanation(static_cast<std::int32_t>(skill), skills.menu.page().may(skill));
		helpX = drawn.x;
		helpY = drawn.lineTop + line * drawn.lineHeight;
	}
	DrawHelp(explained, helpX, helpY);
	return up;
}

// ---- keys ----

void AskMenuAtMouse(const CoopClientSkillView& view)
{
	FullEngineCoopClientPresentationClick ground;
	if (GroundAt(gusMouseXPos, gusMouseYPos, ground)) return AskMenu(view, ground.grid, ground.level ? 1 : 0);
	const TacticalActorSnapshot* const merc = view.snapshot->find(view.selected);
	if (merc) AskMenu(view, merc->grid, merc->level ? 1 : 0);
}

void SendPlan(const CoopClientSkillView& view, bool build)
{
	FullEngineCoopClientPresentationClick ground;
	if (!GroundAt(gusMouseXPos, gusMouseYPos, ground)) return;
	if (build && planStructure < 0) return Line(szFortificationText[0]);
	CoopPlanOrder plan;
	plan.merc = view.selected;
	plan.tile = ground.grid;
	plan.level = ground.level ? 1 : 0;
	plan.build = build;
	if (build)
	{
		plan.structure = static_cast<std::uint16_t>(planStructure);
		plan.index = planIndex;
	}
	CoopBookWriter order;
	WriteCoopPlanOrder(order, plan);
	Order(CoopSkillOrder::Plan, order);
}

void Toggle(CoopDisplay view, const wchar_t* on, const wchar_t* off)
{
	const bool shown = display.wanted.display == view;
	Show(shown ? CoopDisplay::Off : view, shown ? off : on);
}
void Hold(UINT32 key, CoopDisplay view, const wchar_t* text)
{
	if (display.held == key && display.wanted.display == view) return;
	Show(view, text);
	display.held = key;
}

bool Keys(const InputAtom& event, const CoopClientSkillView& view)
{
	const UINT32 key = event.usParam;
	const bool ctrl = (event.usKeyState & CTRL_DOWN) != 0, alt = (event.usKeyState & ALT_DOWN) != 0;
	if (key == DEL || key == END)
	{
		if (alt) Hold(key, key == DEL ? CoopDisplay::Detector : CoopDisplay::Network,
			key == DEL ? NearbyTraps : TrapWords(CoopDisplay::Network));
		else Hold(key, key == DEL ? CoopDisplay::EnemyView : CoopDisplay::MercView,
			gzDisplayCoverText[key == DEL ? CoverTextEnemyView : CoverTextMercView]);
		return true;
	}
	const KeyAct act = KeyMeans(key, ctrl, alt);
	const bool order = act == KeyAct::Menu || act == KeyAct::PlanBuild || act == KeyAct::PlanTearDown || act == KeyAct::Ahead;
	if (order && !view.mayAct)
	{
		Tell(NotNow);
		return true;
	}
	switch (act)
	{
		case KeyAct::Menu: AskMenuAtMouse(view); break;
		case KeyAct::PlanBox: OpenPlanBox(); break;
		case KeyAct::PlanBuild: SendPlan(view, true); break;
		case KeyAct::PlanTearDown: SendPlan(view, false); break;
		case KeyAct::CoverBox: OpenCoverBox(); break;
		case KeyAct::EnemyView:
			Toggle(CoopDisplay::EnemyView, gzDisplayCoverText[CoverTextEnemyView], gzDisplayCoverText[CoverTextOff]);
			break;
		case KeyAct::MercView:
			Toggle(CoopDisplay::MercView, gzDisplayCoverText[CoverTextMercView], gzDisplayCoverText[CoverTextOff]);
			break;
		case KeyAct::EnemyTraps: Toggle(CoopDisplay::Detector, NearbyTraps, TrapWords(CoopDisplay::Off)); break;
		case KeyAct::TrapNetwork:
		{
			const CoopDisplay next = NextTrapDisplay(display.wanted.display);
			Show(next, TrapWords(next));
			break;
		}
		case KeyAct::Ahead:
		{
			CoopBookWriter ahead;
			WriteCoopAheadOrder(ahead, view.selected);
			Order(CoopSkillOrder::Ahead, ahead);
			break;
		}
		case KeyAct::None: return false;
	}
	return true;
}

bool Input(const InputAtom& event, const CoopClientSkillView& view)
{
	// A key that comes up is everybody's: nothing begins with it.
	if (skills.menu.up() || box.kind != BoxKind::None)
	{
		if (event.usEvent == KEY_UP) return false;
		if (box.kind != BoxKind::None) BoxInput(event);
		else MenuInput(event);
		return true;
	}
	if (!view.keys || !view.snapshot || !view.selected.valid()) return false;
	if (event.usEvent == KEY_DOWN) return Keys(event, view);
	FullEngineCoopClientPresentationClick ground;
	if (event.usEvent != RIGHT_BUTTON_UP || (event.usKeyState & ALT_DOWN) == 0 || !view.mayAct ||
		!GroundAt(EventX(event), EventY(event), ground)) return false;
	AskMenu(view, ground.grid, ground.level ? 1 : 0);
	return true;
}

void Serve(const CoopClientSkillView* view)
{
	if (!view || view->world != world)
	{
		// The tiles went with the map they lay on.
		world = view ? view->world : 0;
		CloseMenu();
		CloseBox();
		display.placed.clear();
		display.page = {};
		display.asked = {};
		display.changes = 0;
		display.held = 0;
		display.again = true;
		waiting.set = false;
	}
	if (!view) return;
	ServeOrder();
	// Another question came up, or the merc of the menu is not the selected one any more.
	const bool about = skills.menu.up() || box.kind == BoxKind::Turncoat;
	if ((about && skills.merc != view->selected) || ((about || box.kind != BoxKind::None) && !view->keys))
	{
		CloseMenu();
		CloseBox();
		display.again = true;
	}
	OpenWantedMenu(*view);
	ReadDisplayPage();
	ServeDisplayOrder(*view);
	PlaceDisplay(*view);
}

bool drewOverWorld = false;
void Render()
{
	bool drawn = DrawMenu();
	if (box.kind != BoxKind::None)
	{
		DrawBox();
		drawn = true;
	}
	// What stood over the world last frame is painted over in the next one.
	if (drawn || drewOverWorld) SetRenderFlags(RENDER_FLAG_FULL);
	drewOverWorld = drawn;
}
}

void AttachCoopClientSkills(const CoopClientSkillHands& screen) noexcept { hands = screen; }

void ServeCoopClientSkills(const CoopClientSkillView* view) noexcept
{
	try { Serve(view); }
	catch (...) {}
}

bool HandleCoopClientSkillInput(const InputAtom& event, const CoopClientSkillView& view) noexcept
{
	try { return Input(event, view); }
	catch (...) { return false; }
}

bool GiveCoopClientRobot(const CoopClientSkillView& view, TacticalEntityId person, std::uint16_t pocket, std::uint16_t item) noexcept
{
	try
	{
		const TacticalActorSnapshot* const robot = view.snapshot && person.valid() && person != view.selected
			? view.snapshot->find(person) : nullptr;
		if (!robot || robot->presentation.bodyType != ROBOTNOWEAPON || robot->hostileToPlayerTeam) return false;
		if (!view.mayAct || !item || pocket > 0xFF)
		{
			Tell(NotNow);
			return true;
		}
		CoopRobotOrder give;
		give.merc = view.selected;
		give.robot = person;
		give.pocket = static_cast<std::uint8_t>(pocket);
		give.item = item;
		CoopBookWriter order;
		WriteCoopRobotOrder(order, give);
		Order(CoopSkillOrder::Robot, order);
		return true;
	}
	catch (...) { return false; }
}

void AskCoopClientRecruit(TacticalEntityId merc, std::int32_t tile, std::uint8_t level) noexcept
{
	try
	{
		CoopBookWriter order;
		WriteCoopSkillLook(order, {merc, tile, level});
		skills.recruits = true;
		Order(CoopSkillOrder::Look, order);
	}
	catch (...) {}
}

void RenderCoopClientSkills() noexcept
{
	try { Render(); }
	catch (...) {}
}

void CloseCoopClientSkillBoxes() noexcept
{
	CloseCoopClientWorldUseBox();
	if (!skills.menu.up() && !skills.wanted && box.kind == BoxKind::None) return;
	CloseMenu();
	CloseBox();
	display.again = true;
}

bool CoopClientSkillBoxUp() noexcept { return skills.menu.up() || box.kind != BoxKind::None || CoopClientWorldUseBoxUp(); }

bool TakeCoopClientSkillAnswer(const CoopBookAnswer& answer)
{
	const bool applied = answer.outcome == CoopBookOutcome::Applied;
	if (answer.kind == CoopSkillOrder::Look)
	{
		if (!applied) return false;
		skills.wanted = answer.detail;
		skills.wantedAt = FullEngineCoopClientMessageClock();
		return true;
	}
	if (answer.kind == CoopSkillOrder::Display)
	{
		if (applied) return true;
		if (answer.outcome == CoopBookOutcome::Lost)
		{
			// Asked for again as soon as the line is back.
			display.asked = {};
			return true;
		}
		Show(CoopDisplay::Off);
		display.asked = {};
		return false;
	}
	if (answer.kind == CoopSkillOrder::Robot && answer.detail == CoopSkillRobotNeedsAmmunition && hands.robotAmmunition)
	{
		hands.robotAmmunition();
		return true;
	}
	return answer.detail == CoopSkillSaidIt;
}
