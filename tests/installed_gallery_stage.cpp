// The picture gallery's stage: the fixed, documented state of each scene, set in the program that owns the
// world. That is the ordinary single-player game or the co-op server's test host, and the code is the same,
// so both sides show the same mercs with the same things on the same tiles. See installed_gallery.h.
#include "installed_gallery.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

#include "types.h"
#include "Animation Control.h"
#include "Assignments.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "Dialogue Control.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "Keys.h"
#include "LaptopSave.h"
#include "Overhead.h"
#include "Points.h"
#include "Queen Command.h"
#include "Render Fun.h"
#include "SoldierRepository.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Strategic Movement.h"
#include "TacticalActor.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorTurnBudget.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "gameloop.h"
#include "laptop.h"
#include "opplist.h"
#include "screenids.h"
#include "soldier tile.h"
#include "strategic.h"
#include "strategicmap.h"
#include "structure.h"
#include "worlddef.h"
#include "worldman.h"

extern BOOLEAN gfProgramIsRunning;

namespace InstalledGallery
{
namespace
{
constexpr int Lane = 9;			// tiles between the squad and the enemy in sight
constexpr int Room = 3;			// open tiles around the squad on every side

INT32 site = NOWHERE;			// the squad's tile
int laneX = 1, laneY = 0;		// where the enemy comes into sight from there

template <class Visit> void EachOf(int team, Visit visit)
{
	for (SoldierID id = gTacticalStatus.Team[team].bFirstID; id <= gTacticalStatus.Team[team].bLastID; ++id)
		if (auto* const actor = GetJa2SoldierRepository().resolve(id); actor && actor->roster().active() &&
			actor->vitals().health() > 0 && !(actor->status().flags() & (SOLDIER_DEAD | SOLDIER_VEHICLE)))
			visit(*actor);
}

std::vector<TacticalActor*> Here(int team)
{
	std::vector<TacticalActor*> people;
	EachOf(team, [&](TacticalActor& actor) {
		if (actor.roster().inSector() && actor.vitals().health() >= OKLIFE) people.push_back(&actor);
	});
	return people;
}

std::string Number(long long value) { return std::to_string(value); }

std::string Name(TacticalActor& actor)
{
	const auto id = GetJa2TacticalEntityId(actor);
	return "[" + Number(id.slot) + "," + Number(id.incarnation) + "]";
}

INT32 Beside(INT32 grid, int columns, int rows)
{
	const int column = grid % WORLD_COLS + columns, row = grid / WORLD_COLS + rows;
	return column < 0 || row < 0 || column >= WORLD_COLS || row >= WORLD_ROWS ? NOWHERE : row * WORLD_COLS + column;
}

// Ground under the open sky that anybody can stand on, whoever stands there now.
bool Open(TacticalActor& merc, INT32 grid)
{
	UINT16 room = 0;
	return !TileIsOutOfBounds(grid) && GridNoOnVisibleWorldTile(grid) && !InARoom(grid, &room) &&
		!TERRAIN_IS_WATER(GetTerrainType(grid)) && NewOKDestination(&merc, grid, FALSE, 0);
}

// The tiles around `middle`, ring by ring, always in the same order.
template <class Accept> INT32 Nearest(INT32 middle, int furthest, Accept accept)
{
	for (int ring = 0; ring <= furthest; ++ring)
		for (int rows = -ring; rows <= ring; ++rows)
			for (int columns = -ring; columns <= ring; ++columns)
			{
				if ((std::max)(std::abs(rows), std::abs(columns)) != ring) continue;
				if (const INT32 grid = Beside(middle, columns, rows); !TileIsOutOfBounds(grid) && accept(grid)) return grid;
			}
	return NOWHERE;
}

// The open place nearest the map's middle with a free line of sight to one side. The map alone decides, so
// the game and the server find the same one.
bool FindSite(TacticalActor& merc)
{
	constexpr std::array<std::array<int, 2>, 4> sides{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
	const INT32 found = Nearest((WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2, WORLD_COLS / 2 - 12, [&](INT32 grid) {
		if (!Open(merc, grid)) return false;
		for (int rows = -Room; rows <= Room; ++rows)
			for (int columns = -Room; columns <= Room; ++columns)
				if (!Open(merc, Beside(grid, columns, rows))) return false;
		for (const auto& side : sides)
		{
			bool free = true;
			for (int step = Room; step <= Lane + 1 && free; ++step)
				free = Open(merc, Beside(grid, side[0] * step, side[1] * step));
			if (free) { laneX = side[0]; laneY = side[1]; return true; }
		}
		return false;
	});
	site = found;
	return found != NOWHERE;
}

void Face(TacticalActor& actor, INT32 grid)
{
	const UINT8 facing = GetDirectionFromGridNo(grid, &actor);
	(void)TacticalActorOrientation::setDirection(actor, facing);
	(void)TacticalActorOrientation::setDesiredDirection(actor, facing);
}

bool Give(TacticalActor& merc, UINT16 item)
{
	OBJECTTYPE object;
	return CreateItem(item, 100, &object) && AutoPlaceObject(&merc, &object, FALSE);
}

int SlotOf(TacticalActor& merc, UINT16 item)
{
	for (int slot = 0; slot < static_cast<int>(merc.inventory().size()); ++slot)
		if (merc.inventory()[slot].exists() && merc.inventory()[slot].usItem == item) return slot;
	return -1;
}

// The same gun and the same things for each; what holds the pockets stays as it was hired.
void Dress(TacticalActor& merc, bool first)
{
	for (int slot = 0; slot < static_cast<int>(merc.inventory().size()); ++slot)
		if (!UsingNewInventorySystem() || slot < VESTPOCKPOS || slot > KNIFEPOCKPOS) DeleteObj(&merc.inventory()[slot]);
	OBJECTTYPE gun;
	if (CreateItem(first ? FNFAL : GLOCK_17, 100, &gun))
	{
		gun[0]->data.gun.ubGunShotsLeft = GetMagSize(&gun);
		merc.inventory()[HANDPOS] = gun;
	}
	if (OBJECTTYPE helmet; CreateItem(STEEL_HELMET, 100, &helmet)) merc.inventory()[HELMETPOS] = helmet;
	if (OBJECTTYPE vest; CreateItem(FLAK_JACKET, 100, &vest)) merc.inventory()[VESTPOS] = vest;
	(void)Give(merc, FIRSTAIDKIT);
	if (!first) return;
	(void)Give(merc, MEDICKIT);
	(void)Give(merc, HAND_GRENADE);
	(void)Give(merc, COMBAT_KNIFE);
}

void Rest(TacticalActor& actor)
{
	actor.vitals().health() = actor.vitals().maximumHealth();
	actor.vitals().bleeding() = 0;
	actor.vitals().breath() = actor.vitals().maximumBreath();
	actor.vitals().breathReduction() = 0;
}

// An enemy who stays where they are and has nothing to shoot with.
void Tame(TacticalActor& enemy)
{
	for (int slot = 0; slot < static_cast<int>(enemy.inventory().size()); ++slot)
	{
		auto& object = enemy.inventory()[slot];
		if (!object.exists()) continue;
		if (slot == HANDPOS && (Item[object.usItem].usItemClass & IC_GUN)) object[0]->data.gun.ubGunShotsLeft = 0;
		else if (slot != HELMETPOS && slot != VESTPOS && slot != LEGPOS) DeleteObj(&object);
	}
	enemy.aiBehavior().orders() = STATIONARY;
	enemy.aiBehavior().alertStatus() = STATUS_GREEN;
}

const char* NotNow()
{
	return !IsJa2TacticalWorldLoaded() ? "no sector is loaded" : GetCurrentScreen() != GAME_SCREEN ? "not in the sector" :
		GetJa2PendingTacticalCombatActions() != 0 ? "somebody still acts" :
		IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() != OUR_TEAM ? "not the players' turn" : nullptr;
}

void People(std::uint64_t request)
{
	std::string body = ",\"screen\":" + Number(GetCurrentScreen()) + ",\"loaded\":" + (IsJa2TacticalWorldLoaded() ? "true" : "false") +
		",\"sector\":[" + Number(gWorldSectorX) + "," + Number(gWorldSectorY) + "," + Number(gbWorldSectorZ) + "]" +
		",\"turn_based\":" + (IsJa2TacticalWorldLoaded() && IsJa2TacticalTurnBasedCombat() ? "true" : "false") +
		",\"team\":" + Number(GetJa2TacticalCurrentTeam()) + ",\"pending\":" + Number(GetJa2PendingTacticalCombatActions()) +
		",\"talking\":" + (DialogueActive() || !DialogueQueueIsEmpty() ? "true" : "false") + ",\"minute\":" + Number(GetWorldTotalMin()) + ",\"people\":[";
	bool any = false;
	for (int team = 0; team < MAXTEAMS; ++team)
		EachOf(team, [&](TacticalActor& actor) {
			const auto id = GetJa2TacticalEntityId(actor);
			body += std::string(any ? "," : "") + "{\"slot\":" + Number(id.slot) + ",\"inc\":" + Number(id.incarnation) + ",\"team\":" + Number(team) +
				",\"profile\":" + Number(actor.identity().profile()) + ",\"here\":" + (actor.roster().inSector() ? "true" : "false") +
				",\"grid\":" + Number(actor.position().gridNo()) + ",\"life\":" + Number(actor.vitals().health()) +
				",\"points\":" + Number(actor.actionPoints().current()) +
				",\"sector\":[" + Number(actor.deployment().sectorX()) + "," + Number(actor.deployment().sectorY()) + "]}";
			any = true;
		});
	Answer(request, "people", body + "]");
}

void Starters(std::uint64_t request)
{
	// The four whom the co-op server hires for --campaign-start=starters, by its own rule.
	const auto prepared = PrepareDedicatedCoopStarterMission();
	if (!prepared) { Refuse(request, "the starters cannot be hired: error " + Number(static_cast<int>(prepared.error))); return; }
	std::string profiles;
	for (const auto profile : prepared.profiles) profiles += (profiles.empty() ? "" : ",") + Number(profile);
	Answer(request, "stage", ",\"profiles\":[" + profiles + "]");
}

void Squad(std::uint64_t request)
{
	auto mercs = Here(OUR_TEAM);
	if (mercs.empty()) { Refuse(request, "no mercs in the sector"); return; }
	if (!FindSite(*mercs[0])) { Refuse(request, "no open place on this map"); return; }
	// Everybody hostile goes to the corner furthest from the squad.
	INT32 corner = NOWHERE; int furthest = -1;
	for (const int row : {24, WORLD_ROWS - 24})
		for (const int column : {24, WORLD_COLS - 24})
			if (const INT32 grid = row * WORLD_COLS + column; PythSpacesAway(site, grid) > furthest) { furthest = PythSpacesAway(site, grid); corner = grid; }
	int moved = 0;
	for (auto* const enemy : Here(ENEMY_TEAM))
	{
		Tame(*enemy);
		if (enemy->position().level() != 0) continue;
		const INT32 grid = Nearest(corner, 60, [&](INT32 tile) { return GridNoOnVisibleWorldTile(tile) && NewOKDestination(enemy, tile, TRUE, 0); });
		moved += grid != NOWHERE && TeleportSoldier(enemy, grid, TRUE);
	}
	constexpr std::array<std::array<int, 2>, 6> places{{{0, 0}, {2, 0}, {0, 2}, {2, 2}, {-2, 0}, {0, -2}}};
	std::string names;
	const INT32 ahead = Beside(site, laneX * Lane, laneY * Lane);
	for (std::size_t index = 0; index < mercs.size() && index < places.size(); ++index)
	{
		auto& merc = *mercs[index];
		const INT32 grid = Beside(site, places[index][0], places[index][1]);
		if (merc.position().gridNo() != grid && !TeleportSoldier(&merc, grid, TRUE)) { Refuse(request, "a merc cannot be put on the open place"); return; }
		Dress(merc, index == 0);
		Rest(merc);
		Face(merc, ahead);
		names += (names.empty() ? "" : ",") + Name(merc);
	}
	// The new inventory may have no pocket for the big kit; the first aid kit has one with any of them.
	int kit = SlotOf(*mercs[0], MEDICKIT);
	if (kit < 0) kit = SlotOf(*mercs[0], FIRSTAIDKIT);
	Answer(request, "stage", ",\"site\":" + Number(site) + ",\"ahead\":" + Number(ahead) + ",\"mercs\":[" + names + "],\"enemies_moved\":" + Number(moved) +
		",\"gun_slot\":" + Number(HANDPOS) + ",\"kit_slot\":" + Number(kit) + ",\"walk\":" +
		Number(Beside(site, laneX * 3, laneY * 3)));
}

void Enemy(std::uint64_t request)
{
	const auto mercs = Here(OUR_TEAM), enemies = Here(ENEMY_TEAM);
	if (site == NOWHERE || mercs.empty() || enemies.empty()) { Refuse(request, "no squad on its place, or no enemy"); return; }
	auto& enemy = *enemies[0];
	const INT32 grid = Beside(site, laneX * Lane, laneY * Lane);
	Tame(enemy);
	if (!TeleportSoldier(&enemy, grid, TRUE)) { Refuse(request, "the enemy cannot be put in sight"); return; }
	Face(enemy, site);
	for (auto* const merc : mercs) { Rest(*merc); Face(*merc, grid); }
	AllTeamsLookForAll(NO_INTERRUPTS);
	if (!IsJa2TacticalCombatActive()) EnterCombatMode(OUR_TEAM);
	Answer(request, "stage", ",\"enemy\":" + Name(enemy) + ",\"grid\":" + Number(grid) + ",\"seen\":" +
		(mercs[0]->awareness().opponentKnowledge()[enemy.identity().id()] == SEEN_CURRENTLY ? "true" : "false"));
}

// What the first merc's shot at the enemy costs, part by part (why two sides name another price).
void Shot(std::uint64_t request)
{
	const auto mercs = Here(OUR_TEAM), enemies = Here(ENEMY_TEAM);
	if (mercs.empty() || enemies.empty()) { Refuse(request, "no squad, or no enemy"); return; }
	auto& merc = *mercs[0];
	const INT32 grid = enemies[0]->position().gridNo();
	std::string costs;
	for (INT16 aim = 0; aim <= 4; ++aim) costs += (aim ? "," : "") + Number(CalcTotalAPsToAttack(&merc, grid, TRUE, aim));
	Answer(request, "stage", ",\"costs\":[" + costs + "],\"shown_aim\":" + Number(merc.aiPlanning().shownAimTime()) +
		",\"levels\":" + Number(AllowedAimingLevels(&merc, grid)) + ",\"scope\":" + Number(merc.attackSelection().scopeMode()) +
		",\"mode\":" + Number(merc.attackSelection().weaponMode()) + ",\"animation\":" + Number(merc.animationPlayback().state()) +
		",\"direction\":" + Number(merc.position().direction()) + ",\"desired\":" + Number(merc.pathing().desiredDirection()) +
		",\"ready\":" + Number(GetAPsToReadyWeapon(&merc, 0)) + ",\"turn\":" + Number(GetAPsToLook(&merc)) +
		",\"grant\":" + Number(TacticalActorTurnBudget::calculateTurnGrant(merc)) + ",\"alternative\":" +
		Number(gGameExternalOptions.ubAllowAlternativeWeaponHolding) + ",\"traits\":" + (gGameOptions.fNewTraitSystem ? "true" : "false") +
		",\"new_chance\":" + (UsingNewCTHSystem() ? "true" : "false"));
}

void Win(std::uint64_t request)
{
	const auto enemies = Here(ENEMY_TEAM);
	if (enemies.empty()) { Refuse(request, "no enemies"); return; }
	for (auto* const merc : Here(OUR_TEAM)) Rest(*merc);
	for (auto* const enemy : enemies) { enemy->vitals().health() = 1; enemy->vitals().bleeding() = 0; }
	const bool ended = CheckForEndOfBattle(FALSE) != FALSE;
	Answer(request, "stage", std::string(",\"ended\":") + (ended ? "true" : "false") + ",\"won\":" + (gTacticalStatus.fLastBattleWon ? "true" : "false") +
		",\"enemies\":" + Number(static_cast<long long>(enemies.size())));
}

void Pile(std::uint64_t request)
{
	const auto mercs = Here(OUR_TEAM);
	const INT32 grid = site == NOWHERE ? NOWHERE : Beside(site, 1, 1);
	if (mercs.empty() || TileIsOutOfBounds(grid)) { Refuse(request, "no squad on its place"); return; }
	int laid = 0;
	for (const UINT16 item : {GLOCK_17, HAND_GRENADE, FIRSTAIDKIT, COMBAT_KNIFE, STEEL_HELMET, CANTEEN})
		if (OBJECTTYPE object; CreateItem(item, 100, &object)) laid += AddItemToPool(grid, &object, VISIBLE, 0, 0, -1) != nullptr;
	if (mercs[0]->position().gridNo() != site) (void)TeleportSoldier(mercs[0], site, TRUE);
	Face(*mercs[0], grid);
	Answer(request, "stage", ",\"grid\":" + Number(grid) + ",\"items\":" + Number(laid));
}

void Door(std::uint64_t request)
{
	const auto mercs = Here(OUR_TEAM);
	if (mercs.empty() || site == NOWHERE) { Refuse(request, "no squad on its place"); return; }
	DOOR* best = nullptr; INT32 stand = NOWHERE; int distance = 1 << 30;
	for (UINT8 index = 0; index < gubNumDoors; ++index)
	{
		DOOR* const door = &DoorTable[index];
		STRUCTURE* const part = FindStructure(door->sGridNo, STRUCTURE_ANYDOOR);
		STRUCTURE* const base = part ? FindBaseStructure(part) : nullptr;
		if (!base || base->sGridNo != door->sGridNo || (base->fFlags & STRUCTURE_OPEN)) continue;
		UINT8 direction = 0;
		const INT32 grid = FindAdjacentGridEx(mercs[0], door->sGridNo, &direction, nullptr, FALSE, TRUE);
		if (TileIsOutOfBounds(grid)) continue;
		if (const int away = PythSpacesAway(site, grid); away < distance) { best = door; stand = grid; distance = away; }
	}
	if (!best) { Refuse(request, "no closed door on this map"); return; }
	// Stock's menu comes up at a locked door; the easiest ordinary lock, no trap.
	UINT8 lock = 0, difficulty = 255;
	for (UINT16 id = 0; id < NUM_LOCKS; ++id)
		if (id != LOCK_UNOPENABLE && LockTable[id].ubLockType == LOCK_REGULAR && LockTable[id].ubPickDifficulty < difficulty)
		{ lock = static_cast<UINT8>(id); difficulty = LockTable[id].ubPickDifficulty; }
	best->fLocked = TRUE;
	best->ubLockID = lock;
	best->ubTrapID = NO_TRAP;
	best->ubTrapLevel = 0;
	if (!TeleportSoldier(mercs[0], stand, TRUE)) { Refuse(request, "the merc cannot be put at the door"); return; }
	Face(*mercs[0], best->sGridNo);
	Answer(request, "stage", ",\"door\":" + Number(best->sGridNo) + ",\"stand\":" + Number(stand) + ",\"merc\":" + Name(*mercs[0]));
}

// Puts the first merc beside somebody with a name: the one asked for, or the first who has something to say.
void Speaker(std::uint64_t request, long long wanted)
{
	const auto mercs = Here(OUR_TEAM);
	TacticalActor* person = nullptr;
	for (int team = CREATURE_TEAM; team < MAXTEAMS; ++team)
		for (auto* const actor : Here(team))
			if (actor->identity().profile() != NO_PROFILE && actor->position().level() == 0 &&
				(wanted > 0 ? actor->identity().profile() == wanted :
					actor->aiBehavior().neutral() && (!person || actor->identity().profile() < person->identity().profile()))) person = actor;
	if (mercs.empty() || !person) { Refuse(request, "nobody with a name here"); return; }
	const INT32 there = person->position().gridNo();
	const INT32 grid = Nearest(there, 3, [&](INT32 tile) { return tile != there && NewOKDestination(mercs[0], tile, TRUE, 0) != FALSE; });
	if (grid == NOWHERE || !TeleportSoldier(mercs[0], grid, TRUE)) { Refuse(request, "no free tile beside them"); return; }
	Face(*mercs[0], there);
	Answer(request, "stage", ",\"person\":" + Name(*person) + ",\"profile\":" + Number(person->identity().profile()) + ",\"grid\":" + Number(there) +
		",\"stand\":" + Number(grid) + ",\"merc\":" + Name(*mercs[0]));
}

// The squad arrives in another sector by stock's own arrival: a garrison there asks for the battle.
void Visit(std::uint64_t request, long long column, long long row, long long garrison)
{
	if (column < 1 || column > 16 || row < 1 || row > 16) { Refuse(request, "no such sector"); return; }
	const INT16 x = static_cast<INT16>(column), y = static_cast<INT16>(row);
	std::vector<TacticalActor*> squad;
	EachOf(OUR_TEAM, [&](TacticalActor& merc) {
		if (merc.assignment().current() < ON_DUTY && !merc.deployment().isBetweenSectors() && merc.deployment().groupId() &&
			(squad.empty() || merc.deployment().groupId() == squad[0]->deployment().groupId())) squad.push_back(&merc);
	});
	if (squad.empty() || GetCurrentScreen() != MAP_SCREEN) { Refuse(request, "no squad on the map"); return; }
	auto& sector = SectorInfo[SECTOR(x, y)];
	sector.ubNumElites = 0; sector.ubNumTanks = 0; sector.ubNumJeeps = 0; sector.ubNumRobots = 0; sector.ubNumAdmins = 0;
	sector.ubNumTroops = static_cast<UINT8>((std::max)(0LL, (std::min)(20LL, garrison)));
	gGameExternalOptions.gfAllowReinforcements = FALSE;
	gGameExternalOptions.fEnableChanceOfEnemyAmbushes = FALSE;	// chance alone makes the same arrival an ambush or a battle
	// A sector left behind on the map screen is still loaded in the single-player game: they leave it first.
	for (auto* const merc : squad)
		if (merc->roster().inSector()) RemoveSoldierFromTacticalSector(merc, TRUE);
	(void)CheckAndHandleUnloadingOfCurrentWorld();
	PlaceGroupInSector(squad[0]->deployment().groupId(), static_cast<INT16>(x > 1 ? x - 1 : x + 1), y, x, y, 0, TRUE);
	Answer(request, "stage", ",\"sector\":[" + Number(x) + "," + Number(y) + "],\"enemies\":" + Number(NumNonPlayerTeamMembersInSector(x, y, ENEMY_TEAM)));
}

// The pages a player knows after the first days, without waiting for the mails that tell of them.
void Sites(std::uint64_t request)
{
	SetBookMark(AIM_BOOKMARK);
	SetBookMark(BOBBYR_BOOKMARK);
	SetBookMark(MERC_BOOKMARK);
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
	Answer(request, "stage");
}
}

bool Stage(std::string_view verb, std::uint64_t request, Words words)
{
	if (verb == "S_PEOPLE") { People(request); return true; }
	if (verb == "S_STARTERS") { Starters(request); return true; }
	if (verb == "S_SITES") { Sites(request); return true; }
	if (verb == "S_VISIT")
	{
		const long long x = words.numberOr(0), y = words.numberOr(0), garrison = words.numberOr(0);
		Visit(request, x, y, garrison);
		return true;
	}
	if (verb == "S_STOP") { Answer(request, "stage"); gfProgramIsRunning = FALSE; return true; }
	if (verb != "S_SQUAD" && verb != "S_ENEMY" && verb != "S_WIN" && verb != "S_PILE" && verb != "S_SHOT" && verb != "S_DOOR" && verb != "S_SPEAKER") return false;
	if (const char* const why = NotNow()) { Refuse(request, why); return true; }
	if (verb == "S_SQUAD") Squad(request);
	else if (verb == "S_SHOT") Shot(request);
	else if (verb == "S_ENEMY") Enemy(request);
	else if (verb == "S_WIN") Win(request);
	else if (verb == "S_PILE") Pile(request);
	else if (verb == "S_DOOR") Door(request);
	else Speaker(request, words.numberOr(0));
	return true;
}

void StageFrame(bool withView)
{
	static bool ready = false, ended = false;
	static std::string waiting;
	if (ended) return;
	if (!ready)
	{
		const int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
		if (flags < 0 || fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) < 0) { ended = true; return; }
		ready = true;
	}
	std::array<char, 1024> bytes;
	const ssize_t count = read(STDIN_FILENO, bytes.data(), bytes.size());
	if (count > 0) waiting.append(bytes.data(), static_cast<std::size_t>(count));
	else if (count == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) ended = true;
	for (auto end = waiting.find('\n'); end != std::string::npos; end = waiting.find('\n'))
	{
		const std::string line = waiting.substr(0, end);
		waiting.erase(0, end + 1);
		Words words{line};
		const auto verb = words.next();
		long long request = 0;
		if (!words.number(request) || request <= 0) { Refuse(0, "a line is VERB request arguments"); continue; }
		if (withView && View(verb, static_cast<std::uint64_t>(request), words)) continue;
		if (!Stage(verb, static_cast<std::uint64_t>(request), words)) Refuse(static_cast<std::uint64_t>(request), "unknown command");
	}
}
}
