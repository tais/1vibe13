#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CONTROL_FEEDBACK_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CONTROL_FEEDBACK_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopTacticalIntent.h>
#include <Multiplayer/CoopTacticalProtocol.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Local controller modes are presentation choices only.  This closed enum is
// deliberately independent of JA2's legacy tactical UI modes and cursors.
enum class FullEngineCoopClientPresentationControlMode : std::uint8_t
{
	None,
	Destination,
	Attack,
	Door,
	// Stock's action cursor with a grenade, thrown item or launcher, and with
	// a medical kit (one left-click each).
	Throw,
	Aid,
	// Stock's cursor of another item in hand: cutters, a tool kit, a bomb.
	Use
};

inline constexpr std::size_t
	FullEngineCoopClientPresentationDestinationTextCapacity = 11;

// Pointer-free capture of one synchronized controller state.  Fields outside
// the selected mode must retain their canonical defaults; this prevents stale
// local choices from leaking from a previous mode into native presentation.
// The numbers stock's targeting cursor shows, as the authority computed them
// for exactly the shot being aimed (10.8): its chance to hit and its cost at
// this aim, and whether it can be fired now.
struct FullEngineCoopClientPresentationShotPreview
{
	bool ready = false;
	bool possible = false;
	std::uint8_t chance = 0;
	std::uint8_t maximumAim = 0;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// The rounds of the price, the counts one step of the cursor away in full
	// auto and what is loaded, and the chances of stock's bars (none for a blow).
	std::uint8_t rounds = 0;
	std::uint8_t moreRounds = 0;
	bool moreIsLast = false;
	std::uint8_t fewerRounds = 0;
	std::uint8_t loadedRounds = 0;
	std::uint8_t chanceCount = 0;
	std::array<std::uint8_t, 10> chances{};

	bool operator==(const FullEngineCoopClientPresentationShotPreview& other) const noexcept
	{
		return ready == other.ready && possible == other.possible && chance == other.chance &&
			maximumAim == other.maximumAim && actionPoints == other.actionPoints &&
			availablePoints == other.availablePoints && rounds == other.rounds &&
			moreRounds == other.moreRounds && moreIsLast == other.moreIsLast &&
			fewerRounds == other.fewerRounds && loadedRounds == other.loadedRounds &&
			chanceCount == other.chanceCount && chances == other.chances;
	}
	bool operator!=(const FullEngineCoopClientPresentationShotPreview& other) const noexcept
	{
		return !(*this == other);
	}
};

// Stock's move cursor cost in turn-based combat (10.10): the authority's
// action points for a move of the selected merc to the tile under the mouse.
struct FullEngineCoopClientPresentationMovePreview
{
	bool ready = false;
	bool possible = false;
	std::int32_t grid = -1;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// Stock's turn-based confirm mode: the next click moves (11.20).
	bool armed = false;

	bool operator==(const FullEngineCoopClientPresentationMovePreview& other) const noexcept
	{
		return ready == other.ready && possible == other.possible && grid == other.grid &&
			actionPoints == other.actionPoints && availablePoints == other.availablePoints &&
			armed == other.armed;
	}
};

struct FullEngineCoopClientPresentationControlFeedbackInput
{
	std::uint64_t currentWorldGeneration = 0;
	std::array<TacticalEntityId,
		CoopSession::MaximumCoopTacticalAssignedActors> assignedActors{};
	std::size_t assignedActorCount = 0;
	TacticalEntityId selectedActor;
	FullEngineCoopClientPresentationControlMode mode =
		FullEngineCoopClientPresentationControlMode::None;

	std::array<char,
		FullEngineCoopClientPresentationDestinationTextCapacity> destination{};
	std::uint8_t destinationLength = 0;
	bool reverse = false;

	TacticalEntityId attackTarget;
	std::uint8_t attackAimTime = 0;
	// A gun aimed at a tile (fire at a tile) instead of an actor; -1 if none.
	std::int32_t attackTileGrid = -1;
	// The authority's numbers for an aimed shot at an actor, once answered.
	FullEngineCoopClientPresentationShotPreview shotPreview;
	// The authority's cost of a move to the tile under the mouse (move cursor).
	FullEngineCoopClientPresentationMovePreview movePreview;

