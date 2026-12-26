#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopRuntime.h"
#include "DedicatedCoopAttack.h"
#include "TacticalWorldAdapter.h"
#include "types.h"
#include "Assignments.h"
#include "Meanwhile.h"
#include "Game Clock.h"
#include "Game Event Hook.h"
#include "GameSettings.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "connect.h"
#include <cstdio>
#include <limits>

namespace
{
DedicatedCoopMeanwhileState* bound = nullptr;
bool NativeContext() noexcept
{
	const auto& scene = gCurrentMeanwhileDef;
	return IsDedicatedCoopProcess() && !is_networked && !is_client && !is_server &&
		gfMeanwhileTryingToStart && !gfInMeanwhile && !gfTacticalTraversal &&
		!(gTacticalStatus.uiFlags & LOADING_SAVED_GAME) && !IsJa2TacticalCombatActive() &&
		GamePaused() && PauseStateLocked() && guiLockPauseStateLastReasonId == 6 &&
		scene.ubMeanwhileID < NUM_MEANWHILES && scene.sSectorX >= 1 && scene.sSectorX <= 16 &&
		scene.sSectorY >= 1 && scene.sSectorY <= 16;
}
bool SameContext(const DedicatedCoopMeanwhileNotice& notice) noexcept
{
	const auto& world = CaptureJa2TacticalWorld();
	const auto& scene = gCurrentMeanwhileDef;
	return NativeContext() && notice.worldSeconds == GetWorldTotalSeconds() &&
		notice.worldLoaded == world.loaded && notice.worldGeneration == world.worldGeneration &&
		notice.turnSerial == world.turnSerial && notice.worldSector == world.sector &&
		notice.scene == scene.ubMeanwhileID && notice.npc == scene.ubNPCNumber &&
		notice.triggerEvent == scene.usTriggerEvent && notice.sceneX == scene.sSectorX && notice.sceneY == scene.sSectorY;
}
// The scene does not come: it releases its own pause lock, and nobody else's.
void GiveClockBack() noexcept
{
	gfMeanwhileTryingToStart = FALSE;
	if (PauseStateLocked() && guiLockPauseStateLastReasonId == 6) UnLockPauseState();
	if (!PauseStateLocked()) UnPauseGame();
}
// A fight began while the scene still waited to start (the shot it waited for hit a
// civilian, say). Stock puts a scene off for as long as there are enemies about
// (DelayEventIfBattleInProgress): so does this one, and the clock goes back to the fight.
bool PutOffForFight() noexcept
{
	if (!gfMeanwhileTryingToStart || gfInMeanwhile || !IsJa2TacticalCombatActive()) return false;
	constexpr UINT32 minutes = 5;
	const UINT32 scene = gCurrentMeanwhileDef.ubMeanwhileID;
	try { if (!AddStrategicEvent(EVENT_MEANWHILE, GetWorldTotalMin() + minutes, scene)) return false; }
	catch (...) { return false; }
	GiveClockBack();
	std::printf("[dedicated] native meanwhile put off: scene=%u; a fight began\n", unsigned(scene));
	std::fflush(stdout);
	return true;
}
// CheckForMeanwhileOKStart's own rule, which comes after the point where co-op holds the
// scene: the queen questions nobody when no prisoner is left for her, because they died
// or were fired. Stock then goes on without a box, and this scene has no other effect.
bool NobodyToInterrogate() noexcept
{
	if (!gfMeanwhileTryingToStart || gfInMeanwhile || gCurrentMeanwhileDef.ubMeanwhileID != INTERROGATION) return false;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const actor = GetJa2SoldierRepository().resolve(id.i);
		if (actor && actor->roster().active() && actor->assignment().current() == ASSIGNMENT_POW &&
			actor->vitals().health() > 0 && actor->identity().profile() != NO_PROFILE &&
			gMercProfiles[actor->identity().profile()].bMercStatus != MERC_FIRED_AS_A_POW &&
			actor->deployment().sectorX() == gModSettings.ubMeanwhileInterrogatePOWSectorX &&
			actor->deployment().sectorY() == gModSettings.ubMeanwhileInterrogatePOWSectorY &&
			actor->deployment().sectorZ() == 0) return false;
	}
	return true;
}
bool LeaveOutEmptyInterrogation() noexcept
{
	if (!NobodyToInterrogate()) return false;
	GiveClockBack();
	std::printf("[dedicated] native meanwhile left out: scene=%u; no prisoner is there any more\n", unsigned(INTERROGATION));
	std::fflush(stdout);
	return true;
}
}

DedicatedCoopMeanwhileState::~DedicatedCoopMeanwhileState()
{ UnbindDedicatedCoopMeanwhileState(*this); }
bool BindDedicatedCoopMeanwhileState(DedicatedCoopMeanwhileState& state) noexcept
{
	if (bound && bound != &state) return false;
	bound = &state; return true;
}
void UnbindDedicatedCoopMeanwhileState(DedicatedCoopMeanwhileState& state) noexcept
{ if (bound == &state) bound = nullptr; }
bool DedicatedCoopMeanwhilePending() noexcept
{ return bound && (bound->pending() || bound->failure()); }
const DedicatedCoopMeanwhileNotice* PendingDedicatedCoopMeanwhile() noexcept
{ return bound && !bound->failure() && !bound->acknowledged() ? bound->pending() : nullptr; }
bool DedicatedCoopMeanwhileComesFirst() noexcept
{ return bound && (bound->pending() || (gfMeanwhileTryingToStart && !gfInMeanwhile)); }

