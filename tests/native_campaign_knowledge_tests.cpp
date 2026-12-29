// What the co-op map may tell, captured from a data-free established campaign:
// stock's own answer to what the player knows, never more. And the order that
// moves the landing zone of hired mercs, by the rules of stock's click.
#include "DedicatedCoopCampaignKnowledge.h"
#include "DedicatedCoopLandingZone.h"
#include "DedicatedCoopMapDetails.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Game Clock.h"
#include "Map Screen Interface Map.h"
#include "Merc Hiring.h"
#include "StrategicGroupHost.h"
#include "Strategic Mines.h"
#include "Strategic Movement.h"
#include "Strategic Town Loyalty.h"
#include "mapscreen.h"
#include "strategic.h"
#include "strategicmap.h"
#include "SoldierRepository.h"
#include "Soldier Profile.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalEntityHost.h"
#include "Overhead.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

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
using namespace CoopSession;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
constexpr UINT8 Town = 2;
constexpr std::size_t D13 = 60, B13 = 28, D15 = 62;

std::unique_ptr<CoopCampaignKnowledge> Capture()
{
	auto captured = std::make_unique<CoopCampaignKnowledge>();
	const char* const diagnostic = CaptureDedicatedCoopCampaignKnowledge(*captured);
	if (diagnostic) std::printf("capture: %s\n", diagnostic);
	CHECK(diagnostic == nullptr && captured->available, "the campaign can be read");
	return captured;
}
bool Fails(const char* expected)
{
	auto output = std::make_unique<CoopCampaignKnowledge>();
	output->landingX = 7;
	const char* const diagnostic = CaptureDedicatedCoopCampaignKnowledge(*output);
	return diagnostic && std::strcmp(diagnostic, expected) == 0 && output->landingX == 7 && !output->available;
}

