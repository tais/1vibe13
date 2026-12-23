#ifndef MULTIPLAYER_COOP_CAMPAIGN_STATUS_H
#define MULTIPLAYER_COOP_CAMPAIGN_STATUS_H

#include "CoopSessionProtocol.h"
#include "CoopCampaignArrival.h"
#include "CoopCampaignMeanwhile.h"

#include <algorithm>
#include <limits>

namespace CoopSession
{
inline constexpr const char* CoopCampaignStatusMessageName = "coop.campaign.status";
inline constexpr std::size_t CoopCampaignStatusWireSize = 128;
inline constexpr std::size_t MaximumCampaignStatusReadyPeers = 4;
enum class CoopCampaignPhase : std::uint8_t
{
	Starting = 1, Strategic = 2, Tactical = 3, Transition = 4
};

enum class CoopCampaignBattleNoticeKind : std::uint8_t
{
	None = 0, Defeated = 1, DefeatedByCreatures = 2, Captured = 3, Surrendered = 4,
	// An army attack on a sector only militia defended, autoresolved by the
	// server while no world was loaded. Strategic-phase notices.
	MilitiaHeld = 5, MilitiaDefeated = 6,
	// The enemy took a town, mine or SAM site while no world was loaded (the
	// stock map-screen box). Strategic-phase notice; sectorControlLost is set.
	SectorLost = 7,
	// An army attack on a sector where all our mercs lay unconscious, lost in
	// the server's autoresolve: they died, or were taken prisoner.
	MercsKilled = 8, MercsCaptured = 9
};
// The battles the server autoresolved: they carry the casualty counts.
inline bool IsCoopCampaignMilitiaBattleNotice(CoopCampaignBattleNoticeKind kind) noexcept
{
	return kind == CoopCampaignBattleNoticeKind::MilitiaHeld || kind == CoopCampaignBattleNoticeKind::MilitiaDefeated ||
		kind == CoopCampaignBattleNoticeKind::MercsKilled || kind == CoopCampaignBattleNoticeKind::MercsCaptured;
}
// Notices acknowledged on the map (no loaded battle to end).
inline bool IsCoopCampaignMapNotice(CoopCampaignBattleNoticeKind kind) noexcept
{ return IsCoopCampaignMilitiaBattleNotice(kind) || kind == CoopCampaignBattleNoticeKind::SectorLost; }
struct CoopCampaignBattleNotice
{
	std::uint64_t id = 0;
	CoopCampaignBattleNoticeKind kind = CoopCampaignBattleNoticeKind::None;
	std::uint8_t x = 0, y = 0, z = 0;
	bool sectorControlLost = false;
	// Autoresolved battles only: the militia casualties and the enemy dead.
	std::uint8_t militiaLost = 0, enemiesKilled = 0;
};
inline bool ValidCoopCampaignBattleNotice(const CoopCampaignBattleNotice& value) noexcept
{
	if (!value.id) return value.kind == CoopCampaignBattleNoticeKind::None && !value.x && !value.y && !value.z && !value.sectorControlLost &&
		!value.militiaLost && !value.enemiesKilled;
	const bool militia = IsCoopCampaignMilitiaBattleNotice(value.kind);
	return value.kind >= CoopCampaignBattleNoticeKind::Defeated && value.kind <= CoopCampaignBattleNoticeKind::MercsCaptured &&
		value.x >= 1 && value.x <= 16 && value.y >= 1 && value.y <= 16 && value.z <= 3 && (!value.sectorControlLost || value.z == 0) &&
		(IsCoopCampaignMapNotice(value.kind) ? value.z == 0 : true) &&
		(value.kind != CoopCampaignBattleNoticeKind::MilitiaHeld || !value.sectorControlLost) &&
		(value.kind != CoopCampaignBattleNoticeKind::SectorLost || value.sectorControlLost) &&
		(militia || (!value.militiaLost && !value.enemiesKilled));
}
inline bool SameCoopCampaignBattleNotice(const CoopCampaignBattleNotice& a, const CoopCampaignBattleNotice& b) noexcept
{
	return a.id == b.id && a.kind == b.kind && a.x == b.x && a.y == b.y && a.z == b.z && a.sectorControlLost == b.sectorControlLost &&
		a.militiaLost == b.militiaLost && a.enemiesKilled == b.enemiesKilled;
}
inline bool ValidCoopCampaignBattleNoticeReplacement(const CoopCampaignBattleNotice& previous,
	const CoopCampaignBattleNotice& next, std::uint64_t lastId) noexcept
{
	return ValidCoopCampaignBattleNotice(next) && (!next.id ||
		(next.id == previous.id ? SameCoopCampaignBattleNotice(previous, next) : next.id > lastId));
}

// Observations, not clock commands. A remembered compression mode does not
// prove that native time is advancing: combat/events can stop the scheduler.
struct CoopCampaignStatus
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	std::uint32_t worldSeconds = 0;
	CoopCampaignPhase phase = CoopCampaignPhase::Starting;
	std::int8_t compressionMode = 0;
	bool gamePaused = true;
	bool pauseLocked = false;
	bool compressionActive = false;
	bool timeInterrupted = false;
	// The game is paused by the player (stock's gfPauseDueToPlayerGamePause,
	// S5c): the time leader's Pause key or clock click, not Space's stop or a
	// pause the server holds for a decision. Stock shows its "Game Paused" box.
	bool playerPaused = false;
	PeerIdentity timeLeader{};
	std::uint64_t leadershipRevision = 0;
	bool timeLeaderReady = false;
	// The ready leader has sent nothing for a minute on the map: another ready
	// player may take the time controls.
	bool timeLeaderIdle = false;
	std::uint8_t readyPeers = 0;
	// Changes on clock-control state transitions and consumed time requests,
	// not on ordinary clock ticks. An old resume must never undo a newer pause.
	std::uint64_t timeControlRevision = 1;
	CoopCampaignArrival arrival{};
	// Runtime-scoped native offer identity. Zero means no decision. The server
	// privately binds this ID to the exact world, turn and enemy incarnation.
	std::uint64_t surrenderOffer = 0;
	CoopCampaignBattleNotice battleNotice{};
	CoopCampaignMeanwhileNotice meanwhile{};
	// Runtime-scoped identity of a secured (cleared) tactical sector that is
	// still loaded for peaceful play. Zero means none. It is the decision token
	// for an explicit shared return to the strategic map.
	std::uint32_t securedSector = 0;
	// AIM mercs whose contract has ended and awaits the players' decision
	// (extend or dismiss). While nonzero the campaign clock is held.
	std::uint8_t contractsDue = 0;
	// Deidranna is dead: the stock campaign is won. The clock and map actions
	// stop; the stock end cinematic does not run on a dedicated server.
	bool campaignComplete = false;
	// Stock auto-bandage (5.6) runs in the secured sector: the clock is held,
	// tactical orders wait, and any player may stop it.
	bool autoBandage = false;
	// The live interrupt waits for one player alone, who is here and has sent
	// nothing for a minute: the other player may let it pass.
	bool interruptUnanswered = false;
	// Somebody in the sector asks the squad something in stock's YES/NO box
	// (CoopConversation::question holds the words): everything waits for either
	// player's answer.
	bool npcQuestion = false;
};
using CoopCampaignStatusBytes = std::array<std::uint8_t, CoopCampaignStatusWireSize>;

