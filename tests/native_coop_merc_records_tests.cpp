// The team's records between the campaign and stock's own soldiers on a client: what the
// server reads changes nothing, what the client builds is the same thing again, and it
// stays where it is while the client's soldiers are exchanged. No installed game.
#include "Animation Control.h"
#include "CoopClientMercRecords.h"
#include "CoopItemRecords.h"
#include "DedicatedCoopMercRecords.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "Overhead.h"
#include "Simulation Commands.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Timer Control.h"
#include "Weapons.h"
#include "World Items.h"
#include "connect.h"
#include "tiledef.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <utility>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE;
BOOLEAN gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE;
BOOLEAN gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

namespace
{
using namespace CoopSession;
int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %d: %s\n", __LINE__, message); ++failures; } } while (false)

// The client's book, filled by hand.
std::map<std::pair<unsigned, unsigned>, CoopBookPage> Book;
const CoopBookPage* PageOf(CoopBookChapter chapter, std::uint8_t number)
{
	const auto found = Book.find({static_cast<unsigned>(chapter), number});
	return found == Book.end() || found->second.bytes.empty() ? nullptr : &found->second;
}
void Put(CoopBookChapter chapter, unsigned number, std::vector<std::uint8_t> bytes)
{
	CoopBookPage& page = Book[{static_cast<unsigned>(chapter), number}];
	if (page.bytes == bytes) return;
	page.chapter = chapter;
	page.number = static_cast<std::uint8_t>(number);
	page.bytes = std::move(bytes);
	++page.revision;
}

void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (StackedObjectData& stack : object.objectStack) stack.data.objectStatus = condition;
}

void MakeItemTable()
{
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[SW38].usItemClass = IC_GUN;
	Item[CLIP38_6].usItemClass = IC_AMMO;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[SILENCER].usItemClass = IC_MISC;
	Item[MONEY].usItemClass = IC_MONEY;
	Item[DEFAULT_BPACK].usItemClass = IC_LBEGEAR;
}

// A revolver with something in its second attachment place, and a backpack with that
// revolver and a full stack in it.
void Equip(TacticalActor& merc)
{
	OBJECTTYPE& gun = merc.inventory()[HANDPOS];
	MakeObject(gun, SW38, 1, 77);
	gun[0]->data.gun.ubGunShotsLeft = 5;
	gun[0]->data.gun.usGunAmmoItem = CLIP38_6;
	gun[0]->data.bTemperature = 3.5f;
	gun[0]->attachments.resize(2);
	MakeObject(gun[0]->attachments.back(), SILENCER, 1, 60);

	OBJECTTYPE& pack = merc.inventory()[BPACKPOCKPOS];
	MakeObject(pack, DEFAULT_BPACK, 1, 100);
	LBENODE pockets;
	pockets.uniqueID = 41;
	pockets.lbeClass = 4;
	pockets.lbeIndex = 0;
	pockets.ubID = merc.identity().id();
	pockets.ZipperFlag = TRUE;
	pockets.uiNodeChecksum = 0;
	pockets.inv.resize(12);
	pockets.inv[3] = gun;
	MakeObject(pockets.inv[11], FIRSTAIDKIT, 3, 50);
	LBEArray.push_back(pockets);
	pack[0]->data.lbe.bLBE = -1;
	pack[0]->data.lbe.uniqueID = 41;
}