void EnemiesAndSectors()
{
	auto known = Capture();
	CHECK(known->landingX == 9 && known->landingY == 1 && !known->justStarted && !known->helicopter && !known->mineCount &&
		!known->samCount && !known->prisonCount, "an empty campaign has its landing zone");
	for (const auto& sector : known->sectors)
		CHECK(!sector.visited && sector.enemies == CoopCampaignEnemyKnowledge::Unknown && !sector.items && !sector.controlShown,
			"and knows nothing of any sector");

	SECTORINFO& drassen = SectorInfo[D13];
	drassen.ubNumTroops = 5; drassen.ubNumTanks = 1;
	known = Capture();
	CHECK(known->sectors[D13].enemies == CoopCampaignEnemyKnowledge::Unknown && !known->sectors[D13].enemyCount &&
		!known->sectors[D13].enemyVehicles, "enemies nobody has seen stay secret");
	drassen.uiFlags |= SF_ALREADY_VISITED;
	drassen.uiNumberOfWorldItemsInTempFileThatCanBeSeenByPlayer = 12;
	known = Capture();
	CHECK(known->sectors[D13].visited && known->sectors[D13].items == 12 &&
		known->sectors[D13].enemies == CoopCampaignEnemyKnowledge::Somebody && !known->sectors[D13].enemyCount &&
		!known->sectors[D13].enemyVehicles, "a visited sector tells that they are there, not how many");
	gGameExternalOptions.fNoEnemyDetectionWithoutRecon = TRUE;
	CHECK(Capture()->sectors[D13].enemies == CoopCampaignEnemyKnowledge::Unknown, "without recon not even that, when the options say so");
	gGameExternalOptions.fNoEnemyDetectionWithoutRecon = FALSE;
	drassen.uiFlags |= SF_ASSIGN_NOTICED_ENEMIES_HERE | SF_ASSIGN_NOTICED_ENEMIES_KNOW_NUMBER;
	known = Capture();
	CHECK(known->sectors[D13].enemies == CoopCampaignEnemyKnowledge::Counted && known->sectors[D13].enemyCount == 6 &&
		known->sectors[D13].enemyVehicles == 1 && !known->sectors[D13].enemyHeading, "a scout who counted them");

	// A group on the march: its arrow only for those who know where it goes.
	ENEMYGROUP forces{};
	forces.ubNumTroops = 4;
	GROUP patrol{};
	patrol.ubGroupID = 9; patrol.usGroupTeam = ENEMY_TEAM; patrol.ubGroupSize = 4; patrol.pEnemyGroup = &forces;
	patrol.ubSectorX = 13; patrol.ubSectorY = 4; patrol.ubNextX = 13; patrol.ubNextY = 3;
	gpGroupList = &patrol;
	known = Capture();
	CHECK(known->sectors[D13].enemyCount == 10 && !known->sectors[D13].enemyHeading, "the patrol counts with them, its way unknown");
	drassen.ubDetectionLevel = 1 << 2;
	CHECK(Capture()->sectors[D13].enemyHeading == CoopCampaignHeadingNorth, "a radar station sees where it goes");
	drassen.ubDetectionLevel = 0;
	drassen.uiFlags = SF_ALREADY_VISITED;
	CHECK(!Capture()->sectors[D13].enemyHeading, "and nobody else does");

	// Stock's walk over the transport groups never leaves one without a route.
	gGameExternalOptions.fStrategicTransportGroupsEnabled = TRUE;
	forces.ubIntention = TRANSPORT;
	CHECK(Capture()->sectors[D13].highlight == CoopCampaignSectorHighlight::None, "a transport without a route ends the capture all the same");
	forces.ubIntention = 0;
	gGameExternalOptions.fStrategicTransportGroupsEnabled = FALSE;

	// Faults: each names itself, and the output stays.
	patrol.pEnemyGroup = nullptr;
	CHECK(Fails("group without forces"), "a group without its forces");
	patrol.pEnemyGroup = &forces; patrol.next = &patrol;
	CHECK(Fails("invalid group list"), "a group linked to itself");
	patrol.next = nullptr; gpGroupList = nullptr;
	gsMercArriveSectorX = 0;
	CHECK(Fails("landing zone off the map"), "no landing zone");
	gsMercArriveSectorX = 9;
	drassen.ubNumTroops = 0; drassen.ubNumTanks = 0;
	CHECK(Capture()->sectors[D13].enemies == CoopCampaignEnemyKnowledge::Nobody, "a watched sector with nobody in it");
}

