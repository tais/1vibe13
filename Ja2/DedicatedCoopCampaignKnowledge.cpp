#include "DedicatedCoopCampaignKnowledge.h"
// ASD.h names std::set without including it.
#include <set>
#include "ASD.h"
#include "Campaign Types.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface Map.h"
#include "Merc Hiring.h"
#include "Overhead.h"
#include "Queen Command.h"
#include "Rebel Command.h"
#include "SoldierRepository.h"
#include "strategic.h"
#include "Strategic Mines.h"
#include "Strategic Movement.h"
#include "Strategic Town Loyalty.h"
#include "Strategic Transport Groups.h"
#include "strategicmap.h"
#include "Tactical Save.h"
#include "TacticalActor.h"
#include "Town Militia.h"
#include "Vehicles.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>

namespace
{
using namespace CoopSession;

bool OnTheMap(int x, int y) noexcept { return x >= 1 && x <= 16 && y >= 1 && y <= 16; }

std::uint8_t Percent(int part, int whole) noexcept
{
	return whole > 0 ? static_cast<std::uint8_t>((std::max)(0, (std::min)(100, part * 100 / whole))) : 0;
}

// Stock walks the group list and the player's team unchecked below. Unique
// nonzero ids bound the list (the groups capture's rule), and the forces of
// every enemy and militia group are read.
const char* CheckNativeLists() noexcept
{
	std::array<bool, 256> ids{};
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (!group->ubGroupID || ids[group->ubGroupID]) return "invalid group list";
		ids[group->ubGroupID] = true;
		if ((group->usGroupTeam == ENEMY_TEAM || group->usGroupTeam == MILITIA_TEAM) && !group->pEnemyGroup)
			return "group without forces";
	}
	auto& repository = GetJa2SoldierRepository();
	const auto first = gTacticalStatus.Team[OUR_TEAM].bFirstID.i;
	const auto last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	if (first > last || last >= repository.capacity()) return "invalid player team bounds";
	for (std::size_t slot = first; slot <= last; ++slot)
	{
		TacticalActor* soldier = repository.resolve(slot);
		if (!soldier || !repository.contains(slot, *soldier)) return "invalid player team slot";
	}
	return nullptr;
}

// Stock's arrow for a group that goes to the next sector
// (ShowNonPlayerGroupsInMotion): none for a diagonal step.
std::uint8_t HeadingOf(const GROUP& group) noexcept
{
	if (!OnTheMap(group.ubNextX, group.ubNextY)) return 0;
	const int x = int(group.ubNextX) - group.ubSectorX, y = int(group.ubNextY) - group.ubSectorY;
	if (x && y) return 0;
	return y < 0 ? CoopCampaignHeadingNorth : x > 0 ? CoopCampaignHeadingEast : y > 0 ? CoopCampaignHeadingSouth
		: x < 0 ? CoopCampaignHeadingWest : 0;
}

// Militia ordered from sector to sector (ShowMilitiaInMotion): one arrow.
std::uint8_t MilitiaOrdersOf(UINT32 flags) noexcept
{
	return flags & MILITIA_MOVE_NORTH ? CoopCampaignHeadingNorth : flags & MILITIA_MOVE_EAST ? CoopCampaignHeadingEast
		: flags & MILITIA_MOVE_SOUTH ? CoopCampaignHeadingSouth : flags & MILITIA_MOVE_WEST ? CoopCampaignHeadingWest : 0;
}

