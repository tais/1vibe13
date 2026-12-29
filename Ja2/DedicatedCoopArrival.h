#ifndef JA2_DEDICATED_COOP_ARRIVAL_H
#define JA2_DEDICATED_COOP_ARRIVAL_H

#include <Engine/Adapters/JA2/StrategicGroup.h>
#include "PreBattlePreparation.h"
#include "CoopCampaignGroups.h"
#include "CoopCampaignArrival.h"
#include "CampaignAimArrival.h"
#include "DedicatedCoopArrivalSaveState.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

struct GROUP;
enum class DedicatedCoopArrivalKind : std::uint8_t
{
	WildernessNpc, CoordinateAttack, Battle,
	// Server-only: a battle where no merc of ours can fight (only militia, or
	// only unconscious mercs), with the army, or with creatures who come without
	// a group. There is no player choice in stock either; the server
	// autoresolves it.
	MilitiaBattle
};
struct DedicatedCoopArrivalDecision
{
	std::uint64_t id = 0;
	DedicatedCoopArrivalKind kind = DedicatedCoopArrivalKind::WildernessNpc;
	StrategicGroupId group{}, dialogGroup{};
	std::uint32_t worldSeconds = 0;
	std::uint8_t x = 0, y = 0, z = 0, encounterCode = 0;
	bool finalDestination = false;
	// A wilderness notice's squad: the first merc's assignment when the notice
	// came, the number stock's text names.
	std::uint8_t squad = 0;
	// A coordination question: more than one other squad is on its way, for
	// stock's singular or plural text.
	bool severalSquads = false;
	// Arrival cleanup clears group flags before the later headless preparation.
	bool justRetreated = false, highPotentialForAmbush = false, autoAmbush = false, cantRetreat = false;
	// The players' answer to the stock militia reinforcement question.
	NativePreBattleReinforcement reinforcement = NativePreBattleReinforcement::Unasked;
	// Nobody arrived: creatures attack those who hold the sector without us.
	bool withoutGroup() const noexcept { return kind == DedicatedCoopArrivalKind::MilitiaBattle && !group.valid(); }
};
enum class DedicatedCoopArrivalReply : std::uint8_t { Acknowledge, Stop };
enum class DedicatedCoopMilitiaBattleResult : std::uint8_t
{
	Resolved, NotPending, StaleDecision, NativeContextUnavailable, Failed
};
struct DedicatedCoopMilitiaBattleOutcome
{
	std::uint8_t x = 0, y = 0;
	bool held = false, sectorLost = false;
	std::uint16_t militia = 0, militiaLost = 0, enemies = 0, enemiesKilled = 0;
	// Our unconscious mercs in the sector, if any; captured: the rest of them.
	std::uint16_t mercs = 0, mercsKilled = 0;
	bool captured = false;
	std::uint32_t battleSeconds = 0;
};
enum class DedicatedCoopArrivalReplyResult : std::uint8_t
{
	Applied, NotPending, StaleDecision, NativeContextUnavailable,
	GroupChanged, UnsupportedDecision
};
enum class DedicatedCoopArrivalCoordinationResult : std::uint8_t
{
	Applied, NotPending, StaleDecision, NativeContextUnavailable,
	GroupChanged, UnsupportedDecision, Failed
};
enum class DedicatedCoopArrivalPrepareResult : std::uint8_t
{
	Prepared, NotPending, StaleDecision, NativeContextUnavailable, GroupChanged,
	UnsupportedDecision, ReinforcementDecisionRequired, Failed
};
enum class DedicatedCoopArrivalEnterResult : std::uint8_t
{
	Entered, NotPending, StaleDecision, NotPrepared, NativeContextUnavailable,
	GroupChanged, UnsupportedDecision, OtherDecisionsPending, DeploymentRequired,
	MapUnavailable, Failed
};
enum class DedicatedCoopArrivalRetreatResult : std::uint8_t
{
	Retreated, NotPending, StaleDecision, NotPrepared, NativeContextUnavailable,
	GroupChanged, UnsupportedDecision, OtherDecisionsPending, NotPermitted,
	AutoResolveRequired, Failed
};

enum class DedicatedCoopArrivalFightResult : std::uint8_t
{
	Started, NotPending, StaleDecision, NotPrepared, NativeContextUnavailable,
	GroupChanged, OtherDecisionsPending, NotOffered, Failed
};