void TownsAndSites()
{
	const auto index = CALCULATE_STRATEGIC_INDEX(13, 2);
	StrategicMap[index].bNameId = Town;
	gfHiddenTown[Town] = FALSE;
	gTownLoyalty[Town].fStarted = TRUE; gTownLoyalty[Town].ubRating = 35; gfTownUsesLoyalty[Town] = TRUE;
	gfMilitiaAllowedInTown[Town] = TRUE;
	auto known = Capture();
	CHECK(!known->towns[Town].known && !known->towns[Town].loyaltyShown && !known->towns[Town].loyalty && !known->towns[Town].control &&
		known->towns[Town].sectors == 1 && !known->sectors[B13].controlShown, "a town nobody has found keeps its loyalty to itself");
	gfHiddenTown[Town] = TRUE;
	StrategicMap[index].fEnemyControlled = TRUE;
	SectorInfo[B13].ubMilitiaTrainingPercentDone = 30;
	known = Capture();
	CHECK(known->towns[Town].known && known->towns[Town].loyaltyShown && known->towns[Town].loyalty == 35 && !known->towns[Town].control &&
		known->sectors[B13].controlShown && known->sectors[B13].enemyControlled && known->sectors[B13].militiaTraining == 30,
		"a found town: its loyalty, who holds it and its training");
	gGameExternalOptions.iMinLoyaltyToTrain = 40;
	CHECK(Capture()->towns[Town].loyaltyTooLow, "too low to train militia");
	gGameExternalOptions.iMinLoyaltyToTrain = 20;
	CHECK(!Capture()->towns[Town].loyaltyTooLow, "and enough");

	NUMBER_OF_SAMS = 1; pSamList[0] = static_cast<INT16>(D15); gpSamSectorX[0] = 15; gpSamSectorY[0] = 4;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(15, 4)].bSAMCondition = 80;
	fSamSiteFound[0] = FALSE;
	known = Capture();
	CHECK(!known->samCount && !known->sectors[D15].controlShown, "a SAM site nobody has found is not on the map");
	fSamSiteFound[0] = TRUE;
	known = Capture();
	CHECK(known->samCount == 1 && known->sams[0].sector == D15 && known->sams[0].condition == 80 && known->sectors[D15].controlShown,
		"a found one is");

	gGameExternalOptions.usMineIncomePercentage = 100;
	gMineStatus.assign(2, MINE_STATUS_TYPE{});
	MAX_NUMBER_OF_MINES = 2;
	gMineStatus[0].sSectorX = 13; gMineStatus[0].sSectorY = 4; gMineStatus[0].bAssociatedTown = Town;
	gMineStatus[0].uiMaxRemovalRate = 100; gMineStatus[0].uiRemainingOreSupply = 1000000;
	gMineStatus[1].sSectorX = 4; gMineStatus[1].sSectorY = 4; gMineStatus[1].bAssociatedTown = Town; gMineStatus[1].fEmpty = TRUE;
	known = Capture();
	CHECK(known->mineCount == 2 && known->mines[0].sector == D13 && known->mines[0].town == Town && !known->mines[0].ours &&
		!known->mines[0].income && known->mines[0].potential >= 100 && known->mines[0].productive && known->mines[1].empty &&
		!known->mines[1].potential, "a mine, what it could give, and an empty one");
	gMineStatus[0].bAssociatedTown = -1;
	CHECK(Fails("mine without a town"), "a mine must have its town");
	gMineStatus[0].bAssociatedTown = Town;
}

void Page()
{
	CoopBookView view;
	CoopBookPublisher book;
	TransportPeer transport{};
	std::vector<std::uint8_t> sent;
	const auto keep = [&](const std::uint8_t* bytes, std::size_t size) { sent.assign(bytes, bytes + size); return true; };
	WriteDedicatedCoopCountry(view, book);
	CHECK(book.revision(CoopBookChapter::Country, 0) == 0, "while the campaign may not be read there is no page");
	view.strategic = true;
	WriteDedicatedCoopCountry(view, book);
	book.flush(transport, 5, keep);
	CoopBookPage page;
	auto read = std::make_unique<CoopCampaignKnowledge>();
	CHECK(DecodeCoopBookPage(sent.data(), sent.size(), page) && page.chapter == CoopBookChapter::Country && page.number == 0 &&
		ReadCoopCampaignKnowledge(page.bytes, *read) && SameCoopCampaignKnowledge(*read, *Capture()), "the page is the record");
	WriteDedicatedCoopCountry(view, book);
	CHECK(book.revision(CoopBookChapter::Country, 0) == 1, "nothing new, nothing sent");
	view.strategic = false;
	SectorInfo[B13].uiFlags |= SF_ALREADY_VISITED;
	WriteDedicatedCoopCountry(view, book);
	CHECK(book.revision(CoopBookChapter::Country, 0) == 1, "the last page stands while a sector is being left");
	view.tactical = true;
	WriteDedicatedCoopCountry(view, book);
	CHECK(book.revision(CoopBookChapter::Country, 0) == 2, "what changed is a new page");
	gsMercArriveSectorX = 0;
	WriteDedicatedCoopCountry(view, book);
	gsMercArriveSectorX = 9;
	book.flush(transport, 5, keep);
	CHECK(DecodeCoopBookPage(sent.data(), sent.size(), page) && page.bytes.empty(), "a campaign that cannot be read takes the page away");
}