inline bool ValidCoopCampaignStatus(const CoopCampaignStatus& value) noexcept
{
	const auto phase = static_cast<unsigned>(value.phase);
	return value.sessionEpoch != 0 && value.revision != 0 && value.timeControlRevision != 0 && phase >= 1 && phase <= 4 &&
		value.compressionMode >= -1 && value.compressionMode <= 5 &&
		value.readyPeers <= MaximumCampaignStatusReadyPeers &&
		(IsZero(value.timeLeader) == (value.leadershipRevision == 0)) &&
		(!value.timeLeaderReady || (!IsZero(value.timeLeader) && value.readyPeers != 0)) &&
		(!value.timeLeaderIdle || (value.timeLeaderReady && value.phase == CoopCampaignPhase::Strategic)) &&
		(!value.interruptUnanswered || value.phase == CoopCampaignPhase::Tactical) &&
		(!value.npcQuestion || (value.phase == CoopCampaignPhase::Tactical && value.gamePaused && !value.compressionActive)) &&
		(!value.compressionActive || (!value.gamePaused && value.compressionMode != 0)) &&
		(!value.playerPaused || (value.gamePaused && !value.compressionActive && value.phase == CoopCampaignPhase::Strategic)) &&
		ValidCoopCampaignArrival(value.arrival) && (!value.arrival.decision ||
			(value.gamePaused && !value.compressionActive &&
			 (value.phase == CoopCampaignPhase::Starting || value.phase == CoopCampaignPhase::Strategic))) &&
		(!value.surrenderOffer || (value.phase == CoopCampaignPhase::Tactical &&
			value.gamePaused && !value.compressionActive && !value.arrival.decision)) &&
		ValidCoopCampaignBattleNotice(value.battleNotice) && (!value.battleNotice.id ||
			(IsCoopCampaignMapNotice(value.battleNotice.kind)
				? value.phase == CoopCampaignPhase::Strategic && value.gamePaused && !value.compressionActive && !value.surrenderOffer
				: value.phase == CoopCampaignPhase::Tactical && value.gamePaused && !value.compressionActive &&
				  !value.arrival.decision && !value.surrenderOffer)) &&
		ValidCoopCampaignMeanwhileNotice(value.meanwhile) && (!value.meanwhile.id ||
			(value.phase != CoopCampaignPhase::Transition && value.gamePaused && value.pauseLocked && !value.compressionActive &&
			 !value.arrival.decision && !value.surrenderOffer && !value.battleNotice.id)) &&
		(!value.securedSector || value.phase == CoopCampaignPhase::Tactical) &&
		(!value.autoBandage || (value.phase == CoopCampaignPhase::Tactical && value.securedSector));
}

