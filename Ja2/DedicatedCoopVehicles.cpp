#include "DedicatedCoopVehicles.h"

#include "Assignments.h"
#include "Campaign Types.h"
#include "DedicatedCoopRuntime.h"
#include "Dialogue Control.h"
#include "Encrypted File.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Facilities.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface Map.h"
#include "MemMan.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "Quests.h"
#include "Queen Command.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "StrategicGroupHost.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "VehiclePassengerHost.h"
#include "Vehicles.h"
#include "mapscreen.h"
#include "strategic.h"
#include "strategicmap.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <utility>

// Stock's words after a new destination (mapscreen.cpp).
void HandleNewDestConfirmation(INT16 sMapX, INT16 sMapY);
extern BOOLEAN fPlotForHelicopter;
// Where stock's map would put the face of whoever speaks (Dialogue Control.cpp).
extern INT16 gsExternPanelXPosition, gsExternPanelYPosition;

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopHelicopterGrounded;
using CoopSession::CoopVehicleQuestionKind;
using CoopSession::CoopVehicleRefusal;
using CoopSession::CoopVehicleSector;

namespace
{
using Clock = std::chrono::steady_clock;
constexpr UINT32 NoWay = 0xffffffff;
constexpr UINT32 QuestionMinutes = 5;
constexpr auto SayingStays = std::chrono::seconds(30);

CoopSession::CoopVehicleQuestion Question;
std::uint32_t LastQuestion = 0, LastSaying = 0;
UINT32 AskedAt = 0;
struct Said { CoopSession::CoopVehicleSaying saying; Clock::time_point until; };
std::vector<Said> Sayings;

GROUP* HelicopterGroup() noexcept
{
	return VehicleIdIsValid(iHelicopterVehicleId) && pVehicleList[iHelicopterVehicleId].ubMovementGroup
		? GetGroup(pVehicleList[iHelicopterVehicleId].ubMovementGroup) : nullptr;
}

std::uint8_t Percent(int value) noexcept { return static_cast<std::uint8_t>((std::clamp)(value, 0, 100)); }

// Stock's directions between two neighbours: north, east, south, west.
std::uint8_t DirectionOf(CoopVehicleSector from, CoopVehicleSector to) noexcept
{
	return to.y < from.y ? 0 : to.x > from.x ? 1 : to.y > from.y ? 2 : 3;
}
UINT32 FlightMinutes(CoopVehicleSector from, CoopVehicleSector to, GROUP& group) noexcept
{
	return static_cast<UINT32>(GetSectorMvtTimeForGroupWithoutUiCache(static_cast<UINT8>(SECTOR(from.x, from.y)),
		DirectionOf(from, to), &group));
}

void CaptureVehicle(INT32 id, CoopSession::CoopVehiclesPage& page)
{
	const VEHICLETYPE& source = pVehicleList[id];
	CoopSession::CoopVehicle one;
	if (source.sSectorX < 1 || source.sSectorX > 16 || source.sSectorY < 1 || source.sSectorY > 16 || id > 0xFF) return;
	one.id = static_cast<std::uint8_t>(id);
	one.type = source.ubVehicleType;
	one.x = static_cast<std::uint8_t>(source.sSectorX);
	one.y = static_cast<std::uint8_t>(source.sSectorY);
	one.z = static_cast<std::uint8_t>((std::clamp)(int(source.sSectorZ), 0, 3));
	one.between = source.fBetweenSectors != FALSE;
	one.destroyed = source.fDestroyed != FALSE;
	one.usable = !one.destroyed && OKUseVehicle(source.ubProfileID) != FALSE;
	if (source.ubMovementGroup) one.group = GetJa2StrategicGroupId(source.ubMovementGroup);
	one.seats = static_cast<std::uint8_t>((std::clamp)(int(GetVehicleSeatingCapacity(id)), 0, int(CoopSession::CoopVehicleSeats)));
	const TacticalEntityId driver = GetJa2VehicleDriverActor(static_cast<std::size_t>(id));
	for (std::uint8_t seat = 0; seat < one.seats; ++seat)
	{
		const TacticalActor* const rider = ResolveVehiclePassenger(id, seat);
		if (rider == nullptr) continue;
		one.riders[seat] = GetJa2TacticalEntityId(*rider);
		if (one.riders[seat].valid() && one.riders[seat] == driver) one.driver = seat;
	}
	if (id != iHelicopterVehicleId)
		if (const TacticalActor* const body = GetSoldierStructureForVehicle(id))
		{
			one.body = GetJa2TacticalEntityId(*body);
			one.fuel = Percent(body->vitals().breath());
			one.mostHealth = Percent(body->vitals().maximumHealth());
			one.health = (std::min)(one.mostHealth, Percent(body->vitals().health()));
		}
	if (!one.usable && !one.aboard()) return;
	if (CoopSession::ValidCoopVehicle(one)) page.vehicles.push_back(one);
}

void CaptureHelicopter(CoopSession::CoopHelicopter& heli)
{
	GROUP* const group = HelicopterGroup();
	if (group == nullptr || !fHelicopterAvailable || iHelicopterVehicleId > 0xFF ||
		!CoopSession::ValidCoopCampaignSector(group->ubSectorX, group->ubSectorY)) return;
	const CoopVehicleSector here{group->ubSectorX, group->ubSectorY};
	heli.owned = true;
	heli.vehicle = static_cast<std::uint8_t>(iHelicopterVehicleId);
	heli.x = here.x;
	heli.y = here.y;
	if (group->fBetweenSectors && CoopSession::ValidCoopCampaignSector(group->ubNextX, group->ubNextY))
	{
		heli.next = {group->ubNextX, group->ubNextY};
		// As CheckForClickOverHelicopterIcon: more than half way there.
		const UINT32 now = GetWorldTotalMin();
		if (group->uiTraverseTime && group->uiTraverseTime != NoWay && group->uiArrivalTime > now)
			heli.overNext = 2 * (group->uiArrivalTime - now) < group->uiTraverseTime;
		else heli.overNext = true;
	}
	heli.airborne = fHelicopterIsAirBorne != FALSE;
	heli.hovering = fHoveringHelicopter != FALSE;
	heli.grounded = DedicatedCoopHelicopterGrounded();
	if (!group->fBetweenSectors) heli.mercsBelow = PlayerMercsInSector(here.x, here.y, 0);
	heli.hits = gubHelicopterHitsTaken;
	heli.repairHours = gubHelicopterHoursToRepair;
	heli.range = gHelicopterSettings.ubHelicopterDistanceWithoutRefuel;
	heli.flown = static_cast<std::uint16_t>((std::clamp)(iTotalHeliDistanceSinceRefuel, 0, 0xFFFF));
	// A sector takes the same time everywhere; who is aboard can make it shorter.
	heli.sectorMinutes = 10;
	for (UINT8 direction = 0; direction < 4; ++direction)
	{
		const UINT32 minutes = static_cast<UINT32>(GetSectorMvtTimeForGroupWithoutUiCache(
			static_cast<UINT8>(SECTOR(here.x, here.y)), direction, group));
		if (!minutes || minutes > 0xFF) continue;
		heli.sectorMinutes = static_cast<std::uint8_t>(minutes);
		break;
	}
	heli.slowRefuel = gGameExternalOptions.fAlternativeHelicopterFuelSystem != FALSE;
	heli.safeCost = static_cast<std::uint32_t>((std::max)(0, int(gGameExternalOptions.usHelicopterBaseCostPerGreenTile) + gsSkyriderCostModifier));
	heli.unsafeCost = static_cast<std::uint32_t>((std::max)(0, int(gGameExternalOptions.usHelicopterBaseCostPerRedTile) + gsSkyriderCostModifier));
	heli.bill = static_cast<std::uint32_t>((std::max)(0, int(iTotalAccumulatedCostByPlayer)));
	heli.owed = static_cast<std::uint32_t>((std::max)(0, -int(gMercProfiles[SKYRIDER].iBalance)));
	heli.pilotVoice = static_cast<std::uint16_t>(gMercProfiles[SKYRIDER].usVoiceIndex);
	heli.pilotFace = gMercProfiles[SKYRIDER].ubFaceIndex;
	heli.pilotName = gMercProfiles[SKYRIDER].zNickname;
	std::size_t nodes = 0;
	for (PathStPtr node = MoveToBeginningOfPathList(pVehicleList[iHelicopterVehicleId].pMercPath); node; node = node->pNext)
	{
		if (++nodes > CoopSession::MaximumCoopHelicopterWay) break;
		heli.way.push_back({static_cast<std::uint8_t>(node->uiSectorId % MAP_WORLD_X), static_cast<std::uint8_t>(node->uiSectorId / MAP_WORLD_X)});
	}
	if (heli.way.size() < 2 || heli.way.front() != here || !CoopSession::ValidCoopHelicopterWay(heli.way)) heli.way.clear();
	for (UINT8 site = 0; site < NUMBER_OF_REFUEL_SITES && site < MAX_NUMBER_OF_REFUEL_SITES; ++site)
	{
		const CoopVehicleSector sector{static_cast<std::uint8_t>(sRefuelSectorX[site]), static_cast<std::uint8_t>(sRefuelSectorY[site])};
		if (sector.valid() && (fRefuelingSiteAvailable[site] || fRefuelingSiteKnown[site]))
			heli.refuel.push_back({sector, fRefuelingSiteAvailable[site] != FALSE});
	}
	// HandleAnimationOfSectors: what he talks about now.
	const auto point = [&](int x, int y) {
		const CoopVehicleSector sector{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y)};
		if (x > 0 && y > 0 && sector.valid() && heli.pointed.size() < CoopSession::MaximumCoopPointedSectors) heli.pointed.push_back(sector);
	};
	if (fShowDrassenSAMHighLight) point(gpSamSectorX[1], gpSamSectorY[1]);
	if (fShowCambriaHospitalHighLight) point(gModSettings.ubHospitalSectorX, gModSettings.ubHospitalSectorY);
	if (fShowOtherSAMHighLight) for (const int site : {0, 2, 3}) point(gpSamSectorX[site], gpSamSectorY[site]);
	if (fShowEstoniRefuelHighLight) point(sRefuelSectorX[ESTONI_REFUELING_SITE], sRefuelSectorY[ESTONI_REFUELING_SITE]);
	for (std::uint8_t y = 1; y <= 16; ++y)
		for (std::uint8_t x = 1; x <= 16; ++x)
			if (StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].usAirType & AIRSPACE_ENEMY_ACTIVE) heli.setUnsafe({x, y});
}

