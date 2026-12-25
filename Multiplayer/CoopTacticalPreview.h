#ifndef MULTIPLAYER_COOP_TACTICAL_PREVIEW_H
#define MULTIPLAYER_COOP_TACTICAL_PREVIEW_H

#include "CoopSessionProtocol.h"
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// What stock's targeting cursor shows before a shot (10.8): its action-point
// cost at the chosen aim and its chance to hit. A passive client has neither
// the shooter's stats nor the rules, so it asks the authority, which computes
// the numbers with the shot's own checks and changes nothing. One request per
// player is in flight at a time; the answer goes to that player only.
inline constexpr const char* CoopTacticalPreviewRequestMessageName = "coop.tactical.preview.request";
inline constexpr const char* CoopTacticalPreviewResultMessageName = "coop.tactical.preview.result";
inline constexpr std::size_t CoopTacticalPreviewRequestWireSize = 48;
inline constexpr std::size_t CoopTacticalPreviewResultWireSize = 64;
// Stock aim clicks are a small count; anything wider is not a request.
inline constexpr std::uint8_t MaximumCoopTacticalPreviewAim = 63;

enum class CoopTacticalPreviewKind : std::uint8_t
{
	AimedFire = 1,
	// Stock's move cursor in turn-based combat (10.10): the action points a
	// move to a tile would cost. No target actor; the destination tile and the
	// movement mode (in `aim`) name the move.
	Move = 2,
	// Stock's locked-door menu (11.22; Interface.cpp, InitDoorOpenMenu): which
	// of its actions the merc can try now (DoorMenuActionAvailable). No target
	// and no aim; the door tile in `destination`. The result's `chance` holds
	// one bit per HANDLE_DOOR_* code, bit (code - HANDLE_DOOR_EXAMINE) for the
	// codes EXAMINE (2) to CROWBAR (9), and `availablePoints` the merc's points.
	DoorMenu = 3,
	// Stock's first-aid cursor (slice 10): the target is the patient, the medic
	// itself for self-aid; no tile and no aim. Ready: stock's action tile
	// beside the patient exists, and `actionPoints` is the cursor's number,
	// the begin, the walk there and the turn to the patient
	// (DrawUIMovementPath's MOVEUI_TARGET_MERCSFORAID). Refused: no such tile,
	// so no price. Either way `chance` holds the click's refusal in stock's
	// order, a CoopTacticalFirstAidRefusal, and `availablePoints` the medic's
	// points. Kind 4 stays free for the throw preview.
	FirstAid = 5,
	// What stock's cursor shows before another action on a tile: `destination` is the
	// tile and `aim` a CoopPointerAsk. The answer has the price; the path there and what
	// is in the way follow on the book's battle view page (CoopBattleView.h). Ready: the
	// merc can pay it now.
	Pointer = 8
};
enum class CoopPointerAsk : std::uint8_t
{
	Pickup = 1,      // the walk to a pile and the pickup
	Door = 2,        // the walk to a door or a crate, up straight, and the opening
	Talk = 3,        // the person standing there: whether they hear the merc
	ShotGround = 4,  // a shot nobody is locked for: whether it gets there
	ShotRoof = 5,
	Strike = 6,      // the walk to the person standing there and a blow
	Look = 7         // the turn to the tile, or raising the weapon where the merc faces it
};
constexpr bool ValidCoopPointerAsk(std::uint8_t ask) noexcept { return ask >= 1 && ask <= 7; }
inline constexpr std::uint8_t CoopTacticalDoorMenuFirstCode = 2; // HANDLE_DOOR_EXAMINE