inline bool SameCoopCampaignTimeState(const CoopCampaignStatus& a, const CoopCampaignStatus& b) noexcept
{
	return a.phase == b.phase && a.compressionMode == b.compressionMode &&
		a.gamePaused == b.gamePaused && a.pauseLocked == b.pauseLocked &&
		a.compressionActive == b.compressionActive && a.timeInterrupted == b.timeInterrupted &&
		a.playerPaused == b.playerPaused && a.timeLeader == b.timeLeader && a.leadershipRevision == b.leadershipRevision &&
		a.timeLeaderReady == b.timeLeaderReady && SameCoopCampaignArrival(a.arrival, b.arrival) &&
		a.surrenderOffer == b.surrenderOffer && SameCoopCampaignBattleNotice(a.battleNotice, b.battleNotice) &&
		SameCoopCampaignMeanwhileNotice(a.meanwhile, b.meanwhile) && a.securedSector == b.securedSector &&
		a.contractsDue == b.contractsDue && a.campaignComplete == b.campaignComplete && a.autoBandage == b.autoBandage &&
		a.npcQuestion == b.npcQuestion;
}

inline bool SameCoopCampaignStatus(const CoopCampaignStatus& a, const CoopCampaignStatus& b) noexcept
{
	return SameCoopCampaignTimeState(a, b) && a.sessionEpoch == b.sessionEpoch && a.revision == b.revision &&
		a.worldSeconds == b.worldSeconds && a.readyPeers == b.readyPeers &&
		// Not part of the time state: a leader who comes back keeps an order under way.
		a.timeLeaderIdle == b.timeLeaderIdle && a.interruptUnanswered == b.interruptUnanswered &&
		a.timeControlRevision == b.timeControlRevision;
}