void Items(TacticalActor& merc)
{
	const OBJECTTYPE& gun = merc.inventory()[HANDPOS];
	const OBJECTTYPE& pack = merc.inventory()[BPACKPOCKPOS];
	const std::size_t nodes = LBEArray.size();
	const CoopItem gunRecord = CaptureCoopItem(gun), packRecord = CaptureCoopItem(pack);
	CHECK(LBEArray.size() == nodes && gun[0]->data.gun.ubGunShotsLeft == 5, "reading an item leaves it alone");
	CHECK(gunRecord.units[0].kind == CoopItemKind::Gun && gunRecord.units[0].rounds == 5 && gunRecord.units[0].attachments.size() == 2 &&
		!gunRecord.units[0].attachments[0].exists() && gunRecord.units[0].attachments[1].item == SILENCER,
		"a gun with its rounds, and the silencer in its own place");
	CHECK(packRecord.units[0].active && packRecord.units[0].pocketCount == 12 && packRecord.units[0].pockets.size() == 2 &&
		packRecord.units[0].pockets[1].place == 11 && packRecord.units[0].pockets[1].item.count() == 3, "a pack with what is in it");

	OBJECTTYPE built;
	CHECK(BuildCoopItem(gunRecord, built, SoldierID{5}) && SameCoopItem(CaptureCoopItem(built), gunRecord) &&
		built[0]->attachments.size() == 2 && built[0]->data.gun.usGunAmmoItem == CLIP38_6, "the same gun on the other side");
	CHECK(BuildCoopItem(packRecord, built, SoldierID{5}) && SameCoopItem(CaptureCoopItem(built), packRecord) &&
		LBEArray.size() == nodes + 1 && LBEArray.back().uniqueID == 42 && LBEArray.back().inv[3].exists(),
		"the same pack, with pockets of its own in stock's list");
	CHECK(BuildCoopItem(packRecord, built, SoldierID{5}) && LBEArray.size() == nodes + 1, "made again it leaves nothing behind");
	ReleaseCoopItem(built);
	CHECK(!built.exists() && LBEArray.size() == nodes && LBEArray.front().uniqueID == 41, "and takes its pockets along when it goes");

	CoopItem unknown = gunRecord;
	unknown.item = DEFAULT_BPACK + 1;
	CHECK(!BuildCoopItem(unknown, built, SoldierID{5}) && !built.exists(), "a thing this installation does not know is nothing");
	unknown = gunRecord;
	unknown.units[0].ammoItem = 60000;
	CHECK(BuildCoopItem(unknown, built, SoldierID{5}) && built[0]->data.gun.usGunAmmoItem == 0, "nor is its ammunition");
	unknown = gunRecord;
	unknown.item = FIRSTAIDKIT;
	CHECK(BuildCoopItem(unknown, built, SoldierID{5}) && built[0]->data.objectStatus == 77, "a kit is never read as a gun");

	OBJECTTYPE trapped;
	MakeObject(trapped, FIRSTAIDKIT, 1, 80);
	trapped[0]->data.bTrap = 6;
	CHECK(CaptureCoopItem(trapped).units[0].trap == 0, "a trap nobody found stays the server's secret");
	trapped.fFlags |= OBJECT_KNOWN_TO_BE_TRAPPED;
	CHECK(CaptureCoopItem(trapped).units[0].trap == 6, "until the merc finds it");
	OBJECTTYPE money;
	MakeObject(money, MONEY, 1, 100);
	money[0]->data.money.uiMoneyAmount = 45000;
	CHECK(BuildCoopItem(CaptureCoopItem(money), built, SoldierID{5}) && built[0]->data.money.uiMoneyAmount == 45000, "money is the amount");
}

// Where the merc stopped on the way to, as stock's CheckForMercContMove finds it.
void WayOn(TacticalActor& merc)
{
	const auto way = [&](bool full = true) { return CaptureCoopMercSheet(merc, full, true).wayOn; };
	const INT32 grid = merc.position().gridNo(), wanted = merc.pathing().finalDestinationGrid();
	const UINT16 animation = merc.animationPlayback().state();
	const auto terrain = merc.position().terrainType();
	// Nobody crouches or climbs in the water, so no map is asked whether they could.
	merc.position().terrainType() = DEEP_WATER;
	merc.animationPlayback().state() = STANDING;
	merc.position().gridNo() = merc.pathing().finalDestinationGrid() = 5000;
	CHECK(way() == -1, "a merc who arrived wants nothing more");
	merc.pathing().finalDestinationGrid() = 5003;
	CHECK(way() == 5003 && way(false) == -1, "one who stopped on the way does, and only the own player hears of it");
	merc.movement().setContinuedPath(5007);
	CHECK(way() == 5007, "stock's kept way comes first");
	merc.movement().clearContinuedPath();
	merc.animationPlayback().state() = WALKING;
	CHECK(way() == -1, "who walks needs no word");
	merc.animationPlayback().state() = STANDING;
	const INT8 life = merc.vitals().health();
	merc.vitals().health() = OKLIFE - 1;
	CHECK(way() == -1, "nor does the unconscious");
	merc.vitals().health() = life;
	const INT8 breath = merc.vitals().breath();
	merc.collapseState().tactical() = TRUE;
	merc.vitals().breath() = OKBREATH - 1;
	CHECK(way() == -1, "nor who lies there out of breath");
	merc.vitals().breath() = OKBREATH;
	CHECK(way() == 5003, "until they have it back");
	merc.collapseState().tactical() = FALSE;
	merc.vitals().breath() = breath;
	SetJa2TacticalCombatMode(false);
	CHECK(way() == -1, "and without a fight nobody runs out of points");
	SetJa2TacticalCombatMode(true);
	merc.position().gridNo() = grid;
	merc.position().terrainType() = terrain;
	merc.pathing().finalDestinationGrid() = wanted;
	merc.animationPlayback().state() = animation;
}

