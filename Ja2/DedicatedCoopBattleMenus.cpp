#include "DedicatedCoopBattleMenus.h"

#include "Animation Control.h"
#include "Assignments.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopPlayers.h"
#include "Handle Doors.h"
#include "Handle UI.h"
#include "Isometric Utils.h"
#include "Overhead.h"
#include "Points.h"
#include "Soldier Add.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "Soldier macros.h"
#include "SoldierTooltips.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorMobility.h"
#include "TacticalActorRobotics.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"

#include <algorithm>
#include <cwchar>
#include <memory>
#include <vector>

using CoopSession::CoopBattleMenuEntry;
using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookChapter;
using CoopSession::CoopBookOutcome;
using CoopSession::MakeCoopBookAnswer;

namespace
{
// The person each player last pointed at.
struct PlayerLook
{
	CoopSession::PeerIdentity player{};
	std::uint64_t worldGeneration = 0;
	CoopSession::CoopPersonLook look;
};
std::vector<PlayerLook>& Looks()
{
	static std::vector<PlayerLook> looks;
	return looks;
}

// Stock switches the action entry off for a passenger who can't shoot from their seat.
bool SeatBlocksShots(TacticalActor& merc)
{
	if (!(merc.status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER))) return false;
	const INT32 vehicle = merc.deployment().vehicleId();
	const INT8 seat = GetSeatIndexFromSoldier(&merc);
	if (!pVehicleList || vehicle < 0 || vehicle >= ubNumberOfVehicles || seat < 0 || seat >= MAXPASSENGERS) return false;
	return gNewVehicle[pVehicleList[vehicle].ubVehicleType].VehicleSeats[seat].fBlockedShots == TRUE;
}

std::int16_t Points(INT16 points) noexcept
{
	return (std::max)(points, static_cast<INT16>(0));
}

// "%s" for the merc's name.
std::wstring Named(const wchar_t* text, TacticalActor& merc)
{
	std::wstring words(text);
	const auto at = words.find(L"%s");
	if (at != std::wstring::npos) words.replace(at, 2, merc.GetName());
	return words;
}
CoopBookAnswer Refuse(const wchar_t* text, TacticalActor& merc)
{
	return MakeCoopBookAnswer(CoopBookOutcome::Refused, Named(text, merc).c_str());
}

// Where stock lays down a patient or puts a doctor or repairman to work: a free tile
// beside `grid`. Stock's functions below take the first one without asking whether there
// is any.
bool RoomFor(TacticalActor& merc, UINT16 pose, INT32 grid)
{
	UINT8 direction = 0;
	return merc.position().level() == 0 && !TileIsOutOfBounds(grid) &&
		!TileIsOutOfBounds(FindGridNoFromSweetSpotWithStructData(&merc, pose, grid, 5, &direction, FALSE));
}

// MakeSoldiersTacticalAnimationReflectAssignment, from where the merc is.
void ShowAssignment(TacticalActor& merc)
{
	if (!merc.roster().inSector() || merc.vitals().health() < OKLIFE) return;
	const INT8 now = merc.assignment().current();
	const INT32 grid = merc.position().gridNo();
	// Stock's order: IS_PATIENT also holds for a doctor.
	if (IS_DOCTOR(now))
	{
		if (RoomFor(merc, BEING_DOCTOR, grid)) SoldierInSectorDoctor(&merc, grid);
	}
	else if (IS_PATIENT(now))
	{
		if (RoomFor(merc, BEING_PATIENT, grid)) SoldierInSectorPatient(&merc, grid);
	}
	else if (IS_REPAIR(now))
	{
		if (RoomFor(merc, BEING_REPAIRMAN, grid)) SoldierInSectorRepair(&merc, grid);
	}
	else if (merc.animationPlayback().state() != WKAEUP_FROM_SLEEP && merc.assignment().previous() >= ON_DUTY)
		(void)TacticalActorAnimationTransitions::changeState(merc, STANDING, 1, true);
}
}

