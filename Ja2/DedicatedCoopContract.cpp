#include "DedicatedCoopContract.h"
#include "DedicatedCoopExitGrid.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalWorldAdapter.h"
#include "Assignments.h"
#include "Merc Contract.h"
#include "Map Screen Interface.h"
#include "Dialogue Control.h"
#include "Morale.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "LaptopSave.h"
#include "history.h"
#include "Overhead.h"
#include "Isometric Utils.h"
#include "random.h"
#include "Soldier macros.h"
#include "SoldierRepository.h"
#include "Strategic Status.h"
#include "Map Screen Helicopter.h"
#include "strategic.h"
#include "strategicmap.h"

extern BOOLEAN fPausedTimeDuringQuote;
void HandleUniqueEventWhenPlayerLeavesTeam(TacticalActor* pSoldier);

namespace
{
bool ContractMercReady(const TacticalActor* merc) noexcept
{
	return merc && merc->roster().active() && merc->roster().team() == OUR_TEAM &&
		merc->identity().profile() != NO_PROFILE && merc->vitals().health() >= OKLIFE &&
		merc->assignment().current() != IN_TRANSIT && merc->assignment().current() != ASSIGNMENT_POW &&
		merc->assignment().current() != ASSIGNMENT_DEAD;
}

// Stock lets the time go when somebody leaves the team. In a loaded sector a battle or
// a pause goes on instead.
class KeepsSectorClock
{
public:
	KeepsSectorClock() noexcept : loaded_(IsJa2TacticalWorldLoaded()), locked_(PauseStateLocked() != FALSE),
		paused_(GamePaused() != FALSE), reason_(guiLockPauseStateLastReasonId) {}
	~KeepsSectorClock()
	{
		if (!loaded_) return;
		if (paused_) PauseGame();
		else if (GamePaused()) UnPauseGame();
		if (locked_) LockPauseState(reason_);
	}
	KeepsSectorClock(const KeepsSectorClock&) = delete;
	KeepsSectorClock& operator=(const KeepsSectorClock&) = delete;
private:
	bool loaded_, locked_, paused_;
	UINT32 reason_;
};

// Whoever is fired within three hours of signing holds it against the player for some days,
// and AIM and their friends hear of it (BeginRemoveMercFromContract).
void ResentEarlyFiring(TacticalActor* merc)
{
	if (merc->vitals().health() <= CONSCIOUSNESS || AM_A_ROBOT(merc) ||
		GetWorldTotalMin() - merc->employment().lastContractUpdateTime() >= 60 * 3) return;
	gMercProfiles[merc->identity().profile()].ubDaysOfMoraleHangover = static_cast<UINT8>(3 + Random(4));
	if (merc->employment().mercenaryType() != MERC_TYPE__AIM_MERC) return;
	ModifyPlayerReputation(REPUTATION_EARLY_FIRING);
	HandleBuddiesReactionToFiringMerc(merc, MORALE_BUDDY_FIRED_EARLY);
}
}

bool DedicatedCoopContractEnded(const TacticalActor& merc) noexcept
{
	return merc.roster().active() && merc.employment().mercenaryType() == MERC_TYPE__AIM_MERC &&
		merc.assignment().current() != ASSIGNMENT_DEAD && merc.assignment().current() != ASSIGNMENT_POW &&
		merc.assignment().current() != IN_TRANSIT && merc.employment().endTime() > 0 &&
		merc.employment().endTime() <= static_cast<INT32>(GetWorldTotalMin());
}

std::uint8_t CountDedicatedCoopExpiredContracts() noexcept
{
	try
	{
		unsigned due = 0;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			const TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
			if (merc && DedicatedCoopContractEnded(*merc) && due < 255) ++due;
		}
		return static_cast<std::uint8_t>(due);
	}
	catch (...)
	{
		return 0;
	}
}

