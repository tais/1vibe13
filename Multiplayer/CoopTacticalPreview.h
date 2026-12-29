#ifndef MULTIPLAYER_COOP_TACTICAL_PREVIEW_H
#define MULTIPLAYER_COOP_TACTICAL_PREVIEW_H

#include "CoopSessionProtocol.h"
#include "CoopTacticalIntent.h"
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
inline constexpr std::size_t CoopTacticalPreviewRequestWireSize = 56;
inline constexpr std::size_t CoopTacticalPreviewResultWireSize = 89;
// Stock aim clicks are a small count; anything wider is not a request.
inline constexpr std::uint8_t MaximumCoopTacticalPreviewAim = 63;
// A shot's aim that leaves the number to the authority: the highest the merc can pay, with
// which stock starts a shot (TOPTION_ALT_START_AIM). The answer says which one that is.
inline constexpr std::uint8_t CoopTacticalPreviewHighestAim = MaximumCoopTacticalPreviewAim;
// Stock's cursor draws one bar for each round of a burst, up to ten.
inline constexpr std::size_t MaximumCoopTacticalPreviewChances = 10;

enum class CoopTacticalPreviewKind : std::uint8_t
{
	// The target, or the tile and its level where the shot has no target. In
	// full auto `rounds` is the wanted count (0: as stock proposes), `bodyPart`
	// the aimed part. With a blade or a fist in the hand this is the blow: any
	// aim is stock's one aim level, and the answer has a price and no chance.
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
	// Stock's cursor for the item in hand (UseHandItem): the tile in
	// `destination` and the level in view in `aim`; no target. Ready: there is
	// something to use it on, for the points the walk and the use take. Refused:
	// there is nothing, so no price.
	HandItem = 6,
	// What stock's cursor shows before another action on a tile: `destination` is the
	// tile and `aim` a CoopPointerAsk. The answer has the price; the path there and what
	// is in the way follow on the book's battle view page (CoopBattleView.h). Ready: the
	// merc can pay it now.
	Pointer = 8
};
// The kinds that name a tile instead of a target.
constexpr bool CoopTacticalPreviewNamesTile(CoopTacticalPreviewKind kind) noexcept
{
	return kind == CoopTacticalPreviewKind::Move || kind == CoopTacticalPreviewKind::DoorMenu ||
		kind == CoopTacticalPreviewKind::HandItem || kind == CoopTacticalPreviewKind::Pointer;
}
// A move's `aim` is the way to go (WALKING, RUNNING, SWATTING, CRAWLING), and this bit with
// it for a walk backwards.
inline constexpr std::uint8_t CoopMoveBackwards = 32;
constexpr std::uint8_t CoopMoveGait(std::uint8_t aim) noexcept { return static_cast<std::uint8_t>(aim & (CoopMoveBackwards - 1)); }
enum class CoopPointerAsk : std::uint8_t
{
	Pickup = 1,      // the walk to a pile and the pickup
	Door = 2,        // the walk to a door or a crate, up straight, and the opening
	Talk = 3,        // the person standing there: whether they hear the merc
	ShotGround = 4,  // a shot nobody is locked for: whether it gets there
	ShotRoof = 5,
	Strike = 6,      // the walk to the person standing there and a blow
	Look = 7,        // the turn to the tile, or raising the weapon where the merc faces it
	// Before an order of the book's chapter WorldUse (CoopWorldUse.h).
	Place = 8,       // the walk to a computer, tap or machine and its use
	Steal = 9,       // the walk to the person standing there and a hand in their pocket
	Search = 10,     // the walk to the tile and feeling around there
	Jump = 11,       // the jump over somebody lying in the way
	JumpHeld = 12,   // the same with stock's two keys held: over anything low, or a gap
	Aid = 13,        // first aid for whoever the preview of that has no answer about
	Exchange = 14    // changing places with whoever stands there, beside the merc
};
constexpr bool ValidCoopPointerAsk(std::uint8_t ask) noexcept { return ask >= 1 && ask <= 14; }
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
	// The move's tile, or a shot's that has no target; -1 for a targeted shot.
	std::int32_t destination = -1;
	// A shot's rounds in full auto and body part, and the level of its tile.
	std::uint8_t rounds = 0;
	std::uint8_t bodyPart = 0;
	std::uint8_t level = 0;
};