CoopSession::CoopBattleMenuMerc CaptureDedicatedCoopBattleMenus(TacticalActor& merc)
{
	CoopSession::CoopBattleMenuMerc row;
	row.merc = GetJa2TacticalEntityId(merc);
	const auto grey = [&](CoopBattleMenuEntry entry, bool when) {
		if (when) row.greyed = static_cast<std::uint8_t>(row.greyed | CoopSession::CoopBattleMenuBit(entry));
	};
	const UINT32 flags = merc.status().flags();
	const bool robot = (flags & SOLDIER_ROBOT) != 0, vehicle = (flags & SOLDIER_VEHICLE) != 0;
	const bool obeys = !robot || TacticalActorRobotics::canBeControlled(merc);
	const bool escorted = AM_AN_EPC((&merc)) != 0;
	grey(CoopBattleMenuEntry::Run, robot || TacticalActorMobility::inWater(merc));
	grey(CoopBattleMenuEntry::Walk, !obeys);
	grey(CoopBattleMenuEntry::Sneak, !TacticalActorMobility::isValidStance(merc, ANIM_CROUCH));
	grey(CoopBattleMenuEntry::Crawl, !TacticalActorMobility::isValidStance(merc, ANIM_PRONE));
	grey(CoopBattleMenuEntry::Look, vehicle || !obeys);
	// What the hand holds greys it too: the client sees that itself.
	grey(CoopBattleMenuEntry::Action, vehicle || escorted || SeatBlocksShots(merc));
	grey(CoopBattleMenuEntry::Talk, escorted || vehicle);
	grey(CoopBattleMenuEntry::Hand, escorted || vehicle);

	BOOLEAN down = FALSE, up = FALSE;
	GetMercClimbDirection(merc.identity().id(), &down, &up);
	row.climbDown = down != FALSE;
	row.climbUp = up != FALSE;

	const auto cost = [&](std::uint8_t code, INT16 points) { row.doorPoints[code - 1u] = Points(points); };
	cost(HANDLE_DOOR_OPEN, GetAPsToOpenDoor(&merc));
	cost(HANDLE_DOOR_EXAMINE, APBPConstants[AP_EXAMINE_DOOR]);
	cost(HANDLE_DOOR_LOCKPICK, GetAPsToPicklock(&merc));
	cost(HANDLE_DOOR_FORCE, APBPConstants[AP_BOOT_DOOR]);
	cost(HANDLE_DOOR_UNLOCK, APBPConstants[AP_UNLOCK_DOOR]);
	cost(HANDLE_DOOR_EXPLODE, GetAPsToBombDoor(&merc));
	cost(HANDLE_DOOR_UNTRAP, GetAPsToUntrapDoor(&merc));
	cost(HANDLE_DOOR_CROWBAR, APBPConstants[AP_USE_CROWBAR]);
	return row;
}

std::wstring DedicatedCoopPersonText(TacticalActor& merc, TacticalActor& person)
{
	if (!merc.roster().active() || !merc.roster().inSector() || !person.roster().active() || !person.roster().inSector() ||
		person.awareness().visibility() == -1 || person.vitals().health() <= 0) return {};
	using Text = CHAR16[TOOLTIP_WORK_SIZE];
	static const std::unique_ptr<CHAR16[]> room = std::make_unique<CHAR16[]>(TOOLTIP_WORK_SIZE);
	Text& text = reinterpret_cast<Text&>(room[0]);
	text[0] = L'\0';
	if (!WriteSoldierTooltip(&person, &merc, &person, person.position().gridNo(), FALSE, text)) return {};
	std::wstring words(text, (std::wcslen)(text));
	if (words.size() > CoopSession::MaximumCoopPersonText) words.resize(CoopSession::MaximumCoopPersonText);
	return words;
}

void WriteDedicatedCoopBattleMenus(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	if (!view.tactical)
	{
		book.truncate(CoopBookChapter::BattleMenus, 0);
		return;
	}
	std::vector<CoopSession::CoopBattleMenuMerc> rows;
	for (const TacticalEntityId& id : view.mercs)
	{
		TacticalActor* const merc = ResolveJa2TacticalEntity(id);
		if (merc && merc->roster().active() && merc->roster().inSector() && merc->vitals().health() >= OKLIFE)
			rows.push_back(CaptureDedicatedCoopBattleMenus(*merc));
	}
	CoopSession::CoopBookWriter mercs;
	WriteCoopBattleMenuMercs(mercs, rows);
	(void)book.write(CoopBookChapter::BattleMenus, CoopSession::CoopBattleMenuMercsPage, mercs.bytes());

	auto& looks = Looks();
	const auto look = std::find_if(looks.begin(), looks.end(), [&](const PlayerLook& candidate) { return candidate.player == view.player; });
	if (look == looks.end()) return;
	if (look->worldGeneration != view.worldGeneration)
	{
		looks.erase(look);
		book.truncate(CoopBookChapter::BattleMenus, CoopSession::CoopBattleMenuPersonPage);
		return;
	}
	CoopSession::CoopBookWriter person;
	WriteCoopPersonLook(person, look->look);
	(void)book.write(CoopBookChapter::BattleMenus, CoopSession::CoopBattleMenuPersonPage, person.bytes());
}