void Publish(TacticalActor& merc, bool full, unsigned place)
{
	Put(CoopBookChapter::MercSheets, place, WriteCoopMercSheet(CaptureCoopMercSheet(merc, full, true)));
	auto pages = WriteCoopMercItems(CaptureCoopMercItems(merc, full), BIGPOCK1POS);
	for (unsigned part = 0; part < pages.size(); ++part)
		Put(CoopBookChapter::MercItems, place * CoopItemPagesPerMerc + part, std::move(pages[part]));
}

// As the client's proxies are: a soldier with the same identity and nothing on them.
void Exchange(TacticalActor& soldier, TacticalEntityId id)
{
	soldier.initialize();
	soldier.identity().id() = SoldierID{id.slot};
	soldier.identity().incarnation() = id.incarnation;
	soldier.identity().profile() = 12;
	soldier.roster().active() = soldier.roster().inSector() = TRUE;
	soldier.roster().team() = OUR_TEAM;
	soldier.vitals().health() = 60;
	soldier.vitals().maximumHealth() = 80;
	soldier.position().gridNo() = NOWHERE;
}
}

int main()
{
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() &&
		game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	gGameOptions.ubAttachmentSystem = ATTACHMENT_NEW;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
	MakeItemTable();

	TacticalActor& merc = *repository.resolve(0);
	Exchange(merc, {0, 101});
	CHECK(AdoptJa2TacticalEntity(merc), "a merc of the campaign");
	const TacticalEntityId id = GetJa2TacticalEntityId(merc);
	merc.statistics().strength() = 71;
	merc.statistics().skillTrait(1) = 4;
	merc.morale().morale() = 66;
	merc.vitals().bleeding() = 7;
	merc.statProgress().changedAt(SoldierStatProgressComponent::Stat::Strength) = 5000;
	merc.camouflage().jungleApplied() = 33;
	merc.drugState().alcoholLevel() = 0.5f;
	merc.condition().foodLevel() = -100;
	gMercProfiles[12].sStrengthGain = 19;
	Equip(merc);
	Items(merc);
	WayOn(merc);

	// Reading the merc for a page is only reading.
	const std::vector<std::uint8_t> before = WriteCoopMercSheet(CaptureCoopMercSheet(merc, true, true));
	const CoopItem packBefore = CaptureCoopItem(merc.inventory()[BPACKPOCKPOS]);
	const std::size_t nodes = LBEArray.size();
	CHECK(WriteCoopMercSheet(CaptureCoopMercSheet(merc, true, true)) == before && LBEArray.size() == nodes &&
		SameCoopItem(CaptureCoopItem(merc.inventory()[BPACKPOCKPOS]), packBefore) && game.commands().empty(), "a page changes nothing");
	const CoopMercItems others = CaptureCoopMercItems(merc, false);
	CHECK(!others.full && others.slots.size() == 1 && others.slots[0].place == HANDPOS, "of a team mate's merc only the hands are told");
	CHECK(!CaptureCoopMercSheet(merc, false, true).stats[CoopMercSheet::Strength], "and no stats");

	Publish(merc, true, 0);
	const CoopMercItems carried = CaptureCoopMercItems(merc, true);

	// The client, in the same process: its soldier stands in another slot.
	for (OBJECTTYPE* const own : {&merc.inventory()[HANDPOS], &merc.inventory()[BPACKPOCKPOS]}) ReleaseCoopItem(*own);
	CHECK(LBEArray.empty(), "the campaign's own things are gone from here");
	Exchange(merc, id);
	auto records = std::make_unique<CoopClientMercRecords>();
	CHECK(records->take(&PageOf) && records->sheet(id) && records->items(id) && !records->sheet({0, 102}), "the client knows the merc");
	const auto worn = [&] { return CaptureCoopMercItems(merc, true); };
	CHECK(WriteCoopMercItems(worn(), BIGPOCK1POS) == WriteCoopMercItems(carried, BIGPOCK1POS), "stock's soldier carries the same");
	CHECK(merc.statistics().strength() == 71 && merc.statistics().skillTrait(1) == 4 && merc.morale().morale() == 66 &&
		merc.vitals().bleeding() == 7 && merc.camouflage().jungleApplied() == 33 && merc.drugState().alcoholLevel() == 0.5f &&
		merc.condition().foodLevel() == -100 && merc.vitals().health() == 60 && gMercProfiles[12].sStrengthGain == 19,
		"and is the same, while life stays the battle picture's");
	CHECK(!merc.statProgress().changedAt(SoldierStatProgressComponent::Stat::Strength), "an old gain does not shine again");
	CHECK(!records->take(&PageOf), "the same pages once more are no news");

	// The proxies are exchanged with every picture of the battle.
	const OBJECTTYPE* const gun = &merc.inventory()[HANDPOS];
	merc.renderBindings().faceIndex() = -1;
	merc.uiPresentation().portraitFlashFrame() = 3;
	records->undress();
	CHECK(!merc.inventory()[HANDPOS].exists(), "nothing is left on the old soldier");
	Exchange(merc, id);
	records->dress();
	CHECK(&merc.inventory()[HANDPOS] == gun && gun->exists() && merc.statistics().strength() == 71 &&
		merc.uiPresentation().portraitFlashFrame() == 3 && LBEArray.size() == 1, "the new one wears the very same objects");

	// A shot: the hands change, the pack is not touched.
	const LBENODE* const pockets = &LBEArray.front();
	CoopMercItems after = carried;
	for (CoopItemPocket& slot : after.slots) if (slot.place == HANDPOS) slot.item.units[0].rounds = 4;
	auto pages = WriteCoopMercItems(after, BIGPOCK1POS);
	for (unsigned part = 0; part < pages.size(); ++part) Put(CoopBookChapter::MercItems, part, pages[part]);
	CHECK(records->take(&PageOf) && merc.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 4 && &LBEArray.front() == pockets &&
		LBEArray.size() == 1, "a shot is one new gun");

	// Something found on the way glows in its pocket; what the first moments brought does not.
	const auto glows = [&](unsigned slot) { return merc.inventory().newItemCount(slot) == -1; };
	CHECK(!glows(HANDPOS) && !glows(BPACKPOCKPOS) && !merc.inventory().checkForNewItems(), "nothing the merc came with is new");
	OBJECTTYPE kit;
	MakeObject(kit, FIRSTAIDKIT, 1, 80);
	const auto find = [&](bool found) {
		CoopMercItems now = after;
		if (found) now.slots.push_back({BIGPOCK2POS, CaptureCoopItem(kit)});
		const auto things = WriteCoopMercItems(now, BIGPOCK1POS);
		for (unsigned part = 0; part < things.size(); ++part) Put(CoopBookChapter::MercItems, part, things[part]);
		return records->take(&PageOf) && merc.inventory()[BIGPOCK2POS].exists() == found;
	};
	CHECK(find(true) && !glows(BIGPOCK2POS) && find(false), "the pages come one by one, and that is no news");
	guiBaseJA2Clock += 6000;
	CHECK(find(true) && glows(BIGPOCK2POS) && !glows(HANDPOS) && merc.inventory().checkForNewItems(), "a kit from the ground is");
	CHECK(find(false), "and given away again");
	CoopMercSheet better = *records->sheet(id);
	better.stats[CoopMercSheet::Strength] = 72;
	better.changed[CoopMercSheet::Strength] = 6000;
	Put(CoopBookChapter::MercSheets, 0, WriteCoopMercSheet(better));
	CHECK(records->take(&PageOf) && merc.statistics().strength() == 72 &&
		merc.statProgress().changedAt(SoldierStatProgressComponent::Stat::Strength) != 0, "a new gain shines, by this client's clock");

	// Stock's laptop empties the list of the packs' contents when it opens and when it closes. The
	// records go before that, and the very same pages are news afterwards.
	records->clear();
	CHECK(LBEArray.empty() && !records->sheet(id) && !merc.inventory()[HANDPOS].exists() && !merc.inventory()[BPACKPOCKPOS].exists(),
		"forgotten records leave nothing in stock's lists");
	CHECK(records->take(&PageOf) && LBEArray.size() == 1 && WriteCoopMercItems(worn(), BIGPOCK1POS) == WriteCoopMercItems(after, BIGPOCK1POS) &&
		merc.statistics().strength() == 72, "and everything is there again, the pack with its contents too");

	// The server starts again: its pages count from the start, also up to a number this client has seen.
	better.stats[CoopMercSheet::Strength] = 73;
	better.changed[CoopMercSheet::Strength] = 9000;
	for (CoopItemPocket& slot : after.slots) if (slot.place == HANDPOS) slot.item.units[0].rounds = 3;
	pages = WriteCoopMercItems(after, BIGPOCK1POS);
	for (auto& [key, page] : Book) ++page.sessionEpoch;
	Book[{static_cast<unsigned>(CoopBookChapter::MercSheets), 0}].bytes = WriteCoopMercSheet(better);
	Book[{static_cast<unsigned>(CoopBookChapter::MercItems), 0}].bytes = pages[0];
	CHECK(records->take(&PageOf) && merc.statistics().strength() == 73 && merc.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 3,
		"another session's page is news with the same number");
	CHECK(!merc.statProgress().changedAt(SoldierStatProgressComponent::Stat::Strength), "but its gains are old ones");
	better.stats[CoopMercSheet::Strength] = 72;

	// Broken pages, a broken line, another merc in the place, and nobody.
	Put(CoopBookChapter::MercSheets, 0, {1, 2, 3});
	Put(CoopBookChapter::MercItems, 0, {9, 9, 9});
	(void)records->take(&PageOf);
	CHECK(records->sheet(id) && merc.statistics().strength() == 73 && merc.inventory()[HANDPOS].exists(), "broken pages change nothing");
	const auto kept = Book;
	Book.clear();
	CHECK(!records->take(&PageOf) && records->sheet(id) && merc.inventory()[HANDPOS].exists(), "a broken line leaves the panel as it was");
	Book = kept;
	better.merc = {0, 102};
	Put(CoopBookChapter::MercSheets, 0, WriteCoopMercSheet(better));
	after.merc = better.merc;
	pages = WriteCoopMercItems(after, BIGPOCK1POS);
	for (unsigned part = 0; part < pages.size(); ++part) Put(CoopBookChapter::MercItems, part, pages[part]);
	CHECK(records->take(&PageOf) && !records->sheet(id) && records->sheet({0, 102}) && !merc.inventory()[HANDPOS].exists() &&
		LBEArray.size() == 1, "another merc in the place takes nothing over");
	records->clear();
	CHECK(LBEArray.empty() && !records->sheet({0, 102}), "at the end nothing is left in stock's lists");

	const CoopCampaignRules own = CaptureCoopCampaignRules();
	CoopCampaignRules rules = own;
	rules.newInventory = 0; rules.newAttachments = 0; rules.squadSize = 6; rules.weightDivisor = 2.0f; rules.strengthToLift = 3.0f;
	CHECK(ApplyCoopCampaignRules(rules) && !UsingNewInventorySystem() && !UsingNewAttachmentSystem() &&
		gGameExternalOptions.iStrengthToLiftHalfKilo == 3.0f, "the client plays by the campaign's options");
	CHECK(!ApplyCoopCampaignRules(rules), "and lays nothing out again for the same ones");
	rules.squadSize = 200;
	CHECK(!ApplyCoopCampaignRules(rules) && gGameOptions.ubSquadSize == 6, "nor for impossible ones");
	CHECK(game.commands().empty() && game.commandJournal().size() == 0, "nothing of all this is an order");
	std::printf("co-op merc records on stock's soldiers: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
