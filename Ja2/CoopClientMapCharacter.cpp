#include "CoopClientMapCharacter.h"

#include "CoopClientMapPeople.h"
#include "CoopClientMercRecords.h"
#include "FullEngineCoopClientRuntime.h"

#include "Button System.h"
#include "Font Control.h"
#include "FileMan.h"
#include "Font.h"
#include "GameSettings.h"
#include "Interface Utils.h"
#include "Isometric Utils.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "MapCharacterHost.h"
#include "Render Dirty.h"
#include "Soldier Stat Types.h"
#include "SoldierRepository.h"
#include "Sys Globals.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Timer Control.h"
#include "Utilities.h"
#include "Vehicles.h"
#include "faces.h"
#include "himage.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "sysutil.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

// Stock keeps these to its own files.
extern UINT32 guiCHARINFO;
extern UINT32 guiULICONS;
extern INT32 giMapContractButton;
extern INT32 giMapContractButtonImage;
extern INT32 giCarPortraits[NUM_PROFILES];
extern BOOLEAN fReDrawFace;
extern BOOLEAN fDisableDueToBattleRoster;
extern MOUSE_REGION gCharInfoFaceRegion;
extern MOUSE_REGION gCharInfoHandRegion;
extern MOUSE_REGION gMapStatusBarsRegion;
extern MOUSE_REGION gContractIconRegion;
extern MOUSE_REGION gInsuranceIconRegion;
extern MOUSE_REGION gDepositIconRegion;
extern STR16 pContractButtonString[];
extern STR16 pMapScreenPrevNextCharButtonHelpText[];
extern STR16 pMiscMapScreenMouseRegionHelpText[];
void RenderCharacterInfoBackground(void);
void DrawFace(INT16 sCharNumber);
void HandleCharBarRender(void);

namespace
{
using Part = CoopClientMapCharacterPart;
using Place = CoopClientMapCharacterPlace;

// mapscreen.cpp's CHAR_TEXT_FONT_COLOR, for the contract button's words.
constexpr INT16 ButtonColour = 5;
// A stat that went up or down shows in another colour for a while; how long is over is
// looked at once in this time.
constexpr UINT32 StatLookMs = 1000;

enum class Pictures : std::uint8_t { NotTried, Ready, Missing };

struct Host
{
	Pictures pictures = Pictures::NotTried;
	bool shown = false, dirty = true, covered = false, wide = false;
	MapCharacterPlaces places{};
	std::array<INT32, 2> stepImages{-1, -1}, steps{-1, -1};
	INT32 face = -1;
	bool carsMissing = false;
	std::vector<PIXEL> clean, live;
	UINT32 frame = 0, statsLooked = 0;
	std::uint64_t handSince = 0;
	bool overHand = false;
	CoopClientMapInventoryHost inventory = nullptr;
};

Host& Panel()
{
	static Host* const host = new Host;
	return *host;
}

struct KeepHelpText
{
	KeepHelpText() noexcept { gfKeepSameFastHelpText = TRUE; }
	~KeepHelpText() { gfKeepSameFastHelpText = FALSE; }
	KeepHelpText(const KeepHelpText&) = delete;
	KeepHelpText& operator=(const KeepHelpText&) = delete;
};

// Stock's word for "the pre-battle panel is up", only while its code draws.
class Covered
{
public:
	explicit Covered(bool covered) noexcept : before_(fDisableDueToBattleRoster) { fDisableDueToBattleRoster = covered ? TRUE : FALSE; }
	~Covered() { fDisableDueToBattleRoster = before_; }
	Covered(const Covered&) = delete;
	Covered& operator=(const Covered&) = delete;

private:
	BOOLEAN before_;
};

bool Load(const char* file, UINT32& handle)
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return GraphicFileExists(desc.ImageFile) != FALSE && AddVideoObject(&desc, &handle) != FALSE;
}

bool ExistsHere(const char* file)
{
	SGPFILENAME name{};
	std::snprintf(name, sizeof(name), "%s", file);
	return GraphicFileExists(name) != FALSE;
}