// The sectors stock colours on its normal map (fillMapColoursForVisitedSectors):
// transport groups the team has found, and the enemy's targets once the rebel
// command's agents tell them.
void CaptureHighlights(CoopCampaignKnowledge& captured)
{
	// Stock's walk never leaves a transport group without a route.
	bool transports = gGameExternalOptions.fStrategicTransportGroupsEnabled != FALSE;
	for (const GROUP* group = gpGroupList; group && transports; group = group->next)
		if (group->usGroupTeam == ENEMY_TEAM && group->pEnemyGroup->ubIntention == TRANSPORT && !group->pWaypoints)
			transports = false;
	if (transports)
	{
		INT32 colours[MAXIMUM_VALID_Y_COORDINATE][MAXIMUM_VALID_X_COORDINATE];
		for (auto& row : colours) for (INT32& colour : row) colour = MAP_SHADE_MAX;
		FillMapColoursForTransportGroups(colours);
		for (int y = 0; y < MAXIMUM_VALID_Y_COORDINATE; ++y)
			for (int x = 0; x < MAXIMUM_VALID_X_COORDINATE; ++x)
				if (colours[y][x] == MAP_SHADE_LT_YELLOW || colours[y][x] == MAP_SHADE_LT_BLUE)
					captured.sectors[y * 16 + x].highlight = colours[y][x] == MAP_SHADE_LT_YELLOW ?
						CoopCampaignSectorHighlight::Yellow : CoopCampaignSectorHighlight::Blue;
	}
	if (!RebelCommand::ShowEnemyMovementTargets()) return;
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam != ENEMY_TEAM) continue;
		const auto intention = group->pEnemyGroup->ubIntention;
		if (intention != STAGING && intention != REINFORCEMENTS && intention != PURSUIT && intention != ASSAULT) continue;
		const WAYPOINT* target = group->pWaypoints;
		while (target && target->next) target = target->next;
		if (!target || !OnTheMap(target->x, target->y)) continue;
		auto& sector = captured.sectors[CoopCampaignMapSector(static_cast<std::uint8_t>(target->x),
			static_cast<std::uint8_t>(target->y))];
		if (sector.visited) sector.highlight = CoopCampaignSectorHighlight::Red;
	}
}

void CaptureSectors(CoopCampaignKnowledge& captured)
{
	for (int i = 0; i < 4 && i < NUMBER_OF_SAMS; ++i)
		for (std::size_t sector = 0; sector < CoopCampaignMapSectors; ++sector)
		{
			BOOLEAN working = FALSE;
			if (DoesSamCoverSector(static_cast<UINT8>(i), static_cast<UINT8>(sector), &working) && working)
				captured.sectors[sector].samCoverage |= static_cast<std::uint8_t>(1u << i);
		}
	std::array<std::uint8_t, CoopCampaignMapSectors> enemies{}, militia{};
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if ((group->usGroupTeam != ENEMY_TEAM && group->usGroupTeam != MILITIA_TEAM) || group->ubSectorZ ||
			!OnTheMap(group->ubSectorX, group->ubSectorY)) continue;
		auto& headings = group->usGroupTeam == ENEMY_TEAM ? enemies : militia;
		headings[CoopCampaignMapSector(group->ubSectorX, group->ubSectorY)] |= HeadingOf(*group);
	}
	for (INT16 y = MINIMUM_VALID_Y_COORDINATE; y <= MAXIMUM_VALID_Y_COORDINATE; ++y)
		for (INT16 x = MINIMUM_VALID_X_COORDINATE; x <= MAXIMUM_VALID_X_COORDINATE; ++x)
		{
			const std::size_t at = CoopCampaignMapSector(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y));
			auto& sector = captured.sectors[at];
			const SECTORINFO& info = SectorInfo[at];
			const StrategicMapElement& strategic = StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)];
			sector.visited = (info.uiFlags & SF_ALREADY_VISITED) != 0;
			sector.airOurs = (strategic.usAirType & AIRSPACE_PLAYER_ACTIVE) != 0;
			sector.airTheirs = (strategic.usAirType & AIRSPACE_ENEMY_ACTIVE) != 0;
			sector.onceOurs = info.fSurfaceWasEverPlayerControlled != FALSE;
			sector.landform = info.ubTraversability[THROUGH_STRATEGIC_MOVE];
			sector.items = static_cast<std::uint16_t>((std::min<UINT32>)(UINT16_MAX,
				GetNumberOfVisibleWorldItemsFromSectorStructureForSector(x, y, 0)));
			// Stock's box tells who holds a sector militia can be trained in,
			// once the site is known: visited, in a known town, or a found SAM site.
			const UINT8 town = GetTownIdForSector(x, y);
			bool known = sector.visited || (town != BLANK_SECTOR && town < MAX_TOWNS && gfHiddenTown[town]);
			for (int sam = 0; sam < NUMBER_OF_SAMS && !known; ++sam)
				known = fSamSiteFound[sam] && pSamList[sam] == static_cast<INT16>(at);
			sector.controlShown = known && MilitiaTrainingAllowedInSector(x, y, 0);
			if (sector.controlShown)
			{
				sector.enemyControlled = strategic.fEnemyControlled != FALSE;
				sector.militiaTraining = (std::min<std::uint8_t>)(100, info.ubMilitiaTrainingPercentDone);
			}
			if (NumNonPlayerTeamMembersInSector(x, y, MILITIA_TEAM))
				sector.militiaHeading = MilitiaOrdersOf(strategic.usFlags) | militia[at];
			// The enemies, no further than stock's own answer to what the player knows.
			const UINT32 knowledge = QueryPlayerKnowledgeOfEnemiesInSector(x, y);
			if (knowledge == KNOWS_NOTHING) continue;
			const UINT16 count = NumNonPlayerTeamMembersInSector(x, y, ENEMY_TEAM);
			if (!count)
			{
				sector.enemies = CoopCampaignEnemyKnowledge::Nobody;
				continue;
			}
			sector.enemies = CoopCampaignEnemyKnowledge::Somebody;
			if (knowledge == KNOWS_THEYRE_THERE_AND_HOW_MANY || knowledge == KNOWS_THEYRE_THERE_AND_WHERE_GOING_AND_HOW_MANY)
			{
				sector.enemies = CoopCampaignEnemyKnowledge::Counted;
				sector.enemyCount = count;
				sector.enemyVehicles = static_cast<std::uint8_t>((std::min<unsigned>)((std::min<unsigned>)(count, 255),
					NumEnemyArmedVehiclesInSector(x, y, ENEMY_TEAM)));
			}
			if (knowledge == KNOWS_THEYRE_THERE_AND_WHERE_GOING || knowledge == KNOWS_THEYRE_THERE_AND_WHERE_GOING_AND_HOW_MANY)
				sector.enemyHeading = enemies[at];
		}
	for (const UINT8 at : GetEnemyHeliSectors(TRUE)) captured.sectors[at].enemyHelicopter = true;
	CaptureHighlights(captured);
}

