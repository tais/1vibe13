// The server's side of the skills chapter against stock's own rules, in a data-free
// loaded world: whose merc it is, whose turn it is, what the menu may offer, and what is
// refused when the player's picture of it is old.
#include "DedicatedCoopSkills.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "Campaign Types.h"
#include "DisplayCover.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Handle Items.h"
#include "Interface Panels.h"
#include "Item Types.h"
#include "Items.h"
#include "Overhead.h"
#include "Isometric Utils.h"
#include "Points.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Tile Map.h"
#include "connect.h"
#include "random.h"
#include "renderworld.h"
#include "soldier profile type.h"
#include "strategic.h"
#include "strategicmap.h"
#include "worlddef.h"
#include "worldman.h"

#include <Engine/Core/SimulationRandom.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

constexpr UINT16 RadioItem = 900, PartItem = 901, RobotGun = 902, Clip = 903, ClipKind = 5;
constexpr UINT8 RobotProfile = 60;

INT32 Middle() { return (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2; }

TacticalActor& Person(std::uint16_t slot, INT32 grid, UINT8 profile = NO_PROFILE)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{slot};
	actor.identity().incarnation() = 101u + slot;
	actor.identity().profile() = profile;
	actor.identity().bodyType() = profile == NO_PROFILE ? REGMALE : ROBOTNOWEAPON;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.assignment().current() = FIRST_SQUAD;
	actor.deployment().sectorX() = 9;
	actor.deployment().sectorY() = 9;
	actor.deployment().sectorZ() = 0;
	actor.position().gridNo() = grid;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = SOUTH;
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = CROUCHING;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.actionPoints().current() = 60;
	CHECK(AdoptJa2TacticalEntity(actor), "a person of the fixture is known");
	return actor;
}

void Put(OBJECTTYPE& object, UINT16 item)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = 1;
	object.objectStack.resize(1);
	object[0]->data.objectStatus = 100;
}

BOOLEAN GoOn() { return TRUE; }

// How many of these the merc has in all pockets together.
int Held(const TacticalActor& merc, UINT16 item)
{
	int count = 0;
	for (std::size_t slot = 0; slot < merc.inventory().size(); ++slot)
	{
		const OBJECTTYPE& object = merc.inventory()[slot];
		if (object.ubNumberOfObjects && object.usItem == item) count += object.ubNumberOfObjects;
	}
	return count;
}

CoopBookOrder Written(std::uint16_t kind, const CoopBookWriter& writer)
{
	CoopBookOrder order;
	order.kind = kind;
	order.bytes = writer.bytes();
	return order;
}
CoopBookOrder Look(const CoopSkillLook& look)
{
	CoopBookWriter writer;
	WriteCoopSkillLook(writer, look);
	return Written(CoopSkillOrder::Look, writer);
}
CoopBookOrder Use(const CoopSkillUse& use)
{
	CoopBookWriter writer;
	WriteCoopSkillUse(writer, use);
	return Written(CoopSkillOrder::Use, writer);
}