// The way as stock keeps it, or nothing when the memory is gone.
struct NewWay
{
	PathStPtr head = nullptr;
	~NewWay() { while (head) { PathStPtr next = head->pNext; MemFree(head); head = next; } }
	bool build(const std::vector<CoopVehicleSector>& way, const std::vector<UINT32>& minutes) noexcept
	{
		PathStPtr last = nullptr;
		UINT32 eta = GetWorldTotalMin();
		for (std::size_t step = 0; step < way.size(); ++step)
		{
			auto* const node = static_cast<PathStPtr>(MemAlloc(sizeof(PathSt)));
			if (node == nullptr) return false;
			*node = PathSt{};
			eta += minutes[step];
			node->uiSectorId = CALCULATE_STRATEGIC_INDEX(way[step].x, way[step].y);
			node->uiEta = eta;
			node->fSpeed = NORMAL_MVT;
			node->pPrev = last;
			if (last) last->pNext = node; else head = node;
			last = node;
		}
		return true;
	}
};

bool Ask(CoopVehicleQuestionKind kind, std::uint32_t price, std::uint8_t hours) noexcept
{
	if (!IsDedicatedCoopProcess() || LastQuestion == UINT32_MAX) return false;
	// A newer question replaces an older one, which then gets its "No".
	DeclineDedicatedCoopVehicleQuestion("a newer one");
	Question = {++LastQuestion, kind, price, hours, {}};
	try
	{
		if (kind == CoopVehicleQuestionKind::WaldoRepair) Question.who = gMercProfiles[WALDO].zNickname;
	}
	catch (...) {}
	AskedAt = GetWorldTotalMin();
	// As stock's box: the clock stands still until somebody starts it again.
	StopTimeCompression();
	std::printf("[dedicated] vehicle question %u: kind=%u; price=%u; hours=%u\n", unsigned(Question.number), unsigned(kind),
		unsigned(price), unsigned(hours));
	std::fflush(stdout);
	return true;
}

