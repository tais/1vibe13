#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopRuntime.h"
#include "TacticalWorldAdapter.h"
#include "types.h"
#include "Game Clock.h"
#include "Overhead.h"
#include "strategicmap.h"
#include "strategic.h"
#include "connect.h"
#include <algorithm>
#include <cstdio>
#include <limits>

namespace
{
DedicatedCoopBattleNoticeState* bound = nullptr;
bool NativeContext() noexcept
{
	const auto& world = CaptureJa2TacticalWorld();
	return IsDedicatedCoopProcess() && !is_networked && !is_client && !is_server &&
		world.loaded && world.worldGeneration && world.turnSerial &&
		!world.turn.inCombat && !gTacticalStatus.fLastBattleWon &&
		world.sector.x >= 1 && world.sector.x <= 16 && world.sector.y >= 1 && world.sector.y <= 16 &&
		world.sector.z >= 0 && world.sector.z <= 3;
}
bool SameContext(const DedicatedCoopBattleNotice& notice) noexcept
{
	const auto& world = CaptureJa2TacticalWorld();
	return NativeContext() && notice.worldGeneration == world.worldGeneration &&
		notice.turnSerial == world.turnSerial && notice.sector == world.sector;
}
}

DedicatedCoopBattleNoticeState::~DedicatedCoopBattleNoticeState()
{ UnbindDedicatedCoopBattleNoticeState(*this); }
bool BindDedicatedCoopBattleNoticeState(DedicatedCoopBattleNoticeState& state) noexcept
{
	if (bound && bound != &state) return false;
	bound = &state;
	return true;
}
void UnbindDedicatedCoopBattleNoticeState(DedicatedCoopBattleNoticeState& state) noexcept
{ if (bound == &state) bound = nullptr; }
bool DedicatedCoopBattleNoticePending() noexcept
{ return bound && (bound->pending() || bound->failure()); }

bool HoldDedicatedCoopBattleNoticePause() noexcept
{
	if (!bound || !bound->pending() || bound->acknowledged() || bound->failure() ||
		(GamePaused() && !IsTimeBeingCompressed())) return false;
	StopTimeCompression(); PauseGame();
	return true;
}

bool DeferDedicatedCoopBattleNotice(DedicatedCoopBattleNoticeKind kind) noexcept
{
	if (!bound || !IsDedicatedCoopProcess() || is_networked || is_client || is_server) return false;
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return true;
	if (kind < DedicatedCoopBattleNoticeKind::Defeated || kind > DedicatedCoopBattleNoticeKind::Surrendered || !NativeContext())
	{ bound->failure_ = "invalid native battle notice"; return true; }
	if (bound->notice_.id)
	{
		// The squad gave up, and those who could not go with the others are lost in the same breath.
		// That is one end of one battle; the first notice says it.
		const bool sameEnd = bound->notice_.kind == kind || bound->notice_.kind == DedicatedCoopBattleNoticeKind::Surrendered;
		if (!sameEnd || !SameContext(bound->notice_))
			bound->failure_ = "overlapping native battle notices";
		return true;
	}
	if (bound->nextId_ == std::numeric_limits<std::uint64_t>::max())
	{ bound->failure_ = "native battle notice IDs exhausted"; return true; }
	const auto& world = CaptureJa2TacticalWorld();
	bound->notice_ = {bound->nextId_++, world.worldGeneration, world.turnSerial, world.sector, kind};
	std::printf("[dedicated] native battle notice pending: id=%llu; kind=%u; world=%llu; turn=%llu; awaiting a player acknowledgement\n",
		static_cast<unsigned long long>(bound->notice_.id), unsigned(kind),
		static_cast<unsigned long long>(world.worldGeneration), static_cast<unsigned long long>(world.turnSerial));
	std::fflush(stdout);
	return true;
}