bool DeferDedicatedCoopMeanwhile() noexcept
{
	if (!bound || !IsDedicatedCoopProcess() || is_networked || is_client || is_server) return false;
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return true;
	if (!bound->notice_.id && (PutOffForFight() || LeaveOutEmptyInterrogation())) return true;
	// Somebody's shot is still in the air. The box holds the frames that would end it,
	// and its Skip waits for just that end. Stock asks again every frame.
	if (!bound->notice_.id && (DedicatedCoopAttackPending() || GetJa2PendingTacticalCombatActions() != 0)) return true;
	// BeginMeanwhile locked the pause (reason 6). A merc's line that was being
	// said then released that lock when it ended (HandleDialogue), and stock
	// only asks once nobody talks. Stock's message box would lock the pause
	// again; the held scene does the same. Another owner's lock is left alone.
	if (gfMeanwhileTryingToStart && !gfInMeanwhile && !PauseStateLocked()) LockPauseState(6);
	if (!NativeContext())
	{
		std::printf("[dedicated] native meanwhile refused: scene=%u; trying=%d; running=%d; combat=%d; paused=%d; locked=%d; lock-reason=%u\n",
			unsigned(gCurrentMeanwhileDef.ubMeanwhileID), int(gfMeanwhileTryingToStart), int(gfInMeanwhile),
			int(IsJa2TacticalCombatActive()), int(GamePaused()), int(PauseStateLocked()), unsigned(guiLockPauseStateLastReasonId));
		std::fflush(stdout);
		bound->failure_ = "invalid native meanwhile context"; return true;
	}
	if (bound->notice_.id)
	{
		if (!SameContext(bound->notice_)) bound->failure_ = "overlapping native meanwhile scenes";
		return true;
	}
	if (bound->nextId_ == std::numeric_limits<std::uint64_t>::max())
	{ bound->failure_ = "native meanwhile IDs exhausted"; return true; }
	const auto& world = CaptureJa2TacticalWorld();
	const auto& scene = gCurrentMeanwhileDef;
	bound->notice_ = {bound->nextId_++, world.worldGeneration, world.turnSerial, GetWorldTotalSeconds(),
		world.sector, world.loaded, scene.sSectorX, scene.sSectorY, scene.usTriggerEvent, scene.ubMeanwhileID, scene.ubNPCNumber};
	std::printf("[dedicated] native meanwhile pending: id=%llu; scene=%u; time=%u; awaiting explicit skip\n",
		static_cast<unsigned long long>(bound->notice_.id), unsigned(scene.ubMeanwhileID), GetWorldTotalSeconds());
	std::fflush(stdout);
	return true;
}

DedicatedCoopMeanwhileResult AcknowledgeDedicatedCoopMeanwhile(std::uint64_t id) noexcept
{
	using Result = DedicatedCoopMeanwhileResult;
	if (!bound) return Result::NotPending;
	if (bound->failure_) return Result::Failed;
	if (!bound->notice_.id) return Result::NotPending;
	if (!id || id != bound->notice_.id) return Result::StaleNotice;
	if (bound->acknowledged_) return Result::NotPending;
	if (!SameContext(bound->notice_)) return Result::NativeContextChanged;
	bound->acknowledged_ = true;
	return Result::Applied;
}

DedicatedCoopMeanwhileResult CompleteDedicatedCoopMeanwhile(std::uint64_t id) noexcept
{
	using Result = DedicatedCoopMeanwhileResult;
	if (!bound) return Result::NotPending;
	if (bound->failure_) return Result::Failed;
	if (!bound->notice_.id || !bound->acknowledged_) return Result::NotPending;
	if (!id || id != bound->notice_.id) return Result::StaleNotice;
	if (!SameContext(bound->notice_))
	{ bound->failure_ = "native meanwhile context changed before skip"; return Result::Failed; }
	const auto scene = bound->notice_.scene;
	// Consume before applying consequences: a partial native failure must not
	// permit duplicate troop dispatches, quest starts or RNG consumption.
	bound->notice_ = {}; bound->acknowledged_ = false;
	gfMeanwhileTryingToStart = FALSE;
	try { SkipMeanwhileScene(); }
	catch (...)
	{
		bound->failure_ = "native meanwhile skip failed";
		InterruptTime(); StopTimeCompression(); PauseGame();
		return Result::Failed;
	}
	InterruptTime(); StopTimeCompression(); PauseGame();
	std::printf("[dedicated] native meanwhile skipped: id=%llu; scene=%u; time=%u; campaign paused\n",
		static_cast<unsigned long long>(id), unsigned(scene), GetWorldTotalSeconds());
	std::fflush(stdout);
	return Result::Applied;
}