void CaptureTowns(CoopCampaignKnowledge& captured) noexcept
{
	static_assert(MAX_TOWNS == CoopCampaignKnowledgeTowns, "stock's towns");
	for (int id = FIRST_TOWN; id < MAX_TOWNS; ++id)
	{
		auto& town = captured.towns[id];
		town.sectors = GetTownSectorSize(static_cast<INT8>(id));
		if (!town.sectors) continue;
		town.known = gfHiddenTown[id] != FALSE;
		town.icon = gfHiddenTown[id] && gfIconTown[id] && gfDrawHiddenTown[id];
		// A town nobody has found keeps its loyalty and its control to itself.
		if (!town.known) continue;
		town.control = Percent(GetTownSectorsUnderControl(static_cast<INT8>(id)), town.sectors);
		town.loyaltyShown = gTownLoyalty[id].fStarted && gfTownUsesLoyalty[id];
		if (!town.loyaltyShown) continue;
		town.loyalty = (std::min<std::uint8_t>)(100, gTownLoyalty[id].ubRating);
		town.loyaltyTooLow = gTownLoyalty[id].ubRating < gGameExternalOptions.iMinLoyaltyToTrain &&
			MilitiaTrainingAllowedInTown(static_cast<INT8>(id));
	}
}

const char* CaptureMines(CoopCampaignKnowledge& captured) noexcept
{
	if (MAX_NUMBER_OF_MINES < 0 || static_cast<std::size_t>(MAX_NUMBER_OF_MINES) > gMineStatus.size())
		return "invalid mine table";
	for (INT32 i = 0; i < MAX_NUMBER_OF_MINES; ++i)
	{
		const MINE_STATUS_TYPE& status = gMineStatus[i];
		if (!OnTheMap(status.sSectorX, status.sSectorY)) continue;
		if (status.bAssociatedTown < 0 || status.bAssociatedTown >= MAX_TOWNS) return "mine without a town";
		if (captured.mineCount >= captured.mines.size()) return "too many mines";
		const INT8 index = static_cast<INT8>(i);
		auto& mine = captured.mines[captured.mineCount++];
		mine.sector = static_cast<std::uint8_t>(CoopCampaignMapSector(static_cast<std::uint8_t>(status.sSectorX),
			static_cast<std::uint8_t>(status.sSectorY)));
		mine.type = status.ubMineType; mine.town = static_cast<std::uint8_t>(status.bAssociatedTown);
		mine.empty = status.fEmpty != FALSE; mine.shutDown = status.fShutDown != FALSE;
		mine.runningOut = status.fRunningOut != FALSE; mine.ours = PlayerControlsMine(index) != FALSE;
		// An empty mine's box and label end before its figures.
		if (mine.empty) continue;
		mine.income = PredictDailyIncomeFromAMine(index, TRUE); mine.potential = GetMaxDailyRemovalFromMine(index);
		mine.productive = GetMaxPeriodicRemovalFromMine(index) > 0 && mine.potential > 0;
		if (mine.ours && gGameExternalOptions.fMineRequiresWorkers)
		{
			UINT16 most = 0;
			const UINT16 workers = GetTownWorkers(status.bAssociatedTown, most);
			mine.mostWorkers = most; mine.workers = (std::min)(workers, most);
		}
	}
	return nullptr;
}