void NoClick(GUI_BUTTON*, INT32) {}

INT32 Button(INT32 image, INT32 x, INT32 y)
{
	return image < 0 ? -1 : QuickCreateButton(static_cast<UINT32>(image), static_cast<INT16>(x), static_cast<INT16>(y),
		BUTTON_TOGGLE, MSYS_PRIORITY_HIGHEST - 5, static_cast<GUI_CALLBACK>(NoClick), static_cast<GUI_CALLBACK>(NoClick));
}

void Close(Host& host) noexcept
{
	if (!host.shown) return;
	host.shown = false;
	if (host.face >= 0) SetAutoFaceInActive(host.face);
	host.face = -1;
	for (std::size_t at = 0; at < host.steps.size(); ++at)
	{
		if (host.steps[at] >= 0) RemoveButton(host.steps[at]);
		if (host.stepImages[at] >= 0) UnloadButtonImage(host.stepImages[at]);
		host.steps[at] = host.stepImages[at] = -1;
	}
	if (giMapContractButton >= 0) RemoveButton(giMapContractButton);
	if (giMapContractButtonImage >= 0) UnloadButtonImage(giMapContractButtonImage);
	giMapContractButton = giMapContractButtonImage = -1;
	MSYS_RemoveRegion(&gCharInfoFaceRegion);
	if (!host.wide) MSYS_RemoveRegion(&gCharInfoHandRegion);
	RemoveMapStatusBarsRegion();
	CreateDestroyInsuranceMouseRegionForMercs(FALSE);
	host.dirty = true;
	host.overHand = false;
}

void Region(MOUSE_REGION& region, const SGPRectangle& at)
{
	MSYS_DefineRegion(&region, static_cast<UINT16>(at.x), static_cast<UINT16>(at.y), static_cast<UINT16>(at.x + at.width),
		static_cast<UINT16>(at.y + at.height), MSYS_PRIORITY_HIGH, MSYS_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK);
}

// Stock's regions, for the words it puts on them, and its buttons. Nothing here gets the
// mouse: the Screen reads that itself.
bool Open(Host& host)
{
	const MapCharacterPlaces places = GetMapCharacterPlaces();
	const auto same = [](const SGPRectangle& a, const SGPRectangle& b) {
		return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
	};
	// The campaign's rules came, and with them another inventory.
	if (host.shown && !same(places.Region, host.places.Region)) Close(host);
	if (host.shown) return true;
	if (places.Region.width <= 0 || places.Region.height <= 0 || places.Region.x < 0 || places.Region.y < 0 ||
		places.Region.x + places.Region.width > SCREEN_WIDTH || places.Region.y + places.Region.height > SCREEN_HEIGHT)
		return false;
	host.places = places;
	host.wide = isWidescreenUI();
	host.shown = true;
	host.dirty = true;
	Region(gCharInfoFaceRegion, places.Face);
	if (!host.wide) Region(gCharInfoHandRegion, places.HandItem);
	CreateMapStatusBarsRegion();
	CreateDestroyInsuranceMouseRegionForMercs(TRUE);
	giMapContractButtonImage = LoadButtonImage(const_cast<STR8>("INTERFACE\\contractbutton.sti"), -1, 0, -1, 1, -1);
	giMapContractButton = Button(giMapContractButtonImage, places.Contract.iX + 5, places.Contract.iY - 1);
	host.stepImages[0] = LoadButtonImage(const_cast<STR8>("INTERFACE\\map_screen_bottom_arrows.sti"), 11, 4, -1, 6, -1);
	host.stepImages[1] = LoadButtonImage(const_cast<STR8>("INTERFACE\\map_screen_bottom_arrows.sti"), 12, 5, -1, 7, -1);
	host.steps[0] = Button(host.stepImages[0], places.Previous.iX, places.Previous.iY);
	host.steps[1] = Button(host.stepImages[1], places.Next.iX, places.Next.iY);
	if (giMapContractButton < 0 || host.steps[0] < 0 || host.steps[1] < 0)
	{
		Close(host);
		return false;
	}
	SpecifyButtonText(giMapContractButton, pContractButtonString[0]);
	SpecifyButtonFont(giMapContractButton, MAP_SCREEN_FONT);
	SpecifyButtonUpTextColors(giMapContractButton, ButtonColour, FONT_BLACK);
	SpecifyButtonDownTextColors(giMapContractButton, ButtonColour, FONT_BLACK);
	for (std::size_t at = 0; at < host.steps.size(); ++at)
		SetButtonFastHelpText(host.steps[at], pMapScreenPrevNextCharButtonHelpText[at]);
	return true;
}

