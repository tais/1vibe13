#ifndef COOP_CLIENT_SQUAD_ORDERS_H
#define COOP_CLIENT_SQUAD_ORDERS_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopBook.h>

#include <cstddef>
#include <cstdint>

struct InputAtom;
struct FullEngineCoopClientPresentationClick;

// The chapter SquadOrders on the player's side (Multiplayer/CoopSquadOrders.h): stock's
// rubber band and the orders to everybody it picked, the move of the whole squad, X to
// exchange places, the militia menu, the ways into turns and back, and the pause that
// both players share.

// What the tactical screen knows this moment.
struct CoopClientSquadView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	const TacticalEntityId* own = nullptr;
	std::size_t ownCount = 0;
	std::uint64_t world = 0;
	TacticalEntityId selected;
	bool mayAct = false;    // the selected merc takes an order now
	bool keys = false;      // no panel, menu or question is open: stock's tactical keys work
	bool moveMode = false;  // and the move cursor is up: a click on the ground walks
	bool look = false;      // stock's look cursor is up
	bool talk = false;      // the Talk button's cursor is up
	bool running = false;
	bool turnBased = false; // a battle in turns
	bool formation = false; // stock's option to move in formation
};
// What this file asks the screen to do.
struct CoopClientSquadHands
{
	bool (*select)(TacticalEntityId merc) = nullptr;
	void (*toggleRunning)() = nullptr;
	void (*putCursorAway)() = nullptr; // the look and the talk cursor
	void (*tell)(const wchar_t* text) = nullptr;
	void (*turnGivenAway)() = nullptr;
};
// Stock's words. The screen has them; this file must not add another user of the table.
struct CoopClientSquadWords
{
	const wchar_t* pathBlocked = nullptr;     // one %s
	const wchar_t* tooFewPoints = nullptr;
	const wchar_t* noSuchStance = nullptr;    // one %s
	const wchar_t* cannotMoveThere = nullptr;
	const wchar_t* refusesToMove = nullptr;   // one %s
	const wchar_t* personRefuses = nullptr;
	const wchar_t* noPath = nullptr;
	const wchar_t* doesNotSee = nullptr;      // one %s
	const wchar_t* cannotSpeak = nullptr;     // one %s
	const wchar_t* squadSneaks = nullptr;
	const wchar_t* squadWalks = nullptr;
	const wchar_t* noEnemies = nullptr;
	const wchar_t* sneakingOff = nullptr;
	const wchar_t* const* militiaLines = nullptr;
};
// The order of stock's X, for the click that means it too: whether these two may change
// places as far as this screen knows, and the order.
bool CoopClientMayExchange(const CoopClientSquadView& view, TacticalEntityId other) noexcept;
bool ExchangeCoopClientPlaces(const CoopClientSquadView& view, TacticalEntityId other) noexcept;
void AttachCoopClientSquadOrders(const CoopClientSquadWords& words, const CoopClientSquadHands& hands) noexcept;

// Once a frame, before the frame's input; null while no sector is shown.
void ServeCoopClientSquadOrders(const CoopClientSquadView* view) noexcept;
// True when the event was this file's. The first: before the screen reads the event at
// all. The second: a click on a face or into the sector. The third: a click on the ground
// where the selected merc would walk now.
bool HandleCoopClientSquadInput(const InputAtom& event, const CoopClientSquadView& view) noexcept;
// Stock's Shift+R, for its other places: every gun of the squad is loaded.
void ReloadCoopClientSquad(const CoopClientSquadView& view) noexcept;
bool HandleCoopClientSquadClick(const InputAtom& event, const FullEngineCoopClientPresentationClick& click,
	const CoopClientSquadView& view) noexcept;
bool HandleCoopClientSquadMove(const InputAtom& event, const FullEngineCoopClientPresentationClick& click,
	const CoopClientSquadView& view) noexcept;
// Over everything else of the tactical view.
void RenderCoopClientSquadOrders() noexcept;

// Stock's "Game Paused" stands for both players; any key or click of either goes on.
bool CoopClientGamePaused() noexcept;
// As with the Pause key: a click on stock's clock.
void AskCoopClientPause() noexcept;
void HandleCoopClientPausedInput() noexcept;
// Its box alone, over the map of a loaded sector.
void RenderCoopClientPauseBox() noexcept;

// The rubber band is drawn: the view stays where it is.
bool CoopClientBandUp() noexcept;
// Both buttons are held, and the second right click made it a run.
bool CoopClientWholeSquadRuns() noexcept;

// The mouse belongs to the militia menu, or picks the tile its "Move to" goes to.
bool CoopClientMilitiaMenuUp() noexcept;
bool CoopClientMilitiaPicksTile() noexcept;

// This chapter's answers (CoopClientBook.cpp).
bool TakeCoopClientSquadAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
