#ifndef MULTIPLAYER_COOP_CAMPAIGN_ACTION_H
#define MULTIPLAYER_COOP_CAMPAIGN_ACTION_H

#include "CoopCampaignGroups.h"
#include "CoopCampaignStatus.h"

namespace CoopSession
{
inline constexpr const char* CoopCampaignActionRequestMessageName = "coop.campaign.action.request";
inline constexpr const char* CoopCampaignActionResultMessageName = "coop.campaign.action.result";
inline constexpr std::size_t CoopCampaignActionRequestWireSize = 56;
inline constexpr std::size_t CoopCampaignActionResultWireSize = 80;
enum class CoopCampaignAction : std::uint8_t
{
	Travel = 1, AcknowledgeArrival = 2, StopArrival = 3,
	EnterArrivalForced = 4, EnterArrivalSpread = 5, RetreatArrival = 6,
	DeclineSurrender = 7, AcceptSurrender = 8, AcknowledgeBattleNotice = 9, SkipMeanwhile = 10,
	ReturnToMap = 11, EnterSector = 12, TakeExitGrid = 13,
	// One merc's assignment on the strategic map: decision packs the merc
	// (slot | incarnation << 16), destinationX the co-op assignment code (1-8),
	// destinationY its parameter.
	SetAssignment = 14,
	// Contracts: decision packs the merc as for SetAssignment. ExtendContract's
	// destinationX is the length (1 = one day, 2 = one week, 3 = two weeks).
	ExtendContract = 15, DismissMerc = 16,
	// The time controls: the leader hands them to another ready player, or a
	// ready player takes them while the leader is offline or idle. Carries no fields.
	TransferTimeLead = 17,
	// The stock "militia in neighbouring sectors can help" question of a
	// pending battle: call them in, or fight without them. Decision = arrival.
	AcceptReinforcements = 18, DeclineReinforcements = 19,
	// In a loaded sector the player controlling a merc gives it to the next
	// player there (the teammate, with two players). Decision packs the merc as
	// for SetAssignment; only the server knows who controls it.
	HandOverMerc = 20,
	// Stock's map-edge exit (exit arrows, JumpIntoAdjacentSector): one exact
	// group leaves the exact secured sector (decision) across one map edge into
	// the adjacent surface sector destinationX/Y the client displayed.
	ExitSector = 21,
	// Stock auto-bandage (Alt+A; 5.6) in the exact secured sector (decision):
	// the server runs stock's own pairing and bandaging for the whole team with
	// the clock held, and ends it when stock reports it complete. Any player may
	// stop it early (stock's Esc).
	AutoBandage = 22, StopAutoBandage = 23,
	// Stock's "coordinate a simultaneous arrival?" question of a squad that
	// reached hostiles while others are on their way there: wait and arrive
	// together, or attack alone now. Decision = arrival.
	AcceptCoordination = 24, DeclineCoordination = 25,
	// Lets an interrupt pass whose only remaining player has sent nothing for a
	// minute (interruptUnanswered). Decision = the interrupt's serial.
	PassIdleInterrupt = 26,
	// Either player's answer to what somebody in the sector asks the squad in
	// stock's YES/NO box. Decision = the question's identity.
	AnswerNpcYes = 27, AnswerNpcNo = 28,
	// Stock's map-edge exit in the middle of a battle: the conscious mercs of one
	// exact group walk off one edge of the sector they fight in (decision = the
	// battle's world generation) and travel to the adjacent surface sector
	// destinationX/Y. The wounded and other squads stay.
	RetreatFromSector = 29,
	// Stock's two clicks on the airspace map that move the landing zone of hired
	// mercs to destinationX/Y. Decision packs the zone the player saw
	// (PackCoopCampaignLandingZone), so of two players' orders one holds.
	SetLandingZone = 30
};
// Why the server left the landing zone where it is: the result's nativeDetail.
enum class CoopCampaignLandingRefusal : std::uint16_t
{
	None = 0,
	JustStarted = 1,      // stock keeps it until the first mercs have landed
	MovedAlready = 2,     // it is no longer where the player saw it
	ClosedSector = 3,     // nobody can land there: off the campaign's country, or no ground to stand on
	EnemyAirspace = 4     // stock's pBullseyeStrings[2]
};
constexpr std::uint64_t PackCoopCampaignLandingZone(std::uint8_t x, std::uint8_t y) noexcept
{
	return static_cast<std::uint64_t>(x) | static_cast<std::uint64_t>(y) << 8;
}
enum class CoopCampaignActionOutcome : std::uint8_t
{
	Applied = 1, NotReady = 2, Unauthorized = 3, Stale = 4,
	Unavailable = 5, NativeRejected = 6, Unsupported = 7, Failed = 8
};
struct CoopCampaignActionRequest
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, requestId = 0, decision = 0;
	StrategicGroupId group{};
	std::uint8_t destinationX = 0, destinationY = 0;
	CoopCampaignAction action = CoopCampaignAction::Travel;
};
struct CoopCampaignActionResult
{
	CoopCampaignActionRequest request;
	std::uint64_t controlRevision = 0, groupsRevision = 0;
	CoopCampaignActionOutcome outcome = CoopCampaignActionOutcome::Unavailable;
	// Action-specific native enum, captured at execution rather than inferred
	// from a later state. Policy/readiness/stale/unavailable outcomes use zero.
	std::uint16_t nativeDetail = 0;
};
struct CoopCampaignActionNativeResult
{
	CoopCampaignActionOutcome outcome = CoopCampaignActionOutcome::Failed;
	std::uint16_t nativeDetail = 0;
};
using CoopCampaignActionRequestBytes = std::array<std::uint8_t, CoopCampaignActionRequestWireSize>;
using CoopCampaignActionResultBytes = std::array<std::uint8_t, CoopCampaignActionResultWireSize>;