TacticalActor* Selected() noexcept
{
	if (bSelectedInfoChar < 0 || !gCharactersList[bSelectedInfoChar].fValid) return nullptr;
	return GetJa2SoldierRepository().resolve(gCharactersList[bSelectedInfoChar].usSolID);
}

// Stock draws a portrait without asking whether there is one.
bool HasPortrait(Host& host, const TacticalActor& soldier)
{
	if (!(soldier.status().flags() & SOLDIER_VEHICLE))
	{
		host.face = GetCoopClientMercRecords().face(
			{static_cast<std::uint16_t>(soldier.identity().id()), soldier.identity().incarnation()});
		return host.face >= 0;
	}
	const UINT8 profile = soldier.identity().profile();
	if (giCarPortraits[profile] > 0) return true;
	// Stock loads them by the kind of everybody's profile, which comes with the mercs here.
	UINT32 picture = 0;
	if (gNewVehicle[profile].szIconFace[0] == 0 || !Load(gNewVehicle[profile].szIconFace, picture)) return false;
	giCarPortraits[profile] = static_cast<INT32>(picture);
	return true;
}

template <typename Copy>
bool EachRow(UINT32 surface, const SGPRectangle& place, Copy copy) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(surface, &pitch);
	if (!buffer) return false;
	for (INT32 row = 0; row < place.height; ++row)
		copy(reinterpret_cast<PIXEL*>(buffer + static_cast<std::size_t>(place.y + row) * pitch) + place.x,
			static_cast<std::ptrdiff_t>(row) * place.width);
	UnLockVideoSurface(surface);
	return true;
}

bool Keep(std::vector<PIXEL>& kept, UINT32 surface, const SGPRectangle& place) noexcept
{
	return EachRow(surface, place, [&](const PIXEL* row, std::ptrdiff_t at) { std::copy(row, row + place.width, kept.begin() + at); });
}

bool PutBack(const std::vector<PIXEL>& kept, UINT32 surface, const SGPRectangle& place) noexcept
{
	return EachRow(surface, place, [&](PIXEL* row, std::ptrdiff_t at) {
		std::copy(kept.begin() + at, kept.begin() + at + place.width, row);
	});
}

// A stat shows for a minute that it changed; then the panel is drawn without that.
bool StatsSettle(Host& host, const TacticalActor* soldier) noexcept
{
	const UINT32 now = GetJA2Clock();
	if (!soldier || now - host.statsLooked < StatLookMs) return false;
	host.statsLooked = now;
	using Stats = SoldierStatProgressComponent;
	for (UINT8 stat = 0; stat < Stats::StatCount; ++stat)
		if (soldier->statProgress().changedRecently(static_cast<Stats::Stat>(stat), now, CHANGE_STAT_RECENTLY_DURATION + 2 * StatLookMs))
			return true;
	return false;
}

bool Within(const Place& place, std::int32_t x, std::int32_t y) noexcept
{
	return x >= place.left && x <= place.right && y >= place.top && y <= place.bottom;
}

Place Of(const MOUSE_REGION& region) noexcept
{
	return {region.RegionTopLeftX, region.RegionTopLeftY, region.RegionBottomRightX, region.RegionBottomRightY};
}

const GUI_BUTTON* ButtonOf(INT32 number) noexcept
{
	return number >= 0 && static_cast<std::size_t>(number) < ButtonList.size() ? ButtonList[static_cast<std::size_t>(number)] : nullptr;
}