// Whether the open question still has anything to decide.
bool QuestionStands() noexcept
{
	if (!VehicleIdIsValid(iHelicopterVehicleId) || HelicopterGroup() == nullptr) return false;
	if (Question.kind == CoopVehicleQuestionKind::KickOutPassengers)
		return fHoveringHelicopter && !fHeliReturnStraightToBase && !pVehicleList[iHelicopterVehicleId].fBetweenSectors;
	return !gubHelicopterHoursToRepair && gubHelicopterHitsTaken && !fHelicopterIsAirBorne;
}
}

CoopHelicopterGrounded DedicatedCoopHelicopterGrounded() noexcept
{
	using Why = CoopHelicopterGrounded;
	if (HelicopterGroup() == nullptr || !fHelicopterAvailable) return Why::Unavailable;
	if (CanHelicopterFly()) return Why::No;
	if (gMercProfiles[SKYRIDER].iBalance < 0) return Why::OwedMoney;
	if (fHeliReturnStraightToBase) return Why::ReturningToBase;
	if (!CanHelicopterTakeOff()) return Why::EnemiesInSector;
	if (CheckFact(FACT_LOYALTY_LOW, SKYRIDER)) return Why::DrassenDisloyal;
	if (gubHelicopterHoursToRepair) return Why::UnderRepair;
	if (gGameExternalOptions.fSeriouslyDamagedSkyriderWontFly && gubHelicopterHitsTaken > 1) return Why::TooDamaged;
	if (gGameExternalOptions.fAlternativeHelicopterFuelSystem &&
		iTotalHeliDistanceSinceRefuel > gHelicopterSettings.ubHelicopterDistanceWithoutRefuel) return Why::OutOfFuel;
	return Why::Unavailable;
}