// The lower sectors the team has been in and no other, the maps in use, and the day's money.
void Details(TacticalActor& hired)
{
	UNDERGROUND_SECTORINFO mine{}, lair{}, secret{};
	mine.ubSectorX = 13; mine.ubSectorY = 4; mine.ubSectorZ = 1; mine.fVisited = TRUE; mine.uiFlags = SF_USE_ALTERNATE_MAP;
	mine.uiNumberOfWorldItemsInTempFileThatCanBeSeenByPlayer = 70000;
	lair.ubSectorX = 9; lair.ubSectorY = 10; lair.ubSectorZ = 1; lair.fVisited = TRUE; lair.ubNumCreatures = 4;
	secret.ubSectorX = 4; secret.ubSectorY = 11; secret.ubSectorZ = 2; secret.ubNumCreatures = 9;
	secret.uiNumberOfWorldItemsInTempFileThatCanBeSeenByPlayer = 3;
	secret.next = &mine; mine.next = &lair;
	gpUndergroundSectorInfoHead = &secret;
	const UINT32 kept = SectorInfo[D13].uiFlags;
	SectorInfo[D13].uiFlags = SF_ALREADY_VISITED | SF_USE_ALTERNATE_MAP;
	SectorInfo[D15].uiFlags = SF_USE_ALTERNATE_MAP;
	CoopMapDetails details = CaptureDedicatedCoopMapDetails();
	CHECK(details.below.size() == 2 && details.below[0].sector == D13 && details.below[0].level == 1 && details.below[0].otherMap &&
		!details.below[0].creatures && details.below[0].items == UINT16_MAX && details.below[1].sector == SECTOR(9, 10) &&
		details.below[1].creatures && !details.below[1].otherMap && !details.below[1].items && !details.at(2, SECTOR(4, 11)),
		"the lower sectors the team has been in, in one order, and not a word about another");
	CHECK(details.otherMap[D13] && !details.otherMap[D15], "which map a sector uses is told once somebody has been there");
	CHECK(details.dailyExpenses == 0, "nobody hired costs nothing");

	// Stock counts the pay over a list the map screen keeps, which nobody shows on a server.
	hired.identity().id() = SoldierID{1};
	hired.roster().active() = TRUE; hired.roster().team() = OUR_TEAM; hired.identity().profile() = 40;
	hired.employment().mercenaryType() = MERC_TYPE__MERC; hired.assignment().current() = ON_DUTY; hired.vitals().health() = 80;
	gMercProfiles[40].sSalary = 150;
	gGameExternalOptions.ubIncludeContractsInExpenses = 1;
	details = CaptureDedicatedCoopMapDetails();
	CHECK(details.dailyExpenses == 150, "a merc's pay for the day is in the expenses");
	hired.roster().active() = FALSE;
	CHECK(CaptureDedicatedCoopMapDetails().dailyExpenses == 0, "and goes with the merc");

	CoopBookView view;
	CoopBookPublisher book;
	WriteDedicatedCoopMapDetails(view, book);
	CHECK(book.revision(CoopBookChapter::Country, CoopMapDetailsPage) == 0, "while the campaign may not be read there is no page");
	view.strategic = true;
	WriteDedicatedCoopMapDetails(view, book);
	WriteDedicatedCoopMapDetails(view, book);
	CHECK(book.revision(CoopBookChapter::Country, CoopMapDetailsPage) == 1, "one page, and nothing new is not sent again");
	secret.fVisited = TRUE;
	WriteDedicatedCoopMapDetails(view, book);
	CHECK(book.revision(CoopBookChapter::Country, CoopMapDetailsPage) == 2, "a sector entered is a new page");
	gpUndergroundSectorInfoHead = nullptr;
	SectorInfo[D13].uiFlags = kept; SectorInfo[D15].uiFlags = 0;
}

