#ifndef COOP_CLIENT_BATTLE_VIEW_H
#define COOP_CLIENT_BATTLE_VIEW_H

#include "CoopClientBattleCursor.h"
#include "FullEngineCoopClientHoverPolicy.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopBattleView.h>

#include <cstdint>

// What stock draws around people and under the mouse, on the co-op client: names, bars and
// role pictures, rings, footsteps and tile marks, aim cursors, the glow of enemies and
// their fading in and out, and what people wear. Stock's functions draw it, on the
// client's stand-ins; the facts a snapshot leaves out come from the book's battle view
// chapter. Main thread only.

// Where a person's fade stands (Overhead.cpp): one shade every 60 ms, between the ground's
// and nearly black.
struct CoopClientFade
{
	bool fading = false;
	// Faded out: nobody to draw any more.
	bool gone = false;
	std::uint8_t level = 0;
};
constexpr std::uint8_t CoopClientFadeDark = 12; // SHADE_MIN - 3
constexpr CoopClientFade CoopClientFadeAt(bool out, std::uint8_t ground, std::uint64_t elapsed) noexcept
{
	const std::uint8_t lit = static_cast<std::uint8_t>(ground & 0x0f);
	const std::uint64_t steps = elapsed / 60;
	if (out)
		return lit + steps >= CoopClientFadeDark ? CoopClientFade{false, true, CoopClientFadeDark}
			: CoopClientFade{true, false, static_cast<std::uint8_t>(lit + steps)};
	const std::uint64_t level = steps >= CoopClientFadeDark ? 0 : CoopClientFadeDark - steps;
	return level <= lit ? CoopClientFade{false, false, lit} : CoopClientFade{true, false, static_cast<std::uint8_t>(level)};
}

enum class CoopClientRing : std::uint8_t { None, Other, Chosen };

// The mouse as the Screen found it this frame.
struct CoopClientBattlePointer
{
	std::uint64_t worldGeneration = 0;
	TacticalEntityId selected;
	// The person drawn under the mouse, and the ring under them.
	TacticalEntityId hovered;
	CoopClientRing ring = CoopClientRing::None;
	// 1 CATCH, 2 GIVE, 3 RELOAD, 4 PASS above the person, as gfUIMouseOnValidCatcher; 0 none.
	std::uint8_t offer = 0;
	// Stock's cursor, CoopClientOwnCursor for the client's own picture.
	std::uint16_t cursor = CoopClientOwnCursor;
	// The tile under the mouse, or of the person there; -1 none.
	std::int32_t grid = -1;
	bool roofView = false;
	bool stealth = false;
	// The merc cannot pay the move, or there is no way.
	bool noPoints = false;
	// The path, the tile the merc acts from, and that tile's mark once the click counts.
	bool path = false;
	CoopSession::CoopBattlePointer answer;
	bool actionLocked = false;
	// A door or a crate that answers a click; -1 none.
	std::int32_t interactive = -1;
	// A shot at the locked target has no way there, or not that far.
	bool aimed = false;
	bool blocked = false;
	bool outOfRange = false;
};

// Picks up the mouse for the next picture of the world. Returns whether the mouse cursor
// is drawn: false leaves it to the caller.
bool ShowCoopClientBattlePointer(const CoopClientBattlePointer& pointer) noexcept;
// The number of a confirmed move stands on its tile.
void ShowCoopClientBattleTileNumber(std::int16_t number, bool dark) noexcept;
// Whether two tiles lie at different heights (stock's floating cross).
bool CoopClientBattleHeightsDiffer(std::int32_t left, std::int32_t right) noexcept;
bool CoopClientBattleInTalkRange(std::int32_t left, std::int32_t right) noexcept;
bool CoopClientBattleThrowingKnife(std::uint16_t item) noexcept;
// The server's last answer about the pointer, or null.
const CoopSession::CoopBattlePointer* CoopClientBattlePointerAnswer() noexcept;

// The presentation's hooks, in the order of a frame. People who just went out of sight
// are added for as long as they fade: false = nobody, use the snapshot itself.
bool AddCoopClientLeavingPeople(const TacticalWorldSnapshot& snapshot, TacticalWorldSnapshot& output) noexcept;
void CoopClientBattlePeopleChanged() noexcept;
// Before and after the world is drawn; `bodies` is the player's own option for layered bodies.
void BeginCoopClientBattleWorld(const TacticalWorldSnapshot& snapshot, TacticalEntityId selected, bool bodies) noexcept;
void EndCoopClientBattleWorld() noexcept;
// Stock's names, bars and role pictures; true when the hovered person has theirs.
bool DrawCoopClientBattleLabels(const TacticalWorldSnapshot& snapshot, TacticalEntityId hovered) noexcept;
// This merc of the team sees that enemy now, as the server says.
bool CoopClientBattleSees(TacticalEntityId merc, TacticalEntityId enemy) noexcept;
// The box of the actor's picture, if their stand-in has one.
void CoopClientBattlePictureBox(const TacticalActorSnapshot& actor, FullEngineCoopClientActorScreenBox& box) noexcept;
void ResetCoopClientBattleView() noexcept;

#endif