// Stock's first-aid click refusals, in stock's order: first the UI's
// (UIMouseOnValidAttackLocation's medkit branch), then HandleItem's. Each
// names the line stock shows, from the client's own string tables.
enum class CoopTacticalFirstAidRefusal : std::uint8_t
{
	None = 0,
	// A vehicle or the robot: TacticalStr[CANNOT_DO_FIRST_AID_STR], the patient's name.
	CannotTreat = 1,
	// pMessageStrings[MSG_MERC_HAS_NO_MEDSKILL], the medic's name.
	NoMedicalSkill = 2,
	// Not bleeding, below full life: gzLateLocalizedString[19], the patient's name.
	NeedsRest = 3,
	// Not bleeding, at full life: TacticalStr[CANNOT_NO_NEED_FIRST_AID_STR], the patient's name.
	NoNeed = 4,
	// No action tile beside the patient: stock says nothing and does nothing.
	NoWay = 5,
	// Turn-based, the begin and the walk cost more than the medic has:
	// TacticalStr[NOT_ENOUGH_APS_STR], no name.
	TooFewPoints = 6
};
inline constexpr std::uint8_t MaximumCoopTacticalFirstAidRefusal = 6;

enum class CoopTacticalPreviewOutcome : std::uint8_t
{
	// The shot can be fired now; the numbers are the authority's.
	Ready = 1,
	// The shot's own checks refuse it now (not this team's turn, too few
	// points, no line of sight...). The numbers are filled when they could be
	// computed, so the player still sees the cost and the chance.
	Refused = 2,
	// The authority is in another world than the request.
	Stale = 3,
	// The shooter is not this player's.
	NotYours = 4,
	// No live shooter, target or working gun to compute anything for.
	Unavailable = 5
};

struct CoopTacticalPreviewRequest
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t worldGeneration = 0;
	std::uint64_t requestId = 0;
	TacticalEntityId shooter{};
	TacticalEntityId target{};
	CoopTacticalPreviewKind kind = CoopTacticalPreviewKind::AimedFire;
	// The aim for a shot; the JA2 movement mode for a move.
	std::uint8_t aim = 0;
	// The move's tile; -1 for a shot.
	std::int32_t destination = -1;
};

struct CoopTacticalPreviewResult
{
	CoopTacticalPreviewRequest request;
	CoopTacticalPreviewOutcome outcome = CoopTacticalPreviewOutcome::Unavailable;
	// Filled for Ready and, when computable, Refused.
	bool computed = false;
	std::uint8_t chance = 0;
	std::uint8_t maximumAim = 0;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// The authority's turn serial when it computed the numbers.
	std::uint64_t turnSerial = 0;
};

using CoopTacticalPreviewRequestBytes = std::array<std::uint8_t, CoopTacticalPreviewRequestWireSize>;
using CoopTacticalPreviewResultBytes = std::array<std::uint8_t, CoopTacticalPreviewResultWireSize>;

namespace TacticalPreviewWire
{
inline void Put(std::uint8_t* at, std::uint64_t value, unsigned count) noexcept
{
	for (unsigned i = 0; i < count; ++i) at[i] = static_cast<std::uint8_t>(value >> (8 * i));
}
inline std::uint64_t Get(const std::uint8_t* at, unsigned count) noexcept
{
	std::uint64_t value = 0;
	for (unsigned i = 0; i < count; ++i) value |= static_cast<std::uint64_t>(at[i]) << (8 * i);
	return value;
}
inline bool Zero(const std::uint8_t* at, std::size_t count) noexcept
{
	for (std::size_t i = 0; i < count; ++i) if (at[i]) return false;
	return true;
}
}

inline bool ValidCoopTacticalPreviewRequest(const CoopTacticalPreviewRequest& value) noexcept
{
	if (!value.sessionEpoch || !value.worldGeneration || !value.requestId || !value.shooter.valid() ||
		value.aim > MaximumCoopTacticalPreviewAim)
		return false;
	switch (value.kind)
	{
		case CoopTacticalPreviewKind::AimedFire:
			return value.target.valid() && value.shooter != value.target && value.destination == -1;
		case CoopTacticalPreviewKind::Move:
			// The one encoding of "no target": the default id.
			return value.target == TacticalEntityId{} && value.destination >= 0;
		case CoopTacticalPreviewKind::DoorMenu:
			return value.target == TacticalEntityId{} && value.destination >= 0 && value.aim == 0;
		case CoopTacticalPreviewKind::FirstAid:
			// The patient, the medic itself for self-aid; no tile and no aim.
			return value.target.valid() && value.destination == -1 && value.aim == 0;
		case CoopTacticalPreviewKind::Pointer:
			return value.target == TacticalEntityId{} && value.destination >= 0 && ValidCoopPointerAsk(value.aim);
	}
	return false;
}