INT32 ButtonOf(const Host& host, Part part) noexcept
{
	return part == Part::Contract ? giMapContractButton : part == Part::Previous ? host.steps[0] : part == Part::Next ? host.steps[1] : -1;
}

bool InventoryOpens() noexcept { return Panel().inventory != nullptr && CanToggleSelectedCharInventory() != FALSE; }

void DrawOneButton(INT32 number, bool enabled, bool pressed)
{
	if (enabled) EnableButton(number); else DisableButton(number);
	GUI_BUTTON* const button = ButtonList[static_cast<std::size_t>(number)];
	if (enabled && pressed) button->uiFlags |= BUTTON_CLICKED_ON;
	else button->uiFlags &= ~BUTTON_CLICKED_ON;
	DrawButton(number);
}

// GlowItem.
void DrawGlow(Host& host, const CoopClientMapCharacterView& view)
{
	const bool over = !host.wide && !view.mouseElsewhere && InventoryOpens() &&
		Within(Of(gCharInfoHandRegion), view.mouseX, view.mouseY);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (over && !host.overHand) host.handSince = now;
	host.overHand = over;
	if (!over) return;
	const SGPRectangle& at = host.places.HandItem;
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	const std::int32_t shade = CoopClientMapGlowShade(now - host.handSince);
	RectangleDraw(TRUE, at.x, at.y, at.x + at.width, at.y + at.height,
		Get16BPPColor(FROMRGB(static_cast<UINT8>(25 * shade), 0, 0)), buffer);
	UnLockVideoSurface(FRAME_BUFFER);
}

bool Draw(Host& host, const CoopClientMapCharacterView& view)
{
	if (!Open(host)) return false;
	PumpJA2Clock();
	// The frames of another screen lay between.
	if (host.frame + 1 != guiGameCycleCounter) host.dirty = true;
	host.frame = guiGameCycleCounter;
	TacticalActor* const soldier = Selected();
	if (view.changed || view.covered != host.covered || StatsSettle(host, soldier)) host.dirty = true;
	host.covered = view.covered;

	const SGPRectangle& region = host.places.Region;
	const std::size_t size = static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height);
	host.clean.resize(size);
	host.live.resize(size);
	const Covered covered(view.covered);
	const KeepHelpText keep;
	SetFontShadow(DEFAULT_SHADOW);
	if (host.dirty)
	{
		if (host.face >= 0) SetAutoFaceInActive(host.face);
		host.face = -1;
		fCharacterInfoPanelDirty = TRUE;
		RenderCharacterInfoBackground();
		if (soldier && !view.covered && HasPortrait(host, *soldier))
		{
			fReDrawFace = TRUE;
			DrawFace(bSelectedInfoChar);
		}
		if (!Keep(host.clean, guiSAVEBUFFER, region)) return false;
		host.dirty = false;
	}
	else if (!PutBack(host.clean, guiSAVEBUFFER, region) || !PutBack(host.live, FRAME_BUFFER, region)) return false;
	// The eyes and the mouth.
	if (host.face >= 0) HandleAutoFaces();
	if (!Keep(host.live, FRAME_BUFFER, region)) return false;
	if (!view.covered)
	{
		HandleCharBarRender();
		DrawGlow(host, view);
		// The server has the last word on the contract button.
		DrawOneButton(giMapContractButton, soldier && view.contract, view.pressed == Part::Contract);
		DrawOneButton(host.steps[0], soldier && view.step, view.pressed == Part::Previous);
		DrawOneButton(host.steps[1], soldier && view.step, view.pressed == Part::Next);
	}
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	// As the Screen has it.
	SetFontShadow(FONT_MCOLOR_BLACK);
	SetFontBackground(FONT_MCOLOR_BLACK);
	return true;
}
}

