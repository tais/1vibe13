// Real native militia counts, flag and assignment walk over a data-free
// established campaign. The map capture (M1b) must read stock's own results,
// never mutate a sector, group or clock, and never inspect enemy forces.
#include "DedicatedCoopCampaignMap.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "GameContext.h"
#include "Game Clock.h"
#include "StrategicGroupHost.h"
#include "Strategic Movement.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "Overhead.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1);
}
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
bool Says(const char* diagnostic, const char* expected)
{
	return diagnostic != nullptr && std::strcmp(diagnostic, expected) == 0;
}
// A sector's green, regular and elite counts in the record.
bool Holds(const CoopSession::CoopCampaignMap& map, std::uint8_t x, std::uint8_t y, std::uint16_t green,
	std::uint16_t regular, std::uint16_t elite)
{
	const auto& ranks = map.militia[CoopSession::CoopCampaignMapSector(x, y)];
	return ranks[0] == green && ranks[1] == regular && ranks[2] == elite;
}
// The sums of every sector but one, which the caller checks itself.
bool OthersEmpty(const CoopSession::CoopCampaignMap& map, std::size_t except)
{
	for (std::size_t sector = 0; sector < map.militia.size(); ++sector)
		if (sector != except && (map.militia[sector][0] || map.militia[sector][1] || map.militia[sector][2])) return false;
	return true;
}
}
int main()
{
	using namespace CoopSession;
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	CHECK(gpGroupList == nullptr && SectorInfo.size() == 256, "native groups start empty over stock's sector table");
	if (failures) return 1;
	const auto clock = GetWorldTotalSeconds();
	const std::size_t d13 = CoopCampaignMapSector(13, 4), b9 = CoopCampaignMapSector(9, 2);
	CHECK(SECTOR(13, 4) == d13 && SECTOR(9, 2) == b9 && SECTOR(1, 1) == 0 && SECTOR(16, 16) == 255,
		"the record's sectors are stock's SECTOR numbers");

	// 1. An empty campaign.
	CoopCampaignMap captured;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && captured.available && !captured.anyMilitia &&
		!captured.militiaTraining && OthersEmpty(captured, 256) && !captured.sessionEpoch && !captured.revision,
		"an empty established campaign is available with no militia");

	// 2. Stationary militia. D13 is indexed at each use: fault 6 below
	// reallocates the sector table, so no reference into it may outlive that.
	SectorInfo[d13].ubNumberOfCivsAtLevel[GREEN_MILITIA] = 7; SectorInfo[d13].ubNumberOfCivsAtLevel[REGULAR_MILITIA] = 3;
	SectorInfo[d13].ubNumberOfCivsAtLevel[ELITE_MILITIA] = 12;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && captured.available && Holds(captured, 13, 4, 7, 3, 12) &&
		OthersEmpty(captured, d13) && captured.anyMilitia && !captured.militiaTraining,
		"stationary militia are stock's MilitiaInSectorOfRank in their own sector");
	CHECK(SectorInfo[d13].ubNumberOfCivsAtLevel[0] == 7 && SectorInfo[d13].ubNumberOfCivsAtLevel[1] == 3 &&
		SectorInfo[d13].ubNumberOfCivsAtLevel[2] == 12 &&
		GetWorldTotalSeconds() == clock, "the capture leaves the sector and the clock alone");

	// 3. A militia group adds its ranks there.
	ENEMYGROUP forces{};
	forces.ubNumAdmins = 2; forces.ubNumTroops = 0; forces.ubNumElites = 1;
	GROUP militia{};
	militia.ubGroupID = 21; militia.usGroupTeam = MILITIA_TEAM; militia.ubGroupSize = 3;
	militia.ubSectorX = 13; militia.ubSectorY = 4; militia.pEnemyGroup = &forces;
	gpGroupList = &militia;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && Holds(captured, 13, 4, 9, 3, 13) &&
		OthersEmpty(captured, d13) && captured.anyMilitia, "a militia group's ranks join its sector's");
	CHECK(forces.ubNumAdmins == 2 && forces.ubNumTroops == 0 && forces.ubNumElites == 1 && militia.ubGroupSize == 3 &&
		militia.next == nullptr && gpGroupList == &militia && GetWorldTotalSeconds() == clock,
		"the capture leaves the group alone");

	// 4. Enemy forces are never read.
	GROUP enemy{};
	enemy.ubGroupID = 22; enemy.usGroupTeam = ENEMY_TEAM; enemy.ubGroupSize = 4;
	enemy.ubSectorX = 13; enemy.ubSectorY = 4;
	// Deliberately invalid union pointer: the capture must not follow it.
	enemy.pEnemyGroup = reinterpret_cast<ENEMYGROUP*>(1);
	militia.next = &enemy;
	SectorInfo[d13].ubNumTroops = 5;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && Holds(captured, 13, 4, 9, 3, 13) &&
		OthersEmpty(captured, d13) && captured.anyMilitia, "enemies in the sector change no militia count");
	CHECK(SectorInfo[d13].ubNumTroops == 5 && enemy.ubGroupSize == 4 && enemy.next == nullptr && GetWorldTotalSeconds() == clock,
		"the capture leaves the enemies alone");

	// 5. Stock's flag, not the counts.
	SectorInfo[d13].ubNumberOfCivsAtLevel[GREEN_MILITIA] = SectorInfo[d13].ubNumberOfCivsAtLevel[REGULAR_MILITIA] =
		SectorInfo[d13].ubNumberOfCivsAtLevel[ELITE_MILITIA] = 0;
	militia.ubSectorX = 9; militia.ubSectorY = 2; militia.fVehicle = TRUE;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && Holds(captured, 9, 2, 2, 0, 1) &&
		OthersEmpty(captured, b9) && !captured.anyMilitia,
		"a militia vehicle group counts in stock's ranks but not in DoesPlayerHaveAnyMilitia");
	militia.fVehicle = FALSE;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && Holds(captured, 9, 2, 2, 0, 1) && captured.anyMilitia,
		"a militia group on foot counts in both");

	// 6. Training.
	auto& trainer = *repository.resolve(0);
	trainer.identity().id() = SoldierID{0}; trainer.identity().incarnation() = 101;
	trainer.roster().active() = TRUE; trainer.roster().team() = OUR_TEAM;
	trainer.assignment().current() = TRAIN_TOWN;
	repository.resolve(1)->roster().active() = FALSE;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && captured.militiaTraining && captured.anyMilitia,
		"a merc training town militia is stock's IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN)");
	trainer.assignment().current() = 0;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && !captured.militiaTraining, "another assignment trains no one");
	trainer.assignment().current() = TRAIN_TOWN; trainer.roster().active() = FALSE;
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && !captured.militiaTraining, "an inactive slot trains no one");
	CHECK(trainer.assignment().current() == TRAIN_TOWN && !trainer.roster().active() && GetWorldTotalSeconds() == clock,
		"the capture leaves the team alone");
	trainer.roster().active() = TRUE;

	// 7. Faults: each a diagnostic, the output untouched.
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && captured.militiaTraining && Holds(captured, 9, 2, 2, 0, 1),
		"the fault fixture starts from a coherent capture");
	captured.sessionEpoch = 7; captured.revision = 8;
	const auto before = captured;
	for (unsigned fault = 0; fault < 7; ++fault)
	{
		const char* expected = "";
		switch (fault)
		{
		case 0: militia.pEnemyGroup = nullptr; expected = "militia group without forces"; break;
		case 1: enemy.ubGroupID = militia.ubGroupID; expected = "invalid group list"; break;
		case 2: enemy.next = &enemy; expected = "invalid group list"; break;      // a group linked to itself
		case 3: militia.ubGroupID = 0; expected = "invalid group list"; break;
		case 4: gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{2}; expected = "invalid player team bounds"; break;
		case 5:
			// One past the slots: stock's walk would resolve a null soldier there.
			// With no one training it walks that far (a trainer ends it early).
			trainer.assignment().current() = 0;
			gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{static_cast<UINT16>(repository.capacity())};
			CHECK(gTacticalStatus.Team[OUR_TEAM].bLastID.i == repository.capacity(), "the last id reaches past the slots");
			expected = "invalid player team bounds";
			break;
		case 6: SectorInfo.resize(255); SectorInfo.shrink_to_fit(); expected = "sector table too small"; break;
		}
		auto output = before;
		CHECK(Says(CaptureDedicatedCoopCampaignMap(output), expected) && SameCoopCampaignMap(output, before),
			"each fault names itself and leaves the output alone");
		militia.pEnemyGroup = &forces; militia.ubGroupID = 21; enemy.ubGroupID = 22; enemy.next = nullptr;
		trainer.assignment().current() = TRAIN_TOWN;
		gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
		if (SectorInfo.size() != 256) SectorInfo.resize(256);
	}
	CHECK(!CaptureDedicatedCoopCampaignMap(captured) && SameCoopCampaignMapContent(captured, before) &&
		GetWorldTotalSeconds() == clock, "the fixture recovers after every fault");
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); ResetJa2TacticalEntityDirectory();
	return failures ? 1 : 0;
}