// Fixed little-endian record. Transactional output and explicit reserved bytes
// keep malformed/partial data from replacing the last coherent observation.
inline bool EncodeCoopCampaignStatus(const CoopCampaignStatus& value, CoopCampaignStatusBytes& output) noexcept
{
	if (!ValidCoopCampaignStatus(value)) return false;
	CoopCampaignStatusBytes bytes{};
	bytes[0] = 'J'; bytes[1] = '2'; bytes[2] = 'C'; bytes[3] = 'T';
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) bytes[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	put(4, CurrentProtocolVersion, 2);
	bytes[6] = 1;
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.worldSeconds, 4);
	bytes[28] = static_cast<std::uint8_t>(value.phase);
	// Offset encoding avoids implementation-defined unsigned-to-signed casts.
	bytes[29] = static_cast<std::uint8_t>(value.compressionMode + 1);
	bytes[30] = (value.gamePaused ? 1 : 0) | (value.pauseLocked ? 2 : 0) |
		(value.compressionActive ? 4 : 0) | (value.timeInterrupted ? 8 : 0) | (value.timeLeaderReady ? 16 : 0) |
		(value.playerPaused ? 32 : 0);
	bytes[31] = value.readyPeers;
	std::copy(value.timeLeader.begin(), value.timeLeader.end(), bytes.begin() + 32);
	put(48, value.leadershipRevision, 8);
	put(56, value.timeControlRevision, 8);
	const auto& arrival = value.arrival;
	put(64, arrival.decision, 8);
	bytes[72] = static_cast<std::uint8_t>(arrival.kind); bytes[73] = static_cast<std::uint8_t>(arrival.stage);
	bytes[74] = (arrival.finalDestination ? 1 : 0) | (arrival.nativeAutoResolve ? 2 : 0) |
		(arrival.nativeEnterSector ? 4 : 0) | (arrival.nativeRetreat ? 8 : 0) | (arrival.nativePlacement ? 16 : 0) |
		(arrival.enemiesKnown ? 32 : 0) | (arrival.severalSquads ? 64 : 0);
	bytes[75] = arrival.x; bytes[76] = arrival.y; bytes[77] = arrival.z; bytes[78] = arrival.encounterCode;
	bytes[79] = arrival.militia;
	put(80, arrival.pendingCount, 2); put(82, arrival.involvedMercs, 2); put(84, arrival.uninvolvedMercs, 2);
	put(94, arrival.enemies, 2);
	put(86, value.surrenderOffer, 8);
	put(96, value.battleNotice.id, 8);
	bytes[104] = static_cast<std::uint8_t>(value.battleNotice.kind);
	bytes[105] = value.battleNotice.x; bytes[106] = value.battleNotice.y; bytes[107] = value.battleNotice.z;
	bytes[108] = value.battleNotice.sectorControlLost ? 1 : 0;
	bytes[109] = value.battleNotice.militiaLost; bytes[110] = value.battleNotice.enemiesKilled;
	bytes[111] = arrival.squad;
	put(112, value.meanwhile.id, 8);
	bytes[120] = static_cast<std::uint8_t>(value.meanwhile.scene);
	put(121, value.securedSector, 4);
	bytes[125] = value.contractsDue;
	bytes[126] = (value.campaignComplete ? 1 : 0) | (value.timeLeaderIdle ? 2 : 0) | (value.interruptUnanswered ? 4 : 0) |
		(value.npcQuestion ? 8 : 0);
	bytes[127] = value.autoBandage ? 1 : 0;
	output = bytes;
	return true;
}