bool DeferDedicatedCoopBattleSectorLoss(std::int16_t x, std::int16_t y, std::int8_t z) noexcept
{
	if (!bound || !IsDedicatedCoopProcess() || is_networked || is_client || is_server ||
		!bound->notice_.id || z != 0 || !(bound->notice_.sector == (TacticalWorldSession::Sector{x, y, z})) ||
		IsDedicatedCoopMapNotice(bound->notice_.kind)) return false; // map notices: DeferDedicatedCoopWorldlessSectorLoss
	if (bound->failure_) return true;
	if (bound->acknowledged_ || !SameContext(bound->notice_) ||
		!StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled)
	{ bound->failure_ = "native sector loss changed after battle notice acknowledgement"; return true; }
	if (bound->notice_.sectorControlLost) return true;
	if (bound->nextId_ == std::numeric_limits<std::uint64_t>::max())
	{ bound->failure_ = "native battle notice IDs exhausted"; return true; }
	bound->notice_.id = bound->nextId_++;
	bound->notice_.sectorControlLost = true;
	std::printf("[dedicated] native battle notice includes lost sector: id=%llu; sector=%d,%d,%d\n",
		static_cast<unsigned long long>(bound->notice_.id), int(x), int(y), int(z));
	std::fflush(stdout);
	return true;
}

bool PublishDedicatedCoopMilitiaBattleNotice(std::uint8_t x, std::uint8_t y, DedicatedCoopBattleNoticeKind kind,
	std::uint16_t militiaLost, std::uint16_t enemiesKilled) noexcept
{
	if (!bound || !IsDedicatedCoopProcess() || is_networked || is_client || is_server) return false;
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return false;
	// Reinforcements for a sector the queen wants back take it at once when they win, while stock still
	// clears the battle away. The loss came first then, and one notice says both.
	const bool lostAlready = bound->notice_.id && !bound->acknowledged_ && kind != DedicatedCoopBattleNoticeKind::MilitiaHeld &&
		bound->notice_.kind == DedicatedCoopBattleNoticeKind::SectorLost &&
		bound->notice_.sector == (TacticalWorldSession::Sector{x, y, 0});
	if ((bound->notice_.id && !lostAlready) || !IsDedicatedCoopMilitiaBattleNotice(kind) || x < 1 || x > 16 || y < 1 || y > 16)
	{ bound->failure_ = bound->notice_.id ? "overlapping native battle notices" : "invalid militia battle notice"; return false; }
	if (bound->nextId_ == std::numeric_limits<std::uint64_t>::max())
	{ bound->failure_ = "native battle notice IDs exhausted"; return false; }
	DedicatedCoopBattleNotice notice;
	notice.id = bound->nextId_++;
	notice.sector = {x, y, 0};
	notice.kind = kind;
	notice.sectorControlLost = lostAlready;
	notice.militiaLost = static_cast<std::uint8_t>(std::min<std::uint16_t>(militiaLost, 255));
	notice.enemiesKilled = static_cast<std::uint8_t>(std::min<std::uint16_t>(enemiesKilled, 255));
	bound->notice_ = notice;
	bound->acknowledged_ = false;
	std::printf("[dedicated] militia battle notice pending: id=%llu; sector=%u,%u; outcome=%s; militia_lost=%u; enemies_killed=%u; awaiting a player acknowledgement\n",
		static_cast<unsigned long long>(notice.id), unsigned(x), unsigned(y),
		kind == DedicatedCoopBattleNoticeKind::MilitiaHeld ? "held" : kind == DedicatedCoopBattleNoticeKind::MilitiaDefeated ? "defeated" :
			kind == DedicatedCoopBattleNoticeKind::MercsKilled ? "mercs-killed" : "mercs-captured",
		unsigned(notice.militiaLost), unsigned(notice.enemiesKilled));
	std::fflush(stdout);
	return true;
}

