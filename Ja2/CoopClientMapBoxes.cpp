#include "CoopClientMapBoxes.h"

#include "CoopClientBook.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "Render Dirty.h"
#include "Sound Control.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "english.h"
#include "himage.h"
#include "line.h"
#include "local.h"
#include "renderworld.h"
#include "sysutil.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTeam.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <utility>
#include <vector>

using namespace CoopSession;
using namespace CoopClientMapBoxes;

extern UILayout_Map UI_MAP;

// Stock's help text (sgp/mousesystem.cpp), for buttons the engine does not own.
extern INT16 gsFastHelpDelay;
bool isTooltipScalingEnabled();
UINT16 GetScaledFontHeight();
INT16 GetWidthOfString(const STR16 text);
INT16 GetNumberOfLinesInHeight(const STR16 text);
void DisplayHelpTokenizedString(const STR16 text, INT16 x, INT16 y);

namespace
{
using Kind = CoopClientMapBoxesDrawn::Kind;

Notices Told;
Answered GearAnswered, UpdateAnswered;
ContractEnds Ends;
// Whom the gear answer under way keeps; invalid when it lets somebody go.
TacticalEntityId Rehired{};
ListScroll Scroll;
Opening Panel;
CoopClientAutoResolve AutoResolve;

// The chapter's pages as they last came.
std::uint64_t PagesSeen = UINT64_MAX, PagesSession = 0;
bool HaveGear = false, HaveUpdate = false, HaveMap = false;
CoopMapGearQuestion Gear;
CoopMapUpdateBox Update;
CoopMapState Map;
std::vector<CoopMapRetreat> Retreats;

CoopClientBoxPlace Place = CoopClientBoxPlace::None;
CoopClientMapBoxesDrawn Drawn;
bool DrawnInTactical = false;
FullEngineCoopClientMapMessage OkBox;
std::int32_t Pressed = -1;
std::uint32_t BeepedFor = 0;

struct Picture
{
	const char* file;
	UINT32 handle = 0;
	bool tried = false, ready = false;
	explicit Picture(const char* name) noexcept : file(name) {}
	// Loaded once; one that is missing only leaves its own part out.
	bool load() noexcept
	{
		if (tried) return ready;
		tried = true;
		VOBJECT_DESC description{};
		description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		FilenameForBPP(const_cast<STR>(file), description.ImageFile);
		ready = AddVideoObject(&description, &handle) != FALSE;
		if (!ready)
		{
			std::fprintf(stderr, "[co-op client] %s could not be loaded\n", file);
			std::fflush(stderr);
		}
		return ready;
	}
};
Picture UpdatePanel("INTERFACE\\group_confirm_tactical.sti"), FacePanel("INTERFACE\\panels.sti");

struct Face { std::uint16_t face = 0; bool imp = false; UINT32 handle = 0; bool ready = false; };
std::vector<Face> Faces;

template <class Value>
bool ReadPage(CoopMapBoxesPage number, bool (*read)(const std::vector<std::uint8_t>&, Value&), Value& value)
{
	const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::MapBoxes, CoopMapBoxesPageNumber(number));
	return page && read(page->bytes, value);
}

struct Standing { Kind kind = Kind::None; std::uint32_t number = 0; };
Standing Now() noexcept
{
	if (Place == CoopClientBoxPlace::None) return {};
	if (Told.box()) return {Kind::Told, Told.box()->number};
	if (Place == CoopClientBoxPlace::MapInBattle) return {};
	if (HaveGear && !GearAnswered.down(Gear.question)) return {Kind::Gear, Gear.question};
	if (Place != CoopClientBoxPlace::Map) return {};
	if (HaveUpdate && !UpdateAnswered.down(Update.number)) return {Kind::Update, Update.number};
	return {};
}