inline bool DecodeCoopCampaignStatus(const std::uint8_t* bytes, std::size_t size, CoopCampaignStatus& output) noexcept
{
	if (!bytes || size != CoopCampaignStatusWireSize || bytes[0] != 'J' || bytes[1] != '2' ||
		bytes[2] != 'C' || bytes[3] != 'T' || bytes[6] != 1 || bytes[7] || bytes[29] > 6 || (bytes[30] & ~63u) ||
		(bytes[74] & ~127u)) return false;
	if (bytes[108] > 1) return false;
	if ((bytes[126] & ~15u) || bytes[127] > 1) return false;
	for (std::size_t i = 128; i < CoopCampaignStatusWireSize; ++i) if (bytes[i]) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	CoopCampaignStatus value;
	value.sessionEpoch = get(8, 8); value.revision = get(16, 8); value.worldSeconds = static_cast<std::uint32_t>(get(24, 4));
	value.phase = static_cast<CoopCampaignPhase>(bytes[28]);
	value.compressionMode = static_cast<std::int8_t>(static_cast<int>(bytes[29]) - 1);
	value.gamePaused = (bytes[30] & 1) != 0; value.pauseLocked = (bytes[30] & 2) != 0;
	value.compressionActive = (bytes[30] & 4) != 0; value.timeInterrupted = (bytes[30] & 8) != 0;
	value.timeLeaderReady = (bytes[30] & 16) != 0; value.playerPaused = (bytes[30] & 32) != 0;
	value.readyPeers = bytes[31];
	std::copy(bytes + 32, bytes + 48, value.timeLeader.begin());
	value.leadershipRevision = get(48, 8);
	value.timeControlRevision = get(56, 8);
	auto& arrival = value.arrival;
	arrival.decision = get(64, 8);
	arrival.kind = static_cast<CoopCampaignArrivalKind>(bytes[72]);
	arrival.stage = static_cast<CoopCampaignArrivalStage>(bytes[73]);
	arrival.finalDestination = (bytes[74] & 1) != 0; arrival.nativeAutoResolve = (bytes[74] & 2) != 0;
	arrival.nativeEnterSector = (bytes[74] & 4) != 0; arrival.nativeRetreat = (bytes[74] & 8) != 0;
	arrival.nativePlacement = (bytes[74] & 16) != 0; arrival.enemiesKnown = (bytes[74] & 32) != 0;
	arrival.severalSquads = (bytes[74] & 64) != 0;
	arrival.x = bytes[75]; arrival.y = bytes[76]; arrival.z = bytes[77]; arrival.encounterCode = bytes[78];
	arrival.militia = bytes[79]; arrival.enemies = static_cast<std::uint16_t>(get(94, 2));
	arrival.pendingCount = static_cast<std::uint16_t>(get(80, 2));
	arrival.involvedMercs = static_cast<std::uint16_t>(get(82, 2)); arrival.uninvolvedMercs = static_cast<std::uint16_t>(get(84, 2));
	arrival.squad = bytes[111];
	value.surrenderOffer = get(86, 8);
	value.battleNotice = {get(96, 8), static_cast<CoopCampaignBattleNoticeKind>(bytes[104]), bytes[105], bytes[106], bytes[107], bytes[108] != 0,
		bytes[109], bytes[110]};
	value.meanwhile = {get(112, 8), static_cast<CoopCampaignMeanwhileScene>(bytes[120])};
	value.securedSector = static_cast<std::uint32_t>(get(121, 4));
	value.contractsDue = bytes[125];
	value.campaignComplete = (bytes[126] & 1) != 0;
	value.timeLeaderIdle = (bytes[126] & 2) != 0; value.interruptUnanswered = (bytes[126] & 4) != 0;
	value.npcQuestion = (bytes[126] & 8) != 0;
	value.autoBandage = bytes[127] != 0;
	if (!ValidCoopCampaignStatus(value)) return false;
	output = value;
	return true;
}

