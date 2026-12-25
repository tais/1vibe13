#include "CoopClientAutoResolve.h"

#include "Animation Data.h"
#include "Auto Resolve Internal.h"
#include "CoopClientBook.h"
#include "Font Control.h"
#include "FullEngineCoopClientMapAssignPanel.h"
#include "FullEngineCoopClientRuntime.h"
#include "input.h"
#include "local.h"
#include "MemMan.h"
#include "mousesystem.h"
#include "Music Control.h"
#include "Overhead Types.h"
#include "PreBattle Interface.h"
#include "Render Dirty.h"
#include "Soldier Control.h"
#include "Soldier Profile.h"
#include "Sound Control.h"
#include "TacticalActor.h"
#include "TacticalActorBattleSounds.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"
#include "WordWrap.h"
#include "english.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

using namespace CoopSession;
using namespace CoopAutoResolveWindow;

namespace
{
using Kind = CoopAutoResolveKind;
using Rect = CoopClientAutoResolveDrawn::Rect;

constexpr std::uint64_t HelpDelayMilliseconds = 600; // gsFastHelpDelay
// Of the sound sets there are (TacticalActorBattleSounds.cpp).
constexpr std::uint8_t VoiceSets = 8;

// AutoBtns.sti's frames, not pressed and pressed, and the places (CreateAutoResolveButtons).
struct ButtonPlace { std::uint16_t up, down; std::int32_t x, y; AUTORESOLVE_WORD word; };
constexpr std::array<ButtonPlace, Buttons> Places = {{
	{0, 7, 11, 274, AR_WORD_NONE}, {1, 8, 11, 240, AR_WORD_NONE}, {2, 9, 51, 240, AR_WORD_NONE}, {3, 10, 91, 240, AR_WORD_NONE},
	{4, 11, 21, 257, AR_WORD_NONE}, {5, 12, 81, 257, AR_WORD_NONE}, {6, 13, 11, 245, AR_WORD_NONE},
	{14, 15, 51, 274, AR_WORD_RETREAT}, {14, 15, 51, 245, AR_WORD_DONE}, {16, 17, 25, 245, AR_WORD_DONE}}};

struct Window
{
	bool open = false;
	std::uint64_t pages = 0;
	CoopAutoResolveFight fight;
	CoopAutoResolveState state;
	std::vector<std::unique_ptr<TacticalActor>> actors;
	std::vector<std::uint8_t> hits[3];
	UINT32 buttonPicture = 0;
	bool haveButtons = false;
	// The opening: the map without the window, and the window alone.
	UINT32 behind = 0, alone = 0;
	bool haveSurfaces = false;
	std::uint64_t openedAt = 0;
	std::size_t pressed = Buttons;
	INT32 pressedMerc = -1;
	std::size_t helpButton = Buttons;
	std::uint64_t helpSince = 0;
	bool endPlayed = false;
	UINT8 encounterBefore = 0;
};
Window window;
CoopAutoResolveSoundReader sounds;
// This battle's window was open already: no second opening after a lost connection.
std::uint64_t lastFight = 0;
// Stock's OK box over the window.
std::wstring box;
std::int32_t boxPressed = -1;
CoopClientAutoResolveDrawn drawn;

UINT32 CellFlags(Kind kind) noexcept
{
	switch (kind)
	{
		case Kind::Merc: return CELL_MERC;
		case Kind::Epc: return CELL_MERC | CELL_EPC;
		case Kind::Robot: return CELL_MERC | CELL_ROBOT;
		case Kind::Militia: return CELL_MILITIA;
		case Kind::Elite: return CELL_ELITE;
		case Kind::Troop: return CELL_TROOP;
		case Kind::Administrator: return CELL_ADMIN;
		case Kind::Tank: return CELL_TANK;
		case Kind::Jeep: return CELL_JEEP;
		case Kind::EnemyRobot: return CELL_ENEMYROBOT;
		case Kind::AdultFemale: return CELL_AF_CREATURE;
		case Kind::AdultMale: return CELL_AM_CREATURE;
		case Kind::YoungFemale: return CELL_YF_CREATURE;
		case Kind::YoungMale: return CELL_YM_CREATURE;
		case Kind::Bloodcat: return CELL_BLOODCAT;
		case Kind::Zombie: return CELL_ZOMBIE;
		case Kind::Bandit: return CELL_BANDIT;
	}
	return CELL_TROOP;
}

TacticalActor* NewActor(INT8 team)
{
	window.actors.push_back(std::make_unique<TacticalActor>());
	TacticalActor* const actor = window.actors.back().get();
	actor->roster().team() = team;
	actor->identity().profile() = NO_PROFILE;
	actor->position().gridNo() = NOWHERE; // a voice comes from the middle
	actor->morale().morale() = 50;
	return actor;
}

void FillOthers(SOLDIERCELL* cells, std::size_t count, const std::vector<CoopAutoResolveOther>& known, INT8 team)
{
	// Stock draws no more than the server tells about. The others only have to be somebody.
	TacticalActor* const nobody = count > known.size() ? NewActor(team) : nullptr;
	HVOBJECT faces = nullptr;
	const std::uint16_t faceCount = GetVideoObject(&faces, gpAR->iFaces) && faces ? faces->usNumberOfObjects : 0;
	for (std::size_t i = 0; i < count; ++i)
	{
		cells[i].uiVObjectID = gpAR->iFaces;
		if (i >= known.size()) { cells[i].pSoldier = nobody; continue; }
		const CoopAutoResolveOther& other = known[i];
		TacticalActor* const actor = NewActor(team);
		cells[i].pSoldier = actor;
		cells[i].usIndex = other.face < faceCount ? other.face : 0;
		cells[i].uiFlags = CellFlags(other.cell);
		actor->identity().bodyType() = other.body;
		actor->dialogue().battleSoundSet() = other.voice < VoiceSets ? other.voice : 0;
		if (other.soldier == Kind::Zombie) actor->roster().soldierClass() = SOLDIER_CLASS_ZOMBIE;
		if (other.soldier == Kind::EnemyRobot)
		{
			cells[i].usIndex = 0;
			LoadAutoResolveMercFace(&cells[i], FALSE, other.face);
		}
	}
}

void Close() noexcept
{
	if (!window.open) return;
	for (const UINT32 surface : {window.behind, window.alone})
		if (window.haveSurfaces) DeleteVideoSurfaceFromIndex(surface);
	if (window.haveButtons) DeleteVideoObjectFromIndex(window.buttonPicture);
	if (gpAR)
	{
		for (std::size_t i = 0; i < window.fight.mercs.size(); ++i) DeleteVideoObjectFromIndex(gpMercs[i].uiVObjectID);
		for (std::size_t i = 0; i < window.fight.enemies.size(); ++i)
			if (gpEnemies[i].uiVObjectID != static_cast<UINT32>(gpAR->iFaces)) DeleteVideoObjectFromIndex(gpEnemies[i].uiVObjectID);
		DeleteVideoObjectFromIndex(gpAR->iPanelImages);
		DeleteVideoObjectFromIndex(gpAR->iFaces);
		DeleteVideoObjectFromIndex(gpAR->iIndent);
		DeleteVideoSurfaceFromIndex(gpAR->iInterfaceBuffer);
		MemFree(gpAR); gpAR = nullptr;
		MemFree(gpMercs); gpMercs = nullptr;
		MemFree(gpCivs); gpCivs = nullptr;
		MemFree(gpEnemies); gpEnemies = nullptr;
	}
	gfAutoResolveWatched = false;
	SetEnemyEncounterCode(window.encounterBefore);
	window = {};
	box.clear();
	boxPressed = -1;
	drawn = {};
}

bool ScreenSurface(UINT32& index) noexcept
{
	VSURFACE_DESC description{};
	UINT16 width = 0, height = 0;
	UINT8 depth = 0;
	GetCurrentVideoSettings(&width, &height, &depth);
	description.fCreateFlags = VSURFACE_CREATE_DEFAULT | VSURFACE_SYSTEM_MEM_USAGE;
	description.usWidth = SCREEN_WIDTH;
	description.usHeight = SCREEN_HEIGHT;
	description.ubBitDepth = depth;
	return AddVideoSurface(&description, &index) != FALSE;
}

void Open(const CoopAutoResolveFight& fight)
{
	window = {};
	window.open = true;
	window.fight = fight;
	window.encounterBefore = GetEnemyEncounterCode();
	SetEnemyEncounterCode(fight.encounterCode);
	gfAutoResolveWatched = true;
	AllocateAutoResolveState(fight.x, fight.y);
	gpAR->fEnteringAutoResolve = FALSE;
	gpAR->ubMercs = static_cast<UINT16>(fight.mercs.size());
	gpAR->ubCivs = fight.militiaCount;
	gpAR->ubEnemies = fight.enemyCount;
	gpAR->iNumMercFaces = gpAR->iActualMercFaces = gpAR->ubMercs;
	// CalculateAutoResolveInfo: more mercs, less room for the militia.
	giMaxMilitiaToRender = 50 - ((gpAR->ubMercs + 4) / 5) * 5;
	giMaxMilitiaToRender = (std::min)(giMaxMilitiaToRender, static_cast<INT32>(fight.militia.size()));
	giMaxEnemiesToRender = static_cast<INT32>((std::min)(MaximumCoopAutoResolveEnemies, fight.enemies.size()));
	LoadAutoResolvePictures();
	for (std::size_t i = 0; i < fight.mercs.size(); ++i)
	{
		const CoopAutoResolveMerc& merc = fight.mercs[i];
		TacticalActor* const actor = NewActor(OUR_TEAM);
		actor->identity().profile() = merc.profile;
		actor->identity().bodyType() = merc.body;
		const std::size_t length = (std::min)(merc.name.size(), std::size_t(SOLDIER_NAME_LENGTH - 1));
		std::copy_n(merc.name.data(), length, actor->identity().name());
		actor->identity().name()[length] = L'\0';
		gpMercs[i].pSoldier = actor;
		if (merc.profile != NO_PROFILE) gMercProfiles[merc.profile].usVoiceIndex = merc.voice;
		LoadAutoResolveMercFace(&gpMercs[i], merc.imp, merc.face);
	}
	CalculateRowsAndColumns();
	// Stock's places for the cells, without its mouse areas for the mercs.
	gfHeadlessAutoResolve = true;
	CalculateSoldierCells(FALSE);
	gfHeadlessAutoResolve = false;
	for (std::size_t i = 0; i < fight.mercs.size(); ++i) gpMercs[i].uiFlags = CellFlags(fight.mercs[i].kind);
	FillOthers(gpCivs, gpAR->ubCivs, fight.militia, MILITIA_TEAM);
	FillOthers(gpEnemies, gpAR->ubEnemies, fight.enemies, ENEMY_TEAM);
	BuildInterfaceBuffer();
	gpAR->bVerticalOffset = (240 - gpAR->sHeight / 2) > 120 ? -40 : 0;
	VOBJECT_DESC picture{};
	picture.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::strncpy(picture.ImageFile, "Interface\\AutoBtns.sti", sizeof(picture.ImageFile) - 1);
	window.haveButtons = AddVideoObject(&picture, &window.buttonPicture) != FALSE;
	if (!window.haveButtons) std::fputs("[co-op client] the autoresolve buttons could not be loaded\n", stderr);
	if (fight.fight != lastFight)
	{
		window.haveSurfaces = ScreenSurface(window.behind);
		if (window.haveSurfaces && !ScreenSurface(window.alone))
		{
			DeleteVideoSurfaceFromIndex(window.behind);
			window.haveSurfaces = false;
		}
		window.openedAt = FullEngineCoopClientMessageClock();
		PlayJA2SampleFromFile(const_cast<STR8>("SOUNDS\\Laptop power up (8-11).wav"), RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
	}
	lastFight = fight.fight;
}

void SetCell(SOLDIERCELL& cell, const CoopAutoResolveCell& now, std::uint8_t& hits, bool first) noexcept
{
	cell.pSoldier->vitals().health() = static_cast<INT8>((std::min)(now.life, std::uint8_t(127)));
	cell.pSoldier->vitals().maximumHealth() = static_cast<INT8>((std::min)(now.lifeMax, std::uint8_t(127)));
	cell.uiFlags &= ~(CELL_RETREATING | CELL_RETREATED | CELL_SURRENDERED);
	if (now.flags & CoopAutoResolveCell::Retreating) cell.uiFlags |= CELL_RETREATING;
	if (now.flags & CoopAutoResolveCell::Retreated) cell.uiFlags |= CELL_RETREATED;
	if (now.flags & CoopAutoResolveCell::LaidDownArms) cell.uiFlags |= CELL_SURRENDERED;
	if (!first && now.hits != hits) cell.uiFlags |= CELL_HITBYATTACKER;
	hits = now.hits;
}

void Update(const CoopAutoResolveState& state)
{
	const bool first = window.hits[0].size() != state.mercs.size() || window.hits[1].size() != state.militia.size() ||
		window.hits[2].size() != state.enemies.size() || window.state.fight != state.fight;
	window.hits[0].resize(state.mercs.size());
	window.hits[1].resize(state.militia.size());
	window.hits[2].resize(state.enemies.size());
	for (std::size_t i = 0; i < state.mercs.size(); ++i)
	{
		const auto& merc = state.mercs[i];
		SetCell(gpMercs[i], merc.cell, window.hits[0][i], first);
		TacticalActor& actor = *gpMercs[i].pSoldier;
		actor.vitals().bleeding() = static_cast<INT8>((std::min)(merc.bleeding, std::uint8_t(127)));
		actor.vitals().maximumBreath() = static_cast<INT8>((std::min)(merc.breathMax, std::uint8_t(100)));
		actor.morale().morale() = static_cast<INT8>((std::min)(merc.morale, std::uint8_t(100)));
	}
	for (std::size_t i = 0; i < state.militia.size(); ++i) SetCell(gpCivs[i], state.militia[i], window.hits[1][i], first);
	for (std::size_t i = 0; i < state.enemies.size(); ++i) SetCell(gpEnemies[i], state.enemies[i], window.hits[2][i], first);
	gpAR->ubAliveMercs = state.aliveMercs;
	gpAR->ubAliveCivs = state.aliveMilitia;
	gpAR->ubAliveEnemies = state.aliveEnemies;
	gpAR->ubBattleStatus = static_cast<BOOLEAN>(state.status);
	gpAR->uiTotalElapsedBattleTimeInMilliseconds = state.elapsedMilliseconds;
	gpAR->fPendingSurrender = state.surrenderAsked;
	gpAR->fPaused = state.paused;
	window.state = state;
	// HandleAutoResolveBattleEnd's music.
	if (state.status == CoopAutoResolveStatus::Fighting || window.endPlayed) return;
	window.endPlayed = true;
	if (state.status == CoopAutoResolveStatus::Retreat) return;
	SetMusicMode(state.status == CoopAutoResolveStatus::Victory ? MUSIC_TACTICAL_VICTORY : MUSIC_TACTICAL_DEATH);
	// It begins silent, and stock's fading in needs the game clock, which stands still here.
	MusicSetVolume(MusicGetVolume());
}

void Cry(const SOLDIERCELL* cells, std::size_t count, const CoopAutoResolveSound& sound)
{
	if (sound.cell >= count || !cells[sound.cell].pSoldier) return;
	TacticalActor& actor = *cells[sound.cell].pSoldier;
	// The client's game clock stands still: stock would take every cry for a repeated one.
	actor.dialogue().previousBattleSound() = -1;
	(void)TacticalActorBattleSounds::play(actor, static_cast<UINT8>((std::min)(sound.sound, std::uint16_t(255))));
}

void Play(const CoopAutoResolveSounds* page)
{
	for (const CoopAutoResolveSound& sound : sounds.take(page))
		switch (sound.kind)
		{
			case CoopAutoResolveSoundKind::Sample:
				if (sound.sound < NUM_SAMPLES) PlayJA2Sample(sound.sound, RATE_11025, sound.volume, 1, MIDDLEPAN);
				break;
			case CoopAutoResolveSoundKind::Stream:
				if (sound.sound < NUM_SAMPLES) PlayJA2StreamingSample(sound.sound, RATE_11025, sound.volume, 1, MIDDLEPAN);
				break;
			case CoopAutoResolveSoundKind::MercVoice: Cry(gpMercs, window.fight.mercs.size(), sound); break;
			case CoopAutoResolveSoundKind::MilitiaVoice: Cry(gpCivs, window.fight.militia.size(), sound); break;
			case CoopAutoResolveSoundKind::EnemyVoice: Cry(gpEnemies, window.fight.enemies.size(), sound); break;
		}
}

template <class Page>
bool ReadPage(std::uint8_t number, Page& page, bool (*read)(CoopBookReader&, Page&))
{
	const CoopBookPage* const from = CoopClientBookPage(CoopBookChapter::AutoResolve, number);
	if (!from || from->bytes.empty()) return false;
	CoopBookReader reader(from->bytes);
	return read(reader, page);
}

bool Inside(const Rect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return rect.width > 0 && x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
}

// QuickCreateButton's area: from its place, as large as its picture.
Rect ButtonRect(std::size_t button) noexcept
{
	Rect rect;
	HVOBJECT picture = nullptr;
	if (!window.haveButtons || !GetVideoObject(&picture, window.buttonPicture) || !picture || !picture->pETRLEObject) return rect;
	const ButtonPlace& place = Places[button];
	rect.x = gpAR->sCenterStartX + place.x;
	rect.y = iScreenHeightOffset + place.y + gpAR->bVerticalOffset;
	for (const std::uint16_t frame : {place.up, place.down})
	{
		if (frame >= picture->usNumberOfObjects) return {};
		const ETRLEObject& part = picture->pETRLEObject[frame];
		rect.width = (std::max)(rect.width, static_cast<std::int32_t>(part.usWidth + part.sOffsetX) + 1);
		rect.height = (std::max)(rect.height, static_cast<std::int32_t>(part.usHeight + part.sOffsetY) + 1);
	}
	return rect;
}

std::size_t ButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	const ButtonStates states = ButtonsOf(window.fight, window.state);
	for (std::size_t i = 0; i < Buttons; ++i)
		if (states[i].shown && Inside(ButtonRect(i), x, y)) return i;
	return Buttons;
}

INT32 MercAt(std::int32_t x, std::int32_t y) noexcept
{
	for (INT32 i = 0; i < gpAR->ubMercs; ++i)
		if (Inside({gpMercs[i].xp, gpMercs[i].yp, 51, 45}, x, y)) return i;
	return -1;
}

// Stock's shade over a disabled button with a label, and its hatch over one without.
void Dim(const Rect& rect, bool hatch) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = rect.x;
	clip.iTop = rect.y;
	clip.iRight = rect.x + rect.width - 2;
	clip.iBottom = rect.y + rect.height - 2;
	if (hatch) Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	else Blt16BPPBufferShadowRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

void DrawButtons() noexcept
{
	HVOBJECT picture = nullptr;
	if (!window.haveButtons || !GetVideoObject(&picture, window.buttonPicture) || !picture) return;
	const ButtonStates states = ButtonsOf(window.fight, window.state);
	drawn.states = states;
	for (std::size_t i = 0; i < Buttons; ++i)
	{
		drawn.buttons[i] = states[i].shown ? ButtonRect(i) : Rect{};
		if (!states[i].shown) continue;
		const Rect& rect = drawn.buttons[i];
		if (rect.width <= 0) continue;
		const bool held = states[i].enabled && window.pressed == i;
		const bool down = held || states[i].down;
		BltVideoObject(FRAME_BUFFER, picture, down ? Places[i].down : Places[i].up, rect.x, rect.y, VO_BLT_SRCTRANSPARENCY, nullptr);
		if (STR16 const word = AutoResolveWord(Places[i].word); word && word[0])
		{
			// DrawTextOnButton: centred, and one further while the button is down.
			const std::int32_t width = rect.width - 1, height = rect.height - 1, shift = down ? 1 : 0;
			SetFontDestBuffer(FRAME_BUFFER, rect.x + 3, rect.y + 2, rect.x + width - 3, rect.y + height - 2, FALSE);
			SetFont(BLOCKFONT2);
			SetFontBackground(FONT_MCOLOR_BLACK);
			SetFontForeground(169);
			SetFontShadow(FONT_NEARBLACK);
			mprintf(rect.x + 3 + (width - 6 - StringPixLength(word, BLOCKFONT2)) / 2 + shift,
				rect.y + 2 + (height - GetFontHeight(BLOCKFONT2)) / 2 - 1 + shift, L"%s", word);
			SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		}
		if (!states[i].enabled) Dim(rect, Places[i].word == AR_WORD_NONE);
	}
}

// DetermineBandageButtonState's help, stock's way: after a moment under the mouse.
void DrawHelp(std::uint64_t now) noexcept
{
	const std::size_t over = ButtonAt(gusMouseXPos, gusMouseYPos);
	if (over != window.helpButton) { window.helpButton = over; window.helpSince = now; }
	if (over != static_cast<std::size_t>(Button::Bandage) || now - window.helpSince < HelpDelayMilliseconds) return;
	AUTORESOLVE_WORD word = AR_WORD_NONE;
	switch (window.state.bandage)
	{
		case CoopAutoResolveBandage::None: return;
		case CoopAutoResolveBandage::NobodyBleeds: word = AR_WORD_NOBODY_BLEEDS; break;
		case CoopAutoResolveBandage::NoDoctor: word = AR_WORD_NO_DOCTOR; break;
		case CoopAutoResolveBandage::NoKit: word = AR_WORD_NO_KIT; break;
		case CoopAutoResolveBandage::Allowed: word = AR_WORD_BANDAGE; break;
	}
	const Rect rect = ButtonRect(over);
	MOUSE_REGION region{};
	region.uiFlags = MSYS_FASTHELP | MSYS_GOT_BACKGROUND;
	region.RegionTopLeftX = static_cast<INT16>(rect.x);
	region.RegionTopLeftY = static_cast<INT16>(rect.y);
	region.RegionBottomRightX = static_cast<INT16>(rect.x + rect.width - 1);
	region.RegionBottomRightY = static_cast<INT16>(rect.y + rect.height - 1);
	region.FastHelpText = AutoResolveWord(word);
	if (region.FastHelpText) DisplayFastHelp(&region);
}

void DrawWindow(std::uint64_t now) noexcept
{
	const bool fighting = window.state.status == CoopAutoResolveStatus::Fighting && !window.state.surrenderOffered;
	const INT32 over = fighting && box.empty() ? MercAt(gusMouseXPos, gusMouseYPos) : -1;
	for (INT32 i = 0; i < gpAR->ubMercs; ++i)
	{
		gpMercs[i].uiFlags &= ~CELL_SHOWRETREATTEXT;
		if (i == over && window.fight.mercs[i].mine) gpMercs[i].uiFlags |= CELL_SHOWRETREATTEXT;
	}
	gpAR->fRenderAutoResolve = TRUE;
	guiAutoResolveClock = static_cast<UINT32>(now) | 1u;
	RenderAutoResolve();
	guiAutoResolveClock = 0;
	if (window.state.surrenderOffered && !window.state.surrenderAsked)
		DisplayWrappedString(static_cast<UINT16>(gpAR->sCenterStartX + 16), static_cast<UINT16>(iScreenHeightOffset + 230 + gpAR->bVerticalOffset),
			108, 2, static_cast<UINT8>(FONT10ARIAL), FONT_YELLOW,
			const_cast<STR16>(L"The enemy offers to take prisoners. Waiting for the other player's answer."), FONT_BLACK, FALSE, LEFT_JUSTIFIED);
	DrawButtons();
}

// The window grows out of the pre-battle panel, the rest of the screen as it is.
bool DrawOpening(std::uint64_t now) noexcept
{
	if (!window.haveSurfaces) return false;
	const std::int32_t percentage = OpeningPercentage(now - window.openedAt);
	if (percentage >= 100)
	{
		DeleteVideoSurfaceFromIndex(window.behind);
		DeleteVideoSurfaceFromIndex(window.alone);
		window.haveSurfaces = false;
		return false;
	}
	SGPRect from = gpAR->Rect, to;
	const std::int32_t width = from.iRight - from.iLeft + 1, height = from.iBottom - from.iTop + 1;
	BlitBufferToBuffer(FRAME_BUFFER, window.behind, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	DrawWindow(now);
	BlitBufferToBuffer(FRAME_BUFFER, window.alone, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	BlitBufferToBuffer(window.behind, FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	const std::int32_t startX = 59 + xResOffset, startY = 69 + yResOffset;
	const std::int32_t endX = from.iLeft + gpAR->sWidth / 2, endY = from.iTop + gpAR->sHeight / 2;
	const std::int32_t x = startX + (endX - startX + 1) * percentage / 100, y = startY + (endY - startY + 1) * percentage / 100;
	to.iLeft = x - width * percentage / 200;
	to.iRight = to.iLeft + (std::max)(width * percentage / 100, 1);
	to.iTop = y - height * percentage / 200;
	to.iBottom = to.iTop + (std::max)(height * percentage / 100, 1);
	BltStretchVideoSurface(FRAME_BUFFER, window.alone, 0, 0, 0, &from, &to);
	return true;
}

void ShadeScreen() noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SGPRect all;
	all.iLeft = all.iTop = 0;
	all.iRight = SCREEN_WIDTH;
	all.iBottom = SCREEN_HEIGHT;
	Blt16BPPBufferShadowRect(reinterpret_cast<PIXEL*>(buffer), pitch, &all);
	UnLockVideoSurface(FRAME_BUFFER);
}

bool Send(CoopAutoResolveOrder order, bool yes = false, const CoopAutoResolveMerc* merc = nullptr) noexcept
{
	try
	{
		CoopAutoResolveRequest request;
		request.fight = window.fight.fight;
		request.yes = yes;
		if (merc) { request.slot = merc->slot; request.incarnation = merc->incarnation; }
		CoopBookWriter bytes;
		WriteCoopAutoResolveRequest(bytes, order, request);
		return SendCoopClientBookOrder(CoopAutoResolveOrderKind(order), bytes);
	}
	catch (...) { return false; }
}

void DrawBox() noexcept
{
	if (box.empty()) return;
	FullEngineCoopClientMapAssignMessageView message;
	message.text = box.c_str();
	message.ok = AutoResolveWord(AR_WORD_OK);
	message.pressed = boxPressed;
	message.wholeScreen = true;
	RenderFullEngineCoopClientMapAssignMessage(&message);
	drawn.box = GetFullEngineCoopClientMapAssignDrawn().message;
	if (!drawn.box) box.clear(); // nor a box nobody can see
}
}

bool CoopAutoResolveOffered(const CoopCampaignStatus& battle) noexcept
{
	return battle.arrival.nativeAutoResolve && !CoopClientBookOrderPending();
}

void BeginCoopAutoResolve(const CoopCampaignStatus& battle) noexcept
{
	try
	{
		CoopAutoResolveRequest request;
		request.fight = battle.arrival.decision;
		CoopBookWriter bytes;
		WriteCoopAutoResolveRequest(bytes, CoopAutoResolveOrder::Start, request);
		(void)SendCoopClientBookOrder(CoopAutoResolveOrderKind(CoopAutoResolveOrder::Start), bytes);
	}
	catch (...) {}
}

bool ServeCoopClientAutoResolve() noexcept
{
	try
	{
		const std::uint64_t pages = CoopClientBookChanges(CoopBookChapter::AutoResolve);
		if (window.open && pages == window.pages) return true;
		if (!CoopClientBookPage(CoopBookChapter::AutoResolve, CoopAutoResolveFightPage))
		{
			Close();
			sounds.take(nullptr);
			return false;
		}
		CoopAutoResolveFight fight;
		CoopAutoResolveState state;
		if (!ReadPage(CoopAutoResolveFightPage, fight, ReadCoopAutoResolveFight) ||
			!ReadPage(CoopAutoResolveStatePage, state, ReadCoopAutoResolveState) || !CoopAutoResolveStateFits(fight, state))
			return window.open; // the pages of one moment come one after the other
		const bool same = window.open && window.fight.fight == fight.fight && window.fight.mercs.size() == fight.mercs.size() &&
			window.fight.militia.size() == fight.militia.size() && window.fight.enemies.size() == fight.enemies.size();
		if (!same)
		{
			Close();
			Open(fight);
		}
		window.fight = std::move(fight); // a merc may have changed hands
		window.pages = pages;
		Update(state);
		CoopAutoResolveSounds heard;
		if (ReadPage(CoopAutoResolveSoundPage, heard, ReadCoopAutoResolveSounds)) Play(&heard);
		return true;
	}
	catch (...)
	{
		Close();
		return false;
	}
}

void HandleCoopClientAutoResolveInput(const InputAtom& event) noexcept
{
	if (!window.open) return;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (!box.empty())
	{
		bool ok = kind == KEY_DOWN &&
			(event.usParam == ENTER || event.usParam == ESC || event.usParam == 'n' || event.usParam == 'o');
		if (kind == LEFT_BUTTON_DOWN) boxPressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
		else if (kind == LEFT_BUTTON_UP)
		{
			ok = boxPressed >= 0 && boxPressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y);
			boxPressed = -1;
		}
		if (ok) box.clear();
		return;
	}
	if (window.haveSurfaces) return; // it is still opening
	const bool fighting = window.state.status == CoopAutoResolveStatus::Fighting && !window.state.surrenderOffered;
	if (kind == KEY_DOWN && event.usParam == SPACE && fighting)
	{
		(void)Send(window.state.paused ? CoopAutoResolveOrder::Play : CoopAutoResolveOrder::Pause);
		return;
	}
	if (kind == LEFT_BUTTON_DOWN)
	{
		const std::size_t button = ButtonAt(x, y);
		window.pressed = button < Buttons && ButtonsOf(window.fight, window.state)[button].enabled ? button : Buttons;
		window.pressedMerc = button < Buttons ? -1 : MercAt(x, y);
		return;
	}
	if (kind != LEFT_BUTTON_UP) return;
	const std::size_t pressed = window.pressed;
	const INT32 merc = window.pressedMerc;
	window.pressed = Buttons;
	window.pressedMerc = -1;
	if (pressed < Buttons && ButtonAt(x, y) == pressed)
		(void)Send(OrderOf(static_cast<Button>(pressed)), pressed == static_cast<std::size_t>(Button::Yes));
	else if (merc >= 0 && fighting && MercAt(x, y) == merc)
	{
		// Stock takes no second click on somebody who is leaving already.
		if (!(gpMercs[merc].uiFlags & (CELL_RETREATING | CELL_RETREATED)))
			(void)Send(CoopAutoResolveOrder::RetreatMerc, false, &window.fight.mercs[merc]);
	}
}

void RenderCoopClientAutoResolve() noexcept
{
	if (!ServeCoopClientAutoResolve()) return; // the pages went with the connection
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	drawn = {};
	drawn.shown = true;
	drawn.fight = window.fight.fight;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	ShadeScreen();
	if (!DrawOpening(now))
	{
		DrawWindow(now);
		if (box.empty()) DrawHelp(now);
		DrawBox();
	}
	SetFontShadow(FONT_MCOLOR_BLACK);
	SetFontBackground(FONT_MCOLOR_BLACK);
}

bool TakeCoopClientAutoResolveAnswer(const CoopBookAnswer& answer)
{
	if (!window.open) return false;
	if (answer.outcome == CoopBookOutcome::Applied)
	{
		if (answer.kind != CoopAutoResolveOrderKind(CoopAutoResolveOrder::Bandage) || !answer.detail) return true;
		// AutoBandageMercs' box.
		if (const STR16 text = AutoResolveWord(answer.detail == 1 ? AR_WORD_ALL_BANDAGED : AR_WORD_SOME_STILL_BLEED)) box = text;
		return true;
	}
	// The message list is behind the window. What is only too late shows itself.
	if (answer.outcome == CoopBookOutcome::Stale && answer.text.empty()) return true;
	if (const wchar_t* const text = CoopClientBookAnswerText(answer)) box = text;
	return true;
}

const CoopClientAutoResolveDrawn& GetCoopClientAutoResolveDrawn() noexcept { return drawn; }
