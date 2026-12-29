#include "DedicatedCoopMapBoxes.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopContract.h"
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopMapOrders.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopQuestions.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedServerOptions.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface.h"
#include "mapscreen.h"
#include "Merc Contract.h"
#include "Overhead.h"
#include "Queen Command.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "SoldierRepository.h"
#include "Strategic Movement.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "strategic.h"

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapBoxes.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace CoopSession;

// Merc Contract.cpp: stock's box about a leaving merc's gear.
void NotifyPlayerOfMercDepartureAndPromptEquipmentPlacement(TacticalActor* pSoldier, BOOLEAN fAddRehireButton);

namespace
{
// Something bigger waits for the players on the map: a battle that is about to begin
// counts its mercs already, and time stands still for it.
bool Busy() noexcept
{
	return DedicatedCoopArrivalDecisionPending() || DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending();
}

struct UpdateBox { CoopMapUpdateBox box; UINT32 resume = TIME_COMPRESS_X0; };
struct GearQuestion
{
	std::uint32_t question = 0;
	TacticalEntityId merc{};
	// Who asked for the dismissal; nobody for a merc who goes unasked.
	PeerIdentity asker{};
	// Settled: they go as soon as nothing is in the way (SettleDedicatedCoopDepartures).
	bool settled = false;
	DedicatedCoopLeavingGear gear = DedicatedCoopLeavingGear::Here;
	// Whether stock offers its Rehire button, for whoever it is for.
	bool rehire = false;
	bool dismissal() const noexcept { return asker != PeerIdentity{}; }
};
struct State
{
	std::vector<CoopMapNotice> notices;
	std::uint32_t notice = 0;
	std::vector<UpdateBox> updates;
	std::vector<CoopMapUpdateMerc> updateMercs;
	std::uint32_t update = 0;
	std::vector<GearQuestion> gear;
	std::uint32_t question = 0;
	// Where stock's words about a leaving merc's gear go, while they are asked for.
	CoopMapGearQuestion* words = nullptr;
};
State state;
// More unanswered boxes than this only cost memory: the oldest go.
constexpr std::size_t MostUpdateBoxes = 8, MostGearQuestions = 64;

bool Serving() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop;
}

void Tell(CoopMapNoticeKind kind, std::int32_t x, std::int32_t y, const wchar_t* text) noexcept
{
	if (!Serving() || (kind != CoopMapNoticeKind::Locator && (!text || !*text))) return;
	try
	{
		CoopMapNotice notice;
		notice.kind = kind;
		if (x >= 1 && x <= 16 && y >= 1 && y <= 16)
		{
			notice.x = static_cast<std::uint8_t>(x);
			notice.y = static_cast<std::uint8_t>(y);
		}
		else if (kind != CoopMapNoticeKind::Box) return;
		if (text) notice.text = text;
		if (state.notice == UINT32_MAX) return;
		notice.number = ++state.notice;
		if (state.notices.size() >= MaximumCoopMapNotices) state.notices.erase(state.notices.begin());
		state.notices.push_back(std::move(notice));
	}
	catch (...) {}
}

std::uint8_t Percent(INT32 value) noexcept { return static_cast<std::uint8_t>(std::clamp<INT32>(value, 0, 100)); }

// The merc a gear question is about, while there is still something to ask.
TacticalActor* LeavingMerc(TacticalEntityId identity) noexcept
{
	TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
	return merc && merc->roster().active() && merc->roster().team() == OUR_TEAM && merc->vitals().health() > 0 &&
		merc->identity().profile() != NO_PROFILE && merc->assignment().current() != IN_TRANSIT &&
		merc->assignment().current() != ASSIGNMENT_POW && merc->assignment().current() != ASSIGNMENT_DEAD &&
		merc->employment().mercenaryType() != MERC_TYPE__EPC && merc->employment().mercenaryType() != MERC_TYPE__VEHICLE
		? merc : nullptr;
}

// Stock's own words and buttons, for where the merc is and what the army holds now.
bool GearWords(const GearQuestion& row, CoopMapGearQuestion& output)
{
	TacticalActor* const merc = LeavingMerc(row.merc);
	if (!merc) return false;
	output = {};
	output.question = row.question;
	output.merc = row.merc;
	state.words = &output;
	NotifyPlayerOfMercDepartureAndPromptEquipmentPlacement(merc, row.rehire ? TRUE : FALSE);
	state.words = nullptr;
	return !output.text.empty();
}

