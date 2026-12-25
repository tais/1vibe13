#ifndef JA2_FULL_ENGINE_COOP_CLIENT_ORDER_REFUSAL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_ORDER_REFUSAL_H

#include "FullEngineCoopClientController.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopInventoryProtocol.h>

#include <cstdint>

// Nothing a player does may fail in silence: why a click or a key gives no
// order at all. What the server refuses is said by the receipt
// (FullEngineCoopClientPresentationCommandFeedback.h); this is for what the
// client itself drops. Pure: the Screen shows stock's line, or the words below
// where stock has none.
enum class FullEngineCoopClientOrderRefusal : std::uint8_t
{
	// Nothing to say: the order can go, the last one is still under way (stock's
	// wait cursor) or it is the enemy's turn (stock's banner).
	None,
	CatchingUp,  // the game is being fetched again, or an interrupt is being worked out
	ShotRunning, // the server still carries out a shot
	Unavailable, // not in this interrupt, or down: TacticalStr[MERC_IS_UNAVAILABLE_STR], the merc
	NoPoints     // a step without a point left: TacticalStr[NOT_ENOUGH_APS_STR]
};

// `needsPoints`: the order takes at least one action point (a walk, a drop).
inline FullEngineCoopClientOrderRefusal FullEngineCoopClientWhyNoOrder(
	const FullEngineCoopClientControllerView& view, TacticalEntityId actor, bool needsPoints = false) noexcept
{
	using Refusal = FullEngineCoopClientOrderRefusal;
	if (view.resynchronizing) return Refusal::CatchingUp;
	const TacticalActorSnapshot* const merc = view.snapshot != nullptr ? view.snapshot->find(actor) : nullptr;
	if (merc == nullptr || view.outstandingCommandId != 0) return Refusal::None;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	const bool combat = turn.turnBased && turn.inCombat;
	if (combat && turn.activeTeam != merc->team) return Refusal::None;
	if (turn.interruptPhase == TacticalInterruptPhase::Resolving) return Refusal::CatchingUp;
	if (turn.commandsBlocked) return Refusal::ShotRunning;
	if (!merc->active || !merc->inSector || merc->life <= 0 ||
		(turn.interruptPhase == TacticalInterruptPhase::Active && !merc->interruptActionEligible))
		return Refusal::Unavailable;
	return needsPoints && combat && merc->actionPoints <= 0 ? Refusal::NoPoints : Refusal::None;
}

// The words for what stock has no line for; null for the others.
inline const wchar_t* FullEngineCoopClientOrderRefusalWords(FullEngineCoopClientOrderRefusal refusal) noexcept
{
	return refusal == FullEngineCoopClientOrderRefusal::CatchingUp ? L"Wait a moment, then try again." :
		refusal == FullEngineCoopClientOrderRefusal::ShotRunning ? L"Wait until the shot is over." : nullptr;
}

// Stock's keys that work whatever the cursor is: M, Alt+A, Alt+J and Alt+X. An
// action cursor goes first, as with Esc.
inline constexpr bool FullEngineCoopClientKeyWorksOverCursor(std::uint32_t key, bool alt) noexcept
{
	return key == 'm' ||
		(alt && (key == 'a' || key == 'A' || key == 'j' || key == 'J' || key == 'x' || key == 'X'));
}

// Stock's OUR_TEAM and MILITIA_TEAM (Overhead Types.h; the Screen checks them).
inline constexpr std::uint8_t FullEngineCoopClientOwnTeam = 0;
inline constexpr std::uint8_t FullEngineCoopClientMilitiaTeam = 3;