DedicatedCoopContractCode ExtendDedicatedCoopContract(TacticalEntityId identity, std::uint8_t length) noexcept
{
	using Code = DedicatedCoopContractCode;
	try
	{
		if (length < 1 || length > 3) return Code::InvalidLength;
		TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
		if (!ContractMercReady(merc)) return Code::MercUnavailable;
		if (merc->employment().mercenaryType() != MERC_TYPE__AIM_MERC) return Code::NotAimMerc;
		const auto& profile = gMercProfiles[merc->identity().profile()];
		const INT32 price = length == 1 ? profile.sSalary : length == 2 ? static_cast<INT32>(profile.uiWeeklySalary)
			: static_cast<INT32>(profile.uiBiWeeklySalary);
		if (price <= 0 || LaptopSaveInfo.iCurrentBalance < price) return Code::InsufficientFunds;
		// Somebody else may be saying that they leave: that line takes them off
		// the team and lets the time go again.
		const UINT32 queued = DialogueQueueLength();
		if (!WillMercRenew(merc, FALSE))
		{
			// The merc says why.
			(void)WillMercRenew(merc, TRUE);
			KeepDialogueQueueWords(queued);
			return Code::MercRefuses;
		}
		const INT32 before = merc->employment().endTime();
		const INT32 balance = LaptopSaveInfo.iCurrentBalance;
		// The stock insurance prompt is a modal box; co-op does not extend life
		// insurance on renewal, so hide the flag from MercContractHandling.
		const UINT16 insurance = merc->employment().lifeInsurance();
		merc->employment().lifeInsurance() = 0;
		const UINT8 action = length == 1 ? CONTRACT_EXTEND_1_DAY : length == 2 ? CONTRACT_EXTEND_1_WEEK : CONTRACT_EXTEND_2_WEEK;
		const BOOLEAN handled = MercContractHandling(merc, action);
		merc->employment().lifeInsurance() = insurance;
		// The merc's answer reaches the players; it must not hold the clock, and
		// the server has no menu to lock.
		fPausedTimeDuringQuote = FALSE;
		KeepDialogueQueueWords(queued);
		if (!handled || merc->employment().endTime() <= before || LaptopSaveInfo.iCurrentBalance >= balance)
			return handled ? Code::Failed : Code::MercRefuses;
		return Code::Applied;
	}
	catch (...)
	{
		return Code::Failed;
	}
}

DedicatedCoopContractCode DismissDedicatedCoopMerc(TacticalEntityId identity, DedicatedCoopLeavingGear gear,
	bool unasked, bool outOfSector) noexcept
{
	using Code = DedicatedCoopContractCode;
	try
	{
		const bool inPlay = IsJa2TacticalWorldLoaded();
		TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
		if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM ||
			merc->identity().profile() == NO_PROFILE || merc->assignment().current() == IN_TRANSIT ||
			merc->assignment().current() == ASSIGNMENT_POW ||
			merc->employment().mercenaryType() == MERC_TYPE__EPC || merc->employment().mercenaryType() == MERC_TYPE__VEHICLE)
			return Code::MercUnavailable;
		if (inPlay && ((merc->roster().inSector() && !outOfSector) || !DedicatedCoopLoadedSectorHeldWithout(&identity, 1)))
			return Code::WorldLoaded;
		const KeepsSectorClock clock;
		const UINT32 queued = DialogueQueueLength();
		// Stock's "Remove Merc" for the dead: their gear lies with the body already,
		// and until then a recruit's wages go on.
		if (merc->vitals().health() <= 0)
		{
			if (!StrategicRemoveMerc(merc)) return Code::Failed;
			fPausedTimeDuringQuote = FALSE;
			KeepDialogueQueueHead(queued);
			return Code::Applied;
		}
		// A merc on the road may go as well, as in stock; the gear stays in the sector
		// the squad left. An ended contract holds the clock, so a squad that had to
		// arrive first would never arrive.
		if (!unasked)
		{
			merc->deployment().leaveHistoryCode() = HISTORY_MERC_FIRED;
			ResentEarlyFiring(merc);
		}
		// The unloaded-sector item drop needs an exact grid: without one it
		// picks a random tile from render bounds that only a loaded world sets.
		// Whoever landed in a quiet sector has not stood on any tile yet: their gear
		// lies near the middle (loading the sector looks for a free tile there). Whoever
		// stands in the loaded sector puts it down at their feet.
		if (!merc->roster().inSector() && (merc->deployment().strategicInsertionCode() != INSERTION_CODE_GRIDNO ||
			TileIsOutOfBounds(merc->deployment().strategicInsertionData())))
		{
			const INT32 last = merc->position().gridNo();
			merc->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
			merc->deployment().strategicInsertionData() = TileIsOutOfBounds(last)
				? WORLD_ROWS / 2 * WORLD_COLS + WORLD_COLS / 2 : last;
		}
		// Iggy goes over to the army when he leaves unpaid.
		HandleUniqueEventWhenPlayerLeavesTeam(merc);
		if (gear == DedicatedCoopLeavingGear::Here)
			HandleLeavingOfEquipmentInCurrentSector(merc->identity().id());
		else if (gear == DedicatedCoopLeavingGear::WithMerc) {}
		else if (StrategicMap[CALCULATE_STRATEGIC_INDEX(AIRPORT_X, AIRPORT_Y)].fEnemyControlled == FALSE)
			HandleMercLeavingEquipmentInDrassen(merc->identity().id());
		else HandleMercLeavingEquipmentInOmerta(merc->identity().id());
		if (!StrategicRemoveMerc(merc)) return Code::Failed;
		// In a sector the colleagues may say what they think of it.
		if (inPlay) return Code::Applied;
		fPausedTimeDuringQuote = FALSE;
		KeepDialogueQueueHead(queued);
		return Code::Applied;
	}
	catch (...)
	{
		return Code::Failed;
	}
}