bool DeferDedicatedCoopWorldlessSectorLoss(std::int16_t x, std::int16_t y, std::int8_t z) noexcept
{
	if (!bound || !IsDedicatedCoopProcess() || is_networked || is_client || is_server || IsJa2TacticalWorldLoaded()) return false;
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return true;
	if (z != 0 || x < 1 || x > 16 || y < 1 || y > 16)
	{ bound->failure_ = "invalid worldless sector loss"; return true; }
	if (bound->nextId_ == std::numeric_limits<std::uint64_t>::max())
	{ bound->failure_ = "native battle notice IDs exhausted"; return true; }
	const TacticalWorldSession::Sector sector{x, y, 0};
	if (bound->notice_.id)
	{
		// The battle just lost was for this very sector: one notice says both. A
		// new identity invalidates an acknowledgement prepared for the old text.
		if (!IsDedicatedCoopMilitiaBattleNotice(bound->notice_.kind) ||
			bound->notice_.kind == DedicatedCoopBattleNoticeKind::MilitiaHeld || !(bound->notice_.sector == sector) ||
			bound->acknowledged_)
		{ bound->failure_ = "worldless sector loss overlaps another battle notice"; return true; }
		bound->notice_.id = bound->nextId_++;
		bound->notice_.sectorControlLost = true;
	}
	else
	{
		DedicatedCoopBattleNotice notice;
		notice.id = bound->nextId_++;
		notice.sector = sector;
		notice.kind = DedicatedCoopBattleNoticeKind::SectorLost;
		notice.sectorControlLost = true;
		bound->notice_ = notice;
		bound->acknowledged_ = false;
	}
	std::printf("[dedicated] sector loss notice pending: id=%llu; sector=%d,%d; kind=%u; awaiting a player acknowledgement\n",
		static_cast<unsigned long long>(bound->notice_.id), int(x), int(y), unsigned(bound->notice_.kind));
	std::fflush(stdout);
	return true;
}

DedicatedCoopBattleNoticeResult AcknowledgeDedicatedCoopBattleNotice(std::uint64_t id) noexcept
{
	using Result = DedicatedCoopBattleNoticeResult;
	if (!bound) return Result::NotPending;
	if (bound->failure_) return Result::Failed;
	if (!bound->notice_.id) return Result::NotPending;
	if (!id || id != bound->notice_.id) return Result::StaleNotice;
	if (bound->acknowledged_) return Result::NotPending;
	if (IsDedicatedCoopMapNotice(bound->notice_.kind))
	{
		// Nothing to unload: the battle or loss was resolved and applied already.
		if (IsJa2TacticalWorldLoaded()) return Result::NativeContextChanged;
		std::printf("[dedicated] militia battle notice acknowledged: id=%llu\n", static_cast<unsigned long long>(id));
		std::fflush(stdout);
		bound->notice_ = {};
		return Result::Applied;
	}
	if (!SameContext(bound->notice_)) return Result::NativeContextChanged;
	bound->acknowledged_ = true;
	return Result::Applied;
}

DedicatedCoopBattleNoticeResult CompleteDedicatedCoopBattleNotice(std::uint64_t id) noexcept
{
	using Result = DedicatedCoopBattleNoticeResult;
	if (!bound) return Result::NotPending;
	if (bound->failure_) return Result::Failed;
	if (!bound->notice_.id || !bound->acknowledged_) return Result::NotPending;
	if (!id || id != bound->notice_.id) return Result::StaleNotice;
	if (!SameContext(bound->notice_))
	{
		bound->failure_ = "native battle notice context changed before unload";
		return Result::Failed;
	}
	// Consume before the ordinary native unload. A partial sector save, exception
	// or refusal must not allow a duplicate acknowledgement to repeat its effects.
	bound->notice_ = {};
	bound->acknowledged_ = false;
	try
	{
		if (!CheckAndHandleUnloadingOfCurrentWorld() || IsJa2TacticalWorldLoaded())
		{
			bound->failure_ = "native battle notice world unload refused";
			return Result::Failed;
		}
	}
	catch (...)
	{
		bound->failure_ = "native battle notice continuation failed";
		return Result::Failed;
	}
	return Result::Applied;
}