// Where the gear goes, by the button's own words: the server puts the question to the
// player who has to answer it, and takes the first answer.
void AnswerGear(std::int32_t button) noexcept
{
	try
	{
		const CoopMapGearAnswer answer = GearAnswerOf(Gear, static_cast<std::size_t>(button));
		CoopBookWriter order;
		WriteCoopMapGearAnswer(order, answer);
		if (!SendCoopClientBookOrder(CoopMapBoxesAnswerGear, order)) return;
		GearAnswered.sent(Gear.question);
		Rehired = answer.choice == CoopMapGearChoice::Rehire ? Gear.merc : TacticalEntityId{};
	}
	catch (...) {}
}
void AnswerUpdate(bool goOn) noexcept
{
	try
	{
		CoopBookWriter order;
		order.u32(Update.number);
		order.flag(goOn);
		if (SendCoopClientBookOrder(CoopMapBoxesAnswerUpdate, order)) UpdateAnswered.sent(Update.number);
	}
	catch (...) {}
}

bool Inside(const Rect& place, std::int32_t x, std::int32_t y) noexcept
{
	return x >= place.x && y >= place.y && x < place.x + place.width && y < place.y + place.height;
}
std::int32_t ButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	for (std::size_t button = 0; button < Drawn.buttons && button < Drawn.button.size(); ++button)
		if (Inside(Drawn.button[button], x, y)) return static_cast<std::int32_t>(button);
	return -1;
}

void Blit(const Picture& picture, UINT16 frame, std::int32_t x, std::int32_t y) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, picture.handle, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
}

void ReleaseFaces() noexcept
{
	for (const Face& face : Faces)
		if (face.ready) DeleteVideoObjectFromIndex(face.handle);
	Faces.clear();
}
bool FacePicture(const CoopMapUpdateMerc& merc, UINT32& handle)
{
	for (const Face& face : Faces)
		if (face.face == merc.face && face.imp == merc.imp)
		{
			handle = face.handle;
			return face.ready;
		}
	Face face;
	face.face = merc.face;
	face.imp = merc.imp;
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::snprintf(description.ImageFile, sizeof(description.ImageFile), merc.face < 100 ? "%s\\%02u.sti" : "%s\\%03u.sti",
		merc.imp ? "IMPFaces\\65Face" : "Faces\\65Face", unsigned(merc.face));
	face.ready = AddVideoObject(&description, &face.handle) != FALSE;
	Faces.push_back(face);
	handle = face.handle;
	return face.ready;
}

// One bar beside a small face, a dark and a light column side by side.
void Bar(std::int32_t x, std::int32_t y, unsigned percent, UINT32 dark, UINT32 light) noexcept
{
	const std::int32_t bottom = y + 29, top = bottom - 27 * static_cast<std::int32_t>(percent) / 100;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x, top, x + 1, bottom, Get16BPPColor(dark));
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 1, top, x + 2, bottom, Get16BPPColor(light));
}

// RenderSoldierSmallFaceForUpdatePanel, from the merc's numbers in the page.
void DrawFace(const CoopMapUpdateMerc& merc, std::int32_t x, std::int32_t y)
{
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 36, y + 2, x + 44, y + 30, 0);
	if (FacePanel.load()) Blit(FacePanel, 0, x, y);
	UINT32 face = 0;
	if (FacePicture(merc, face)) BltVideoObjectFromIndex(FRAME_BUFFER, face, 0, x + 2, y + 2, VO_BLT_SRCTRANSPARENCY, nullptr);
	if (merc.life)
	{
		Bar(x + 36, y, merc.lifeMax, FROMRGB(107, 107, 57), FROMRGB(222, 181, 115));
		Bar(x + 36, y, merc.lifeMax - merc.bleeding, FROMRGB(156, 57, 57), FROMRGB(222, 132, 132));
		Bar(x + 36, y, merc.life, FROMRGB(107, 8, 8), FROMRGB(206, 0, 0));
		Bar(x + 39, y, merc.breathMax, FROMRGB(8, 8, 132), FROMRGB(8, 8, 107));
		Bar(x + 42, y, merc.morale, FROMRGB(8, 156, 8), FROMRGB(8, 107, 8));
	}
	std::wstring name = merc.name;
	DrawTextToScreen(name.data(), static_cast<UINT16>(x - 5), static_cast<UINT16>(y + 31), 57, TINYFONT1, FONT_LTRED,
		FONT_BLACK, 0, CENTER_JUSTIFIED);
}