bool CoopClientMapCharacterReady() noexcept
{
	Host& host = Panel();
	if (host.pictures == Pictures::NotTried)
	{
		host.pictures = Pictures::Missing;
		try
		{
			if (ExistsHere("INTERFACE\\contractbutton.sti") && ExistsHere("INTERFACE\\map_screen_bottom_arrows.sti") &&
				ExistsHere("INTERFACE\\Bars.sti") && Load("INTERFACE\\charinfo.sti", guiCHARINFO) &&
				Load("INTERFACE\\top_left_corner_icons.sti", guiULICONS))
				host.pictures = Pictures::Ready;
		}
		catch (...) {}
		if (host.pictures == Pictures::Missing)
			std::fprintf(stderr, "[co-op client] a picture of stock's character panel is missing; the map shows plain text there\n");
	}
	return host.pictures == Pictures::Ready;
}

bool RenderCoopClientMapCharacter(const CoopClientMapCharacterView& view) noexcept
{
	Host& host = Panel();
	try
	{
		if (CoopClientMapCharacterReady() && CoopClientMapPeopleShown() && Draw(host, view)) return true;
	}
	catch (...) {}
	Close(host);
	return false;
}

void CloseCoopClientMapCharacter() noexcept { Close(Panel()); }
void CoopClientMapCharacterDirty() noexcept { Panel().dirty = true; }
bool CoopClientMapCharacterShown() noexcept { return Panel().shown; }

bool CoopClientMapCharacterPlaceOf(CoopClientMapCharacterPart part, CoopClientMapCharacterPlace& place) noexcept
{
	const Host& host = Panel();
	if (!host.shown || part == Part::None || (part == Part::Hand && host.wide)) return false;
	if (part == Part::Panel)
	{
		const SGPRectangle& region = host.places.Region;
		place = {region.x, region.y, region.x + region.width - 1, region.y + region.height - 1};
		return true;
	}
	if (part == Part::Face || part == Part::Hand)
	{
		place = Of(part == Part::Face ? gCharInfoFaceRegion : gCharInfoHandRegion);
		return true;
	}
	const GUI_BUTTON* const button = ButtonOf(ButtonOf(host, part));
	if (!button) return false;
	place = Of(button->Area);
	return true;
}

CoopClientMapCharacterPart CoopClientMapCharacterAt(std::int32_t x, std::int32_t y) noexcept
{
	for (const Part part : {Part::Contract, Part::Previous, Part::Next, Part::Face, Part::Hand, Part::Panel})
	{
		// Under the pre-battle panel only the panel's place is left of it.
		if (Panel().covered && part != Part::Panel) continue;
		Place place;
		if (CoopClientMapCharacterPlaceOf(part, place) && Within(place, x, y)) return part;
	}
	return Part::None;
}

const wchar_t* CoopClientMapCharacterTip(std::int32_t x, std::int32_t y, std::int32_t& left, std::int32_t& top) noexcept
{
	const Host& host = Panel();
	if (!host.shown || host.covered || !Selected()) return nullptr;
	const auto told = [&](const MOUSE_REGION& region, const wchar_t*& text) {
		if (!Within(Of(region), x, y)) return false;
		left = region.RegionTopLeftX;
		top = region.RegionTopLeftY;
		text = region.FastHelpText;
		return true;
	};
	const wchar_t* text = nullptr;
	for (const Part part : {Part::Contract, Part::Previous, Part::Next})
		if (const GUI_BUTTON* const button = ButtonOf(ButtonOf(host, part)); button && told(button->Area, text)) return text;
	for (const MOUSE_REGION* const region : {&gMapStatusBarsRegion, &gContractIconRegion, &gInsuranceIconRegion, &gDepositIconRegion})
		if (told(*region, text)) return text;
	if (!host.wide && told(gCharInfoHandRegion, text)) return InventoryOpens() ? text : nullptr;
	return told(gCharInfoFaceRegion, text) ? text : nullptr;
}

void BindCoopClientMapInventory(CoopClientMapInventoryHost host) noexcept { Panel().inventory = host; }

bool ToggleCoopClientMapInventory(TacticalEntityId merc) noexcept
{
	if (!merc.valid() || !InventoryOpens()) return false;
	try { Panel().inventory(merc); }
	catch (...) { return false; }
	return true;
}
