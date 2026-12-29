#include <Ja2/TacticalBattleCheckpointPolicy.h>
#include <cstdio>
#include <initializer_list>
#include <string_view>

namespace { int failures = 0; }
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
using Reason = Ja2TacticalBattleCheckpointReason;

namespace
{
Ja2TacticalCheckpointReadiness Quiet()
{
	Ja2TacticalCheckpointReadiness r;
	r.observed = true;
	r.turn.worldLoaded = r.turn.worldIntegrityValid = r.turn.sectorValid = true;
	r.turn.turnBased = r.turn.inCombat = true;
	r.turn.currentTeam = r.turn.playerTeam = 0;
	r.actors.complete = true; r.actors.activeActors = r.actors.inSectorActors = 8;
	r.effects.complete = true;
	return r;
}
template <typename Mutate>
void Expect(Reason expected, Mutate mutate, const char* message)
{
	auto r = Quiet();
	mutate(r);
	CHECK(EvaluateJa2TacticalBattleCheckpoint(r) == expected, message);
}
}

int main()
{
	CHECK(EvaluateJa2TacticalBattleCheckpoint(Quiet()) == Reason::None, "a quiet player turn of turn-based combat is supported");
	CHECK(EvaluateJa2TacticalBattleCheckpoint(Ja2TacticalCheckpointReadiness{}) == Reason::NotObserved,
		"nothing observed authorizes nothing");
	Expect(Reason::WorldNotLoaded, [](auto& r) { r.turn.worldLoaded = false; }, "a battle needs a loaded world");
	Expect(Reason::WorldIntegrityInvalid, [](auto& r) { r.turn.worldIntegrityValid = false; }, "a failed world never saves");
	Expect(Reason::NotTurnBasedCombat, [](auto& r) { r.turn.inCombat = false; }, "real-time play is not this class");
	Expect(Reason::NotTurnBasedCombat, [](auto& r) { r.turn.turnBased = false; }, "real-time combat is not this class");
	Expect(Reason::NotPlayerTurn, [](auto& r) { r.turn.currentTeam = 1; }, "an enemy turn waits");
	Expect(Reason::CombatActionsPending, [](auto& r) { r.turn.pendingCombatActions = 1; }, "a combat action in flight waits");
	Expect(Reason::EventsPending, [](auto& r) { r.events.delayed = 1; }, "a delayed tactical event waits");
	Expect(Reason::InterruptPending, [](auto& r) { r.turn.interruptActive = true; }, "an active interrupt waits");
	Expect(Reason::InterruptPending, [](auto& r) { r.turn.queuedInterrupters = 1; }, "queued interrupters wait");
	Expect(Reason::ActorScanIncomplete, [](auto& r) { r.actors.complete = false; }, "an incomplete actor scan fails closed");
	Expect(Reason::ActorBusy, [](auto& r) { r.actors.busyActors = 1; r.actors.hazards = 1u << 5; }, "a moving actor waits");
	Expect(Reason::EffectScanIncomplete, [](auto& r) { r.effects.complete = false; }, "an incomplete effect scan fails closed");
	Expect(Reason::ProjectileActive, [](auto& r) { r.effects.physicsObjects = 1; }, "a flying grenade waits");
	Expect(Reason::ProjectileActive, [](auto& r) { r.effects.bullets = 1; }, "a bullet in flight waits");
	Expect(Reason::ExplosionActive, [](auto& r) { r.effects.queuedExplosions = 1; }, "a blast about to come waits");
	Expect(Reason::None, [](auto& r) { r.effects.timedWorldBombs = 1; }, "a bomb that ticks is saved with the time it has left");
	Expect(Reason::None, [](auto& r) { r.actors.hazards = static_cast<std::uint32_t>(Ja2TacticalCheckpointActorHazard::Interaction); },
		"so is a merc who drags a body or keeps an enemy talking");
	Expect(Reason::None, [](auto& r) { r.effects.smokeEffects = 3; r.effects.lightEffects = 1; }, "smoke, fire and flares are saved with the battle");
	Expect(Reason::AnimationTileActive, [](auto& r) { r.effects.animationTilesPresent = true; }, "a transient tile waits");
	Expect(Reason::DialogueOrTimerPending, [](auto& r) { r.continuations.dialogueQueued = true; }, "queued dialogue waits");
	Expect(Reason::DecisionPending, [](auto& r) { r.continuations.surrenderDecision = true; }, "a pending surrender waits");
	Expect(Reason::DecisionPending, [](auto& r) { r.continuations.npcQuestion = true; }, "so does somebody's question");
	Expect(Reason::TransitionPending, [](auto& r) { r.continuations.traversal = true; }, "a traversal waits");
	Expect(Reason::SightPending, [](auto& r) { r.continuations.enemySighting = true; }, "an enemy sighting waits");
	// Real time: may the turns start now, to save the players' turn they begin?
	{
		using Hazard = Ja2TacticalCheckpointActorHazard;
		const auto realTime = [](Hazard hazard) {
			auto r = Quiet();
			r.turn.turnBased = true; r.turn.inCombat = false; r.turn.currentTeam = 1;
			r.actors.hazards = static_cast<std::uint32_t>(hazard); r.actors.busyActors = 1;
			return r;
		};
		for (Hazard hazard : {Hazard::NonIdleAnimation, Hazard::RouteContinuation, Hazard::Turning, Hazard::AnimationContinuation,
			Hazard::PendingAction, Hazard::AiContinuation, Hazard::ScheduleContinuation, Hazard::DormantAiState})
			CHECK(Ja2TacticalCombatMayStartForSave(realTime(hazard)), "whoever walks, turns or changes pose does not hold the turns up");
		for (Hazard hazard : {Hazard::InvalidBinding, Hazard::CoweringOrCollapsed, Hazard::PendingItem, Hazard::MedicalService,
			Hazard::DamageRecovery, Hazard::DeferredCallback, Hazard::FireContinuation, Hazard::WorldObjectContinuation})
			CHECK(!Ja2TacticalCombatMayStartForSave(realTime(hazard)), "a throw, first aid, a hit or a shot ends first");
		auto r = realTime(Hazard::RouteContinuation); r.turn.pendingCombatActions = 1;
		CHECK(!Ja2TacticalCombatMayStartForSave(r), "an attack under way ends first");
		r = realTime(Hazard::RouteContinuation); r.effects.smokeEffects = 1;
		CHECK(Ja2TacticalCombatMayStartForSave(r), "nor does smoke, which the save holds");
		r = realTime(Hazard::RouteContinuation); r.continuations.dialogueActive = true;
		CHECK(!Ja2TacticalCombatMayStartForSave(r), "a line is spoken to its end");
		r = realTime(Hazard::RouteContinuation); r.continuations.arrivalDecision = true;
		CHECK(!Ja2TacticalCombatMayStartForSave(r), "a decision the players owe comes first");
		CHECK(EvaluateJa2TacticalBattleCheckpoint(realTime(Hazard::DormantAiState)) == Reason::NotTurnBasedCombat,
			"and a battle is never saved in real time");
		// A won or peaceful sector is saved as it plays on.
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(realTime(Hazard::RouteContinuation)) == Reason::None,
			"a sector is saved while people walk about in it");
		r = realTime(Hazard::RouteContinuation); r.turn.turnBased = false;
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(r) == Reason::None, "with or without stock's turn mode");
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(realTime(Hazard::MedicalService)) == Reason::ActorBusy,
			"first aid that auto-bandage hands out ends first");
		r = realTime(Hazard::RouteContinuation); r.effects.timedWorldBombs = 1;
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(r) == Reason::None, "a bomb that ticks does not hold it up");
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(realTime(Hazard::Interaction)) == Reason::None, "nor does who drags a body");
		r = realTime(Hazard::RouteContinuation); r.turn.worldLoaded = false;
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(r) == Reason::WorldNotLoaded, "and it needs a sector");
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(Quiet()) == Reason::NotRealTime, "a battle keeps to its own rule");
		CHECK(EvaluateJa2TacticalRealTimeCheckpoint(Ja2TacticalCheckpointReadiness{}) == Reason::NotObserved,
			"nothing observed authorizes nothing here either");
	}
	for (unsigned value = 0; value <= static_cast<unsigned>(Reason::NotRealTime); ++value)
		CHECK(std::string_view(Ja2TacticalBattleCheckpointReasonName(static_cast<Reason>(value))) != "unknown",
			"every reason has a name");
	if (failures) return 1;
	std::printf("tactical battle checkpoint policy tests passed\n");
	return 0;
}