void Words(const wchar_t* text, std::int32_t x, std::int32_t y, std::int32_t width)
{
	if (!text) return;
	std::wstring words = text;
	DisplayWrappedString(static_cast<UINT16>(x), static_cast<UINT16>(y), static_cast<UINT16>(width), 0, MAP_SCREEN_FONT,
		FONT_WHITE, words.data(), FONT_BLACK, 0, CENTER_JUSTIFIED);
}

// DisplaySoldierUpdateBox: the same pictures in the same places and order.
bool DrawUpdate(const CoopClientMapBoxTexts& texts)
{
	HVOBJECT panel = nullptr;
	if (!UpdatePanel.load() || !GetVideoObject(&panel, UpdatePanel.handle) || !panel || panel->usNumberOfObjects < 21) return false;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	const auto count = static_cast<std::int32_t>(Update.mercs.size());
	const UpdateLayout box = LayoutUpdate(Update.mercs.size(), MAP_BORDER_X + (SCREEN_WIDTH - MAP_BORDER_X) / 2,
		MAP_BORDER_Y + (SCREEN_HEIGHT - 121) / 2);
	const std::int32_t right = box.x + box.width, bottom = box.y + box.height;
	Blit(UpdatePanel, 0, box.x - 4, box.y - 4);
	Blit(UpdatePanel, 2, right, box.y - 4);
	if (box.fourWide())
	{
		Blit(UpdatePanel, 3, box.x - 4, bottom - 73);
		Blit(UpdatePanel, 5, right, bottom - 73);
		Blit(UpdatePanel, 0, box.x - 4, bottom - 3);
		Blit(UpdatePanel, 2, right, bottom - 3);
	}
	for (std::int32_t cell = 0; cell < (box.rows + 1) * box.columns; ++cell)
		Blit(UpdatePanel, 20, box.x + cell % box.columns * UpdateLayout::BlockWidth,
			box.y + cell / box.columns * UpdateLayout::BlockHeight);
	for (std::int32_t merc = 0; merc < count; ++merc)
		DrawFace(Update.mercs[static_cast<std::size_t>(merc)], box.x + merc % box.columns * UpdateLayout::BlockWidth + 8,
			box.y + merc / box.columns * UpdateLayout::BlockHeight + 14 + 6);
	const std::int32_t under = box.y + box.rows * UpdateLayout::BlockHeight + 17;
	Blit(UpdatePanel, 19, box.x - 4 + (box.fourWide() ? UpdateLayout::BlockWidth : 0), under);
	Words(texts.updateQuestion, box.x, under + 5, box.width);
	for (std::int32_t row = 0; row < box.rows; ++row)
	{
		Blit(UpdatePanel, 3, box.x - 4, box.y + row * UpdateLayout::BlockHeight);
		Blit(UpdatePanel, 5, right, box.y + row * UpdateLayout::BlockHeight);
	}
	for (std::int32_t column = 0; column < box.columns; ++column)
	{
		Blit(UpdatePanel, 1, box.x + column * UpdateLayout::BlockWidth, box.y - 4);
		Blit(UpdatePanel, 1, box.x + column * UpdateLayout::BlockWidth, bottom - 3);
	}
	Words(texts.updateReasons ? texts.updateReasons[Update.reason] : nullptr, box.x, box.y + (box.fourWide() ? 6 : 3), box.width);

	// Continue and Stop.
	constexpr UINT16 Up = 7, Down = 8;
	const ETRLEObject& shape = panel->pETRLEObject[Up];
	Drawn.buttons = 2;
	for (int button = 0; button < 2; ++button)
	{
		Rect& place = Drawn.button[static_cast<std::size_t>(button)];
		place = {box.buttonX(button), box.buttonY(), shape.usWidth + shape.sOffsetX, shape.usHeight + shape.sOffsetY};
		const bool over = Inside(place, gusMouseXPos, gusMouseYPos), held = Pressed == button && over;
		Blit(UpdatePanel, held ? Down : Up, place.x, place.y);
		if (over) WantCoopClientHelp(texts.updateHelp[static_cast<std::size_t>(button)], place.x, place.y);
		if (!texts.updateButtons[static_cast<std::size_t>(button)]) continue;
		std::wstring label = texts.updateButtons[static_cast<std::size_t>(button)];
		SetFont(MAP_SCREEN_FONT);
		SetFontBackground(FONT_BLACK);
		SetFontForeground(FONT_MCOLOR_BLACK);
		SetFontShadow(FONT_BLACK);
		mprintf(place.x + (place.width - StringPixLength(label.data(), MAP_SCREEN_FONT)) / 2 + (held ? 1 : 0),
			place.y + (place.height - GetFontHeight(MAP_SCREEN_FONT)) / 2 + 1 + (held ? 1 : 0), L"%s", label.c_str());
	}
	Drawn.mercs = Update.mercs.size();
	Drawn.text = texts.updateReasons && texts.updateReasons[Update.reason] ? texts.updateReasons[Update.reason] : L"";
	if (BeepedFor != Update.number)
	{
		BeepedFor = Update.number;
		PlayJA2SampleFromFile(const_cast<STR8>("Sounds\\newbeep.wav"), RATE_11025, MIDVOLUME, 1, MIDDLEPAN);
	}
	return true;
}