// What becomes of creatures (or a raid) about to attack a sector with somebody of ours in it.
enum class DedicatedCoopCreatureAttackResult : std::uint8_t
{
	// A decision waits: the players' panel, or the autoresolve of those who hold the sector.
	Pending,
	// A quiet sector is loaded. The players return to the map, and the caller books the attack again.
	WaitsForMap,
	// The server cannot offer this battle. Nothing changed.
	NoBattle
};

// Main-thread, runtime-owned pending native decisions. Not a second encounter
// engine and not a peer authority. No default binding: single player and legacy
// multiplayer retain their existing dialogs. The save made when the server stops
// carries the pending decisions (6.5); every other checkpoint waits for them.
class DedicatedCoopArrivalState
{
public:
	DedicatedCoopArrivalState() = default;
	~DedicatedCoopArrivalState();
	DedicatedCoopArrivalState(const DedicatedCoopArrivalState&) = delete;
	DedicatedCoopArrivalState& operator=(const DedicatedCoopArrivalState&) = delete;
	static constexpr std::size_t Capacity = 256;
	const DedicatedCoopArrivalDecision* front() const noexcept
	{ return count_ ? &decisions_[0] : nullptr; }
	std::size_t size() const noexcept { return count_; }
	const char* failure() const noexcept { return failure_; }
	// Not while a battle is half prepared or being autoresolved, nor one co-op
	// cannot offer: the save before it is the players' way out of that one.
	bool savable() const noexcept
	{
		using Stage = CoopSession::CoopCampaignArrivalStage;
		return count_ && !failure_ && !fighting_ && battlePreparationStarted_ == battlePrepared_ &&
			(decisions_[0].kind != DedicatedCoopArrivalKind::Battle || battleStage_ == Stage::Pending ||
			 battleStage_ == Stage::Prepared || battleStage_ == Stage::ReinforcementsRequired);
	}
	// Runtime lifecycle ownership, independent of transient native startup or
	// world-loaded flags. Once promoted, malformed arrivals cannot fall back to
	// legacy execution. Only campaign teardown resets this mode.
	void enableEstablishedAimArrivals() noexcept { establishedAimArrivals_ = true; }
	bool establishedAimArrivals() const noexcept { return establishedAimArrivals_; }
	const NativePreBattlePreparation* preparedBattle() const noexcept
	{ return battlePrepared_ ? &battlePreparation_ : nullptr; }
	// Cached read only: never prepares/rerolls a battle or traverses native
	// pointers. Transactional output, including explicit no-decision replacement.
	bool captureObservation(CoopSession::CoopCampaignArrival& output) const noexcept;
	// Campaign shutdown only. Never reuse request IDs in the same runtime.
	void reset() noexcept;
private:
	friend bool DeferDedicatedCoopArrival(DedicatedCoopArrivalKind, const GROUP*, const GROUP*, unsigned) noexcept;
	friend DedicatedCoopCreatureAttackResult DeferDedicatedCoopCreatureAttack() noexcept;
	friend void UnbindDedicatedCoopArrivalState(DedicatedCoopArrivalState&) noexcept;
	friend bool CaptureDedicatedCoopArrivals(std::optional<DedicatedCoopArrivalSaveState>&) noexcept;
	friend void AdoptStagedDedicatedCoopArrivals(DedicatedCoopArrivalState&) noexcept;
	friend DedicatedCoopArrivalReplyResult ReplyToDedicatedCoopArrival(std::uint64_t, DedicatedCoopArrivalReply) noexcept;
	friend DedicatedCoopArrivalPrepareResult PrepareDedicatedCoopArrivalBattle(std::uint64_t, NativePreBattlePreparation&) noexcept;
	friend DedicatedCoopArrivalEnterResult EnterDedicatedCoopArrivalBattle(std::uint64_t, NativePreBattleDeployment) noexcept;
	friend DedicatedCoopArrivalRetreatResult RetreatFromDedicatedCoopArrivalBattle(std::uint64_t) noexcept;
	friend DedicatedCoopMilitiaBattleResult ResolveDedicatedCoopMilitiaBattle(std::uint64_t, DedicatedCoopMilitiaBattleOutcome&) noexcept;
	friend DedicatedCoopArrivalFightResult BeginDedicatedCoopArrivalFight(std::uint64_t) noexcept;
	friend DedicatedCoopMilitiaBattleResult CloseDedicatedCoopArrivalFight(std::uint64_t, DedicatedCoopMilitiaBattleOutcome&) noexcept;
	friend DedicatedCoopArrivalPrepareResult AnswerDedicatedCoopArrivalReinforcements(std::uint64_t, bool, NativePreBattlePreparation&) noexcept;
	friend DedicatedCoopArrivalCoordinationResult AnswerDedicatedCoopArrivalCoordination(std::uint64_t, bool) noexcept;
	// The front battle is over. The others wait at the minute it ended.
	void consumeFought() noexcept;
	std::array<DedicatedCoopArrivalDecision, Capacity> decisions_{};
	std::size_t count_ = 0;
	std::uint64_t nextId_ = 1;
	const char* failure_ = nullptr;
	bool establishedAimArrivals_ = false;
	NativePreBattlePreparation battlePreparation_{};
	CoopSession::CoopCampaignGroups preparedGroups_{};
	bool battlePreparationStarted_ = false, battlePrepared_ = false;
	// The front battle is autoresolved before the players' eyes.
	bool fighting_ = false;
	CoopSession::CoopCampaignArrivalStage battleStage_ = CoopSession::CoopCampaignArrivalStage::Pending;
};