// Stock unloads a sector as soon as the last merc in it is off the team
// (CheckAndHandleUnloadingOfCurrentWorld), and here both players still look at it. Such a
// merc goes once everybody is back on the map.
bool SectorNeeds(const TacticalActor& leaver) noexcept
{
	const TacticalEntityId identity = GetJa2TacticalEntityId(leaver);
	return IsJa2TacticalWorldLoaded() && !DedicatedCoopLoadedSectorHeldWithout(&identity, 1);
}

bool AskedOf(const GearQuestion& row, const CoopBookView& view) noexcept
{
	return !row.settled && (row.dismissal() ? row.asker == view.player : !view.ownedByOther(row.merc));
}

// On the map every question. Over a sector also whom the player dismisses on the map
// screen there, but nobody is dismissed out of a battle: that box waits until it is over.
// Whoever goes unasked is asked about in a battle too, as in stock.
bool AskedHere(const GearQuestion& row, const CoopBookView& view) noexcept
{
	if (view.strategic) return true;
	const TacticalActor* const merc = view.tactical ? LeavingMerc(row.merc) : nullptr;
	if (!merc) return false;
	if (!row.dismissal()) return !SectorNeeds(*merc);
	const DedicatedCoopMapMerc where = DedicatedCoopMapMercNow(view, *merc);
	return where == DedicatedCoopMapMerc::Elsewhere || where == DedicatedCoopMapMerc::Here;
}

// Somebody unpaid stopped the clock for their last words (HandleMercLeavingUnpaid and its
// like), and stock lets go of it with the merc. The players see the box with time stopped on
// the map, and may let it run before they answer.
void LetGoOfTime() noexcept
{
	StopTimeCompression();
	if (!Busy())
	{
		UnLockPauseState();
		UnPauseGame();
	}
	if (!IsJa2TacticalWorldLoaded()) (void)TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0);
}

void DropGoneQuestions()
{
	state.gear.erase(std::remove_if(state.gear.begin(), state.gear.end(),
		[](const GearQuestion& row) { return !LeavingMerc(row.merc); }), state.gear.end());
}

// Why stock's click in the sleep column would only open a box (CanCharacterSleep,
// CanCharacterBeAwakened); false when it would work or say nothing.
bool SleepRefusal(TacticalActor& merc, CoopMapSleepRefusal& why)
{
	if (!CanChangeSleepStatusForSoldier(&merc)) return false;
	if (merc.assignment().isAsleep())
	{
		why = CoopMapSleepRefusal::TooTired;
		return !CanCharacterBeAwakenedWithoutSideEffects(&merc);
	}
	if (merc.vitals().health() < OKLIFE || CanCharacterSleep(&merc, FALSE)) return false;
	if (merc.deployment().isBetweenSectors())
	{
		if (merc.assignment().current() != VEHICLE) { why = CoopMapSleepRefusal::OnTheMove; return true; }
		if (SoldierMustDriveVehicle(&merc, merc.deployment().vehicleId(), FALSE)) { why = CoopMapSleepRefusal::Driving; return true; }
	}
	else if (!SoldierAboardAirborneHeli(&merc) && merc.deployment().sectorZ() == 0 &&
		NumNonPlayerTeamMembersInSector(merc.deployment().sectorX(), merc.deployment().sectorY(), ENEMY_TEAM) > 0)
	{
		why = CoopMapSleepRefusal::EnemiesInSector;
		return true;
	}
	why = CoopMapSleepRefusal::NotTired;
	return true;
}

CoopMapState CaptureMap(const CoopBookView& view)
{
	CoopMapState map;
	map.everHired = gfAtLeastOneMercWasHired != FALSE;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
		if (!merc || !merc->roster().active()) continue;
		const TacticalEntityId identity = GetJa2TacticalEntityId(*merc);
		if (!identity.valid()) continue;
		CoopMapSleepRefusal why{};
		if (gGameExternalOptions.fSleepDisplayFailNotification && SleepRefusal(*merc, why)) map.sleepers.push_back({identity, why});
		// In a sector everybody goes back to the map for it, and the menu opens there.
		if (view.strategic && DedicatedCoopContractEnded(*merc) && !view.ownedByOther(identity)) map.ended.push_back(identity);
	}
	return map;
}