// This player's pages as they went out.
struct Pages
{
	CoopBookPublisher book;
	std::map<std::uint8_t, std::vector<std::uint8_t>> pages;
	void write(const CoopBookView& view)
	{
		WriteDedicatedCoopSkills(view, book);
		book.flush(TransportPeer{}, 1, [&](const std::uint8_t* bytes, std::size_t size) {
			CoopBookPage page;
			if (DecodeCoopBookPage(bytes, size, page)) pages[page.number] = page.bytes;
			return true;
		});
	}
};
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "the fixture has its random numbers");
	GameContext& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning())
	{
		std::puts("FAIL the runtime starts");
		return 1;
	}
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "the map exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.fNewTraitSystem = FALSE;
	gMAXITEMS_READ = Clip + 1;
	Item[RadioItem].usItemClass = IC_MISC;
	Item[RadioItem].usItemFlag = RADIO_SET;
	Item[PartItem].usItemClass = IC_MISC;
	Item[RobotGun].usItemClass = IC_GUN;
	Weapon[RobotGun].ubCalibre = 7;
	Item[Clip].usItemClass = IC_AMMO;
	Item[Clip].ubClassIndex = ClipKind;
	Item[Clip].ubPerPocket = 4;
	Magazine[ClipKind].ubCalibre = 7;
	Magazine[ClipKind].ubMagSize = 30;
	gMercProfiles[RobotProfile].ubBodyType = ROBOTNOWEAPON;
	for (int team = 0; team < MAXTEAMS; ++team)
	{
		gTacticalStatus.Team[team].bFirstID = SoldierID{1};
		gTacticalStatus.Team[team].bLastID = SoldierID{0};
	}
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};

	TacticalActor& ivan = Person(0, Middle());
	TacticalActor& fox = Person(1, Middle() + 20);
	TacticalActor& robot = Person(2, Middle() + 30, RobotProfile);
	const TacticalEntityId ivanId = GetJa2TacticalEntityId(ivan), foxId = GetJa2TacticalEntityId(fox), robotId = GetJa2TacticalEntityId(robot);

	CoopBookView view;
	view.tactical = true;
	view.worldGeneration = 1;
	view.mercs = {ivanId};
	Pages pages;
	CoopSkillMenu menu;

	// Whose merc, whose turn, and which tile.
	const CoopSkillLook here{ivanId, Middle() + 3, 0};
	CHECK(LookAtDedicatedCoopSkills(view, Look({foxId, Middle(), 0})).outcome == CoopBookOutcome::Refused, "the other player's merc opens no menu");
	CHECK(LookAtDedicatedCoopSkills(view, Look({ivanId, WORLD_MAX + 5, 0})).outcome == CoopBookOutcome::Invalid, "a tile off the map");
	pages.write(view);
	CHECK(pages.pages.empty(), "nothing asked, nothing told");
	CoopBookAnswer answer = LookAtDedicatedCoopSkills(view, Look(here));
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == 1, "the first menu");
	pages.write(view);
	CHECK(ReadCoopSkillMenu(pages.pages[CoopSkillPage::Menu], menu) && menu.number == 1 && menu.look.merc == ivanId && menu.look.tile == Middle() + 3,
		"is about the merc and the tile that were asked for");
	CHECK(!menu.may(CoopSkillList::Radio) && menu.may(CoopSkillList::Spy) && menu.may(CoopSkillList::Disguise) && menu.may(CoopSkillList::Various) &&
		!menu.may(CoopSkillList::Bandage), "stock's own grey lines, no first aid for all in a battle");
	CHECK(!menu.may(CoopSkill::Jam) && !menu.may(CoopSkill::RadioOff) && !menu.may(CoopSkill::Recruit) && !menu.may(CoopSkill::Hide) &&
		!menu.may(CoopSkill::FillCanteens) && menu.artillery.empty(), "and nothing the merc cannot do");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	CHECK(LookAtDedicatedCoopSkills(view, Look(here)).outcome == CoopBookOutcome::NotNow, "not in the enemy's turn");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 1);
	CHECK(LookAtDedicatedCoopSkills(view, Look(here)).outcome == CoopBookOutcome::NotNow, "nor while a shot is under way");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gTacticalStatus.fAutoBandageMode = TRUE;
	CHECK(LookAtDedicatedCoopSkills(view, Look(here)).outcome == CoopBookOutcome::NotNow, "nor while stock leads the whole team in first aid");
	gTacticalStatus.fAutoBandageMode = FALSE;
	ivan.assignment().current() = DOCTOR;
	CHECK(LookAtDedicatedCoopSkills(view, Look(here)).outcome == CoopBookOutcome::Refused, "somebody at another work takes no orders here");
	ivan.assignment().current() = FIRST_SQUAD;
	view.mercs = {ivanId, robotId};
	robot.status().flags() |= SOLDIER_ROBOT;
	CHECK(LookAtDedicatedCoopSkills(view, Look({robotId, Middle(), 0})).outcome == CoopBookOutcome::Refused,
		"nor does the robot without somebody at its remote control");
	view.mercs = {ivanId};

	// A radio operator, with militia who have mortars in the sector south of here.
	ivan.statistics().skillTrait(0) = RADIO_OPERATOR_NT;
	Put(ivan.inventory()[BIGPOCK1POS], RadioItem);
	gSkillTraitValues.fROAllowArtillery = TRUE;
	gSkillTraitValues.usVOMortarCountDivisor = 4;
	gSkillTraitValues.usVOMortarShellDivisor = 1;
	gSkillTraitValues.usVOMortarPointsAdmin = 10;
	SectorInfo[SECTOR(9, 10)].ubNumberOfCivsAtLevel[0] = 8;
	answer = LookAtDedicatedCoopSkills(view, Look(here));
	pages.write(view);
	CHECK(answer.detail == 2 && ReadCoopSkillMenu(pages.pages[CoopSkillPage::Menu], menu) && menu.number == 2 && menu.may(CoopSkillList::Radio) &&
		menu.may(CoopSkill::Jam) && menu.may(CoopSkill::Listen) && !menu.may(CoopSkill::RadioOff), "with a radio the merc may use it");
	CHECK(menu.may(CoopSkill::Artillery) && menu.artillery.size() == 4 && menu.reinforcements.size() == 4, "the four sectors around are listed");
	bool guns = !menu.artillery.empty();
	for (const CoopSkillArtillery& row : menu.artillery) guns = guns && row.militia == (row.x == 9 && row.y == 10) && !row.mercs;
	CHECK(guns, "only the militia who are there can fire");
	CoopSkillUse use;
	use.look = here;
	use.skill = CoopSkill::Artillery;
	use.x = 9; use.y = 8; use.number = 1;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "no shells from an empty sector");
	use.y = 11;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "nor from one that is not beside this one");
	use.skill = CoopSkill::Reinforcements; use.y = 10; use.number = 9;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "nine cannot come where eight are");
	use = {}; use.look = here; use.skill = CoopSkill::Recruit; use.number = 1;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "nobody stands there to be won over");
	use = {}; use.look = here; use.skill = CoopSkill::Hide;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "no hiding here");
	DedicatedCoopHiding hiding;
	CHECK(!TakeDedicatedCoopHiding(hiding), "and nothing for the frame loop to do");
	{
		// Alone among the enemies, dressed as somebody of the town, and nobody has noticed.
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
		SetJa2TacticalWorldSector(9, 9, 0);
		SectorInfo[SECTOR(9, 9)].ubNumTroops = 5;
		fox.deployment().sectorY() = robot.deployment().sectorY() = 8;
		ivan.featureFlags().primaryFlags() |= SOLDIER_COVERT_CIV;
		const auto answered = UseDedicatedCoopSkill(view, Use(use));
		CHECK(answered.outcome == CoopBookOutcome::Applied && ivan.assignment().current() == FIRST_SQUAD,
			"a merc may go into hiding, and does so when the frame loop says");
		const auto again = UseDedicatedCoopSkill(view, Use(use));
		CHECK(DedicatedCoopHidingAccepted() && again.outcome == CoopBookOutcome::NotNow && !again.text.empty(), "once is enough");
		CHECK(TakeDedicatedCoopHiding(hiding) && hiding.merc == ivanId && hiding.skill == CoopSkill::Hide &&
			!TakeDedicatedCoopHiding(hiding) && !DedicatedCoopHidingAccepted(), "the frame loop takes the order once");
		CHECK(DedicatedCoopMayHide(hiding), "nothing changed since");
		gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition = TRUE;
		CHECK(!DedicatedCoopMayHide(hiding) && UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused,
			"nobody vanishes before the eyes of enemies who look for them");
		gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition = FALSE;
		fox.deployment().sectorY() = 9;
		CHECK(!DedicatedCoopMayHide(hiding), "nor beside somebody else of the team");
		fox.deployment().sectorY() = 8;
		use.skill = CoopSkill::GatherIntel;
		view.securedSector = 1;
		CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::NotNow, "nor in a sector the players hold");
		view.securedSector = 0;
		CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Applied && DedicatedCoopHidingAccepted(), "asking around as well");
		DropDedicatedCoopHiding();
		CHECK(!TakeDedicatedCoopHiding(hiding), "a sector that is gone takes the order with it");
		SectorInfo[SECTOR(9, 9)].ubNumTroops = 0;
		CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "no enemies, no hiding");
		ivan.featureFlags().primaryFlags() &= ~SOLDIER_COVERT_CIV;
		fox.deployment().sectorY() = robot.deployment().sectorY() = 9;
		SetJa2TacticalWorldSector(0, 0, -1);
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	}
	use = {}; use.look = here; use.skill = CoopSkill::RadioOff;
	ivan.featureFlags().primaryFlags() |= SOLDIER_RADIO_OPERATOR_JAMMING;
	use.look.merc = foxId;
	CHECK(UseDedicatedCoopSkill(view, Use(use)).outcome == CoopBookOutcome::Refused, "the other player's merc is not this player's to use");
	use.look.merc = ivanId;
	answer = UseDedicatedCoopSkill(view, Use(use));
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.text.empty() && answer.detail == 0 &&
		!(ivan.featureFlags().primaryFlags() & SOLDIER_RADIO_OPERATOR_JAMMING), "a skill that may be used runs stock's own function");
	ivan.featureFlags().primaryFlags() |= SOLDIER_RADIO_OPERATOR_JAMMING;
	use.skill = CoopSkill::Jam;
	answer = UseDedicatedCoopSkill(view, Use(use));
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail == CoopSkillSaidIt && answer.text.empty(),
		"what stock writes in the message lines is not said twice");
	ivan.featureFlags().primaryFlags() &= ~SOLDIER_RADIO_OPERATOR_JAMMING;

	// A display belongs to one player and to one of their mercs.
	const auto show = [&](const CoopDisplayOrder& shown) {
		CoopBookWriter writer;
		WriteCoopDisplayOrder(writer, shown);
		return ShowDedicatedCoopDisplay(view, Written(CoopSkillOrder::Display, writer)).outcome;
	};
	CoopDisplayPage tiles;
	CHECK(show({CoopDisplay::Network, foxId}) == CoopBookOutcome::Refused, "not through the other player's eyes");
	CHECK(show({CoopDisplay::Network, ivanId}) == CoopBookOutcome::Applied, "the traps the team knows");
	pages.write(view);
	CHECK(ReadCoopDisplayPage(pages.pages[CoopSkillPage::Display], tiles) && tiles.shown.display == CoopDisplay::Network && tiles.tiles.empty(),
		"an empty sector shows none");
	CHECK(show({}) == CoopBookOutcome::Applied, "off");
	pages.write(view);
	CHECK(pages.pages[CoopSkillPage::Display].empty(), "and the page is gone");

	// The chance to hit: as far as the gun reaches in the direction the merc looks, in
	// stock's colours. A merc who cannot shoot at all has the same least chance everywhere.
	Put(ivan.inventory()[HANDPOS], RobotGun);
	Weapon[RobotGun].usRange = 5 * CELL_X_SIZE;
	ivan.statistics().marksmanship() = 0;
	ivan.targeting().level() = 1;
	ivan.attackSelection().selectWeapon(SECONDHANDPOS, PartItem);
	gGameExternalOptions.fUseNCTH = FALSE;
	const auto shotAt = [&](INT8 colour) {
		std::vector<CoopDisplayTile> wanted;
		for (INT32 row = -6; row <= 6; ++row)
			for (INT32 column = -6; column <= 6; ++column)
			{
				const INT32 tile = Middle() + row * WORLD_COLS + column;
				if (PythSpacesAway(Middle(), tile) <= 5 && GetDirectionToGridNoFromGridNo(Middle(), tile) == SOUTH)
					wanted.push_back({tile, OverlayColour(colour), false});
			}
		return wanted;
	};
	// The server works them out in slices of a few milliseconds.
	const auto shown = [&](const CoopDisplayOrder& order, const std::vector<CoopDisplayTile>& wanted) {
		if (show(order) != CoopBookOutcome::Applied) return false;
		for (int frame = 0; frame < 5000; ++frame)
		{
			pages.write(view);
			if (ReadCoopDisplayPage(pages.pages[CoopSkillPage::Display], tiles) && tiles.shown.display == CoopDisplay::Shots &&
				tiles.shown.aim == order.aim && tiles.tiles == wanted) return true;
		}
		return false;
	};
	gGameExternalOptions.ubMinimumCTH = 60;
	CHECK(shotAt(MED_COVER).size() > 5 && shown({CoopDisplay::Shots, ivanId, 2}, shotAt(MED_COVER)),
		"three shots in five, only ahead of the merc and no farther than the gun reaches");
	gGameExternalOptions.ubMinimumCTH = 10;
	CHECK(shown({CoopDisplay::Shots, ivanId, 3}, shotAt(NO_COVER)), "one in ten has another colour");
	CHECK(ivan.targeting().level() == 1 && ivan.attackSelection().weapon() == PartItem && ivan.attackSelection().hand() == SECONDHANDPOS,
		"looking changes nothing of the merc's own shot");
	gGameExternalOptions.ubMinimumCTH = 0;
	CHECK(shown({CoopDisplay::Shots, ivanId, 0}, {}), "a shot that cannot hit has none");
	gGameExternalOptions.ubMinimumCTH = 60;
	CHECK(shown({CoopDisplay::Shots, ivanId, 1}, shotAt(MED_COVER)), "the colours are back");
	ivan.inventory()[HANDPOS].initialize();
	CHECK(shown({CoopDisplay::Shots, ivanId, 0}, {}), "nor has one with empty hands");
	ivan.targeting().level() = 0;
	ivan.attackSelection().selectWeapon(HANDPOS, NOTHING);
	// Somebody the team does not see must not be found by a colour that is not like the
	// others around it.
	{
		const INT32 before = Middle() + WORLD_COLS, there = before + WORLD_COLS, behind = there + WORLD_COLS;
		STRUCTURE body{}, legs{};
		body.fFlags = legs.fFlags = STRUCTURE_PERSON;
		body.usStructureID = legs.usStructureID = fox.identity().id();
		gpWorldLevelData[there].pStructureHead = &body;
		gpWorldLevelData[behind].pStructureHead = &legs;
		CHECK(WhoIsThere2(there, 0) == fox.identity().id() && ShotTileToAsk(&ivan, there, FALSE) == there, "a teammate is no secret");
		fox.roster().team() = ENEMY_TEAM;
		CHECK(ShotTileToAsk(&ivan, there, FALSE) == before && ShotTileToAsk(&ivan, behind, FALSE) == before,
			"over an enemy nobody sees stands the chance before them");
		CHECK(ShotTileToAsk(&ivan, there, TRUE) == there && ShotTileToAsk(&ivan, behind + WORLD_COLS, FALSE) == behind + WORLD_COLS,
			"not on the roof above, nor beyond");
		ivan.awareness().opponentKnowledge()[fox.identity().id()] = SEEN_CURRENTLY;
		CHECK(ShotTileToAsk(&ivan, there, FALSE) == there, "over one the merc sees their own");
		ivan.awareness().opponentKnowledge()[fox.identity().id()] = NOT_HEARD_OR_SEEN;
		fox.roster().team() = OUR_TEAM;
		gpWorldLevelData[there].pStructureHead = gpWorldLevelData[behind].pStructureHead = nullptr;
	}
	CHECK(show({}) == CoopBookOutcome::Applied, "off again");
	pages.write(view);

	// Stock's danger view is green where nobody can stand, its view of the merc leaves it out.
	std::vector<OVERLAY_TILE> cover{{1, FALSE, INVALID_COVER}, {Middle() + 1, FALSE, INVALID_COVER}};
	CHECK(CalculateCoverOfTiles(&ivan, COVER_DRAW_ENEMY_VIEW, cover, 0, &GoOn) == 2 && cover[0].bOverlayType == MAX_COVER &&
		cover[1].bOverlayType == MAX_COVER, "no enemy, no danger, off the visible map as well");
	cover.resize(1);
	CHECK(CalculateCoverOfTiles(&ivan, COVER_DRAW_MERC_VIEW, cover, 0, &GoOn) == 1 && cover[0].bOverlayType == INVALID_COVER,
		"the merc's own view says nothing about it");
	// The colours on the client's map, and how it knows that they are gone.
	PutOverlayTile(Middle() + 1, 2, FALSE);
	CHECK(OverlayTileLies(Middle() + 1, 2, FALSE) && !OverlayTileLies(Middle() + 1, 3, FALSE) && !OverlayTileLies(Middle() + 1, 2, TRUE) &&
		!OverlayTileLies(Middle() + 2, 2, FALSE) && !OverlayTileLies(NOWHERE, 2, FALSE), "a coloured tile lies where it was put");
	TakeOverlayTile(Middle() + 1, 2, FALSE);
	CHECK(!OverlayTileLies(Middle() + 1, 2, FALSE), "and nowhere after it was taken away");

	// The plan is the sector's; only one's own merc writes on it.
	const auto plan = [&](const CoopPlanOrder& planned) {
		CoopBookWriter writer;
		WriteCoopPlanOrder(writer, planned);
		return PlanDedicatedCoopFortification(view, Written(CoopSkillOrder::Plan, writer)).outcome;
	};
	CHECK(plan({foxId, Middle(), 0, true, 1, 1}) == CoopBookOutcome::Refused, "no plan by the other player's merc");
	CHECK(plan({ivanId, Middle(), 0, true, STRUCTURE_CONSTRUCT_MAX, 1}) == CoopBookOutcome::Invalid, "no structure beyond the table");
	{
		CoopBookWriter writer;
		WriteCoopPlanOrder(writer, {ivanId, Middle(), 0, false, 0, 0});
		answer = PlanDedicatedCoopFortification(view, Written(CoopSkillOrder::Plan, writer));
		CHECK(answer.outcome == CoopBookOutcome::Refused && (!answer.text.empty() || answer.detail == CoopSkillSaidIt),
			"a tile without a plan is said to have none");
	}

	// The robot takes what the player saw, from somebody who stands beside it.
	const auto given = [&](const CoopRobotOrder& gift) {
		CoopBookWriter writer;
		WriteCoopRobotOrder(writer, gift);
		return EquipDedicatedCoopRobot(view, Written(CoopSkillOrder::Robot, writer));
	};
	const auto give = [&](const CoopRobotOrder& gift) { return given(gift).outcome; };
	gGameExternalOptions.fRobotUpgradeable = TRUE;
	Put(ivan.inventory()[BIGPOCK2POS], PartItem);
	CHECK(give({ivanId, foxId, BIGPOCK2POS, PartItem}) == CoopBookOutcome::Refused, "a merc is no robot");
	CHECK(give({ivanId, robotId, BIGPOCK2POS, RadioItem}) == CoopBookOutcome::Stale, "another item lies there now");
	CHECK(give({ivanId, robotId, BIGPOCK2POS, PartItem}) == CoopBookOutcome::Refused, "thirty tiles are too far");
	robot.position().gridNo() = Middle() + 1;
	CHECK(give({ivanId, robotId, BIGPOCK2POS, PartItem}) == CoopBookOutcome::Refused, "what does nothing for the robot stays with the merc");
	CHECK(given({ivanId, robotId, BIGPOCK2POS, PartItem}).detail == CoopSkillRobotNeedsAmmunition,
		"the player hears which ammunition the robot takes");
	CHECK(ivan.inventory()[BIGPOCK2POS].exists() && ivan.inventory()[BIGPOCK2POS].usItem == PartItem && ivan.actionPoints().current() == 60,
		"nothing was lost and nothing paid");
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	const CoopRobotOrder part{ivanId, robotId, BIGPOCK1POS, RadioItem};
	ivan.actionPoints().current() = 2;
	answer = given(part);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail != CoopSkillRobotNeedsAmmunition &&
		(!answer.text.empty() || answer.detail == CoopSkillSaidIt), "stock's word about too few points reaches the player");
	ivan.actionPoints().current() = 60;
	robot.actionPoints().current() = 2;
	answer = given(part);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail != CoopSkillRobotNeedsAmmunition &&
		(!answer.text.empty() || answer.detail == CoopSkillSaidIt) && Held(ivan, RadioItem) == 1 && ivan.actionPoints().current() == 60,
		"the robot pays as well");
	robot.actionPoints().current() = 60;
	CHECK(give(part) == CoopBookOutcome::Applied, "a radio set is a part for it");
	CHECK(robot.inventory()[ROBOT_UTILITY_SLOT].exists() && robot.inventory()[ROBOT_UTILITY_SLOT].usItem == RadioItem &&
		Held(ivan, RadioItem) == 0, "it is in the place it is made for and nowhere else");
	CHECK(ivan.actionPoints().current() == 58 && robot.actionPoints().current() == 58, "two points of both, as on stock's panel");
	Put(ivan.inventory()[BIGPOCK1POS], RadioItem);
	CHECK(give({ivanId, robotId, BIGPOCK1POS, RadioItem}) == CoopBookOutcome::Refused && Held(ivan, RadioItem) == 1, "no second one on top of it");
	gGameOptions.ubInventorySystem = INVENTORY_OLD;

	// A magazine is loaded with an order of its own (ReloadRobot): here nothing takes it, so
	// no click can load it twice.
	Put(robot.inventory()[HANDPOS], RobotGun);
	Put(ivan.inventory()[BIGPOCK3POS], Clip);
	CHECK(give({ivanId, robotId, BIGPOCK3POS, Clip}) == CoopBookOutcome::Refused && Held(ivan, Clip) == 1 &&
		!ivan.pendingItem().hasObject() && !ivan.pendingAction().active(), "ammunition is not built in and stays in its pocket");

	// Another sector: what was open belongs to the old one, and the numbers go on.
	view.worldGeneration = 2;
	pages.write(view);
	CHECK(pages.pages[CoopSkillPage::Menu].empty(), "the old menu is gone");
	CHECK(LookAtDedicatedCoopSkills(view, Look(here)).detail == 3, "the next one has the next number");

	ReleaseWorldTileMap();
	if (failures) return 1;
	std::puts("native coop skills tests passed");
	return 0;
}