// Main-thread authority ledger, independent of tactical world/merc ownership.
// The first observed ready cohort selects its lowest identity on a tie. An
// offline/retired leader is retained, never silently replaced by another peer.
// This assigns no hiring, spending or tactical-command authority.
class CoopCampaignStatusLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; lastArrivalDecision_ = lastSurrenderOffer_ = lastBattleNotice_ = lastMeanwhile_ = 0;
		return true;
	}
	void clear() noexcept { value_ = {}; lastArrivalDecision_ = lastSurrenderOffer_ = lastBattleNotice_ = lastMeanwhile_ = 0; }
	const CoopCampaignStatus& value() const noexcept { return value_; }
	// Moves the time controls to `to` (a ready peer chosen by the authority);
	// a new leadership and control revision.
	bool transferTimeLeadership(const PeerIdentity& to) noexcept
	{
		if (!value_.revision || IsZero(to) || to == value_.timeLeader || value_.leadershipRevision == UINT64_MAX ||
			value_.revision == UINT64_MAX || value_.timeControlRevision == UINT64_MAX) return false;
		auto next = value_;
		next.timeLeader = to; next.timeLeaderReady = true; next.timeLeaderIdle = false;
		++next.leadershipRevision; ++next.timeControlRevision; ++next.revision;
		if (!ValidCoopCampaignStatus(next)) return false;
		value_ = next;
		return true;
	}
	bool consumeTimeControlRevision(std::uint64_t expected) noexcept
	{
		if (!value_.revision || expected != value_.timeControlRevision ||
			value_.revision == UINT64_MAX || expected == UINT64_MAX) return false;
		++value_.timeControlRevision;
		++value_.revision;
		return true;
	}
	bool observe(CoopCampaignStatus clock, const PeerIdentity* ready, std::size_t count) noexcept
	{
		if (!value_.sessionEpoch || count > MaximumCampaignStatusReadyPeers || (count && !ready)) return false;
		for (std::size_t i = 0; i < count; ++i)
			if (IsZero(ready[i]) || (i && !(ready[i - 1] < ready[i]))) return false;
		clock.sessionEpoch = value_.sessionEpoch;
		clock.revision = value_.revision ? value_.revision : 1;
		clock.timeLeader = value_.timeLeader;
		clock.leadershipRevision = value_.leadershipRevision;
		if (IsZero(clock.timeLeader) && count)
		{
			clock.timeLeader = ready[0]; clock.leadershipRevision = 1;
		}
		clock.readyPeers = static_cast<std::uint8_t>(count);
		clock.timeLeaderReady = count && std::find(ready, ready + count, clock.timeLeader) != ready + count;
		clock.timeControlRevision = value_.timeControlRevision;
		if (value_.revision && !SameCoopCampaignTimeState(value_, clock))
		{
			if (clock.timeControlRevision == UINT64_MAX) return false;
			++clock.timeControlRevision;
		}
		if (!ValidCoopCampaignStatus(clock) || (value_.revision && clock.worldSeconds < value_.worldSeconds) ||
			!ValidCoopCampaignArrivalReplacement(value_.arrival, clock.arrival, lastArrivalDecision_) ||
			(clock.surrenderOffer && clock.surrenderOffer != value_.surrenderOffer && clock.surrenderOffer <= lastSurrenderOffer_) ||
			!ValidCoopCampaignBattleNoticeReplacement(value_.battleNotice, clock.battleNotice, lastBattleNotice_) ||
			!ValidCoopCampaignMeanwhileReplacement(value_.meanwhile, clock.meanwhile, lastMeanwhile_)) return false;
		if (value_.revision && !SameCoopCampaignStatus(value_, clock))
		{
			if (value_.revision == std::numeric_limits<std::uint64_t>::max()) return false;
			++clock.revision;
		}
		value_ = clock;
		lastArrivalDecision_ = std::max(lastArrivalDecision_, clock.arrival.decision);
		lastSurrenderOffer_ = std::max(lastSurrenderOffer_, clock.surrenderOffer);
		lastBattleNotice_ = std::max(lastBattleNotice_, clock.battleNotice.id);
		lastMeanwhile_ = std::max(lastMeanwhile_, clock.meanwhile.id);
		return true;
	}
private:
	CoopCampaignStatus value_;
	std::uint64_t lastArrivalDecision_ = 0;
	std::uint64_t lastSurrenderOffer_ = 0;
	std::uint64_t lastBattleNotice_ = 0;
	std::uint64_t lastMeanwhile_ = 0;
};
}
#endif