bool DrawMessage(const wchar_t* text, const std::array<const wchar_t*, 3>& labels, std::size_t buttons)
{
	if (!FullEngineCoopClientMapBoxesReady()) return false;
	FullEngineCoopClientMapMessageView view;
	view.text = text;
	view.buttons = labels;
	view.buttonCount = buttons;
	view.pressed = Pressed;
	view.wholeScreen = Place == CoopClientBoxPlace::Tactical;
	OkBox.render(&view);
	const FullEngineCoopClientMapMessageDrawn& drawn = OkBox.drawn();
	if (!drawn.shown) return false;
	Drawn.text = text;
	Drawn.buttons = drawn.buttonCount;
	for (std::size_t button = 0; button < drawn.buttonCount && button < Drawn.button.size(); ++button)
		Drawn.button[button] = {drawn.buttonX[button], drawn.buttonY[button], drawn.buttonWidth, drawn.buttonHeight};
	return true;
}

bool DrawGear(const CoopClientMapBoxTexts& texts)
{
	const GearButtons buttons = GearButtonsOf(Gear);
	std::array<const wchar_t*, 3> labels{};
	for (std::size_t button = 0; button < buttons.count; ++button)
		labels[button] = buttons.choice[button] == CoopMapGearChoice::Rehire ? texts.rehire
			: buttons.choice[button] == CoopMapGearChoice::DropOff ? Gear.dropOff.c_str()
			: Gear.choice() ? Gear.here.c_str() : texts.ok;
	return DrawMessage(Gear.text.c_str(), labels, buttons.count);
}

// Stock's flashing sector (HandleBlitOfSectorLocatorIcon), in red.
void DrawFlash(Sector sector, std::uint64_t nowMs) noexcept
{
	static Picture flash(isWidescreenUI() || iResolution >= _1024x768 ? "INTERFACE\\hilite_1024x768.sti"
		: iResolution >= _800x600 ? "INTERFACE\\hilite_800x600.sti" : "INTERFACE\\hilite.sti");
	constexpr std::uint64_t Frames = 13, FrameMs = 80;
	if (!sector.valid() || !flash.load()) return;
	INT16 x = 0, y = 0;
	GetScreenXYFromMapXY(sector.x, sector.y, &x, &y);
	const std::int32_t left = (std::max)(static_cast<std::int32_t>(x), static_cast<std::int32_t>(UI_MAP.GridSize.iX));
	const std::int32_t top = (std::max)(static_cast<std::int32_t>(y) - 1, static_cast<std::int32_t>(UI_MAP.GridSize.iY));
	Blit(flash, static_cast<UINT16>(nowMs / FrameMs % Frames), left, top);
	Drawn.flashing = sector;
}