bool CaptureDedicatedCoopVehicles(CoopSession::CoopVehiclesPage& output)
{
	CoopSession::CoopVehiclesPage page;
	for (INT32 id = 0; pVehicleList != nullptr && id < ubNumberOfVehicles && page.vehicles.size() < CoopSession::MaximumCoopVehicles; ++id)
		if (VehicleIdIsValid(id)) CaptureVehicle(id, page);
	CaptureHelicopter(page.helicopter);
	page.question = Question;
	if (!CoopSession::ValidCoopVehiclesPage(page)) return false;
	output = std::move(page);
	return true;
}

void WriteDedicatedCoopVehicles(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	const auto page = std::make_unique<CoopSession::CoopVehiclesPage>();
	CoopSession::CoopBookWriter vehicles, sayings;
	if (CaptureDedicatedCoopVehicles(*page) && CoopSession::WriteCoopVehiclesPage(*page, vehicles))
		(void)book.write(CoopSession::CoopBookChapter::Vehicles, 0, vehicles.bytes());
	if (CoopSession::WriteCoopVehicleSayings(DedicatedCoopVehicleSayings(), sayings))
		(void)book.write(CoopSession::CoopBookChapter::Vehicles, 1, sayings.bytes());
}

CoopVehicleRefusal BoardDedicatedCoopVehicle(TacticalEntityId identity, std::uint8_t vehicle) noexcept
{
	using Refusal = CoopVehicleRefusal;
	if (IsJa2TacticalWorldLoaded()) return Refusal::MercUnavailable;
	TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
	if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM || merc->identity().profile() == NO_PROFILE ||
		(merc->status().flags() & SOLDIER_VEHICLE) || merc->vitals().health() < OKLIFE || IsCharacterInTransit(merc) ||
		merc->assignment().current() == ASSIGNMENT_POW || SPY_LOCATION(merc->assignment().current()) ||
		merc->assignment().current() == ASSIGNMENT_REBELCOMMAND ||
		(merc->assignment().current() == ASSIGNMENT_MINIEVENT && merc->assignment().miniEventHoursRemaining() > 0) ||
		merc->deployment().isBetweenSectors() || merc->deployment().sectorZ() != 0) return Refusal::MercUnavailable;
	const INT8 before = merc->assignment().current();
	// A merc keeps the number of a vehicle that is gone until somebody gives them other work.
	if (before == VEHICLE && merc->deployment().vehicleId() == vehicle)
		return VehicleIdIsValid(vehicle) ? Refusal::None : Refusal::OutOfReach;
	// CanCharacterVehicle: nobody climbs out of the helicopter over enemies.
	if (before == VEHICLE && merc->deployment().vehicleId() == iHelicopterVehicleId &&
		NumNonPlayerTeamMembersInSector(merc->deployment().sectorX(), merc->deployment().sectorY(), ENEMY_TEAM) > 0)
		return Refusal::EnemiesBelow;
	if (!IsThisVehicleAccessibleToSoldier(merc, vehicle)) return Refusal::OutOfReach;
	if (!IsEnoughSpaceInVehicle(vehicle)) return Refusal::Full;
	// A car needs its own body on the road; one no player ever saw has none yet.
	if (vehicle != iHelicopterVehicleId && GetSoldierStructureForVehicle(vehicle) == nullptr) return Refusal::NeverManned;
	merc->assignment().previous() = before;
	if (!PutSoldierInVehicle(merc, static_cast<INT8>(vehicle)) || merc->assignment().current() != VEHICLE ||
		merc->deployment().vehicleId() != vehicle) return Refusal::OutOfReach;
	// The map screen loop would look at idle mercs again; the server has none.
	ReEvaluateEveryonesNothingToDo();
	return Refusal::None;
}