	std::int32_t doorBaseGrid = -1;
	std::uint16_t doorStructureId = 0;
	bool doorOpen = false;
};

struct FullEngineCoopClientPresentationControlFeedback
{
	FullEngineCoopClientPresentationControlMode mode =
		FullEngineCoopClientPresentationControlMode::None;
	TacticalEntityId selectedActor;

	std::array<char,
		FullEngineCoopClientPresentationDestinationTextCapacity> destination{};
	std::uint8_t destinationLength = 0;
	bool reverse = false;

	TacticalEntityId attackTarget;
	std::int32_t attackTargetGrid = -1;
	std::int8_t attackTargetLevel = 0;
	std::uint8_t attackAimTime = 0;
	FullEngineCoopClientPresentationShotPreview shotPreview;
	FullEngineCoopClientPresentationMovePreview movePreview;
	// From the snapshot: stock's right-click aims in turn-based combat only.
	bool turnBased = false;

	std::int32_t doorBaseGrid = -1;
	std::uint16_t doorStructureId = 0;
	bool doorOpen = false;
	std::int16_t bleeding = 0;
	std::uint16_t handMedicalKitPoints = 0;
	TacticalMedicalServiceSnapshot medicalService;
	// Resolve the exact service identity only in this committed public snapshot.
	// A missing/withheld/retired patient never reuses an earlier target's vitals.
	bool medicalPatientPresent = false;
	std::int16_t medicalPatientBleeding = 0;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits>
		medicalPatientNameUtf16{};
	bool medicalActorConscious = false;
	bool turnBasedFirstAid = false;

	bool operator==(
		const FullEngineCoopClientPresentationControlFeedback& other)
		const noexcept
	{
		return mode == other.mode && selectedActor == other.selectedActor &&
			destination == other.destination &&
			destinationLength == other.destinationLength &&
			reverse == other.reverse && attackTarget == other.attackTarget &&
			attackTargetGrid == other.attackTargetGrid &&
			attackTargetLevel == other.attackTargetLevel &&
			attackAimTime == other.attackAimTime &&
			shotPreview == other.shotPreview && movePreview == other.movePreview && turnBased == other.turnBased &&
			doorBaseGrid == other.doorBaseGrid &&
			doorStructureId == other.doorStructureId &&
			doorOpen == other.doorOpen && bleeding == other.bleeding &&
			handMedicalKitPoints == other.handMedicalKitPoints &&
			medicalService == other.medicalService &&
			medicalPatientPresent == other.medicalPatientPresent &&
			medicalPatientBleeding == other.medicalPatientBleeding &&
			medicalPatientNameUtf16 == other.medicalPatientNameUtf16 &&
			medicalActorConscious == other.medicalActorConscious &&
			turnBasedFirstAid == other.turnBasedFirstAid;
	}

	bool operator!=(
		const FullEngineCoopClientPresentationControlFeedback& other)
		const noexcept
	{
		return !(*this == other);
	}
};

// The validated control state of one frame: which stock mode the controller
// is in and the exact authority facts behind it (the targeted marker, the
// selected door, the previews the cursor shows). Slice 8 retired its text
// line: the cursor carries stock's number and bar instead.
struct FullEngineCoopClientPresentationControlFeedbackPlan
{
	FullEngineCoopClientPresentationControlFeedback feedback{};

	bool operator==(
		const FullEngineCoopClientPresentationControlFeedbackPlan& other)
		const noexcept
	{
		return feedback == other.feedback;
	}

	bool operator!=(
		const FullEngineCoopClientPresentationControlFeedbackPlan& other)
		const noexcept
	{
		return !(*this == other);
	}
};

// Validates the local capture against the exact immutable authority snapshot,
// then publishes the complete plan. Failure leaves output untouched.
bool BuildFullEngineCoopClientPresentationControlFeedbackPlan(
	const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationControlFeedbackInput& input,
	FullEngineCoopClientPresentationControlFeedbackPlan& output) noexcept;

#endif