// The arrows out of the battle's sector while the mouse is in Retreat (ShowPeopleInMotion).
void DrawRetreat(Sector battle, const CoopCampaignGroups* groups) noexcept
{
	HVOBJECT arrows = nullptr;
	if (!GetVideoObject(&arrows, guiCHARBETWEENSECTORICONS) || !arrows || !arrows->pETRLEObject || !arrows->p16BPPPalette ||
		arrows->usNumberOfObjects < 4) return;
	Drawn.retreat = RetreatWays(Retreats, battle);
	// Stock's orange. It writes the colours with their blue cut off; this is what one sees.
	const PIXEL own[4] = {arrows->p16BPPPalette[2], arrows->p16BPPPalette[3], arrows->p16BPPPalette[4], arrows->p16BPPPalette[5]};
	arrows->p16BPPPalette[2] = Get16BPPColor(FROMRGB(244, 103, 0));
	arrows->p16BPPPalette[3] = Get16BPPColor(FROMRGB(239, 182, 0));
	arrows->p16BPPPalette[4] = Get16BPPColor(FROMRGB(234, 158, 0));
	arrows->p16BPPPalette[5] = Get16BPPColor(FROMRGB(225, 118, 0));
	constexpr int StepX[4] = {0, 1, 0, -1}, StepY[4] = {-1, 0, 1, 0};
	for (int way = 0; way < 4; ++way)
	{
		if (!Drawn.retreat[static_cast<std::size_t>(way)]) continue;
		bool entering = false;
		for (std::size_t i = 0; groups && groups->available && i < groups->groupCount && i < groups->groups.size(); ++i)
		{
			const CoopCampaignGroup& group = groups->groups[i];
			if (group.betweenSectors && group.x == battle.x + StepX[way] && group.y == battle.y + StepY[way] &&
				group.nextX == battle.x && group.nextY == battle.y) entering = true;
		}
		const ETRLEObject& shape = arrows->pETRLEObject[way];
		const Point place = RetreatArrowPlace(way, UI_MAP.GridSize.iX, UI_MAP.GridSize.iY, shape.usWidth, shape.usHeight, entering);
		BltVideoObject(FRAME_BUFFER, arrows, static_cast<UINT16>(way), UI_MAP.ViewRegion.x + battle.x * UI_MAP.GridSize.iX + place.x,
			UI_MAP.ViewRegion.y + battle.y * UI_MAP.GridSize.iY + place.y - 1, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
	std::copy(own, own + 4, arrows->p16BPPPalette + 2);
}

// What the panel stands on while it grows, and its place.
std::vector<PIXEL> Ground;
Rect GroundPlace;
Sector GroundSector;
bool Growing = false;

template <class Copy>
bool EachRow(const Rect& place, Copy copy) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return false;
	for (std::int32_t row = 0; row < place.height; ++row)
		copy(reinterpret_cast<PIXEL*>(buffer + static_cast<std::size_t>(place.y + row) * pitch) + place.x,
			static_cast<std::size_t>(row) * static_cast<std::size_t>(place.width));
	UnLockVideoSurface(FRAME_BUFFER);
	return true;
}

struct HelpText
{
	std::wstring text;
	std::int32_t x = 0, y = 0;
	std::uint64_t since = 0;
	bool wanted = false;
};
HelpText Help;
}

void FollowCoopClientMapBoxes() noexcept
{
	try
	{
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::MapBoxes);
		if (changes == PagesSeen) return;
		PagesSeen = changes;
		std::vector<CoopMapNotice> notices;
		const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::MapBoxes, CoopMapBoxesPageNumber(CoopMapBoxesPage::Notices));
		if (page && page->sessionEpoch != PagesSession)
		{
			// A server that was started again counts its boxes from one again.
			PagesSession = page->sessionEpoch;
			GearAnswered.again();
			UpdateAnswered.again();
			Ends.reset();
			Rehired = {};
			BeepedFor = 0;
		}
		if (page && ReadCoopMapNotices(page->bytes, notices))
			Told.follow(page->sessionEpoch, notices, FullEngineCoopClientMessageClock());
		else Told.lost();
		HaveGear = ReadPage(CoopMapBoxesPage::Gear, &ReadCoopMapGearQuestion, Gear);
		HaveUpdate = ReadPage(CoopMapBoxesPage::Update, &ReadCoopMapUpdateBox, Update);
		HaveMap = ReadPage(CoopMapBoxesPage::Map, &ReadCoopMapState, Map);
		if (!ReadPage(CoopMapBoxesPage::Battle, &ReadCoopMapRetreats, Retreats)) Retreats.clear();
	}
	catch (...) {}
}