CoopVehicleRefusal FlyDedicatedCoopHelicopter(const std::vector<CoopVehicleSector>& way, bool& stale) noexcept
{
	using Refusal = CoopVehicleRefusal;
	stale = false;
	if (!CoopSession::ValidCoopHelicopterWay(way)) return Refusal::NoWay;
	if (DedicatedCoopHelicopterGrounded() != CoopHelicopterGrounded::No) return Refusal::Grounded;
	try
	{
		GROUP* const group = HelicopterGroup();
		VEHICLETYPE& helicopter = pVehicleList[iHelicopterVehicleId];
		stale = way.front() != CoopVehicleSector{group->ubSectorX, group->ubSectorY};
		if (stale) return Refusal::NoWay;
		if (way.size() == 1)
		{
			// CancelPathForVehicle without its words on the map: he turns round when he already left.
			if (!group->fBetweenSectors && GetLengthOfPath(helicopter.pMercPath) < 2) return Refusal::None;
			helicopter.pMercPath = ClearStrategicPathList(helicopter.pMercPath, helicopter.ubMovementGroup);
			RebuildWayPointsForGroupPath(helicopter.pMercPath, helicopter.ubMovementGroup);
			return Refusal::None;
		}
		std::vector<UINT32> minutes{0};
		for (std::size_t step = 1; step < way.size(); ++step)
		{
			const UINT32 one = FlightMinutes(way[step - 1], way[step], *group);
			if (one == NoWay || !IsTheCursorAllowedToHighLightThisSector(way[step].x, way[step].y)) return Refusal::NoWay;
			minutes.push_back(one);
		}
		// IsSectorOutOfTheWay, for the whole way: he must reach a place to refuel from its end.
		const INT32 left = gHelicopterSettings.ubHelicopterDistanceWithoutRefuel - iTotalHeliDistanceSinceRefuel -
			static_cast<INT32>(way.size() - 1);
		if (DistanceToNearestRefuelPoint(way.back().x, way.back().y) > left) return Refusal::TooFar;
		NewWay prepared;
		if (!prepared.build(way, minutes)) return Refusal::NoWay;
		TakeOffHelicopter();
		helicopter.pMercPath = ClearStrategicPathList(helicopter.pMercPath, 0);
		helicopter.pMercPath = prepared.head;
		prepared.head = nullptr;
		RebuildWayPointsForGroupPath(helicopter.pMercPath, helicopter.ubMovementGroup);
		SetFactTrue(FACT_SKYRIDER_USED_IN_MAPSCREEN);
		// Skyrider confirms it, and both players hear him.
		const BOOLEAN plotting = fPlotForHelicopter;
		fPlotForHelicopter = TRUE;
		HandleNewDestConfirmation(way.back().x, way.back().y);
		fPlotForHelicopter = plotting;
		return Refusal::None;
	}
	catch (...)
	{
		return Refusal::NoWay;
	}
}