struct CoopTacticalPreviewResult
{
	CoopTacticalPreviewRequest request;
	CoopTacticalPreviewOutcome outcome = CoopTacticalPreviewOutcome::Unavailable;
	// Filled for Ready and, when computable, Refused.
	bool computed = false;
	std::uint8_t chance = 0;
	std::uint8_t maximumAim = 0;
	// A shot only: the aim these numbers are for.
	std::uint8_t aim = 0;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// The authority's turn serial when it computed the numbers.
	std::uint64_t turnSerial = 0;
	// A shot only. The rounds the price is for: as many of the wanted ones as
	// the merc can pay in full auto, those of a burst, 1 for a single shot, 0 for
	// a blow. In full auto also what one step of the cursor up and down gives
	// (`moreIsLast`: stock shows that count in orange, and starts again at one),
	// and the rounds in the gun.
	std::uint8_t rounds = 0;
	std::uint8_t moreRounds = 0;
	bool moreIsLast = false;
	std::uint8_t fewerRounds = 0;
	std::uint8_t loadedRounds = 0;
	// The bars of stock's cursor: a chance for each round of a burst, or for the
	// first and the last of full auto. None: the cursor shows no chance.
	std::uint8_t chanceCount = 0;
	std::array<std::uint8_t, MaximumCoopTacticalPreviewChances> chances{};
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
	if (value.kind != CoopTacticalPreviewKind::AimedFire && (value.rounds || value.bodyPart || value.level))
		return false;
	switch (value.kind)
	{
		case CoopTacticalPreviewKind::AimedFire:
			if (value.rounds > MaximumTacticalAutofireRounds || value.bodyPart > MaximumTacticalAimedBodyPart ||
				value.level > 1)
				return false;
			// At a target, or at a tile: nobody there has a body part to aim at.
			return value.target.valid()
				? value.shooter != value.target && value.destination == -1 && value.level == 0
				: value.target == TacticalEntityId{} && value.destination >= 0 && value.bodyPart == 0;
		case CoopTacticalPreviewKind::Move:
			// The one encoding of "no target": the default id.
			return value.target == TacticalEntityId{} && value.destination >= 0;
		case CoopTacticalPreviewKind::DoorMenu:
			return value.target == TacticalEntityId{} && value.destination >= 0 && value.aim == 0;
		case CoopTacticalPreviewKind::FirstAid:
			// The patient, the medic itself for self-aid; no tile and no aim.
			return value.target.valid() && value.destination == -1 && value.aim == 0;
		case CoopTacticalPreviewKind::HandItem:
			return value.target == TacticalEntityId{} && value.destination >= 0 && value.aim <= 1;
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
		a.destination == b.destination && a.rounds == b.rounds && a.bodyPart == b.bodyPart && a.level == b.level;
}

// Bytes 44-47: the tile of a kind that names one, or of a shot without a target.
inline bool CoopTacticalPreviewCarriesTile(const CoopTacticalPreviewRequest& value) noexcept
{
	return CoopTacticalPreviewNamesTile(value.kind) ||
		(value.kind == CoopTacticalPreviewKind::AimedFire && value.target == TacticalEntityId{});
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
	if (CoopTacticalPreviewCarriesTile(value))
		Put(bytes.data() + 44, static_cast<std::uint32_t>(value.destination), 4);
	bytes[48] = value.rounds;
	bytes[49] = value.bodyPart;
	bytes[50] = value.level;
	output = bytes;
	return true;
}

// `details` are the request's bytes 48-55, which an answer keeps elsewhere.
inline bool DecodeCoopTacticalPreviewRequestBody(const std::uint8_t* bytes, const std::uint8_t* details,
	CoopTacticalPreviewRequest& output) noexcept
{
	using namespace TacticalPreviewWire;
	if (Get(bytes + 4, 2) != CurrentProtocolVersion) return false;
	CoopTacticalPreviewRequest value;
	value.kind = static_cast<CoopTacticalPreviewKind>(bytes[6]);
	value.aim = bytes[7];
	value.sessionEpoch = Get(bytes + 8, 8);
	value.worldGeneration = Get(bytes + 16, 8);
	value.requestId = Get(bytes + 24, 8);
	value.shooter = {static_cast<std::uint16_t>(Get(bytes + 32, 2)), static_cast<std::uint32_t>(Get(bytes + 34, 4))};
	value.target = {static_cast<std::uint16_t>(Get(bytes + 38, 2)), static_cast<std::uint32_t>(Get(bytes + 40, 4))};
	// The tile's bytes stay zero for everything that names a target.
	if (CoopTacticalPreviewCarriesTile(value))
		value.destination = static_cast<std::int32_t>(static_cast<std::uint32_t>(Get(bytes + 44, 4)));
	else if (!Zero(bytes + 44, 4)) return false;
	if (!Zero(details + 3, 5)) return false;
	value.rounds = details[0];
	value.bodyPart = details[1];
	value.level = details[2];
	if (!ValidCoopTacticalPreviewRequest(value)) return false;
	output = value;
	return true;
}

inline bool DecodeCoopTacticalPreviewRequest(const std::uint8_t* bytes, std::size_t size,
	CoopTacticalPreviewRequest& output) noexcept
{
	if (!bytes || size != CoopTacticalPreviewRequestWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'P' || bytes[3] != 'Q') return false;
	return DecodeCoopTacticalPreviewRequestBody(bytes, bytes + 48, output);
}

// The rounds and the bars belong to a computed shot. A price of a burst or of
// full auto names its rounds; only full auto has steps.
inline bool ValidCoopTacticalPreviewRounds(const CoopTacticalPreviewResult& value) noexcept
{
	if (value.chanceCount > MaximumCoopTacticalPreviewChances) return false;
	for (std::size_t i = 0; i < value.chances.size(); ++i)
		if (value.chances[i] > (i < value.chanceCount ? 100 : 0)) return false;
	if (value.request.kind != CoopTacticalPreviewKind::AimedFire || !value.computed)
		return !value.rounds && !value.moreRounds && !value.moreIsLast && !value.fewerRounds &&
			!value.loadedRounds && !value.chanceCount;
	if (value.rounds > MaximumTacticalAutofireRounds || value.moreRounds > MaximumTacticalAutofireRounds ||
		value.loadedRounds > MaximumTacticalAutofireRounds) return false;
	return value.moreRounds == 0 ? !value.moreIsLast && !value.fewerRounds && !value.loadedRounds
		: value.rounds != 0 && value.moreRounds >= value.rounds && value.fewerRounds != 0 &&
			value.fewerRounds <= value.rounds;
}

inline bool ValidCoopTacticalPreviewResult(const CoopTacticalPreviewResult& value) noexcept
{
	using Outcome = CoopTacticalPreviewOutcome;
	if (!ValidCoopTacticalPreviewRequest(value.request) || value.outcome < Outcome::Ready ||
		value.outcome > Outcome::Unavailable) return false;
	if (value.outcome == Outcome::Ready && !value.computed) return false;
	if (value.outcome != Outcome::Ready && value.outcome != Outcome::Refused && value.computed) return false;
	if (!ValidCoopTacticalPreviewRounds(value)) return false;
	if (value.aim > (value.computed && value.request.kind == CoopTacticalPreviewKind::AimedFire ? MaximumTacticalFirearmAimTime : 0))
		return false;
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
	// The item in hand has a price only where there is something to use it on.
	if (value.request.kind == CoopTacticalPreviewKind::HandItem)
		return !value.chance && !value.maximumAim && value.availablePoints >= 0 && value.actionPoints >= 0 &&
			(value.outcome == Outcome::Ready || !value.actionPoints);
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
	for (std::size_t i = 0; i < 48; ++i) bytes[i] = request[i];
	for (std::size_t i = 48; i < request.size(); ++i) bytes[i + 16] = request[i];
	bytes[3] = 'R';
	bytes[48] = static_cast<std::uint8_t>(value.outcome);
	bytes[49] = value.computed ? 1 : 0;
	bytes[50] = value.chance;
	bytes[51] = value.maximumAim;
	Put(bytes.data() + 52, static_cast<std::uint16_t>(value.actionPoints), 2);
	Put(bytes.data() + 54, static_cast<std::uint16_t>(value.availablePoints), 2);
	Put(bytes.data() + 56, value.turnSerial, 8);
	bytes[72] = value.rounds;
	bytes[73] = value.moreRounds;
	bytes[74] = value.moreIsLast ? 1 : 0;
	bytes[75] = value.fewerRounds;
	bytes[76] = value.loadedRounds;
	bytes[77] = value.chanceCount;
	for (std::size_t i = 0; i < value.chances.size(); ++i) bytes[78 + i] = value.chances[i];
	bytes[88] = value.aim;
	output = bytes;
	return true;
}

inline bool DecodeCoopTacticalPreviewResult(const std::uint8_t* bytes, std::size_t size,
	CoopTacticalPreviewResult& output) noexcept
{
	using namespace TacticalPreviewWire;
	if (!bytes || size != CoopTacticalPreviewResultWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'P' || bytes[3] != 'R' || bytes[49] > 1 || bytes[74] > 1) return false;
	CoopTacticalPreviewResult value;
	if (!DecodeCoopTacticalPreviewRequestBody(bytes, bytes + 64, value.request)) return false;
	value.outcome = static_cast<CoopTacticalPreviewOutcome>(bytes[48]);
	value.computed = bytes[49] != 0;
	value.chance = bytes[50];
	value.maximumAim = bytes[51];
	value.actionPoints = static_cast<std::int16_t>(static_cast<std::uint16_t>(Get(bytes + 52, 2)));
	value.availablePoints = static_cast<std::int16_t>(static_cast<std::uint16_t>(Get(bytes + 54, 2)));
	value.turnSerial = Get(bytes + 56, 8);
	value.rounds = bytes[72];
	value.moreRounds = bytes[73];
	value.moreIsLast = bytes[74] != 0;
	value.fewerRounds = bytes[75];
	value.loadedRounds = bytes[76];
	value.chanceCount = bytes[77];
	for (std::size_t i = 0; i < value.chances.size(); ++i) value.chances[i] = bytes[78 + i];
	value.aim = bytes[88];
	if (!ValidCoopTacticalPreviewResult(value)) return false;
	output = value;
	return true;
}
}
#endif