inline bool ValidCoopCampaignAction(CoopCampaignAction action) noexcept
{
	return action >= CoopCampaignAction::Travel && action <= CoopCampaignAction::SetLandingZone;
}
inline bool ValidCoopCampaignActionRequest(const CoopCampaignActionRequest& request) noexcept
{
	if (!request.sessionEpoch || !request.controlRevision || !request.groupsRevision || !request.requestId ||
		!ValidCoopCampaignAction(request.action)) return false;
	// Travel names a destination; EnterSector names the group's own sector as an
	// explicit confirmation of what the client displayed.
	if (request.action == CoopCampaignAction::Travel || request.action == CoopCampaignAction::EnterSector)
		return !request.decision && request.group.valid() && ValidCoopCampaignSector(request.destinationX, request.destinationY);
	// An exit grid moves one exact group out of the exact secured sector.
	if (request.action == CoopCampaignAction::TakeExitGrid)
		return request.decision && request.group.valid() && !request.destinationX && !request.destinationY;
	// A map edge does too, into the named adjacent sector; so does a retreat over
	// one from the exact battle.
	if (request.action == CoopCampaignAction::ExitSector || request.action == CoopCampaignAction::RetreatFromSector)
		return request.decision && request.group.valid() && ValidCoopCampaignSector(request.destinationX, request.destinationY);
	// Auto-bandage names only the secured sector.
	if (request.action == CoopCampaignAction::AutoBandage || request.action == CoopCampaignAction::StopAutoBandage)
		return request.decision && !request.group.slot && !request.group.incarnation &&
			!request.destinationX && !request.destinationY;
	// The landing zone moves from one surface sector to another.
	if (request.action == CoopCampaignAction::SetLandingZone)
		return !(request.decision >> 16) && !request.group.slot && !request.group.incarnation &&
			ValidCoopCampaignSector(static_cast<std::uint8_t>(request.decision), static_cast<std::uint8_t>(request.decision >> 8)) &&
			ValidCoopCampaignSector(request.destinationX, request.destinationY);
	const bool packedMerc = (request.decision & 0xFFFFu) != 0xFFFFu && (request.decision >> 16) != 0 &&
		(request.decision >> 48) == 0 && !request.group.slot && !request.group.incarnation;
	if (request.action == CoopCampaignAction::SetAssignment)
		return packedMerc && request.destinationX >= 1 && request.destinationX <= 9;
	if (request.action == CoopCampaignAction::ExtendContract)
		return packedMerc && request.destinationX >= 1 && request.destinationX <= 3 && !request.destinationY;
	if (request.action == CoopCampaignAction::DismissMerc || request.action == CoopCampaignAction::HandOverMerc)
		return packedMerc && !request.destinationX && !request.destinationY;
	if (request.action == CoopCampaignAction::TransferTimeLead)
		return !request.decision && !request.group.slot && !request.group.incarnation &&
			!request.destinationX && !request.destinationY;
	if (request.action == CoopCampaignAction::AcceptReinforcements || request.action == CoopCampaignAction::DeclineReinforcements)
		return request.decision && !request.group.slot && !request.group.incarnation &&
			!request.destinationX && !request.destinationY;
	return request.decision && !request.group.slot && !request.group.incarnation && !request.destinationX && !request.destinationY;
}
inline bool SameCoopCampaignActionRequest(const CoopCampaignActionRequest& a, const CoopCampaignActionRequest& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.controlRevision == b.controlRevision && a.groupsRevision == b.groupsRevision &&
		a.requestId == b.requestId && a.decision == b.decision && a.group == b.group && a.destinationX == b.destinationX &&
		a.destinationY == b.destinationY && a.action == b.action;
}
inline void PutCoopCampaignActionWord(std::uint8_t* bytes, std::uint64_t word, unsigned count) noexcept
{
	for (unsigned i = 0; i < count; ++i) bytes[i] = static_cast<std::uint8_t>(word >> (8 * i));
}
inline std::uint64_t GetCoopCampaignActionWord(const std::uint8_t* bytes, unsigned count) noexcept
{
	std::uint64_t word = 0;
	for (unsigned i = 0; i < count; ++i) word |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
	return word;
}
inline bool EncodeCoopCampaignActionRequest(const CoopCampaignActionRequest& request, CoopCampaignActionRequestBytes& output) noexcept
{
	if (!ValidCoopCampaignActionRequest(request)) return false;
	CoopCampaignActionRequestBytes bytes{{'J','2','A','Q'}};
	PutCoopCampaignActionWord(bytes.data() + 4, CurrentProtocolVersion, 2);
	bytes[6] = static_cast<std::uint8_t>(request.action);
	PutCoopCampaignActionWord(bytes.data() + 8, request.sessionEpoch, 8);
	PutCoopCampaignActionWord(bytes.data() + 16, request.controlRevision, 8);
	PutCoopCampaignActionWord(bytes.data() + 24, request.groupsRevision, 8);
	PutCoopCampaignActionWord(bytes.data() + 32, request.requestId, 8);
	PutCoopCampaignActionWord(bytes.data() + 40, request.decision, 8);
	bytes[48] = request.group.slot; bytes[49] = request.destinationX; bytes[50] = request.destinationY;
	PutCoopCampaignActionWord(bytes.data() + 52, request.group.incarnation, 4);
	output = bytes;
	return true;
}
inline bool DecodeCoopCampaignActionRequest(const std::uint8_t* bytes, std::size_t size, CoopCampaignActionRequest& output) noexcept
{
	if (!bytes || size != CoopCampaignActionRequestWireSize || bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'A' ||
		bytes[3] != 'Q' || bytes[7] || bytes[51] || GetCoopCampaignActionWord(bytes + 4, 2) != CurrentProtocolVersion) return false;
	CoopCampaignActionRequest value;
	value.action = static_cast<CoopCampaignAction>(bytes[6]);
	value.sessionEpoch = GetCoopCampaignActionWord(bytes + 8, 8);
	value.controlRevision = GetCoopCampaignActionWord(bytes + 16, 8);
	value.groupsRevision = GetCoopCampaignActionWord(bytes + 24, 8);
	value.requestId = GetCoopCampaignActionWord(bytes + 32, 8);
	value.decision = GetCoopCampaignActionWord(bytes + 40, 8);
	value.group = {bytes[48], static_cast<std::uint32_t>(GetCoopCampaignActionWord(bytes + 52, 4))};
	value.destinationX = bytes[49]; value.destinationY = bytes[50];
	if (!ValidCoopCampaignActionRequest(value)) return false;
	output = value;
	return true;
}
inline bool ValidCoopCampaignActionResult(const CoopCampaignActionResult& result) noexcept
{
	return ValidCoopCampaignActionRequest(result.request) && result.controlRevision && result.groupsRevision &&
		result.outcome >= CoopCampaignActionOutcome::Applied && result.outcome <= CoopCampaignActionOutcome::Failed &&
		(result.outcome != CoopCampaignActionOutcome::Applied || result.controlRevision > result.request.controlRevision) &&
		(result.outcome != CoopCampaignActionOutcome::NativeRejected || result.controlRevision > result.request.controlRevision) &&
		(!result.nativeDetail || result.outcome == CoopCampaignActionOutcome::Applied ||
		 result.outcome == CoopCampaignActionOutcome::NativeRejected || result.outcome == CoopCampaignActionOutcome::Unsupported ||
		 result.outcome == CoopCampaignActionOutcome::Failed);
}
inline bool EncodeCoopCampaignActionResult(const CoopCampaignActionResult& result, CoopCampaignActionResultBytes& output) noexcept
{
	if (!ValidCoopCampaignActionResult(result)) return false;
	CoopCampaignActionRequestBytes request;
	if (!EncodeCoopCampaignActionRequest(result.request, request)) return false;
	CoopCampaignActionResultBytes bytes{};
	std::copy(request.begin(), request.end(), bytes.begin());
	bytes[3] = 'R'; bytes[7] = static_cast<std::uint8_t>(result.outcome);
	PutCoopCampaignActionWord(bytes.data() + 56, result.controlRevision, 8);
	PutCoopCampaignActionWord(bytes.data() + 64, result.groupsRevision, 8);
	PutCoopCampaignActionWord(bytes.data() + 72, result.nativeDetail, 2);
	output = bytes;
	return true;
}
inline bool DecodeCoopCampaignActionResult(const std::uint8_t* bytes, std::size_t size, CoopCampaignActionResult& output) noexcept
{
	if (!bytes || size != CoopCampaignActionResultWireSize || bytes[3] != 'R') return false;
	for (std::size_t i = 74; i < CoopCampaignActionResultWireSize; ++i) if (bytes[i]) return false;
	CoopCampaignActionRequestBytes request;
	std::copy(bytes, bytes + request.size(), request.begin());
	request[3] = 'Q'; request[7] = 0;
	CoopCampaignActionResult value;
	value.outcome = static_cast<CoopCampaignActionOutcome>(bytes[7]);
	value.controlRevision = GetCoopCampaignActionWord(bytes + 56, 8);
	value.groupsRevision = GetCoopCampaignActionWord(bytes + 64, 8);
	value.nativeDetail = static_cast<std::uint16_t>(GetCoopCampaignActionWord(bytes + 72, 2));
	if (!DecodeCoopCampaignActionRequest(request.data(), request.size(), value.request) || !ValidCoopCampaignActionResult(value)) return false;
	output = value;
	return true;
}