// The squads the panel's Retreat button would send back, and where to.
std::vector<CoopMapRetreat> CaptureRetreats()
{
	std::vector<CoopMapRetreat> ways;
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam != OUR_TEAM || group->fBetweenSectors || !group->ubGroupSize || group->ubSectorZ ||
			IsGroupTheHelicopterGroup(group)) continue;
		const CoopMapRetreat way{group->ubSectorX, group->ubSectorY, group->ubPrevX, group->ubPrevY};
		if (ValidCoopMapRetreat(way) && ways.size() < MaximumCoopMapRetreats &&
			std::find(ways.begin(), ways.end(), way) == ways.end()) ways.push_back(way);
	}
	return ways;
}

template <class Value, class Write>
void WritePage(CoopBookPublisher& book, CoopMapBoxesPage number, const Value& value, Write write)
{
	CoopBookWriter page;
	write(page, value);
	(void)book.write(CoopBookChapter::MapBoxes, CoopMapBoxesPageNumber(number), page.bytes());
}
void NoPage(CoopBookPublisher& book, CoopMapBoxesPage number)
{
	(void)book.write(CoopBookChapter::MapBoxes, CoopMapBoxesPageNumber(number), {});
}
}

void TellDedicatedCoopMapBox(const wchar_t* text, std::int32_t x, std::int32_t y) noexcept
{ Tell(CoopMapNoticeKind::Box, x, y, text); }
void PointDedicatedCoopMapAt(std::int32_t x, std::int32_t y) noexcept
{ Tell(CoopMapNoticeKind::Locator, x, y, nullptr); }
void NoteDedicatedCoopSectorLossWords(std::int32_t x, std::int32_t y, const wchar_t* text) noexcept
{ Tell(CoopMapNoticeKind::SectorLost, x, y, text); }

void AddDedicatedCoopUpdateMerc(const TacticalActor& merc) noexcept
{
	if (!Serving() || state.updateMercs.size() >= MaximumCoopMapUpdateMercs || merc.identity().profile() == NO_PROFILE) return;
	try
	{
		const MERCPROFILESTRUCT& profile = gMercProfiles[merc.identity().profile()];
		CoopMapUpdateMerc row;
		row.face = profile.ubFaceIndex;
		row.imp = profile.Type == PROFILETYPE_IMP;
		row.lifeMax = Percent(merc.vitals().maximumHealth());
		row.life = (std::min)(Percent(merc.vitals().health()), row.lifeMax);
		row.bleeding = (std::min)(Percent(merc.vitals().bleeding()), row.lifeMax);
		row.breathMax = Percent(merc.vitals().maximumBreath());
		row.morale = Percent(merc.morale().morale());
		row.name = merc.identity().name();
		state.updateMercs.push_back(std::move(row));
	}
	catch (...) {}
}

void ShowDedicatedCoopUpdateBox(std::int32_t reason) noexcept
{
	if (!Serving() || state.updateMercs.empty()) return;
	try
	{
		UpdateBox update;
		update.box.reason = static_cast<std::uint8_t>(reason >= 0 && reason <= MostCoopMapUpdateReason ? reason : 0);
		update.box.mercs = std::move(state.updateMercs);
		state.updateMercs.clear();
		if (state.update == UINT32_MAX) return;
		update.box.number = ++state.update;
		// Stock's Continue lets time run as fast as it did (StartTimeCompression). A second box
		// comes while time stands still for the first.
		update.resume = !state.updates.empty() ? state.updates.back().resume :
			giTimeCompressMode >= TIME_COMPRESS_5MINS && giTimeCompressMode <= TIME_COMPRESS_60MINS
				? static_cast<UINT32>(giTimeCompressMode) : static_cast<UINT32>(TIME_COMPRESS_5MINS);
		if (state.updates.size() >= MostUpdateBoxes) state.updates.erase(state.updates.begin());
		state.updates.push_back(std::move(update));
	}
	catch (...) { state.updateMercs.clear(); }
}