bool BindDedicatedCoopArrivalState(DedicatedCoopArrivalState& state) noexcept;
void UnbindDedicatedCoopArrivalState(DedicatedCoopArrivalState& state) noexcept;
bool DedicatedCoopArrivalDecisionPending() noexcept;
// The pending decisions as the last save of a stopping server may hold them.
// Nothing pending captures nothing. False: they cannot be saved now, or a
// resume could not match them with the campaign, so there must be no save.
bool DedicatedCoopArrivalsSavable() noexcept;
bool CaptureDedicatedCoopArrivals(std::optional<DedicatedCoopArrivalSaveState>& output) noexcept;
// What a loaded campaign carried, or nothing. The next state bound takes it
// over, with a prepared battle's native state, and without a single effect of
// that preparation; decisions that do not fit the campaign fail by name.
void StageDedicatedCoopArrivals(std::optional<DedicatedCoopArrivalSaveState>&& saved) noexcept;
bool UsesCheckedDedicatedCoopAimArrivals() noexcept;
// Called only after native NPC/battle/coordination rules detect an interaction.
// True means the headless host handled it (including fail-closed capture errors);
// false leaves the normal GUI path in charge. Always pauses a handled arrival.
// otherSquads is stock's count of the squads a coordination question is about.
bool DeferDedicatedCoopArrival(DedicatedCoopArrivalKind kind, const GROUP* group,
	const GROUP* dialogGroup = nullptr, unsigned otherSquads = 0) noexcept;
// The same for creatures (or a raid): stock's own code has chosen their sector and
// their number (Creature Spreading.h, CreaturesAreAttacking) and would open its panel or
// its autoresolve now. They come without a group. A squad of ours on foot in the sector
// stands for its battle; without one the battle is settled as the army's there would be.
DedicatedCoopCreatureAttackResult DeferDedicatedCoopCreatureAttack() noexcept;
// Peaceful play in a loaded sector runs the clock, and no stock box can be
// answered there. A battle arriving in any sector, the loaded one included
// (walls 3/3n), is postponed one game minute, as stock postpones one during a
// battle, and marks that it wants the map:
// the runtime brings both players back, where the arrival then happens and is
// deferred as usual. Called from the native arrival before the group moves;
// true means the arrival was postponed.
bool PostponeDedicatedCoopArrivalForMap(GROUP* group) noexcept;
// A dedicated co-op campaign keeps arrivals: nobody can answer a stock box about one.
bool DedicatedCoopArrivalsKept() noexcept;
// Enemies or militia who arrive in the loaded surface sector while it is still
// fought over join that fight, also when only militia are left to fight it.
bool DedicatedCoopArrivalJoinsLoadedBattle(const GROUP* group) noexcept;
// True from a postponement until the strategic map is up again.
bool DedicatedCoopArrivalWaitsForMap() noexcept;
// Clears the flag once the strategic map is up. The runtime calls this every
// frame, whatever its state: a flag left set would hold the clock and send the
// players back to the map from the next sector they enter.
void SettleDedicatedCoopArrivalMapWait() noexcept;
// Wall 4: a checked AIM landing that comes due while a world is loaded.
// Into the loaded sector it waits for the map (it marks the same flag, so the
// runtime holds the clock and takes both players back); during a battle it
// waits for the battle's end; an overdue landing (behind the clock after a
// warp that skips events) waits for the next minute, whatever its path. Each
// time the landing is booked again for the next game minute
// (PostponeAimMercArrivalChecked) and Waited is returned: the dispatcher then
// retires the executing event. Arrive leaves the landing to the checked
// arrival: no world or a loaded world elsewhere, exactly due. Refused is a
// refused booking; the hook stops on it, as on a refused arrival.
enum class DedicatedCoopAimLandingWait : std::uint8_t { Arrive, Waited, Refused };
DedicatedCoopAimLandingWait PostponeDedicatedCoopAimLanding(const CampaignAimArrivalRequest& request) noexcept;
// One line for each completed checked landing, naming its path.
void ReportDedicatedCoopAimLanding(const CampaignAimArrivalResult& result) noexcept;
// With no free sector to land in, stock drops the mercs among the enemy. The
// last merc of a flight to land there brings the battle's decision, as a squad
// arriving on foot does; a landing without enemies brings none.
void DeferDedicatedCoopLandingBattle(const CampaignAimArrivalRequest& request,
	const CampaignAimArrivalResult& result) noexcept;