void RenderCoopClientMapBoxes(CoopClientBoxPlace place, const CoopClientMapBoxTexts& texts) noexcept
{
	Place = place;
	const Standing now = Now();
	if (now.kind != Drawn.kind || now.number != Drawn.number) Pressed = -1;
	const bool before = Drawn.kind != Kind::None;
	const Sector flashing = Drawn.flashing;
	const auto retreat = Drawn.retreat;
	const TacticalEntityId ended = Drawn.contractEnd;
	bool shown = false;
	try
	{
		std::wstring help = std::move(Drawn.help);
		Drawn = {};
		Drawn.help = std::move(help);
		if (place == CoopClientBoxPlace::Map || place == CoopClientBoxPlace::MapInBattle)
		{
			Drawn.flashing = flashing;
			Drawn.retreat = retreat;
		}
		Drawn.contractEnd = ended;
		switch (now.kind)
		{
			case Kind::Told: shown = DrawMessage(Told.box()->text.c_str(), {texts.ok}, 1); break;
			case Kind::Gear: shown = DrawGear(texts); break;
			case Kind::Update: shown = DrawUpdate(texts); break;
			case Kind::None: break;
		}
	}
	catch (...) {}
	if (!shown || now.kind == Kind::Update) OkBox.render(nullptr);
	if (now.kind != Kind::Update) ReleaseFaces();
	if (shown)
	{
		Drawn.kind = now.kind;
		Drawn.number = now.number;
		DrawnInTactical = place == CoopClientBoxPlace::Tactical;
		return;
	}
	Pressed = -1;
	// A box that cannot be drawn takes no input, so nothing stands in anybody's way unseen.
	if (now.kind == Kind::Told) Told.close();
	if (before && DrawnInTactical && place != CoopClientBoxPlace::Map) SetRenderFlags(RENDER_FLAG_FULL);
	DrawnInTactical = false;
}

bool HandleCoopClientMapBoxInput(const InputAtom& event) noexcept
{
	const Standing now = Now();
	if (now.kind == Kind::None || now.kind != Drawn.kind || now.number != Drawn.number || event.usEvent == KEY_UP) return false;
	const UINT32 key = event.usParam;
	std::int32_t answer = -1;
	if (event.usEvent == KEY_DOWN)
	{
		// Stock's update box leaves the map its other keys; its message boxes take them all,
		// and one with more than an OK button has none itself.
		if (now.kind == Kind::Update)
		{
			if (key != SPACE && key != ESC) return false;
			answer = key == SPACE ? 0 : 1;
		}
		else if (Drawn.buttons == 1 && (key == ENTER || key == ESC || key == 'n' || key == 'o')) answer = 0;
	}
	else
	{
		const std::int32_t under = ButtonAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
		if (event.usEvent == LEFT_BUTTON_DOWN) Pressed = under;
		else if (event.usEvent == LEFT_BUTTON_UP)
		{
			if (under >= 0 && under == Pressed) answer = under;
			Pressed = -1;
		}
		// Stock's mask under the update box lets the right button close it.
		else if (event.usEvent == RIGHT_BUTTON_UP && now.kind == Kind::Update) answer = 1;
	}
	if (answer < 0) return true;
	switch (now.kind)
	{
		case Kind::Told: Told.close(); break;
		case Kind::Gear: AnswerGear(answer); break;
		case Kind::Update: AnswerUpdate(answer == 0); break;
		case Kind::None: break;
	}
	return true;
}

bool CoopClientMapBoxShown() noexcept { return Drawn.kind != Kind::None; }