bool AskDedicatedCoopLeavingGear(TacticalActor* merc, bool rehire) noexcept
{
	if (!Serving() || !merc) return false;
	try
	{
		const TacticalEntityId identity = GetJa2TacticalEntityId(*merc);
		if (!LeavingMerc(identity) || state.question == UINT32_MAX || state.gear.size() >= MostGearQuestions) return false;
		const auto same = std::find_if(state.gear.begin(), state.gear.end(),
			[&](const GearQuestion& row) { return row.merc == identity; });
		if (same != state.gear.end())
		{
			same->asker = {};
			same->rehire = rehire;
		}
		else
		{
			GearQuestion row;
			row.question = ++state.question;
			row.merc = identity;
			row.rehire = rehire;
			state.gear.push_back(row);
			std::printf("[dedicated] merc %u:%u leaves: their owner is asked where the gear goes (question %u)\n",
				unsigned(identity.slot), unsigned(identity.incarnation), unsigned(row.question));
			std::fflush(stdout);
		}
		LetGoOfTime();
		return true;
	}
	catch (...) { return false; }
}

void CaptureDedicatedCoopLeavingGear(DedicatedCoopQuestionSaveState& output)
{
	for (const GearQuestion& row : state.gear)
	{
		DedicatedCoopSavedLeavingMerc saved;
		saved.rehire = row.rehire;
		saved.settled = row.settled ? static_cast<std::uint8_t>(static_cast<unsigned>(row.gear) + 1u) : std::uint8_t{0};
		// Somebody the player only thought of dismissing stays.
		if ((row.settled || !row.dismissal()) && LeavingMerc(row.merc) && DedicatedCoopProfileOfMerc(row.merc, saved.profile))
			output.leaving.push_back(saved);
	}
}

void RestoreDedicatedCoopLeavingGear(const DedicatedCoopQuestionSaveState& saved)
{
	for (const DedicatedCoopSavedLeavingMerc& leaving : saved.leaving)
	{
		GearQuestion row;
		row.merc = DedicatedCoopMercOfProfile(leaving.profile);
		row.rehire = leaving.rehire;
		row.settled = leaving.settled != 0;
		if (row.settled) row.gear = static_cast<DedicatedCoopLeavingGear>(leaving.settled - 1);
		if (!LeavingMerc(row.merc) || state.question == UINT32_MAX || state.gear.size() >= MostGearQuestions) continue;
		row.question = ++state.question;
		state.gear.push_back(row);
	}
}

bool HoldDedicatedCoopDeparture(TacticalActor* merc) noexcept
{
	if (!Serving() || !merc || (!SectorNeeds(*merc) && !Busy())) return false;
	try
	{
		const TacticalEntityId identity = GetJa2TacticalEntityId(*merc);
		if (!LeavingMerc(identity) || state.question == UINT32_MAX) return false;
		auto row = std::find_if(state.gear.begin(), state.gear.end(), [&](const GearQuestion& known) { return known.merc == identity; });
		if (row == state.gear.end())
		{
			if (state.gear.size() >= MostGearQuestions) return false;
			row = state.gear.insert(state.gear.end(), GearQuestion{});
			row->question = ++state.question;
			row->merc = identity;
		}
		row->asker = {};
		row->settled = true;
		row->gear = DedicatedCoopLeavingGear::WithMerc;
		LetGoOfTime();
		return true;
	}
	catch (...) { return false; }
}

bool DedicatedCoopDepartureWaitsForMap() noexcept
{
	return IsJa2TacticalWorldLoaded() && std::any_of(state.gear.begin(), state.gear.end(), [](const GearQuestion& row) {
		const TacticalActor* const merc = row.dismissal() ? nullptr : LeavingMerc(row.merc);
		return merc && SectorNeeds(*merc);
	});
}

void SettleDedicatedCoopDepartures() noexcept
{
	if (std::none_of(state.gear.begin(), state.gear.end(), [](const GearQuestion& row) { return row.settled; }) || Busy()) return;
	// Never in the middle of a shot, nor in the other side's turn.
	if (IsJa2TacticalWorldLoaded() && (GetJa2PendingTacticalCombatActions() != 0 ||
		(IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() != gbPlayerNum))) return;
	try
	{
		DropGoneQuestions();
		const auto next = std::find_if(state.gear.begin(), state.gear.end(), [](const GearQuestion& row) {
			const TacticalActor* const merc = row.settled ? LeavingMerc(row.merc) : nullptr;
			return merc && !SectorNeeds(*merc);
		});
		if (next == state.gear.end()) return;
		const GearQuestion row = *next;
		state.gear.erase(next);
		const DedicatedCoopContractCode code = DismissDedicatedCoopMerc(row.merc, row.gear, true, true);
		std::printf("[dedicated] question %u is settled and the merc leaves: gear=%u; result=%u\n", unsigned(row.question),
			unsigned(row.gear), unsigned(code));
		std::fflush(stdout);
	}
	catch (...) {}
}