// Internal native entry, not exposed to peers. Only final NPC acknowledgment or
// stopping an NPC-interrupted route is supported. Battles and coordination stay
// pending here: each has its own entry below.
// Replies never resume time, choose a battle result or rebuild a multi-leg path.
DedicatedCoopArrivalReplyResult ReplyToDedicatedCoopArrival(std::uint64_t decision,
	DedicatedCoopArrivalReply reply) noexcept;
// Something that passes by itself stands in the way of the preparation below:
// the events of the same minute, or a box the server is about to answer.
bool DedicatedCoopArrivalBattleMustWait() noexcept;
// Internal exact-once native battle preparation. No battle choice, world load,
// time resume, peer authority or output publication on failure. A valid retry
// returns the cached result without repeating native RNG/morale/wake effects.
DedicatedCoopArrivalPrepareResult PrepareDedicatedCoopArrivalBattle(std::uint64_t decision,
	NativePreBattlePreparation& output) noexcept;
// Explicit internal decision, not a peer authorization or automatic time-leader
// action. Consumes only a successfully entered sole pending battle. A partial
// native failure latches permanently; no replay can reload/reroll the world.
DedicatedCoopArrivalEnterResult EnterDedicatedCoopArrivalBattle(std::uint64_t decision,
	NativePreBattleDeployment deployment) noexcept;
// Explicit internal retreat, with the same exact preparation and route
// ownership requirements as entry. Success consumes only the sole battle and
// leaves time paused; partial native failure is latched, never replayed.
DedicatedCoopArrivalRetreatResult RetreatFromDedicatedCoopArrivalBattle(std::uint64_t decision) noexcept;
// The players' answer to the stock militia reinforcement question of the front
// battle (only while its preparation asks for it), then the exact preparation:
// accepting moves the neighbouring militia in as the stock Yes button does.
DedicatedCoopArrivalPrepareResult AnswerDedicatedCoopArrivalReinforcements(std::uint64_t decision, bool accept,
	NativePreBattlePreparation& output) noexcept;
// The players' answer to stock's "coordinate a simultaneous arrival?" (wall
// 2). Together: the squad goes back on the road and arrives with the last of
// the others, at stock's own minute. Alone: the question becomes the battle
// stock's NO starts, as a later decision, without the militia question. Time
// stays paused either way.
DedicatedCoopArrivalCoordinationResult AnswerDedicatedCoopArrivalCoordination(std::uint64_t decision,
	bool together) noexcept;
// Runs the stock autoresolve of the front militia battle headless and applies
// it (casualties, promotions, loyalty, enemy losses, battle time), consuming
// the decision. Context refusals have no side effects; anything else that does
// not resolve latches a failure, never a silent skip.
DedicatedCoopMilitiaBattleResult ResolveDedicatedCoopMilitiaBattle(std::uint64_t decision,
	DedicatedCoopMilitiaBattleOutcome& outcome) noexcept;
// Stock's autoresolve of the front battle, step by step before the players' eyes: a
// prepared battle whose Autoresolve button works, or one of militia or unconscious
// mercs alone. The decision stays pending and holds the campaign until the battle is
// closed; a refusal has no side effects.
DedicatedCoopArrivalFightResult BeginDedicatedCoopArrivalFight(std::uint64_t decision) noexcept;
// Stock's Done button for that battle, once it is over.
DedicatedCoopMilitiaBattleResult CloseDedicatedCoopArrivalFight(std::uint64_t decision,
	DedicatedCoopMilitiaBattleOutcome& outcome) noexcept;

#endif