inline bool SameCoopTacticalPreviewRequest(const CoopTacticalPreviewRequest& a,
	const CoopTacticalPreviewRequest& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.worldGeneration == b.worldGeneration && a.requestId == b.requestId &&
		a.shooter == b.shooter && a.target == b.target && a.kind == b.kind && a.aim == b.aim &&
		a.destination == b.destination;
}

inline bool EncodeCoopTacticalPreviewRequest(const CoopTacticalPreviewRequest& value,
	CoopTacticalPreviewRequestBytes& output) noexcept
{
	if (!ValidCoopTacticalPreviewRequest(value)) return false;
	using namespace TacticalPreviewWire;
	CoopTacticalPreviewRequestBytes bytes{{'J', '2', 'P', 'Q'}};
	Put(bytes.data() + 4, CurrentProtocolVersion, 2);
	bytes[6] = static_cast<std::uint8_t>(value.kind);
	bytes[7] = value.aim;
	Put(bytes.data() + 8, value.sessionEpoch, 8);
	Put(bytes.data() + 16, value.worldGeneration, 8);
	Put(bytes.data() + 24, value.requestId, 8);
	Put(bytes.data() + 32, value.shooter.slot, 2);
	Put(bytes.data() + 34, value.shooter.incarnation, 4);
	Put(bytes.data() + 38, value.target.slot, 2);
	Put(bytes.data() + 40, value.target.incarnation, 4);
	if (value.kind == CoopTacticalPreviewKind::Move || value.kind == CoopTacticalPreviewKind::DoorMenu ||
		value.kind == CoopTacticalPreviewKind::Pointer)
		Put(bytes.data() + 44, static_cast<std::uint32_t>(value.destination), 4);
	output = bytes;
	return true;
}

inline bool DecodeCoopTacticalPreviewRequestBody(const std::uint8_t* bytes, CoopTacticalPreviewRequest& output) noexcept
{
	using namespace TacticalPreviewWire;
	if (Get(bytes + 4, 2) != CurrentProtocolVersion) return false;
	CoopTacticalPreviewRequest value;
	value.kind = static_cast<CoopTacticalPreviewKind>(bytes[6]);
	// Bytes 44-47 carry a move's or a door's tile and stay zero for a shot.
	if (value.kind == CoopTacticalPreviewKind::Move || value.kind == CoopTacticalPreviewKind::DoorMenu ||
		value.kind == CoopTacticalPreviewKind::Pointer)
		value.destination = static_cast<std::int32_t>(static_cast<std::uint32_t>(Get(bytes + 44, 4)));
	else if (!Zero(bytes + 44, 4)) return false;
	value.aim = bytes[7];
	value.sessionEpoch = Get(bytes + 8, 8);
	value.worldGeneration = Get(bytes + 16, 8);
	value.requestId = Get(bytes + 24, 8);
	value.shooter = {static_cast<std::uint16_t>(Get(bytes + 32, 2)), static_cast<std::uint32_t>(Get(bytes + 34, 4))};
	value.target = {static_cast<std::uint16_t>(Get(bytes + 38, 2)), static_cast<std::uint32_t>(Get(bytes + 40, 4))};
	if (!ValidCoopTacticalPreviewRequest(value)) return false;
	output = value;
	return true;
}

inline bool DecodeCoopTacticalPreviewRequest(const std::uint8_t* bytes, std::size_t size,
	CoopTacticalPreviewRequest& output) noexcept
{
	if (!bytes || size != CoopTacticalPreviewRequestWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'P' || bytes[3] != 'Q') return false;
	return DecodeCoopTacticalPreviewRequestBody(bytes, output);
}