namespace
{
// The client has stock's own words for some of these, by the detail.
CoopBookAnswer Answer(CoopVehicleRefusal refusal)
{
	const wchar_t* words = nullptr;
	switch (refusal)
	{
		case CoopVehicleRefusal::None: return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopVehicleRefusal::MercUnavailable: words = L"This merc can't get into a vehicle now."; break;
		case CoopVehicleRefusal::OutOfReach: words = L"This vehicle is not within reach."; break;
		case CoopVehicleRefusal::Full: words = L"This vehicle is full."; break;
		case CoopVehicleRefusal::NeverManned: words = L"Somebody has to get into this vehicle in its sector first."; break;
		case CoopVehicleRefusal::EnemiesBelow: words = L"Nobody can leave the helicopter over enemies."; break;
		case CoopVehicleRefusal::Grounded: words = L"The helicopter takes no orders now."; break;
		case CoopVehicleRefusal::TooFar: words = L"That is too far for the helicopter."; break;
		case CoopVehicleRefusal::NoWay: words = L"The helicopter can't fly there."; break;
	}
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Refused, words, static_cast<std::uint32_t>(refusal));
}
}

CoopBookAnswer RunDedicatedCoopVehicleBoarding(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopVehicleBoarding boarding;
	if (!CoopSession::ReadCoopVehicleBoarding(order.bytes, boarding)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.strategic) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const CoopVehicleRefusal refusal = BoardDedicatedCoopVehicle(boarding.merc, boarding.vehicle);
	std::printf("[dedicated] board vehicle %u: merc slot %u; result=%u\n", unsigned(boarding.vehicle), unsigned(boarding.merc.slot),
		unsigned(refusal));
	std::fflush(stdout);
	return Answer(refusal);
}

CoopBookAnswer RunDedicatedCoopHelicopterFlight(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	std::vector<CoopVehicleSector> way;
	if (!CoopSession::ReadCoopHelicopterFlight(order.bytes, way)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.strategic) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	bool stale = false;
	const CoopVehicleRefusal refusal = FlyDedicatedCoopHelicopter(way, stale);
	std::printf("[dedicated] helicopter from (%u,%u) to (%u,%u) in %zu steps: result=%u; stale=%d\n", unsigned(way.front().x),
		unsigned(way.front().y), unsigned(way.back().x), unsigned(way.back().y), way.size() - 1, unsigned(refusal), int(stale));
	std::fflush(stdout);
	return stale ? CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale) : Answer(refusal);
}