const char* CaptureSites(CoopCampaignKnowledge& captured) noexcept
{
	static_assert(MAX_NUMBER_OF_SAMS == CoopCampaignKnowledgeSamSites &&
		MAX_NUMBER_OF_REFUEL_SITES == CoopCampaignKnowledgeRefuelSites, "stock's sites");
	static_assert(static_cast<std::size_t>(PRISONER_MAX) == CoopCampaignKnowledgePrisonerKinds, "stock's prisoners");
	if (NUMBER_OF_SAMS > MAX_NUMBER_OF_SAMS || NUMBER_OF_REFUEL_SITES > MAX_NUMBER_OF_REFUEL_SITES)
		return "invalid site tables";
	for (int i = 0; i < NUMBER_OF_SAMS; ++i)
	{
		if (!fSamSiteFound[i] || !OnTheMap(gpSamSectorX[i], gpSamSectorY[i])) continue;
		const StrategicMapElement& site = StrategicMap[CALCULATE_STRATEGIC_INDEX(gpSamSectorX[i], gpSamSectorY[i])];
		captured.sams[captured.samCount++] = {static_cast<std::uint8_t>(CoopCampaignMapSector(
			static_cast<std::uint8_t>(gpSamSectorX[i]), static_cast<std::uint8_t>(gpSamSectorY[i]))),
			site.bSAMCondition, site.sSamHackStatus};
	}
	for (int i = 0; i < NUMBER_OF_REFUEL_SITES; ++i)
	{
		if (!OnTheMap(sRefuelSectorX[i], sRefuelSectorY[i])) continue;
		const std::size_t at = CoopCampaignMapSector(static_cast<std::uint8_t>(sRefuelSectorX[i]),
			static_cast<std::uint8_t>(sRefuelSectorY[i]));
		if (fRefuelingSiteKnown[i] || captured.sectors[at].visited)
			captured.refuels[captured.refuelCount++] = {static_cast<std::uint8_t>(at), fRefuelingSiteAvailable[i] != FALSE};
	}
	for (std::size_t at = 0; at < CoopCampaignMapSectors; ++at)
	{
		INT16 prisoners[PRISONER_MAX] = {};
		if (!GetNumberOfPrisoners(&SectorInfo[at], prisoners)) continue;
		if (captured.prisonCount >= captured.prisons.size()) return "too many prisons";
		auto& prison = captured.prisons[captured.prisonCount++];
		prison.sector = static_cast<std::uint8_t>(at);
		for (std::size_t kind = 0; kind < prison.prisoners.size(); ++kind)
			prison.prisoners[kind] = static_cast<std::uint16_t>((std::max<INT16>)(0, prisoners[kind]));
	}
	return nullptr;
}