CoopBookAnswer Order(const CoopBookView& view, std::vector<std::uint8_t> bytes)
{
	CoopBookOrder order;
	order.kind = CoopCampaignLandingOrder; order.number = 1; order.sessionEpoch = 5; order.bytes = std::move(bytes);
	return RunDedicatedCoopLandingZoneOrder(view, order);
}
bool Refused(const CoopBookAnswer& answer, CoopBookOutcome outcome, CoopCampaignLandingRefusal why)
{
	return answer.outcome == outcome && answer.detail == static_cast<std::uint32_t>(why) && gsMercArriveSectorX == 9 && gsMercArriveSectorY == 1;
}

void LandingZone(TacticalActor& hired)
{
	using Refusal = CoopCampaignLandingRefusal;
	CoopBookView view;
	CHECK(Order(view, {9, 1, 13, 2}).outcome == CoopBookOutcome::NotNow, "not while the campaign is between two things");
	view.strategic = true;
	CHECK(Order(view, {9, 1, 13}).outcome == CoopBookOutcome::Invalid && Order(view, {9, 1, 17, 2}).outcome == CoopBookOutcome::Invalid &&
		gsMercArriveSectorX == 9, "nor off the map");
	gTacticalStatus.fDidGameJustStart = TRUE;
	CHECK(Refused(Order(view, {9, 1, 13, 2}), CoopBookOutcome::NotNow, Refusal::JustStarted), "nor before the first landing");
	gTacticalStatus.fDidGameJustStart = FALSE;
	CHECK(Refused(Order(view, {10, 1, 13, 2}), CoopBookOutcome::Stale, Refusal::MovedAlready), "nor from where it no longer is");
	SectorInfo[B13].ubTraversability[THROUGH_STRATEGIC_MOVE] = GROUNDBARRIER;
	CHECK(Refused(Order(view, {9, 1, 13, 2}), CoopBookOutcome::Refused, Refusal::ClosedSector), "nor where nobody can stand");
	SectorInfo[B13].ubTraversability[THROUGH_STRATEGIC_MOVE] = PLAINS;
	auto& sky = StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].usAirType;
	sky |= AIRSPACE_ENEMY_ACTIVE;
	CHECK(Refused(Order(view, {9, 1, 13, 2}), CoopBookOutcome::Refused, Refusal::EnemyAirspace), "nor under the enemy's sky");
	sky &= ~AIRSPACE_ENEMY_ACTIVE;

	// Somebody hired is on the way: they land in the new place.
	hired.roster().active() = TRUE; hired.roster().team() = OUR_TEAM; hired.assignment().current() = IN_TRANSIT;
	hired.deployment().useLandingZoneForArrival() = TRUE;
	hired.deployment().sectorX() = 9; hired.deployment().sectorY() = 1;
	CHECK(Order(view, {9, 1, 13, 2}).outcome == CoopBookOutcome::Applied && gsMercArriveSectorX == 13 && gsMercArriveSectorY == 2,
		"the zone moves");
	CHECK(hired.deployment().sectorX() == 13 && hired.deployment().sectorY() == 2, "and takes the merc on the way along");
	hired.roster().active() = FALSE;
	const auto known = Capture();
	CHECK(known->landingX == 13 && known->landingY == 2, "every player's map shows it");
}
}
int main()
{
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "native fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gTacticalStatus.fDidGameJustStart = FALSE;
	for (auto& sector : SectorInfo) sector.ubGarrisonID = NO_GARRISON;
	gsMercArriveSectorX = 9; gsMercArriveSectorY = 1;
	CHECK(gpGroupList == nullptr && SectorInfo.size() == 256 && SECTOR(13, 4) == D13 && SECTOR(13, 2) == B13 && SECTOR(15, 4) == D15,
		"native groups start empty over stock's sector table");
	if (failures) return 1;
	const auto clock = GetWorldTotalSeconds();
	EnemiesAndSectors();
	TownsAndSites();
	Page();
	Details(*repository.resolve(1));
	LandingZone(*repository.resolve(1));
	CHECK(GetWorldTotalSeconds() == clock, "nobody touched the clock");
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); ResetJa2TacticalEntityDirectory();
	return failures ? 1 : 0;
}