CoopBookAnswer RunDedicatedCoopVehicleAnswer(const CoopSession::CoopBookView&, const CoopSession::CoopBookOrder& order)
{
	std::uint32_t question = 0;
	bool yes = false;
	if (!CoopSession::ReadCoopVehicleAnswer(order.bytes, question, yes)) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	// The other player was faster: the box is gone already, and nothing needs saying.
	(void)AnswerDedicatedCoopVehicleQuestion(question, yes);
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

const CoopSession::CoopVehicleQuestion& DedicatedCoopVehicleQuestion() noexcept
{
	return Question;
}

bool AnswerDedicatedCoopVehicleQuestion(std::uint32_t question, bool yes) noexcept
{
	if (!Question.number || question != Question.number) return false;
	const bool stands = QuestionStands();
	const CoopVehicleQuestionKind kind = Question.kind;
	std::printf("[dedicated] vehicle question %u answered %s%s\n", unsigned(question), yes ? "YES" : "NO", stands ? "" : " (nothing left to decide)");
	std::fflush(stdout);
	Question = {};
	if (!stands) return true;
	try
	{
		const UINT8 answer = yes ? MSG_BOX_RETURN_YES : MSG_BOX_RETURN_NO;
		if (kind == CoopVehicleQuestionKind::KickOutPassengers) KickOutPassengersBoxCallBack(answer);
		else OfferHelicopterRepairBoxCallBack(answer);
	}
	catch (...)
	{
		std::fprintf(stderr, "[dedicated] vehicle question %u: stock's callback failed\n", unsigned(question));
	}
	return true;
}

void DeclineDedicatedCoopVehicleQuestion(const char* reason) noexcept
{
	if (!Question.number) return;
	std::printf("[dedicated] vehicle question %u gets \"No\": %s\n", unsigned(Question.number), reason);
	(void)AnswerDedicatedCoopVehicleQuestion(Question.number, false);
}

void ServeDedicatedCoopVehicles() noexcept
{
	if (!Question.number) return;
	if (!QuestionStands()) DeclineDedicatedCoopVehicleQuestion("it no longer matters");
	else if (GetWorldTotalMin() >= AskedAt + QuestionMinutes) DeclineDedicatedCoopVehicleQuestion("nobody answered");
}

bool AskDedicatedCoopAboutPassengers() noexcept
{
	// Short of fuel on the way, he would be in the next sector before anybody answers.
	// He turns round at once, with everybody aboard: stock's "No".
	if (IsDedicatedCoopProcess() && !fHoveringHelicopter)
	{
		try { KickOutPassengersBoxCallBack(MSG_BOX_RETURN_NO); }
		catch (...) { std::fprintf(stderr, "[dedicated] the helicopter could not turn round\n"); }
		return true;
	}
	return Ask(CoopVehicleQuestionKind::KickOutPassengers, 0, 0);
}

bool AskDedicatedCoopAboutHelicopterRepair() noexcept
{
	if (!IsDedicatedCoopProcess()) return false;
	const BOOLEAN serious = CheckFact(FACT_HELI_DAMAGED_CAN_START_REPAIR, 0) != TRUE;
	return Ask(CoopVehicleQuestionKind::WaldoRepair, CalculateHelicopterRepairCost(serious),
		serious ? gHelicopterSettings.ubHelicopterSeriousRepairTime : gHelicopterSettings.ubHelicopterBasicRepairTime);
}

void NoteDedicatedCoopExternalSpeech(unsigned profile, unsigned quote) noexcept
{
	if (!IsDedicatedCoopProcess() || LastSaying == UINT32_MAX || profile >= NUM_PROFILES) return;
	try
	{
		CoopSession::CoopVehicleSaying saying;
		saying.profile = static_cast<std::uint16_t>(profile);
		saying.quote = static_cast<std::uint16_t>(quote);
		saying.voice = static_cast<std::uint16_t>(gMercProfiles[profile].usVoiceIndex);
		saying.face = gMercProfiles[profile].ubFaceIndex;
		saying.name = gMercProfiles[profile].zNickname;
		saying.x = static_cast<std::uint16_t>((std::clamp)(int(gsExternPanelXPosition), 0, 640));
		saying.y = static_cast<std::uint16_t>((std::clamp)(int(gsExternPanelYPosition), 0, 480));
		// A record of the quote file holds two bytes a character, whatever the size of a CHAR16 here.
		constexpr UINT32 Record = 480;
		CHAR16 words[Record / 2 + 1] = {};
		STR8 file = nullptr;
		if (DialogueDataFileExistsForProfile(static_cast<UINT8>(profile), 0, FALSE, &file) &&
			LoadEncryptedDataFromFile(file, words, quote * Record, Record)) saying.text = words;
		saying.number = ++LastSaying;
		if (Sayings.size() == CoopSession::MaximumCoopVehicleSayings) Sayings.erase(Sayings.begin());
		Sayings.push_back({std::move(saying), Clock::now() + SayingStays});
	}
	catch (...) {}
}

std::vector<CoopSession::CoopVehicleSaying> DedicatedCoopVehicleSayings()
{
	const auto now = Clock::now();
	Sayings.erase(std::remove_if(Sayings.begin(), Sayings.end(), [&](const Said& one) { return one.until <= now; }), Sayings.end());
	std::vector<CoopSession::CoopVehicleSaying> sayings;
	for (const Said& one : Sayings) sayings.push_back(one.saying);
	return sayings;
}