// Anybody the mouse means: the hovered body, else whoever stands on the tile
// on the level in view.
inline const TacticalActorSnapshot* FullEngineCoopClientPersonMeant(const TacticalWorldSnapshot& snapshot,
	TacticalEntityId hovered, std::int32_t grid, std::int8_t level) noexcept
{
	if (const TacticalActorSnapshot* const body = hovered.valid() ? snapshot.find(hovered) : nullptr) return body;
	for (const TacticalActorSnapshot& actor : snapshot.actors())
		if (actor.active && actor.inSector && actor.grid == grid && actor.level == level) return &actor;
	return nullptr;
}

// A click with the gun, fist or blade cursor when no enemy is under the mouse.
struct FullEngineCoopClientAttackClick
{
	enum class Kind : std::uint8_t
	{
		Nothing,    // the merc's own tile, or a fist or blade at nobody
		Tile,       // a shot at this tile
		OwnPeople,  // refused: stock asks first here, co-op has no such question
		OnlyEnemies // refused: a fist or a blade at somebody who is no enemy
	};
	Kind kind = Kind::Nothing;
	std::int32_t grid = -1;
	std::int8_t level = 0;
};

// Whoever else the mouse means is shot at where they stand, the queen too, whom
// the game counts as neutral: her body is drawn over other tiles than her own.
inline FullEngineCoopClientAttackClick ChooseFullEngineCoopClientAttackClick(const TacticalActorSnapshot* person,
	TacticalEntityId attacker, bool melee, std::int32_t grid, std::int8_t level) noexcept
{
	using Kind = FullEngineCoopClientAttackClick::Kind;
	if (person != nullptr)
	{
		if (person->id == attacker) return {};
		if (person->team == FullEngineCoopClientOwnTeam || person->team == FullEngineCoopClientMilitiaTeam)
			return {Kind::OwnPeople, -1, 0};
		if (melee) return {Kind::OnlyEnemies, -1, 0};
		return {Kind::Tile, person->grid, person->level};
	}
	return melee ? FullEngineCoopClientAttackClick{} : FullEngineCoopClientAttackClick{Kind::Tile, grid, level};
}

// Why a click with the first-aid cursor on somebody in need is no order; stock's
// own refusals come before (FullEngineCoopClientFirstAidPolicy.h).
enum class FullEngineCoopClientAidRefusal : std::uint8_t
{
	None,
	Unavailable, // the medic is down: TacticalStr[MERC_IS_UNAVAILABLE_STR], the medic
	MedicBusy,   // the medic already treats, or is treated
	PatientBusy, // the patient already treats, or is treated
	NoWay,       // on another level: TacticalStr[NO_PATH]
	NotOurs,     // militia or a civilian: the server treats the players' mercs only
	NoBandages   // TacticalStr[MERC_IS_OUT_OF_BANDAGES_STR], the medic
};

inline FullEngineCoopClientAidRefusal FullEngineCoopClientWhyNoAid(
	const TacticalActorSnapshot& medic, const TacticalActorSnapshot& patient) noexcept
{
	using Refusal = FullEngineCoopClientAidRefusal;
	if (medic.life < 15) return Refusal::Unavailable;
	if (patient.hostileToPlayerTeam || patient.team != medic.team) return Refusal::NotOurs;
	if (patient.level != medic.level) return Refusal::NoWay;
	if (medic.medicalService.providing || medic.medicalService.receivingCount != 0) return Refusal::MedicBusy;
	if (patient.medicalService.providing || patient.medicalService.receivingCount != 0) return Refusal::PatientBusy;
	return medic.handMedicalKitPoints == 0 ? Refusal::NoBandages : Refusal::None;
}

// An item the server shows but takes no orders for (its state cannot be
// checked): it stays where it is.
inline bool FullEngineCoopClientItemStays(const CoopSession::CoopOwnerInventorySnapshot* inventory,
	std::uint16_t slot) noexcept
{
	if (inventory == nullptr) return false;
	for (const auto& summary : inventory->slots)
		if (summary.slot == slot)
			return summary.item != 0 && summary.support == CoopSession::CoopInventorySlotSupport::UnsupportedComplex;
	return false;
}

#endif