// Where the helicopter is (DisplayPositionOfHelicopter). Nothing is repaired
// here: a helicopter without its group is simply not shown.
void CaptureHelicopter(CoopCampaignKnowledge& captured) noexcept
{
	if (!fHelicopterAvailable || iHelicopterVehicleId < 0 || iHelicopterVehicleId >= ubNumberOfVehicles ||
		!pVehicleList || !pVehicleList[iHelicopterVehicleId].ubMovementGroup) return;
	const GROUP* group = GetGroup(pVehicleList[iHelicopterVehicleId].ubMovementGroup);
	if (!group || !OnTheMap(group->ubSectorX, group->ubSectorY)) return;
	captured.helicopter = true;
	captured.helicopterX = captured.helicopterNextX = group->ubSectorX;
	captured.helicopterY = captured.helicopterNextY = group->ubSectorY;
	if (group->uiTraverseTime > 0 && group->uiTraverseTime != 0xffffffff && OnTheMap(group->ubNextX, group->ubNextY))
	{
		const std::int64_t whole = group->uiTraverseTime;
		const std::int64_t done = (std::max<std::int64_t>)(0, (std::min)(whole,
			whole + static_cast<std::int64_t>(GetWorldTotalMin()) - static_cast<std::int64_t>(group->uiArrivalTime)));
		captured.helicopterNextX = group->ubNextX; captured.helicopterNextY = group->ubNextY;
		captured.helicopterStep = static_cast<std::uint8_t>(done * CoopCampaignHelicopterSteps / whole);
	}
	captured.helicopterPassengers = static_cast<std::uint8_t>((std::max)(0, (std::min)(255, GetNumberOfPassengersInHelicopter())));
}
}

const char* CaptureDedicatedCoopCampaignKnowledge(CoopCampaignKnowledge& output) noexcept
{
	if (SectorInfo.size() < CoopCampaignMapSectors) return "sector table too small";
	if (const char* const diagnostic = CheckNativeLists()) return diagnostic;
	if (!OnTheMap(gsMercArriveSectorX, gsMercArriveSectorY)) return "landing zone off the map";
	CoopCampaignKnowledge captured;
	captured.available = true;
	captured.justStarted = DidGameJustStart() != FALSE;
	captured.landingX = static_cast<std::uint8_t>(gsMercArriveSectorX);
	captured.landingY = static_cast<std::uint8_t>(gsMercArriveSectorY);
	CaptureSectors(captured);
	CaptureTowns(captured);
	if (const char* const diagnostic = CaptureMines(captured)) return diagnostic;
	if (const char* const diagnostic = CaptureSites(captured)) return diagnostic;
	CaptureHelicopter(captured);
	if (!ValidCoopCampaignKnowledge(captured)) return "invalid knowledge projection";
	output = captured;
	return nullptr;
}

// Stock works this out whenever it draws a map: every sector against every merc
// and militia nearby. So the book's row looks a few times a second, not every
// frame. While the campaign may not be read, the last page stands.
void WriteDedicatedCoopCountry(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!view.strategic && !view.tactical) return;
	static std::string told;
	CoopCampaignKnowledge captured;
	CoopBookWriter page;
	const char* const diagnostic = CaptureDedicatedCoopCampaignKnowledge(captured);
	if (diagnostic == nullptr && WriteCoopCampaignKnowledge(captured, page) &&
		book.write(CoopBookChapter::Country, 0, page.bytes()))
	{
		// For the probes: how much of the country is known, never what is hidden.
		unsigned visited = 0, seen = 0, counted = 0;
		for (const auto& sector : captured.sectors)
		{
			visited += sector.visited ? 1u : 0u;
			seen += sector.enemies == CoopCampaignEnemyKnowledge::Somebody ? 1u : 0u;
			counted += sector.enemies == CoopCampaignEnemyKnowledge::Counted ? 1u : 0u;
		}
		std::string line = "visited=" + std::to_string(visited) + " enemies=" + std::to_string(seen) + "," +
			std::to_string(counted) + " mines=" + std::to_string(captured.mineCount) + " sams=" +
			std::to_string(captured.samCount) + " landing=" + std::to_string(captured.landingX) + "," +
			std::to_string(captured.landingY);
		if (line == told) return;
		std::printf("[dedicated] country %s bytes=%zu\n", line.c_str(), page.size());
		std::fflush(stdout);
		told = std::move(line);
		return;
	}
	// Without a sound record the players see stock's empty map.
	book.truncate(CoopBookChapter::Country, 0);
	const std::string line = diagnostic ? diagnostic : "the page does not fit";
	if (line != told) std::fprintf(stderr, "[dedicated] country unavailable: %s\n", line.c_str());
	told = line;
}