CoopBookAnswer RunDedicatedCoopPersonLook(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	TacticalEntityId looker, seen;
	if (!CoopSession::ReadCoopPersonLookOrder(order.bytes, looker, seen)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.tactical || !view.controls(looker)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* const merc = ResolveJa2TacticalEntity(looker);
	TacticalActor* const person = ResolveJa2TacticalEntity(seen);
	if (!merc || !person) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	auto& looks = Looks();
	auto look = std::find_if(looks.begin(), looks.end(), [&](const PlayerLook& candidate) { return candidate.player == view.player; });
	if (look == looks.end())
	{
		// Players of an earlier session have no pages any more.
		if (looks.size() >= CoopSession::MaximumAuthorityPeers) looks.erase(looks.begin());
		look = looks.insert(looks.end(), PlayerLook{view.player});
	}
	look->worldGeneration = view.worldGeneration;
	look->look = {looker, seen, DedicatedCoopPersonText(*merc, *person)};
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

void ShowDedicatedCoopSectorAssignment(TacticalActor& merc)
{
	// Whoever got into a vehicle has the pose of their seat already.
	if (!merc.roster().inSector() || merc.assignment().current() == VEHICLE) return;
	(void)TacticalActorRouteExecution::stop(merc);
	ShowAssignment(merc);
}

CoopBookAnswer ApplyDedicatedCoopSectorAssignment(TacticalActor& merc, std::uint8_t kind, std::uint8_t parameter)
{
	using Code = DedicatedCoopAssignmentCode;
	using Kind = DedicatedCoopAssignmentKind;
	// Stock's menu in a sector has no sleep line: that is the map's column.
	if (kind == static_cast<std::uint8_t>(Kind::Rest) || kind == static_cast<std::uint8_t>(Kind::Wake))
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	const TacticalEntityId id = GetJa2TacticalEntityId(merc);
	switch (ApplyDedicatedCoopAssignment(id, kind, parameter, true))
	{
		case Code::Applied:
			// Whoever is no longer on the team (Unescort) keeps the pose they had.
			if (kind != static_cast<std::uint8_t>(Kind::Unescort) && ResolveJa2TacticalEntity(id) == &merc)
				ShowDedicatedCoopSectorAssignment(merc);
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case Code::Unchanged: return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case Code::InvalidParameter:
		case Code::UnsupportedKind: return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		case Code::InsufficientFunds: return Refuse(L"There is not enough money for that.", merc);
		case Code::FeeNotAgreed: return Refuse(L"The militia training in this sector has to be paid for first.", merc);
		case Code::BetweenSectors:
		case Code::MercUnavailable: return Refuse(L"%s can't take an assignment now.", merc);
		case Code::WorldLoaded:
		case Code::OthersMerc:
		case Code::Refused: break;
	}
	return Refuse(L"%s can't do that now.", merc);
}

const wchar_t* DedicatedCoopSectorAssignRefusal(const CoopSession::CoopBookView& view, TacticalActor& merc, std::uint8_t kind) noexcept
{
	const INT8 now = merc.assignment().current();
	if (!view.securedSector)
	{
		// Stock's menu refuses nearly all of it while a battle is on, and in co-op the other
		// player's fight goes on too. But whoever was at work when the enemy came can be
		// called back to a squad, as in stock: nobody could command them otherwise.
		if (kind != static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::Squad) || now < ON_DUTY || now == VEHICLE)
			return L"Not while there may be enemies in this sector.";
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0))
			return L"Not now. Try again in your own turn.";
	}
	// Auto-bandage walks the squad about and stands everybody up again when it ends; stock
	// lets nobody do anything else meanwhile.
	if (gTacticalStatus.fAutoBandageMode || gTacticalStatus.fAutoBandagePending) return L"Not while first aid is being given.";
	return nullptr;
}

CoopBookAnswer RefuseOthersDedicatedCoopMerc(const CoopSession::CoopBookView& view, const TacticalActor& merc)
{
	const CoopSession::PeerIdentity* const owner = view.ownerOf(GetJa2TacticalEntityId(merc));
	const std::wstring words = std::wstring(merc.identity().name()) + L" belongs to " +
		(owner ? DedicatedCoopPlayerName(*owner) : std::wstring(L"another player")) + L".";
	return MakeCoopBookAnswer(CoopBookOutcome::Refused, words.c_str());
}

bool MayAssignInDedicatedCoopSector(const CoopSession::CoopBookView& view, TacticalActor& merc, std::uint8_t kind, CoopBookAnswer& refusal)
{
	if (const wchar_t* const notNow = DedicatedCoopSectorAssignRefusal(view, merc, kind))
	{
		refusal = MakeCoopBookAnswer(CoopBookOutcome::NotNow, notNow);
		return false;
	}
	// Whoever works on something is nobody's to command; any player may call them back.
	if (view.controls(GetJa2TacticalEntityId(merc)) || !OK_CONTROLLABLE_MERC((&merc))) return true;
	refusal = RefuseOthersDedicatedCoopMerc(view, merc);
	return false;
}

CoopBookAnswer RunDedicatedCoopSectorAssign(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopSectorAssign assign;
	if (!ReadCoopSectorAssign(order.bytes, assign)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.tactical) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* const merc = ResolveJa2TacticalEntity(assign.merc);
	if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM || !merc->roster().inSector())
		return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	CoopBookAnswer refusal;
	if (!MayAssignInDedicatedCoopSector(view, *merc, assign.kind, refusal)) return refusal;
	return ApplyDedicatedCoopSectorAssignment(*merc, assign.kind, assign.parameter);
}