inline bool ValidCoopTacticalPreviewResult(const CoopTacticalPreviewResult& value) noexcept
{
	using Outcome = CoopTacticalPreviewOutcome;
	if (!ValidCoopTacticalPreviewRequest(value.request) || value.outcome < Outcome::Ready ||
		value.outcome > Outcome::Unavailable) return false;
	if (value.outcome == Outcome::Ready && !value.computed) return false;
	if (value.outcome != Outcome::Ready && value.outcome != Outcome::Refused && value.computed) return false;
	if (!value.computed)
		return !value.chance && !value.maximumAim && !value.actionPoints && !value.availablePoints;
	// A door menu's `chance` is its availability bits, any byte.
	if (value.request.kind == CoopTacticalPreviewKind::DoorMenu)
		return !value.maximumAim && !value.actionPoints && value.availablePoints >= 0;
	// A first-aid answer's `chance` is its refusal. Ready is priced at stock's
	// tile, so never NoWay; Refused has no tile, so no price, a refusal that
	// stands, and never TooFewPoints, which needs a price.
	if (value.request.kind == CoopTacticalPreviewKind::FirstAid)
	{
		using Refusal = CoopTacticalFirstAidRefusal;
		if (value.maximumAim || value.availablePoints < 0 || value.chance > MaximumCoopTacticalFirstAidRefusal)
			return false;
		const Refusal refusal = static_cast<Refusal>(value.chance);
		return value.outcome == Outcome::Ready ? value.actionPoints >= 0 && refusal != Refusal::NoWay :
			!value.actionPoints && refusal != Refusal::None && refusal != Refusal::TooFewPoints;
	}
	return value.chance <= 100 && value.maximumAim <= MaximumCoopTacticalPreviewAim &&
		value.actionPoints >= 0 && value.availablePoints >= 0;
}

inline bool EncodeCoopTacticalPreviewResult(const CoopTacticalPreviewResult& value,
	CoopTacticalPreviewResultBytes& output) noexcept
{
	if (!ValidCoopTacticalPreviewResult(value)) return false;
	using namespace TacticalPreviewWire;
	CoopTacticalPreviewRequestBytes request;
	if (!EncodeCoopTacticalPreviewRequest(value.request, request)) return false;
	CoopTacticalPreviewResultBytes bytes{};
	for (std::size_t i = 0; i < request.size(); ++i) bytes[i] = request[i];
	bytes[3] = 'R';
	bytes[48] = static_cast<std::uint8_t>(value.outcome);
	bytes[49] = value.computed ? 1 : 0;
	bytes[50] = value.chance;
	bytes[51] = value.maximumAim;
	Put(bytes.data() + 52, static_cast<std::uint16_t>(value.actionPoints), 2);
	Put(bytes.data() + 54, static_cast<std::uint16_t>(value.availablePoints), 2);
	Put(bytes.data() + 56, value.turnSerial, 8);
	output = bytes;
	return true;
}

inline bool DecodeCoopTacticalPreviewResult(const std::uint8_t* bytes, std::size_t size,
	CoopTacticalPreviewResult& output) noexcept
{
	using namespace TacticalPreviewWire;
	if (!bytes || size != CoopTacticalPreviewResultWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'P' || bytes[3] != 'R' || bytes[49] > 1) return false;
	CoopTacticalPreviewResult value;
	if (!DecodeCoopTacticalPreviewRequestBody(bytes, value.request)) return false;
	value.outcome = static_cast<CoopTacticalPreviewOutcome>(bytes[48]);
	value.computed = bytes[49] != 0;
	value.chance = bytes[50];
	value.maximumAim = bytes[51];
	value.actionPoints = static_cast<std::int16_t>(static_cast<std::uint16_t>(Get(bytes + 52, 2)));
	value.availablePoints = static_cast<std::int16_t>(static_cast<std::uint16_t>(Get(bytes + 54, 2)));
	value.turnSerial = Get(bytes + 56, 8);
	if (!ValidCoopTacticalPreviewResult(value)) return false;
	output = value;
	return true;
}
}
#endif