// The transport supplies identity; authorization is an explicit campaign policy
// decision, independent of both admission readiness and time leadership. Applied
// here means eligible for fresh native validation, never an executed command.
// An order that names its group, merc or won sector is checked against that as
// it is now, whatever else changed since the player saw it: squads on the march
// change the groups every second or two. The others need the current picture,
// because the second of two would do the thing again (pay a contract twice) or
// answer a question twice.
inline bool CoopCampaignActionTakesAnOlderPicture(CoopCampaignAction action) noexcept
{
	using Action = CoopCampaignAction;
	return action == Action::Travel || action == Action::EnterSector || action == Action::SetAssignment ||
		action == Action::ReturnToMap || action == Action::TakeExitGrid || action == Action::ExitSector ||
		action == Action::RetreatFromSector || action == Action::AutoBandage || action == Action::StopAutoBandage ||
		action == Action::HandOverMerc || action == Action::SetLandingZone;
}
inline CoopCampaignActionOutcome ValidateCoopCampaignActionRequest(const CoopCampaignActionRequest& request,
	const CoopCampaignStatus& status, const CoopCampaignGroups& groups,
	bool ready, bool authorized, bool worldlessStrategic) noexcept
{
	using Outcome = CoopCampaignActionOutcome;
	if (!ready) return Outcome::NotReady;
	if (!authorized) return Outcome::Unauthorized;
	if (!ValidCoopCampaignActionRequest(request) || !ValidCoopCampaignStatus(status) || !ValidCoopCampaignGroups(groups) ||
		request.sessionEpoch != status.sessionEpoch || request.sessionEpoch != groups.sessionEpoch ||
		request.controlRevision > status.timeControlRevision || request.groupsRevision > groups.revision) return Outcome::Stale;
	if (!CoopCampaignActionTakesAnOlderPicture(request.action) && request.controlRevision != status.timeControlRevision)
		return Outcome::Stale;
	// Who may move the time controls depends on the requesting peer; the
	// peer-aware overload below decides that.
	if (request.action == CoopCampaignAction::TransferTimeLead) return Outcome::Applied;
	if (request.action == CoopCampaignAction::SkipMeanwhile)
		return status.meanwhile.id && request.decision == status.meanwhile.id ? Outcome::Applied : Outcome::Stale;
	if (status.meanwhile.id) return Outcome::Unavailable;
	// An open question holds everything but the boxes that come before it. The
	// server compares the identity: the status only says that one stands.
	const bool answersNpc = request.action == CoopCampaignAction::AnswerNpcYes || request.action == CoopCampaignAction::AnswerNpcNo;
	if (answersNpc) return status.npcQuestion && !status.surrenderOffer && !status.battleNotice.id ? Outcome::Applied : Outcome::Stale;
	if (status.npcQuestion && request.action != CoopCampaignAction::AcknowledgeBattleNotice &&
		request.action != CoopCampaignAction::DeclineSurrender && request.action != CoopCampaignAction::AcceptSurrender)
		return Outcome::Unavailable;
	if (request.action == CoopCampaignAction::PassIdleInterrupt)
		return status.phase == CoopCampaignPhase::Tactical && status.interruptUnanswered && !status.surrenderOffer &&
			!status.battleNotice.id ? Outcome::Applied : Outcome::Unavailable;
	// Any ready player may end peaceful play in a secured sector, exactly like
	// ordering shared travel. Pending battle decisions keep the sector open.
	if (request.action == CoopCampaignAction::ReturnToMap)
	{
		if (status.phase != CoopCampaignPhase::Tactical || !status.securedSector ||
			status.surrenderOffer || status.battleNotice.id) return Outcome::Unavailable;
		return request.decision == status.securedSector ? Outcome::Applied : Outcome::Stale;
	}
	if (request.action == CoopCampaignAction::TakeExitGrid)
	{
		if (status.phase != CoopCampaignPhase::Tactical || !status.securedSector ||
			status.surrenderOffer || status.battleNotice.id || !groups.available) return Outcome::Unavailable;
		if (request.decision != status.securedSector) return Outcome::Stale;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != request.group) continue;
			if (group.betweenSectors || group.destinationX) return Outcome::Unavailable;
			// Native rules decide whether a member stands on an exit grid.
			return group.vehicle ? Outcome::Unsupported : Outcome::Applied;
		}
		return Outcome::Stale;
	}
	// Stock auto-bandage (5.6) in the secured sector: started when nothing else
	// is pending there, stopped while it runs; native rules decide who bandages.
	if (request.action == CoopCampaignAction::AutoBandage || request.action == CoopCampaignAction::StopAutoBandage)
	{
		if (status.phase != CoopCampaignPhase::Tactical || !status.securedSector ||
			status.surrenderOffer || status.battleNotice.id) return Outcome::Unavailable;
		if (request.decision != status.securedSector) return Outcome::Stale;
		const bool start = request.action == CoopCampaignAction::AutoBandage;
		return start != status.autoBandage ? Outcome::Applied : Outcome::Unavailable;
	}
	// Stock's map-edge exit: the destination is the surface sector across one
	// edge of the group's own; native rules decide whether the squad stands at
	// that edge and whether the edge can be crossed. In a secured sector it names
	// that sector; a retreat names the battle, whose world only the server knows.
	if (request.action == CoopCampaignAction::ExitSector || request.action == CoopCampaignAction::RetreatFromSector)
	{
		const bool retreats = request.action == CoopCampaignAction::RetreatFromSector;
		if (status.phase != CoopCampaignPhase::Tactical || retreats == (status.securedSector != 0) ||
			status.surrenderOffer || status.battleNotice.id || !groups.available) return Outcome::Unavailable;
		if (!retreats && request.decision != status.securedSector) return Outcome::Stale;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != request.group) continue;
			if (group.betweenSectors || group.destinationX) return Outcome::Unavailable;
			// Underground the squad crosses into the next sector, but nobody retreats there.
			if (group.vehicle || (retreats && group.z)) return Outcome::Unsupported;
			const int dx = static_cast<int>(request.destinationX) - group.x;
			const int dy = static_cast<int>(request.destinationY) - group.y;
			return (dx == 0) != (dy == 0) && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1
				? Outcome::Applied : Outcome::Stale;
		}
		return Outcome::Stale;
	}
	if (request.action == CoopCampaignAction::AcknowledgeBattleNotice)
	{
		// A militia autoresolve notice is acknowledged on the map; the others
		// end a loaded battle.
		if (status.phase != (IsCoopCampaignMapNotice(status.battleNotice.kind)
			? CoopCampaignPhase::Strategic : CoopCampaignPhase::Tactical)) return Outcome::Unavailable;
		return request.decision == status.battleNotice.id ? Outcome::Applied : Outcome::Stale;
	}
	if (request.action == CoopCampaignAction::DeclineSurrender || request.action == CoopCampaignAction::AcceptSurrender)
	{
		if (status.phase != CoopCampaignPhase::Tactical) return Outcome::Unavailable;
		return request.decision == status.surrenderOffer ? Outcome::Applied : Outcome::Stale;
	}
	// Peaceful or in battle; the server checks the requester controls the merc.
	if (request.action == CoopCampaignAction::HandOverMerc)
		return status.phase == CoopCampaignPhase::Tactical && !status.surrenderOffer && !status.battleNotice.id
			? Outcome::Applied : Outcome::Unavailable;
	if (status.phase != CoopCampaignPhase::Strategic || !worldlessStrategic || status.surrenderOffer || status.battleNotice.id ||
		status.campaignComplete)
		return Outcome::Unavailable;
	if (request.action == CoopCampaignAction::EnterSector)
	{
		// Load the group's own sector, including an underground level: for peaceful
		// play or, with enemies there, for the battle. Native rules decide.
		if (!groups.available || status.arrival.decision) return Outcome::Unavailable;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != request.group) continue;
			if (group.betweenSectors || group.destinationX) return Outcome::Unavailable;
			if (group.vehicle) return Outcome::Unsupported;
			return group.x == request.destinationX && group.y == request.destinationY ? Outcome::Applied : Outcome::Stale;
		}
		return Outcome::Stale;
	}
	// Any ready player may reassign any merc on the strategic map, as with
	// shared travel; the native gates decide whether that merc can take it.
	// The same goes for the landing zone.
	if (request.action == CoopCampaignAction::SetAssignment || request.action == CoopCampaignAction::ExtendContract ||
		request.action == CoopCampaignAction::DismissMerc || request.action == CoopCampaignAction::SetLandingZone)
		return status.arrival.decision ? Outcome::Unavailable : Outcome::Applied;
	if (request.action == CoopCampaignAction::Travel)
	{
		if (!groups.available || status.arrival.decision) return Outcome::Unavailable;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != request.group) continue;
			if (group.z || group.vehicle) return Outcome::Unsupported;
			// A squad on the road goes on from the next sector, or stops or turns
			// round there: for a player who has seen that it left, not for the
			// second of two orders for a squad that stood still.
			if (group.betweenSectors)
				return request.groupsRevision == groups.revision ? Outcome::Applied : Outcome::Unavailable;
			// Any other surface sector: the server plans the native route.
			return request.destinationX != group.x || request.destinationY != group.y ? Outcome::Applied : Outcome::Unsupported;
		}
		return Outcome::Stale;
	}
	const auto& arrival = status.arrival;
	if (request.decision != arrival.decision) return Outcome::Stale;
	if (arrival.stage == CoopCampaignArrivalStage::Failed) return Outcome::Failed;
	// Stock's notice box (S4c): OK where the route ends, Continue or Stop on
	// the way. Acknowledging is OK and Continue alike; only a route can stop.
	if (request.action == CoopCampaignAction::AcknowledgeArrival || request.action == CoopCampaignAction::StopArrival)
		return arrival.kind == CoopCampaignArrivalKind::WildernessNpc && arrival.stage == CoopCampaignArrivalStage::Pending &&
			(request.action == CoopCampaignAction::AcknowledgeArrival || !arrival.finalDestination) ? Outcome::Applied : Outcome::Unsupported;
	if (request.action == CoopCampaignAction::AcceptReinforcements || request.action == CoopCampaignAction::DeclineReinforcements)
		return arrival.kind == CoopCampaignArrivalKind::Battle && arrival.stage == CoopCampaignArrivalStage::ReinforcementsRequired
			? Outcome::Applied : Outcome::Unsupported;
	if (request.action == CoopCampaignAction::AcceptCoordination || request.action == CoopCampaignAction::DeclineCoordination)
		return arrival.kind == CoopCampaignArrivalKind::CoordinateAttack && arrival.stage == CoopCampaignArrivalStage::Pending
			? Outcome::Applied : Outcome::Unsupported;
	if (arrival.kind != CoopCampaignArrivalKind::Battle || arrival.stage != CoopCampaignArrivalStage::Prepared) return Outcome::Unsupported;
	if (arrival.pendingCount != 1) return Outcome::Unavailable;
	if (request.action == CoopCampaignAction::RetreatArrival)
		return arrival.nativeRetreat ? Outcome::Applied : Outcome::Unsupported;
	if (!arrival.nativeEnterSector) return Outcome::Unsupported;
	// Forced insertion is available only when native rules require no deployment;
	// an explicit Spread choice handles the supported native deployment path.
	if (request.action == CoopCampaignAction::EnterArrivalForced && arrival.nativePlacement) return Outcome::Unsupported;
	if (request.action == CoopCampaignAction::EnterArrivalSpread && !arrival.nativePlacement) return Outcome::Unsupported;
	return Outcome::Applied;
}
inline CoopCampaignActionOutcome ValidateCoopCampaignActionRequest(const CoopCampaignActionRequest& request,
	const CoopCampaignStatus& status, const CoopCampaignGroups& groups, const PeerIdentity& peer,
	bool ready, bool authorized, bool worldlessStrategic) noexcept
{
	const auto outcome = ValidateCoopCampaignActionRequest(request, status, groups, ready && !IsZero(peer), authorized,
		worldlessStrategic);
	if (outcome != CoopCampaignActionOutcome::Applied || request.action != CoopCampaignAction::TransferTimeLead) return outcome;
	// The leader may hand the controls to another ready player; anyone else may
	// take them only while the leader is not ready (offline or retired) or idle.
	if (peer == status.timeLeader) return status.readyPeers >= 2 ? outcome : CoopCampaignActionOutcome::Unavailable;
	return status.timeLeaderReady && !status.timeLeaderIdle ? CoopCampaignActionOutcome::Unauthorized : outcome;
}
}
#endif
