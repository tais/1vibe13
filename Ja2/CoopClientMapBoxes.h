#ifndef JA2_COOP_CLIENT_MAP_BOXES_H
#define JA2_COOP_CLIENT_MAP_BOXES_H

#include "CoopClientMapBoxState.h"

#include "input.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace CoopSession
{
struct CoopBookAnswer;
struct CoopCampaignGroups;
struct CoopCampaignStatus;
struct CoopCampaignTeam;
}

// The co-op client's side of the chapter MapBoxes (Multiplayer/CoopMapBoxes.h): stock's OK
// boxes, its question about a leaving merc's gear and its update box over the map, the
// flashing sector and the retreat arrows on it, and what stock's pre-battle panel does
// besides showing the battle. The Screen passes stock's words, says where the player
// looks, and gives these boxes the mouse and the keys first.

enum class CoopClientBoxPlace : std::uint8_t
{
	None,          // no box may show: they wait
	Map,           // every box, over the map
	MapInBattle,   // the map while an arrival waits: only the boxes that tell something
	Tactical       // the boxes that tell something and a leaving merc's gear, over the battlefield
};
struct CoopClientMapBoxTexts
{
	const wchar_t* ok = nullptr;
	const wchar_t* rehire = nullptr;
	const wchar_t* const* updateReasons = nullptr;   // pUpdateMercStrings
	const wchar_t* updateQuestion = nullptr;
	std::array<const wchar_t*, 2> updateButtons{}, updateHelp{};
};

// Every frame, before the input: reads the chapter's pages.
void FollowCoopClientMapBoxes() noexcept;
void RenderCoopClientMapBoxes(CoopClientBoxPlace place, const CoopClientMapBoxTexts& texts) noexcept;
// True when a standing box took the event, as stock's box does.
bool HandleCoopClientMapBoxInput(const InputAtom& event) noexcept;
// Whether the last frame drew one of them.
bool CoopClientMapBoxShown() noexcept;
// The answers to the chapter's orders (Ja2/CoopClientBook.cpp).
bool TakeCoopClientMapBoxAnswer(const CoopSession::CoopBookAnswer& answer);

// An OK box of the client's own, about what this player just tried.
void TellCoopClientMapBox(const wchar_t* text) noexcept;
// Stock says something about a battle before its panel comes up. Every frame: the battle
// on the map and those words, or 0. True while its box stands and the panel has to wait.
bool HoldCoopClientMapBattle(std::uint64_t battle, const wchar_t* words) noexcept;
// Stock's words for a sector that was lost; null when the server sent none.
const wchar_t* CoopClientSectorLossWords(std::uint8_t x, std::uint8_t y) noexcept;
// What the map's clicks need to know, or null while the server has not said it.
const CoopSession::CoopMapState* CoopClientMapState() noexcept;
// "Are you sure?" was answered with yes for a living merc: the server asks about the gear
// next. False when the order could not go out.
bool AskCoopClientDismissal(const TacticalEntityId& merc) noexcept;
// A merc on this client's list whose time is up and whose contract menu has not opened by
// itself yet, or whom the player just chose to keep; invalid when there is none.
TacticalEntityId NextCoopClientContractEnd(const CoopSession::CoopCampaignTeam& team) noexcept;
void OpenedCoopClientContractEnd(const TacticalEntityId& merc) noexcept;

// On the map itself, right after it is drawn: the red flash on a sector and the arrows of
// the squads that could retreat.
struct CoopClientMapMarks
{
	CoopClientMapBoxes::Sector battle;   // while the pre-battle panel stands
	bool retreat = false;                // the mouse is in its working Retreat button
	CoopClientMapBoxes::Sector notice;   // the sector the campaign's own box is about
	const CoopSession::CoopCampaignGroups* groups = nullptr;
};
void RenderCoopClientMapMarks(const CoopClientMapMarks& marks) noexcept;

// The pre-battle panel growing out of its sector: called before the panel is drawn and
// after it, on `place`. True while it grows; until then it takes no input.
bool BeginCoopClientMapBattle(std::uint64_t battle, CoopClientMapBoxes::Sector sector,
	const CoopClientMapBoxes::Rect& place) noexcept;
void EndCoopClientMapBattle() noexcept;
bool CoopClientMapBattleGrowing() noexcept;
CoopClientMapBoxes::ListScroll& CoopClientMapBattleScroll() noexcept;

// Stock's yellow help text over a button, after stock's wait: whoever draws a button under
// the mouse wants its help this frame, and the last thing drawn is the help.
void WantCoopClientHelp(const wchar_t* text, std::int32_t buttonX, std::int32_t buttonY) noexcept;
void RenderCoopClientHelp() noexcept;

// The pre-battle panel's Autoresolve button belongs to the slice that brings autoresolve.
// It gives both functions once with SetCoopClientAutoResolve; until then the button is
// grey, as stock greys it, and its key does nothing.
struct CoopClientAutoResolve
{
	// Whether the button works for this battle now.
	bool (*ready)(const CoopSession::CoopCampaignStatus& battle) = nullptr;
	// The player pressed it, or the key A: ask the server to resolve the battle.
	void (*begin)(const CoopSession::CoopCampaignStatus& battle) = nullptr;
};
void SetCoopClientAutoResolve(const CoopClientAutoResolve& autoResolve) noexcept;
bool CoopClientAutoResolveReady(const CoopSession::CoopCampaignStatus* battle) noexcept;
void BeginCoopClientAutoResolve(const CoopSession::CoopCampaignStatus& battle) noexcept;

// What the last frame drew, for the test client.
struct CoopClientMapBoxesDrawn
{
	enum class Kind : std::uint8_t { None, Told, Gear, Update };
	Kind kind = Kind::None;
	std::uint32_t number = 0;
	std::wstring text;
	std::size_t buttons = 0;
	std::array<CoopClientMapBoxes::Rect, 3> button{};
	std::size_t mercs = 0;
	CoopClientMapBoxes::Sector flashing;
	std::array<bool, 4> retreat{};
	std::wstring help;
	// The last merc whose contract menu opened by itself.
	TacticalEntityId contractEnd{};
};
const CoopClientMapBoxesDrawn& GetCoopClientMapBoxesDrawn() noexcept;

#endif