bool TakeDedicatedCoopLeavingGearWords(const wchar_t* text, const wchar_t* here, const wchar_t* dropOff, bool rehire) noexcept
{
	if (!state.words) return false;
	try
	{
		state.words->text = text ? text : L"";
		if (here && *here && dropOff && *dropOff)
		{
			// As much as goes on a button and in the answer that names it.
			state.words->here = std::wstring(here).substr(0, MaximumCoopMapGearButton);
			state.words->dropOff = std::wstring(dropOff).substr(0, MaximumCoopMapGearButton);
		}
		state.words->rehire = rehire;
	}
	catch (...) { state.words->text.clear(); }
	return true;
}

void WriteDedicatedCoopMapBoxes(const CoopBookView& view, CoopBookPublisher& book)
{
	// Always there, also without a notice: whoever joins sees from it where they come in.
	WritePage(book, CoopMapBoxesPage::Notices, state.notices, &WriteCoopMapNotices);
	if (!view.map())
	{
		book.truncate(CoopBookChapter::MapBoxes, CoopMapBoxesPageNumber(CoopMapBoxesPage::Update));
		return;
	}
	// Whoever leads the time has let it run again: that answers the box too.
	if (view.strategic && !state.updates.empty() && IsTimeBeingCompressed()) state.updates.clear();
	// Continue and Stop are about the map's time, and the retreat about a battle that waits.
	if (!view.strategic || state.updates.empty()) NoPage(book, CoopMapBoxesPage::Update);
	else WritePage(book, CoopMapBoxesPage::Update, state.updates.front().box, &WriteCoopMapUpdateBox);

	DropGoneQuestions();
	bool asked = false;
	for (const GearQuestion& row : state.gear)
	{
		CoopMapGearQuestion gear;
		if (!AskedOf(row, view) || !AskedHere(row, view) || !GearWords(row, gear)) continue;
		WritePage(book, CoopMapBoxesPage::Gear, gear, &WriteCoopMapGearQuestion);
		asked = true;
		break;
	}
	if (!asked) NoPage(book, CoopMapBoxesPage::Gear);
	WritePage(book, CoopMapBoxesPage::Map, CaptureMap(view), &WriteCoopMapState);
	if (view.strategic) WritePage(book, CoopMapBoxesPage::Battle, CaptureRetreats(), &WriteCoopMapRetreats);
	else NoPage(book, CoopMapBoxesPage::Battle);
}

