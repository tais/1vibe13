#ifndef JA2_PRE_BATTLE_PREPARATION_H
#define JA2_PRE_BATTLE_PREPARATION_H

#include <cstdint>
struct GROUP;
class TacticalActor;

// Native gameplay permissions, not buttons, network authority or a decision.
struct NativePreBattleActions
{
	bool autoResolve = false, enterSector = false, retreat = false;
	bool tacticalPlacement = false;
};
struct NativePreBattlePreparation
{
	std::uint8_t encounterCode = 0;
	std::uint32_t involvedMercs = 0, uninvolvedMercs = 0;
	// The panel's Enemies and Militia counts (RenderPreBattleInterface): the
	// enemies only while NativePreBattleEnemyCountKnown, else stock shows "?".
	std::uint32_t enemies = 0, militia = 0;
	bool enemiesKnown = false;
	float ambushRadiusModifier = 0;
	NativePreBattleActions actions{};
};
// The stock "militia in neighbouring sectors can help" question, answered by
// the players before preparation: Accepted moves them in (stock MSCallBack).
enum class NativePreBattleReinforcement : std::uint8_t { Unasked, Declined, Accepted };
enum class NativePreBattlePrepareResult : std::uint8_t
{
	Prepared, InvalidContext, UnsupportedContext, ReinforcementDecisionRequired
};

// Spread is an explicit player choice, not a default that skips deployment.
// Forced insertion is only legal when the native encounter has no placement UI.
enum class NativePreBattleDeployment : std::uint8_t { Forced, Spread };
enum class NativePreBattleEnterResult : std::uint8_t
{
	Entered, InvalidContext, UnsupportedContext, DeploymentRequired, MapUnavailable, Failed
};
enum class NativePreBattleRetreatResult : std::uint8_t
{
	Retreated, InvalidContext, NotPermitted, UnsupportedContext, AutoResolveRequired, Failed,
	// The mercs are gone and the militia fight on: autoresolve settles it, as
	// stock's Retreat button does.
	RetreatedMilitiaFightsOn
};

// The army group the militia would go on fighting if the mercs retreat now, or
// null: no militia there, or no group of the army to fight.
GROUP* ResolveHeadlessPreBattleMilitiaFight();

bool NativePreBattleUsesTacticalPlacement(const GROUP* battleGroup);
// Whether the pre-battle panel shows the enemies' number rather than "?":
// not for creature, bloodcat, zombie or bandit encounters, and only once the
// player knows how many are in the battle sector.
bool NativePreBattleEnemyCountKnown();
// What stock calls an army (or militia) group's attack on the sector it is in:
// a transport met on its way, an invasion where the sector matters (a town, a
// SAM site), else an encounter. Autoresolve favours the defenders only in the
// last and the first. Our own squad enters an enemy sector where a garrison
// stands, or else meets a transport or a group on the road.
std::uint8_t NativeGroupAttackEncounterCode(const GROUP& attacker);
// Every merc of ours in this surface sector is alive but unconscious, and
// there is at least one: stock sends that battle straight to autoresolve.
// False when anybody there can fight, or is a robot, an escorted person or in
// a vehicle, which co-op does not autoresolve.
bool NativeOnlyUnconsciousMercsDefend(std::uint8_t x, std::uint8_t y);
// Our first squad, on foot or in a vehicle, in this surface sector that can meet an attack there: all of it can take part, and
// somebody in it can speak for it. Null: none.
GROUP* FindNativePreBattleSquad(std::uint8_t x, std::uint8_t y);
// The panel's COND column for a merc: the index of stock's pConditionStrings
// that GetSoldierConditionInfo prints (0 excellent .. 8 dead).
std::uint8_t NativeSoldierConditionIndex(TacticalActor& soldier);
void ApplyNativePreBattleMorale(const GROUP& dialogGroup);
bool IsHeadlessPreBattleActive() noexcept;
// Worldless surface arrival only, after the caller has bounded and validated
// the native group/member graph. Rejections have no gameplay side effects.
// The caller owns exact-once execution and must latch any thrown failure:
// preparation consumes native RNG, wakes mercs and applies native records.
// An unanswered reinforcement question (militia adjacent, reinforcements on)
// returns ReinforcementDecisionRequired with no side effects.
// Creatures (or a raid) that attack the sector have no group: battleGroup and
// dialogGroup are then the squad that stands there (FindNativePreBattleSquad).
NativePreBattlePrepareResult PrepareHeadlessPreBattle(GROUP& battleGroup,
	GROUP& dialogGroup, bool justRetreated, NativePreBattleReinforcement reinforcement,
	NativePreBattlePreparation& output);
// A resumed campaign's prepared battle: the same native state as after the
// preparation that was saved, without any of its effects (dice, morale,
// wake-ups, militia moves), which the campaign already holds. False, and no
// change, when the campaign's mercs are not the ones it was prepared with.
bool RestoreHeadlessPreBattle(GROUP& battleGroup, const NativePreBattlePreparation& saved);
// Separate committed-frame action after exact preparation/context validation.
// Uses the normal sector loader, insertion, quests and AI initialization. The
// caller must latch Failed/exception: world entry cannot be rolled back/retried.
NativePreBattleEnterResult EnterHeadlessPreBattle(NativePreBattleDeployment deployment);
// Surface on-foot squads only. Uses the same retreat gameplay as the local
// button, including records, movement events, loyalty and enemy response.
// Militia requiring an autoresolve continuation reject before mutation. Failed
// is terminal after native effects begin; the caller must never replay it.
NativePreBattleRetreatResult RetreatHeadlessPreBattle();
// Loader-only boundary, after the map/temp state is loaded and before native
// soldiers/AI are populated. False aborts the load; no GUI is opened.
bool ApplyHeadlessPreBattleDeployment();
bool IsHeadlessPreBattleEntryInProgress() noexcept;
// The prepared battle's Autoresolve button works.
bool HeadlessPreBattleOffersAutoResolve() noexcept;
// Whether every squad in the current battle has a sector to retreat to: stock's autoresolve
// lets the mercs leave without asking.
bool NativeBattleMercsCanRetreat();
// Campaign teardown only, not a player cancellation or rollback of preparation.
void ResetHeadlessPreBattle() noexcept;

#endif