bool TakeCoopClientMapBoxAnswer(const CoopBookAnswer& answer)
{
	const TacticalEntityId rehired = answer.kind == CoopMapBoxesAnswerGear ? std::exchange(Rehired, {}) : TacticalEntityId{};
	if (answer.outcome == CoopBookOutcome::Applied)
	{
		// HandleExtendMercsContract: they stay, and their contract menu is there again.
		if (rehired.valid()) Ends.want(rehired);
		return true;
	}
	// The box comes back while its page still stands, and the usual words say why.
	if (answer.kind == CoopMapBoxesAnswerGear) GearAnswered.again();
	else if (answer.kind == CoopMapBoxesAnswerUpdate) UpdateAnswered.again();
	return false;
}

void TellCoopClientMapBox(const wchar_t* text) noexcept
{
	try
	{
		if (text) Told.tell(text);
	}
	catch (...) {}
}

bool HoldCoopClientMapBattle(std::uint64_t battle, const wchar_t* words) noexcept
{
	try
	{
		Told.battle(battle, words ? words : L"");
	}
	catch (...) {}
	return Told.holdsBattle();
}

const wchar_t* CoopClientSectorLossWords(std::uint8_t x, std::uint8_t y) noexcept { return Told.lossWords({x, y}); }
const CoopMapState* CoopClientMapState() noexcept { return HaveMap ? &Map : nullptr; }

bool AskCoopClientDismissal(const TacticalEntityId& merc) noexcept
{
	try
	{
		CoopBookWriter order;
		WriteCoopMapMerc(order, merc);
		return SendCoopClientBookOrder(CoopMapBoxesAskToDismiss, order);
	}
	catch (...) { return false; }
}

TacticalEntityId NextCoopClientContractEnd(const CoopCampaignTeam& team) noexcept
{
	try
	{
		static const std::vector<TacticalEntityId> nobody;
		return Ends.next(HaveMap ? Map.ended : nobody,
			[&](const TacticalEntityId& merc) { return FindCoopCampaignTeamMember(team, merc) != nullptr; });
	}
	catch (...) { return {}; }
}
void OpenedCoopClientContractEnd(const TacticalEntityId& merc) noexcept
{
	try
	{
		Ends.opened(merc);
		Drawn.contractEnd = merc;
	}
	catch (...) {}
}

void RenderCoopClientMapMarks(const CoopClientMapMarks& marks) noexcept
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	Drawn.flashing = {};
	Drawn.retreat = {};
	if (marks.retreat && marks.battle.valid()) DrawRetreat(marks.battle, marks.groups);
	const Sector told = Told.box() ? Told.box()->sector : Sector{}, pointed = Told.pointed(now);
	DrawFlash(marks.battle.valid() ? marks.battle : marks.notice.valid() ? marks.notice : told.valid() ? told : pointed, now);
}