CoopBookAnswer AnswerDedicatedCoopUpdateBox(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32();
	const bool goOn = read.flag();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.strategic) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	// The other player was first: the box is gone for both, and nothing is left to say.
	if (state.updates.empty() || state.updates.front().box.number != number) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	const UINT32 resume = state.updates.front().resume;
	state.updates.erase(state.updates.begin());
	// Another box still stands, or the time leader's own pause does, or a battle waits.
	if (!goOn || !state.updates.empty() || view.playerPaused || Busy()) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	if (TrySetWorldlessStrategicTimeCompression(resume) == FALSE)
		return MakeCoopBookAnswer(CoopBookOutcome::Refused, L"Time cannot run right now.");
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer AskDedicatedCoopDismissal(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const TacticalEntityId identity = ReadCoopMapMerc(read);
	if (!read.done() || !identity.valid()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.map()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const TacticalActor* const merc = LeavingMerc(identity);
	if (!merc)
	{
		// A vehicle, or somebody who is only escorted, never had a contract.
		TacticalActor* const other = ResolveJa2TacticalEntity(identity);
		const bool contract = !other || (other->employment().mercenaryType() != MERC_TYPE__EPC &&
			other->employment().mercenaryType() != MERC_TYPE__VEHICLE);
		return contract ? MakeCoopBookAnswer(CoopBookOutcome::Stale)
			: MakeCoopBookAnswer(CoopBookOutcome::Refused, L"They cannot be dismissed.");
	}
	if (Busy()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const DedicatedCoopMapMerc where = DedicatedCoopMapMercNow(view, *merc);
	if (where == DedicatedCoopMapMerc::Fighting || where == DedicatedCoopMapMerc::Others)
		return DedicatedCoopMapMercRefusal(view, where, *merc);
	const auto same = std::find_if(state.gear.begin(), state.gear.end(),
		[&](const GearQuestion& row) { return row.merc == identity; });
	if (same != state.gear.end())
	{
		// They go anyway, or this player asked before: the box is there already.
		if (AskedOf(*same, view)) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		// The other player was busy with the same merc; whoever asked last gets the box.
		if (same->dismissal()) same->asker = view.player;
		return same->dismissal() ? MakeCoopBookAnswer(CoopBookOutcome::Applied) : MakeCoopBookAnswer(CoopBookOutcome::Refused,
			L"They are leaving already. The other player says where their equipment goes.");
	}
	if (state.question == UINT32_MAX || state.gear.size() >= MostGearQuestions) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	GearQuestion row;
	row.question = ++state.question;
	row.merc = identity;
	row.asker = view.player;
	// Stock offers it for every dismissal and leaves it out for whom it cannot be.
	row.rehire = true;
	state.gear.push_back(row);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer AnswerDedicatedCoopLeavingGear(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopMapGearAnswer answer;
	if (!ReadCoopMapGearAnswer(order.bytes, answer)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.map() || Busy()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	DropGoneQuestions();
	const auto found = std::find_if(state.gear.begin(), state.gear.end(),
		[&](const GearQuestion& row) { return row.question == answer.question; });
	if (found == state.gear.end() || !AskedOf(*found, view)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	// A dismissal says below why it has to wait.
	if (!found->dismissal() && !AskedHere(*found, view)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const GearQuestion row = *found;
	CoopMapGearQuestion now;
	if (!GearWords(row, now)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	const bool dropOff = answer.choice == CoopMapGearChoice::DropOff;
	if (answer.choice == CoopMapGearChoice::Rehire)
	{
		// They stay as they are, and the player's own contract menu opens again.
		if (!now.rehire) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		state.gear.erase(found);
		std::printf("[dedicated] leaving gear answered: question=%u; rehire\n", unsigned(answer.question));
		std::fflush(stdout);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	}
	// The army took or lost the airfield meanwhile, or the merc walked on: the button would
	// mean another place now. The page brings the new words.
	if (answer.place != (dropOff ? now.dropOff : now.here)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	const DedicatedCoopLeavingGear gear = dropOff ? DedicatedCoopLeavingGear::DropOff : DedicatedCoopLeavingGear::Here;
	if (!view.strategic && !row.dismissal())
	{
		// Somebody may be shooting just now, and the players' own snapshot of the sector is
		// under way: they go between two frames, also out of a battle.
		found->settled = true;
		found->gear = gear;
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	}
	const TacticalActor* const merc = LeavingMerc(row.merc);
	const DedicatedCoopMapMerc where = merc ? DedicatedCoopMapMercNow(view, *merc) : DedicatedCoopMapMerc::Elsewhere;
	if (where != DedicatedCoopMapMerc::Elsewhere)
	{
		if (where != DedicatedCoopMapMerc::Here) return DedicatedCoopMapMercRefusal(view, where, *merc);
		// Out of the sector they stand in: once nothing there is half done.
		if (DedicatedCoopSectorExitBusy() || !AcceptDedicatedCoopMapDeparture(row.merc, gear, !row.dismissal()))
			return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		state.gear.erase(found);
		std::printf("[dedicated] leaving gear answered: question=%u; %s; the merc stands in the loaded sector\n",
			unsigned(answer.question), dropOff ? "drop-off" : "here");
		std::fflush(stdout);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	}
	state.gear.erase(found);
	const DedicatedCoopContractCode code = DismissDedicatedCoopMerc(row.merc, gear, !row.dismissal());
	std::printf("[dedicated] leaving gear answered: question=%u; %s; result=%u\n", unsigned(answer.question),
		dropOff ? "drop-off" : "here", unsigned(code));
	std::fflush(stdout);
	return MakeCoopBookAnswer(code == DedicatedCoopContractCode::Applied ? CoopBookOutcome::Applied : CoopBookOutcome::Refused,
		nullptr, static_cast<std::uint32_t>(code));
}

void ClearDedicatedCoopMapBoxes() noexcept
{
	// The numbers go on: a client that stays connected must not take a new box for an old one.
	state.notices.clear();
	state.updates.clear();
	state.updateMercs.clear();
	state.gear.clear();
}