bool BeginCoopClientMapBattle(std::uint64_t battle, Sector sector, const Rect& place) noexcept
{
	Growing = false;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	Scroll.begin(battle);
	if (!battle)
	{
		Panel.forget();
		return false;
	}
	if (Panel.begin(battle, now))
		PlayJA2SampleFromFile(const_cast<STR8>("SOUNDS\\Laptop power up (8-11).wav"), RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
	if (!Panel.running(now) || !gfExtraBuffer || !sector.valid() || place.x < 0 || place.y < 0 || place.width <= 0 ||
		place.height <= 0 || place.x + place.width > SCREEN_WIDTH || place.y + place.height > SCREEN_HEIGHT) return false;
	try
	{
		Ground.resize(static_cast<std::size_t>(place.width) * static_cast<std::size_t>(place.height));
		Growing = EachRow(place, [&](const PIXEL* row, std::size_t at) { std::copy(row, row + place.width, Ground.begin() + static_cast<std::ptrdiff_t>(at)); });
		GroundPlace = place;
		GroundSector = sector;
	}
	catch (...) {}
	return Growing;
}

void EndCoopClientMapBattle() noexcept
{
	if (!Growing) return;
	// The whole panel stands on the screen now: put it aside, the map back, and the panel
	// over it as big as it has grown.
	const Rect& place = GroundPlace;
	BlitBufferToBuffer(FRAME_BUFFER, guiEXTRABUFFER, static_cast<UINT16>(place.x), static_cast<UINT16>(place.y),
		static_cast<UINT16>(place.width), static_cast<UINT16>(place.height));
	(void)EachRow(place, [&](PIXEL* row, std::size_t at) {
		std::copy_n(Ground.begin() + static_cast<std::ptrdiff_t>(at), place.width, row);
	});
	INT16 x = 0, y = 0;
	GetScreenXYFromMapXY(GroundSector.x, GroundSector.y, &x, &y);
	const Rect now = Panel.at(FullEngineCoopClientMessageClock(), x + UI_MAP.GridSize.iX / 2, y + UI_MAP.GridSize.iY / 2, place);
	SGPRect from, to;
	from.iLeft = place.x; from.iTop = place.y; from.iRight = place.x + place.width; from.iBottom = place.y + place.height;
	to.iLeft = now.x; to.iTop = now.y; to.iRight = now.x + now.width; to.iBottom = now.y + now.height;
	BltStretchVideoSurface(FRAME_BUFFER, guiEXTRABUFFER, 0, 0, 0, &from, &to);
}

bool CoopClientMapBattleGrowing() noexcept { return Growing; }
ListScroll& CoopClientMapBattleScroll() noexcept { return Scroll; }

void WantCoopClientHelp(const wchar_t* text, std::int32_t buttonX, std::int32_t buttonY) noexcept
{
	try
	{
		if (!text || !*text || gfLeftButtonState) return;
		if (Help.text != text || Help.x != buttonX || Help.y != buttonY)
		{
			Help.text = text;
			Help.x = buttonX;
			Help.y = buttonY;
			Help.since = FullEngineCoopClientMessageClock();
		}
		Help.wanted = true;
	}
	catch (...) {}
}

void RenderCoopClientHelp() noexcept
{
	Drawn.help.clear();
	if (!Help.wanted)
	{
		Help.text.clear();
		return;
	}
	Help.wanted = false;
	if (FullEngineCoopClientMessageClock() - Help.since < static_cast<std::uint64_t>((std::max)(gsFastHelpDelay, INT16(0)))) return;
	// DisplayFastHelp.
	const bool scaled = isTooltipScalingEnabled();
	const std::int32_t width = static_cast<std::int32_t>(GetWidthOfString(Help.text.data()) + 10 * fTooltipScaleFactor);
	const std::int32_t height = static_cast<std::int32_t>(GetNumberOfLinesInHeight(Help.text.data()) * (GetScaledFontHeight() + 1) +
		8 * fTooltipScaleFactor);
	std::int32_t x = (std::max)(0, static_cast<std::int32_t>(Help.x + 10 * fTooltipScaleFactor)), y = (std::max)(0, Help.y - height);
	if (x + width >= SCREEN_WIDTH) x = SCREEN_WIDTH - width - 4;
	if (y + height >= SCREEN_HEIGHT) y = SCREEN_HEIGHT - height - 10;
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	RectangleDraw(TRUE, x + 1, y + 1, x + width - 1, y + height - 1, Get16BPPColor(FROMRGB(65, 57, 15)), buffer);
	RectangleDraw(TRUE, x, y, x + width - 2, y + height - 2, Get16BPPColor(FROMRGB(227, 198, 88)), buffer);
	UnLockVideoSurface(FRAME_BUFFER);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	DisplayHelpTokenizedString(Help.text.data(), static_cast<INT16>(x + (scaled ? 5 * fTooltipScaleFactor : 5)),
		static_cast<INT16>(y + (scaled ? 4 * fTooltipScaleFactor : 5)));
	try
	{
		Drawn.help = Help.text;
	}
	catch (...) {}
}

void SetCoopClientAutoResolve(const CoopClientAutoResolve& autoResolve) noexcept { AutoResolve = autoResolve; }
bool CoopClientAutoResolveReady(const CoopCampaignStatus* battle) noexcept
{
	return battle && AutoResolve.ready && AutoResolve.begin && AutoResolve.ready(*battle);
}
void BeginCoopClientAutoResolve(const CoopCampaignStatus& battle) noexcept
{
	if (CoopClientAutoResolveReady(&battle)) AutoResolve.begin(battle);
}

const CoopClientMapBoxesDrawn& GetCoopClientMapBoxesDrawn() noexcept { return Drawn; }
