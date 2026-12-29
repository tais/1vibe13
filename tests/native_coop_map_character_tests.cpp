// Stock's character panel on the map (Multiplayer/CoopMapCharacter.h) from the campaign to a
// client's screen, without an installed game.
// `orders`: one order for several mercs, and what the server says of each of them.
// `640`, `1024` or `1280`: stock draws every merc of a campaign, then the client draws the
// same merc from the server's pages alone, and the two pictures are the same, dot by dot.
// So are the levels below the ground.
#include "CoopClientMapCharacter.h"
#include "CoopClientMapLevels.h"
#include "CoopClientMapPeople.h"
#include "CoopClientMercRecords.h"
#include "CoopClientStockPanels.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopCampaignTeam.h"
#include "DedicatedCoopMapCharacter.h"
#include "DedicatedCoopMercRecords.h"
#include "MapCharacterHost.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Button System.h"
#include "CampaignClockAdapter.h"
#include "Campaign Types.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "Facilities.h"
#include "FileMan.h"
#include "Font Control.h"
#include "Font.h"
#include "Game Clock.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Interface Utils.h"
#include "Interface.h"
#include "InterfaceItemImages.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Map Screen Interface Border.h"
#include "Map Screen Interface Bottom.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "MemMan.h"
#include "Merc Contract.h"
#include "Overhead.h"
#include "Points.h"
#include "Render Dirty.h"
#include "Simulation Commands.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "Strategic Town Loyalty.h"
#include "Sys Globals.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Timer Control.h"
#include "Vehicles.h"
#include "Weapons.h"
#include "connect.h"
#include "faces.h"
#include "gameloop.h"
#include "himage.h"
#include "input.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "random.h"
#include "screenids.h"
#include "strategic.h"
#include "strategicmap.h"
#include "sysutil.h"
#include "timer.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/Location/vfs_directory_tree.h>
#include <vfs/Core/vfs.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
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

// Stock keeps these to its own files.
extern CHAR16 ItemNames[MAXITEMS][80];
extern BOOLEAN fReDrawFace;
extern INT32 giCarPortraits[NUM_PROFILES];
extern MOUSE_REGION gMapStatusBarsRegion;
extern MOUSE_REGION gCharInfoFaceRegion;
void initMapViewAndBorderCoordinates(void);
void RenderCharacterInfoBackground(void);
void DrawFace(INT16 sCharNumber);
void HandleCharBarRender(void);
void HandleLowerLevelMapBlit(void);
extern UILayout_Map UI_MAP;

namespace
{
using namespace CoopSession;

int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %d: %s\n", __LINE__, message); ++failures; } } while (false)

constexpr UINT32 FaceColour = FROMRGB(200, 40, 40), GunColour = FROMRGB(40, 200, 40), CarColour = FROMRGB(40, 40, 200),
	PanelColour = FROMRGB(90, 90, 90), MineColour = FROMRGB(160, 130, 20), OtherColour = FROMRGB(120, 70, 20);

constexpr std::size_t People = 12;
constexpr unsigned FirstProfile = 12;

void Put16(std::vector<UINT8>& bytes, unsigned value)
{
	bytes.push_back(static_cast<UINT8>(value));
	bytes.push_back(static_cast<UINT8>(value >> 8));
}
void Put32(std::vector<UINT8>& bytes, std::size_t value)
{
	Put16(bytes, static_cast<unsigned>(value & 0xffff));
	Put16(bytes, static_cast<unsigned>(value >> 16 & 0xffff));
}

// An .STI file: the first picture as large as asked, the others small unless told otherwise.
void Picture(const std::filesystem::path& file, int count, int width, int height, UINT32 colour, bool packed = true, int others = 8)
{
	std::vector<UINT8> places, pixels;
	for (int frame = 0; packed && frame < count; ++frame)
	{
		const int wide = frame == 0 ? width : (std::min)(width, others), high = frame == 0 ? height : (std::min)(height, others);
		const std::size_t start = pixels.size();
		for (int row = 0; row < high; ++row)
		{
			for (int left = wide; left > 0;)
			{
				const int run = (std::min)(left, 127);
				pixels.push_back(static_cast<UINT8>(run));
				pixels.insert(pixels.end(), static_cast<std::size_t>(run), UINT8{2});
				left -= run;
			}
			pixels.push_back(0);
		}
		Put32(places, start);
		Put32(places, pixels.size() - start);
		Put16(places, 0);
		Put16(places, 0);
		Put16(places, static_cast<unsigned>(high));
		Put16(places, static_cast<unsigned>(wide));
	}
	if (!packed) pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), UINT8{2});

	std::vector<UINT8> bytes{'S', 'T', 'C', 'I'};
	Put32(bytes, static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
	Put32(bytes, pixels.size());
	Put32(bytes, 0);
	Put32(bytes, packed ? 0x28 : 0x08);
	Put16(bytes, static_cast<unsigned>(height));
	Put16(bytes, static_cast<unsigned>(width));
	Put32(bytes, 256);
	Put16(bytes, packed ? static_cast<unsigned>(count) : 0);
	bytes.insert(bytes.end(), {8, 8, 8});
	bytes.resize(44, 0);
	bytes.push_back(8);
	bytes.resize(64, 0);
	std::array<UINT8, 768> palette{};
	palette[6] = SGPGetRValue(colour);
	palette[7] = SGPGetGValue(colour);
	palette[8] = SGPGetBValue(colour);
	bytes.insert(bytes.end(), palette.begin(), palette.end());
	bytes.insert(bytes.end(), places.begin(), places.end());
	bytes.insert(bytes.end(), pixels.begin(), pixels.end());
	std::ofstream output(file, std::ios::binary | std::ios::trunc);
	output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	output.close();
	CHECK(output, "a picture is written");
}

struct Folder
{
	std::filesystem::path root = std::filesystem::temp_directory_path() / ("ja2-map-character-" +
		std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	Folder() { for (const char* const name : {"FONTS", "INTERFACE", "FACES", "TEMP"}) std::filesystem::create_directories(root / name); }
	~Folder()
	{
		std::error_code ignored;
		std::filesystem::remove_all(root, ignored);
	}
};

bool Mount(const std::filesystem::path& root)
{
	auto* const profile = new vfs::CVirtualProfile(L"_MAP_CHARACTER_TEST", vfs::Path(root.c_str()), true);
	getVFS()->getProfileStack()->pushProfile(profile);
	auto* const tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
	if (!tree->init()) return false;
	profile->addLocation(tree);
	return getVFS()->addLocation(tree, profile);
}

void DrawFiles(const std::filesystem::path& root)
{
	for (const char* const name : {"LARGEFONT1", "SMALLFONT1", "TINYFONT1", "FONT12POINT1", "CLOCKFONT", "COMPFONT",
		"SMALLCOMPFONT", "FONT10ROMAN", "FONT12ROMAN", "FONT14SANSERIF", "FONT10ARIAL", "FONT14ARIAL", "FONT10ARIALBOLD",
		"FONT12ARIAL", "BLOCKFONT", "BLOCKFONT2", "FONT12ARIALFIXEDWIDTH", "FONT16ARIAL", "BLOCKFONTNARROW", "FONT14HUMANIST"})
		Picture(root / "FONTS" / (std::string(name) + ".sti"), 300, 4, 7, OtherColour);
	for (const char* const name : {"GENBUTN.STI", "GENBUTN2.STI", "GENBUTN3.STI", "GENBUTN4.STI"})
		Picture(root / name, 16, 8, 8, OtherColour);
	const auto small = [&](const char* name, UINT32 colour = OtherColour) {
		Picture(root / "INTERFACE" / (std::string(name) + ".sti"), 64, 16, 16, colour);
	};
	// What stock loads when it starts (InitializeTacticalInterface), and the map's panel.
	for (const char* const name : {"newicons3", "door_op2", "hatch", "Silhouettes", "button_frame", "aimcubes", "aimbars", "inventor",
		"burst1", "fish", "RoleIcons", "squadpanel", "portraiticons", "AssignmentIcons", "radio", "radio2", "communicationpopup",
		"communicationpopup_2", "itemgrid", "p_close", "p_dead", "Bars", "contractbutton", "map_screen_bottom_arrows",
		"ItemInfoAdvancedIcons"})
		small(name);
	Picture(root / "INTERFACE" / "IN_TEXT.STI", 1, 16, 16, OtherColour, false);
	Picture(root / "INTERFACE" / "mdguns.sti", 4, 20, 12, GunColour);
	for (const char* const name : {"mdp1items", "mdp2items", "mdp3items"})
		Picture(root / "INTERFACE" / (std::string(name) + ".sti"), 4, 20, 12, OtherColour);
	Picture(root / "INTERFACE" / "charinfo.sti", 1, 262, 106, PanelColour);
	for (const char* const name : {"Mine_1", "Mine_2", "Mine_3"})
		Picture(root / "INTERFACE" / (std::string(name) + ".sti"), 3, 260, 200, MineColour, true, 260);
	small("GreenArr");
	Picture(root / "INTERFACE" / "top_left_corner_icons.sti", 4, 8, 8, OtherColour);
	Picture(root / "INTERFACE" / "testcar.sti", 1, 48, 43, CarColour);
	for (unsigned face = FirstProfile; face < FirstProfile + People; ++face)
		Picture(root / "FACES" / (std::to_string(face) + ".sti"), 8, 48, 43, FaceColour);
}

void Screen(int resolution, int width, int height, int panel)
{
	iResolution = resolution;
	SCREEN_WIDTH = static_cast<UINT16>(width);
	SCREEN_HEIGHT = static_cast<UINT16>(height);
	iScreenWidthOffset = (width - 640) / 2;
	iScreenHeightOffset = (height - 480) / 2;
	xResOffset = (width - panel) / 2;
	yResOffset = (height - (panel == 640 ? 480 : panel == 800 ? 600 : 768)) / 2;
	xResSize = width - 2 * xResOffset;
	yResSize = height - 2 * yResOffset;
}

// As the game does before its first screen (sgp.cpp, gameloop.cpp, Overhead.cpp).
bool Start()
{
#define NEED(step) do { if (!(step)) { std::printf("FAIL %d: %s\n", __LINE__, #step); return false; } } while (false)
	NEED(InitializeInputManager());
	NEED(InitializeVideoManager());
	NEED(InitializeVideoObjectManager());
	NEED(InitializeVideoSurfaceManager());
	NEED(InitializeClockManager());
	FontTranslationTable* const table = CreateEnglishTransTable();
	NEED(table && InitializeFontManager(8, table));
	MemFree(table);
	NEED(GetRGBDistribution());
	NEED(MSYS_Init());
	NEED(InitButtonSystem());
	InitCursors();
	NEED(InitializeFonts());
	NEED(InitializeJA2Clock());
	InitializeBaseDirtyRectQueue();
	NEED(InitializeBackgroundRects());
	NEED(InitializeGameVideoObjects());
	NEED(InitializeTacticalInterface());
	// The game sets it with the z-buffer of the battle; without it every clipped picture falls away.
	SGPRect whole{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
	SetClippingRect(&whole);
	return true;
#undef NEED
}

void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (StackedObjectData& stack : object.objectStack) stack.data.objectStatus = condition;
}

template <std::size_t Size>
void Name(CHAR16 (&to)[Size], const wchar_t* from)
{
	std::size_t at = 0;
	for (; at + 1 < Size && from[at]; ++at) to[at] = static_cast<CHAR16>(from[at]);
	for (; at < Size; ++at) to[at] = 0;
}

void MakeItems()
{
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[SW38].usItemClass = IC_GUN;
	Item[SW38].ubGraphicType = 0;
	Name(ItemNames[SW38], L"Revolver");
	Weapon[SW38].ubShotsPer4Turns = 10;
	Weapon[SW38].ubMagSize = 6;
	APBPConstants[DEFAULT_APS] = 100;
	APBPConstants[DEFAULT_AIMSKILL] = 80;
	APBPConstants[AP_MAXIMUM] = 100;
	if (LoadBearingEquipment.empty()) LoadBearingEquipment.resize(1);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	if (LBEPocketType.size() < 4) LBEPocketType.resize(4);
	for (auto& type : LBEPocketType) if (type.ItemCapacityPerSize.size() < 2) type.ItemCapacityPerSize.assign(2, 4);
}

// Everything somebody on the map can be, for the panel.
enum Person : std::size_t { Healthy, Wounded, Sleeper, OnTheRoad, Landing, Dead, Mechanic, Robot, Car, Passenger, Student, Captured };
constexpr UINT8 CarNumber = 1, CarType = 33;
constexpr UINT32 Now = 3 * 86400 + 10 * 3600;
constexpr UINT32 Minutes = Now / 60;

TacticalActor& Soldier(std::size_t person) { return *GetJa2SoldierRepository().resolve(person); }

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}

TacticalActor& Hire(std::size_t slot, INT8 assignment)
{
	TacticalActor& merc = Soldier(slot);
	merc.initialize();
	merc.identity().id() = SoldierID{static_cast<UINT16>(slot)};
	merc.identity().incarnation() = static_cast<std::uint32_t>(101 + slot);
	merc.identity().profile() = static_cast<UINT8>(FirstProfile + slot);
	merc.identity().bodyType() = REGMALE;
	merc.roster().active() = TRUE;
	merc.roster().inSector() = FALSE;
	merc.roster().team() = OUR_TEAM;
	merc.deployment().setSector(9, 1, 0);
	merc.deployment().groupId() = 0;
	merc.vitals().health() = merc.vitals().maximumHealth() = 80;
	merc.vitals().breath() = merc.vitals().maximumBreath() = 100;
	merc.position().gridNo() = NOWHERE;
	merc.renderBindings().faceIndex() = -1;
	merc.assignment().reset();
	merc.assignment().clearFacility();
	merc.assignment().clearRepairVehicle();
	merc.assignment().current() = merc.assignment().previous() = assignment;
	merc.statistics().experienceLevel() = 4;
	merc.morale().morale() = 70;
	CHECK(AdoptJa2TacticalEntity(merc), "a merc of the campaign");
	return merc;
}

void Campaign()
{
	pVehicleList = new VEHICLETYPE[CarNumber + 1]();
	ubNumberOfVehicles = CarNumber + 1;
	pVehicleList[CarNumber].fValid = TRUE;
	pVehicleList[CarNumber].ubVehicleType = CarType;
	pVehicleList[CarNumber].sSectorX = 9;
	pVehicleList[CarNumber].sSectorY = 1;
	Name(gNewVehicle[CarType].NewVehicleStrings, L"A long car");
	Name(gNewVehicle[CarType].NewShortVehicleStrings, L"Car");
	RestoreJa2CampaignClock(Now, Now);

	for (std::size_t person = 0; person < People; ++person)
	{
		TacticalActor& merc = Hire(person, SQUAD_1);
		const auto less = static_cast<INT8>(person);
		merc.statistics().strength() = static_cast<INT8>(70 + less);
		merc.statistics().agility() = static_cast<INT8>(60 + less);
		merc.statistics().dexterity() = static_cast<INT8>(50 + less);
		merc.statistics().wisdom() = static_cast<INT8>(40 + less);
		merc.statistics().leadership() = static_cast<INT8>(30 + less);
		merc.statistics().marksmanship() = static_cast<INT8>(90 - less);
		merc.statistics().mechanical() = static_cast<INT8>(80 - less);
		merc.statistics().explosives() = static_cast<INT8>(20 + less);
		merc.statistics().medical() = static_cast<INT8>(10 + less);
		auto& employment = merc.employment();
		employment.mercenaryType() = MERC_TYPE__AIM_MERC;
		employment.endTime() = static_cast<INT32>(Minutes + 1440 * (person + 1));
		employment.totalLength() = 7;
		employment.lastContractType() = CONTRACT_EXTEND_1_WEEK;
		MERCPROFILESTRUCT& profile = gMercProfiles[merc.identity().profile()];
		profile = MERCPROFILESTRUCT();
		Name(profile.zNickname, (L"Nick" + std::to_wstring(person)).c_str());
		Name(profile.zName, (L"Somebody with the number " + std::to_wstring(person)).c_str());
		Name(merc.identity().name(), profile.zNickname);
		profile.ubFaceIndex = merc.identity().profile();
		profile.usEyesX = profile.usEyesY = profile.usMouthX = 8;
		profile.usMouthY = 24;
		profile.ubBodyType = REGMALE;
		profile.bExpLevel = 4;
		profile.sSalary = static_cast<INT16>(500 + 100 * less);
		profile.uiWeeklySalary = static_cast<UINT32>(3500 + 500 * less);
		profile.uiBiWeeklySalary = static_cast<UINT32>(7000 + 900 * less);
		profile.sMedicalDepositAmount = static_cast<INT16>(1000 * less);
		// Every stat is a part of the way to its next point.
		profile.sAgilityGain = profile.sDexterityGain = profile.sStrengthGain = profile.sWisdomGain = 20;
		profile.sMarksmanshipGain = profile.sLeadershipGain = profile.sMechanicGain = 10;
		profile.sExplosivesGain = profile.sMedicalGain = 15;
		profile.sExpLevelGain = 90;
		OBJECTTYPE& gun = merc.inventory()[HANDPOS];
		MakeObject(gun, SW38, 1, 77);
		gun[0]->data.gun.ubGunShotsLeft = 5;
	}
	Soldier(Healthy).employment().lifeInsurance() = 1;
	Soldier(Healthy).employment().medicalDeposit() = 700;
	for (UINT8 trait = 0; trait < 2; ++trait)
		gMercProfiles[Soldier(Healthy).identity().profile()].bSkillTraits[trait] = static_cast<INT8>(
			Soldier(Healthy).statistics().skillTrait(trait) = static_cast<UINT8>(trait + 1));

	TacticalActor& wounded = Soldier(Wounded);
	wounded.vitals().health() = 30;
	wounded.vitals().bleeding() = 20;
	wounded.vitals().breath() = 60;
	wounded.morale().morale() = 35;
	// Of M.E.R.C.: days since they were paid, and since they came.
	wounded.employment().mercenaryType() = MERC_TYPE__MERC;
	wounded.employment().startTime() = 1;
	gMercProfiles[wounded.identity().profile()].iMercMercContractLength = 2;

	TacticalActor& sleeper = Soldier(Sleeper);
	sleeper.assignment().current() = DOCTOR;
	sleeper.vitals().maximumBreath() = sleeper.vitals().breath() = 55;
	sleeper.assignment().fallAsleep();
	sleeper.employment().lastContractType() = CONTRACT_EXTEND_2_WEEK;
	// The last hours of a contract are red.
	sleeper.employment().endTime() = static_cast<INT32>(Minutes + 200);

	TacticalActor& traveller = Soldier(OnTheRoad);
	const UINT8 group = CreateNewPlayerGroupDepartingFromSector(9, 1);
	GROUP* const way = GetGroup(group);
	auto* const stop = static_cast<WAYPOINT*>(MemAlloc(sizeof(WAYPOINT)));
	CHECK(way && stop, "a squad on the road");
	if (way && stop)
	{
		*stop = {10, 1, nullptr};
		way->pWaypoints = stop;
		way->ubNextX = 10;
		way->ubNextY = 1;
		way->fBetweenSectors = TRUE;
		way->uiArrivalTime = Minutes + 95;
	}
	traveller.deployment().groupId() = group;
	traveller.deployment().betweenSectors() = TRUE;

	Soldier(Landing).assignment().current() = IN_TRANSIT;
	Soldier(Landing).deployment().arrivalTime() = Minutes + 1500;
	Soldier(Dead).assignment().current() = ASSIGNMENT_DEAD;
	Soldier(Dead).vitals().health() = 0;
	Soldier(Dead).status().set(SOLDIER_DEAD);
	Soldier(Mechanic).assignment().current() = REPAIR;
	Soldier(Mechanic).assignment().repairVehicleId() = CarNumber;
	Soldier(Robot).identity().bodyType() = ROBOTNOWEAPON;
	gMercProfiles[Soldier(Robot).identity().profile()].ubBodyType = ROBOTNOWEAPON;
	Soldier(Robot).vitals().health() = 65;
	Soldier(Robot).employment().mercenaryType() = MERC_TYPE__NPC;
	TacticalActor& car = Soldier(Car);
	car.status().set(SOLDIER_VEHICLE);
	car.vehicleState().tacticalVehicleId() = CarNumber;
	car.assignment().current() = SQUAD_2;
	car.employment().mercenaryType() = MERC_TYPE__VEHICLE;
	// As in the game's list of people; IsVehicle asks for it.
	gMercProfiles[car.identity().profile()].Type = PROFILETYPE_VEHICLE;
	car.vitals().breath() = 40;
	pVehicleList[CarNumber].ubProfileID = car.identity().profile();
	Soldier(Passenger).assignment().current() = VEHICLE;
	Soldier(Passenger).deployment().vehicleId() = CarNumber;
	Soldier(Student).assignment().current() = TRAIN_SELF;
	Soldier(Student).assignment().trainingStat() = EXPLOSIVE_ASSIGN;
	Soldier(Captured).assignment().current() = ASSIGNMENT_POW;
}

struct Seen
{
	std::vector<PIXEL> dots;
	// What the mouse hears over the three bars, and over the face.
	std::wstring bars, face;
};

Seen Look(const SGPRectangle& place)
{
	Seen seen;
	UINT32 pitch = 0;
	const BYTE* const bytes = LockVideoSurface(FRAME_BUFFER, &pitch);
	for (INT32 row = 0; bytes && row < place.height; ++row)
	{
		const PIXEL* const line = reinterpret_cast<const PIXEL*>(bytes + static_cast<std::size_t>(place.y + row) * pitch) + place.x;
		seen.dots.insert(seen.dots.end(), line, line + place.width);
	}
	if (bytes) UnLockVideoSurface(FRAME_BUFFER);
	if (gMapStatusBarsRegion.FastHelpText) seen.bars = gMapStatusBarsRegion.FastHelpText;
	if (gCharInfoFaceRegion.FastHelpText) seen.face = gCharInfoFaceRegion.FastHelpText;
	return seen;
}

// The whole panel but the client's three buttons.
bool Same(const Seen& stock, const Seen& client, const SGPRectangle& place, std::size_t person)
{
	std::array<CoopClientMapCharacterPlace, 3> buttons{};
	std::size_t at = 0;
	for (const auto part : {CoopClientMapCharacterPart::Contract, CoopClientMapCharacterPart::Previous, CoopClientMapCharacterPart::Next})
		CHECK(CoopClientMapCharacterPlaceOf(part, buttons[at++]), "the panel's buttons are there");
	if (stock.dots.size() != client.dots.size() || stock.dots.empty()) return false;
	std::size_t other = 0;
	INT32 left = place.width, top = place.height, right = -1, bottom = -1;
	for (INT32 y = 0; y < place.height; ++y)
		for (INT32 x = 0; x < place.width; ++x)
		{
			const std::size_t dot = static_cast<std::size_t>(y) * static_cast<std::size_t>(place.width) + static_cast<std::size_t>(x);
			if (stock.dots[dot] == client.dots[dot]) continue;
			if (std::any_of(buttons.begin(), buttons.end(), [&](const CoopClientMapCharacterPlace& button) {
				return place.x + x >= button.left && place.x + x <= button.right && place.y + y >= button.top && place.y + y <= button.bottom; }))
				continue;
			++other;
			left = (std::min)(left, x); right = (std::max)(right, x);
			top = (std::min)(top, y); bottom = (std::max)(bottom, y);
		}
	if (other) std::printf("     person %u: %u dots differ, from %d,%d to %d,%d of the panel\n", static_cast<unsigned>(person),
		static_cast<unsigned>(other), left, top, right, bottom);
	if (stock.bars != client.bars) std::printf("     person %u: stock says \"%ls\", the client \"%ls\"\n", static_cast<unsigned>(person),
		stock.bars.c_str(), client.bars.c_str());
	if (stock.face != client.face) std::printf("     person %u: over the face stock says \"%ls\", the client \"%ls\"\n",
		static_cast<unsigned>(person), stock.face.c_str(), client.face.c_str());
	return !other && stock.bars == client.bars && stock.face == client.face;
}

bool Shows(const Seen& seen, UINT32 colour)
{
	const PIXEL wanted = Get16BPPColor(colour);
	return std::any_of(seen.dots.begin(), seen.dots.end(), [&](PIXEL dot) {
		bool close = true;
		for (unsigned part = 0; part < 32; part += 8)
			close = close && std::abs(static_cast<int>(static_cast<UINT32>(dot) >> part & 255) -
				static_cast<int>(static_cast<UINT32>(wanted) >> part & 255)) <= 1;
		return close;
	});
}

// As stock's map screen draws the panel for whoever is selected.
Seen StockDraws(std::size_t person, const SGPRectangle& place)
{
	TacticalActor& merc = Soldier(person);
	const bool face = !(merc.status().flags() & SOLDIER_VEHICLE);
	bSelectedInfoChar = static_cast<INT16>(person);
	if (face) merc.renderBindings().faceIndex() = InitSoldierFace(&merc);
	fCharacterInfoPanelDirty = TRUE;
	RenderCharacterInfoBackground();
	fReDrawFace = TRUE;
	DrawFace(bSelectedInfoChar);
	HandleAutoFaces();
	HandleCharBarRender();
	const Seen seen = Look(place);
	if (face) DeleteSoldierFace(&merc);
	return seen;
}

int Buttons() { return static_cast<int>(std::count_if(ButtonList.begin(), ButtonList.end(), [](const GUI_BUTTON* button) { return button != nullptr; })); }

CoopBookStore Pages;
const CoopBookPage* PageOf(CoopBookChapter chapter, std::uint8_t number) { return Pages.page(chapter, number); }

// The server writes what one player may see, and it goes over the line.
void Publish(const CoopBookView& view, std::vector<CoopMapCharacter>& characters)
{
	CoopBookPublisher book;
	WriteDedicatedCoopMercSheets(view, book);
	WriteDedicatedCoopMercItems(view, book);
	WriteDedicatedCoopMapCharacter(view, book);
	for (unsigned frame = 0; frame < 200; ++frame)
		book.flush({}, 7, [&](const std::uint8_t* bytes, std::size_t size) { return Pages.receive(bytes, size, 7); });
	const CoopBookPage* const page = PageOf(CoopBookChapter::MapCharacter, CoopMapCharacterPage);
	CHECK(page && ReadCoopMapCharacters(page->bytes, characters) && characters.size() == People, "a row for everybody on the team");
}

// The three levels below the ground: stock from its campaign, the client from the page.
void Levels()
{
	std::puts("below the ground");
	std::vector<UNDERGROUND_SECTORINFO> places;
	places.reserve(256 * CoopUndergroundLevels);
	std::vector<CoopUndergroundSector> known;
	for (unsigned place = 0; place < 256 * CoopUndergroundLevels; ++place)
	{
		UNDERGROUND_SECTORINFO sector = UNDERGROUND_SECTORINFO();
		sector.ubSectorX = static_cast<UINT8>(place % 16 + 1);
		sector.ubSectorY = static_cast<UINT8>(place / 16 % 16 + 1);
		sector.ubSectorZ = static_cast<UINT8>(place / 256 + 1);
		sector.fVisited = place % 7 == 0;
		if (sector.fVisited) known.push_back({sector.ubSectorZ, static_cast<std::uint8_t>(place % 256), 3, false});
		places.push_back(sector);
		if (place) places[place - 1].next = &places[place];
	}
	UNDERGROUND_SECTORINFO* const before = gpUndergroundSectorInfoHead;
	gpUndergroundSectorInfoHead = places.data();
	UINT32* const pictures[] = {&guiSubLevel1, &guiSubLevel2, &guiSubLevel3};
	for (unsigned level = 1; level <= 3; ++level)
	{
		VOBJECT_DESC picture{};
		picture.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		std::snprintf(picture.ImageFile, sizeof(picture.ImageFile), "INTERFACE\\Mine_%u.sti", level);
		CHECK(AddVideoObject(&picture, pictures[level - 1]), "stock's picture of the level");
	}
	LoadCoopClientMapLevels();
	// Stock draws it into the buffer it keeps, which here is the frame.
	const UINT32 kept = guiSAVEBUFFER;
	const SGPRectangle map{UI_MAP.ViewRegion.x, UI_MAP.ViewRegion.y, UI_MAP.ViewRegion.width, UI_MAP.ViewRegion.height};
	const auto clear = [&] { ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Get16BPPColor(PanelColour)); };
	Seen last;
	for (std::uint8_t level = 1; level <= 3; ++level)
	{
		clear();
		guiSAVEBUFFER = FRAME_BUFFER;
		iCurrentMapSectorZ = level;
		HandleLowerLevelMapBlit();
		guiSAVEBUFFER = kept;
		const Seen stock = Look(map);
		clear();
		CoopClientMapLevelsView view;
		view.level = level;
		view.known = &known;
		DrawCoopClientMapLevel(view);
		CHECK(Shows(stock, MineColour) && stock.dots == Look(map).dots, "the client shows what stock shows, and hides the rest");
		CHECK(stock.dots != last.dots, "every level is another one");
		last = stock;
		clear();
		view.known = nullptr;
		DrawCoopClientMapLevel(view);
		CHECK(last.dots != Look(map).dots, "and before the page came nothing of it");
	}
	iCurrentMapSectorZ = 0;
	gpUndergroundSectorInfoHead = before;

	// The buttons' places, which the client's bottom panel sets when it loads.
	InitMapScreenInterfaceBottomCoords();
	InitMapBorderButtonCoordinates();
	for (std::int32_t level = 0; level <= 3; ++level)
	{
		std::int32_t left = 0, top = 0;
		CHECK(CoopClientMapLevelPlace(level, left, top) && CoopClientMapLevelAt(left + 5, top + 3) == level &&
			top == UI_MAP.LevelMarkerArea.y + level * UI_MAP.LevelMarkerArea.height, "the four places beside the filters");
		clear();
		const SGPRectangle row{left, top, UI_MAP.LevelMarkerArea.width, UI_MAP.LevelMarkerArea.height};
		DrawCoopClientMapLevelMark(static_cast<std::uint8_t>(level));
		CHECK(Shows(Look(row), OtherColour), "the mark is on its level");
	}
	std::int32_t left = 0, top = 0;
	CHECK(!CoopClientMapLevelPlace(4, left, top) && !CoopClientMapLevelPlace(-1, left, top) && CoopClientMapLevelAt(1, 1) == -1 &&
		CoopClientMapLevelAt(UI_MAP.LevelMarkerArea.x + 5, UI_MAP.LevelMarkerArea.y + 4 * UI_MAP.LevelMarkerArea.height + 1) == -1,
		"and there are no others");
}

TacticalEntityId ToggledFor{};

int Pictures(int width)
{
	Folder folder;
	DrawFiles(folder.root);
	if (!InitializeMemoryManager() || !InitializeFileManager(NULL) || !Mount(folder.root))
	{
		std::puts("FAIL: no files");
		return 1;
	}
	if (width == 640) Screen(_640x480, 640, 480, 640);
	else if (width == 1280) Screen(_1280x720, 1280, 720, 800);
	else Screen(_1024x768, 1024, 768, 1024);
	gGameOptions.ubInventorySystem = width == 640 ? INVENTORY_OLD : INVENTORY_NEW;
	gGameOptions.ubAttachmentSystem = width == 640 ? ATTACHMENT_OLD : ATTACHMENT_NEW;
	gGameExternalOptions.ubNumPItems = 3;
	MakeItems();
	if (!Start()) return 1;
	[[maybe_unused]] const auto screen = OverrideCurrentScreen(MAP_SCREEN);
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	InitSquads();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{static_cast<UINT16>(People - 1)};
	Campaign();

	// Stock itself, on the campaign.
	std::puts("stock draws its panel");
	CHECK(CoopClientMapCharacterReady(), "the panel's pictures");
	initMapViewAndBorderCoordinates();
	if (UsingNewInventorySystem()) InitializeInvPanelCoordsNew();
	else InitializeInvPanelCoordsOld();
	const MapCharacterPlaces places = GetMapCharacterPlaces();
	CHECK(places.Region.width > 200 && places.Region.x >= 0 && places.Region.x + places.Region.width <= SCREEN_WIDTH &&
		places.Region.y + places.Region.height <= SCREEN_HEIGHT, "stock knows where its panel is");
	VOBJECT_DESC portrait{};
	portrait.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::snprintf(portrait.ImageFile, sizeof(portrait.ImageFile), "INTERFACE\\testcar.sti");
	UINT32 carPicture = 0;
	CHECK(AddVideoObject(&portrait, &carPicture) && carPicture, "the car's portrait");
	const UINT8 carProfile = Soldier(Car).identity().profile();
	giCarPortraits[carProfile] = static_cast<INT32>(carPicture);
	for (std::size_t person = 0; person < People; ++person)
	{
		gCharactersList[person].fValid = TRUE;
		gCharactersList[person].usSolID = SoldierID{static_cast<UINT16>(person)};
	}
	// Stock's words are only kept by a place the mouse can be over.
	CreateMapStatusBarsRegion();
	MSYS_DefineRegion(&gCharInfoFaceRegion, static_cast<UINT16>(places.Face.x), static_cast<UINT16>(places.Face.y),
		static_cast<UINT16>(places.Face.x + places.Face.width), static_cast<UINT16>(places.Face.y + places.Face.height),
		MSYS_PRIORITY_HIGH, MSYS_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK);
	std::vector<Seen> stock;
	for (std::size_t person = 0; person < People; ++person) stock.push_back(StockDraws(person, places.Region));
	RemoveMapStatusBarsRegion();
	MSYS_RemoveRegion(&gCharInfoFaceRegion);
	CHECK(stock[Healthy].bars.find(L"80/80") != std::wstring::npos && !stock[Healthy].face.empty() &&
		stock[Healthy].face != stock[Wounded].face && stock[Robot].face.empty(), "and words for the mouse");
	CHECK(Shows(stock[Healthy], FaceColour) && Shows(stock[Car], CarColour), "with a portrait");
	CHECK((width == 1280) != Shows(stock[Healthy], GunColour), "and the gun in the hand, but in the wide layout");
	for (std::size_t person = 1; person < People; ++person) CHECK(stock[person].dots != stock[0].dots, "everybody's panel is another one");

	// What the server says of them, to the one player who is here.
	auto team = std::make_unique<CoopCampaignTeam>();
	const char* const wrong = CaptureDedicatedCoopCampaignTeam(*team);
	if (wrong) std::printf("     %s\n", wrong);
	CHECK(!wrong && team->memberCount == People, "the team list");
	team->sessionEpoch = team->revision = 1;
	CoopBookView view;
	view.player = Player(1);
	view.strategic = true;
	std::vector<CoopMapCharacter> characters;
	Publish(view, characters);

	// From here on it is another computer: nobody there, another time, and no numbers.
	std::puts("the client draws the same");
	for (std::size_t person = 0; person < People; ++person)
	{
		TacticalActor& merc = Soldier(person);
		merc.inventory()[HANDPOS].initialize();
		merc.initialize();
		merc.identity().incarnation() = 0;
		merc.roster().active() = FALSE;
		gMercProfiles[FirstProfile + person] = MERCPROFILESTRUCT();
		gCharactersList[person].fValid = FALSE;
	}
	pVehicleList = nullptr;
	ubNumberOfVehicles = 0;
	giCarPortraits[carProfile] = 0;
	std::snprintf(gNewVehicle[carProfile].szIconFace, sizeof(gNewVehicle[carProfile].szIconFace), "INTERFACE\\testcar.sti");
	bSelectedInfoChar = -1;
	RestoreJa2CampaignClock(86400, 86400);
	const int buttons = Buttons();
	CHECK(GetCoopClientMercRecords().take(&PageOf), "the client reads the pages");

	auto list = std::make_unique<FullEngineCoopClientMapTeam>();
	auto names = std::make_unique<FullEngineCoopClientMapTeam::Names>();
	list->show(22);
	list->synchronize(team.get(), *names, true);
	CHECK(list->count() == People, "and has everybody in the list");
	const auto show = [&](std::size_t person, bool first) {
		for (std::size_t row = 0; row < list->count(); ++row)
			if (list->actor(row).slot == person) list->choose(static_cast<std::int32_t>(row));
		++guiGameCycleCounter;
		CoopClientMapCharacterView panel;
		panel.changed = ShowCoopClientMapPeople({team.get(), list.get(), Now, first ? &characters : nullptr});
		panel.contract = panel.step = true;
		const bool drawn = RenderCoopClientMapCharacter(panel);
		CHECK(drawn && CoopClientMapCharacterShown(), "the client draws stock's panel");
		return panel.changed;
	};
	(void)show(Healthy, true);
	CHECK(GetWorldTotalMin() == Minutes && CoopClientMapPeopleShown(), "with the server's clock");
	const MapCharacterPlaces there = GetMapCharacterPlaces();
	CHECK(there.Region.x == places.Region.x && there.Region.y == places.Region.y && there.Region.width == places.Region.width, "in the same place");
	const char* const who[] = {"a healthy merc", "a wounded merc of M.E.R.C.", "a merc who sleeps", "a merc on the road", "a merc who comes from the airport",
		"a dead merc", "a merc who repairs the car", "the robot", "the car", "somebody in the car", "a merc who learns", "a captured merc"};
	for (std::size_t person = 0; person < People; ++person)
	{
		(void)show(person, false);
		CHECK(Same(stock[person], Look(places.Region), places.Region, person), who[person]);
		CHECK(!show(person, false) && Same(stock[person], Look(places.Region), places.Region, person), "and the same again when nothing is new");
	}

	std::puts("the mouse on the panel");
	(void)show(Healthy, false);
	using Part = CoopClientMapCharacterPart;
	CoopClientMapCharacterPlace place;
	const auto middle = [&](Part part) {
		CHECK(CoopClientMapCharacterPlaceOf(part, place), "a part of the panel");
		return CoopClientMapCharacterAt((place.left + place.right) / 2, (place.top + place.bottom) / 2);
	};
	for (const Part part : {Part::Contract, Part::Previous, Part::Next, Part::Face})
		CHECK(middle(part) == part, "every part is where it is drawn");
	std::int32_t left = 0, top = 0;
	const wchar_t* const tip = CoopClientMapCharacterTip((gMapStatusBarsRegion.RegionTopLeftX + gMapStatusBarsRegion.RegionBottomRightX) / 2,
		(gMapStatusBarsRegion.RegionTopLeftY + gMapStatusBarsRegion.RegionBottomRightY) / 2, left, top);
	CHECK(tip && std::wcsstr(tip, L"80/80") && left == gMapStatusBarsRegion.RegionTopLeftX, "stock's words about life, energy and morale");
	CHECK(!CoopClientMapCharacterTip(SCREEN_WIDTH - 2, SCREEN_HEIGHT - 2, left, top), "and none beside the panel");
	const TacticalEntityId healthy = team->members[Healthy].actor;
	CHECK(!ToggleCoopClientMapInventory(healthy), "nobody opens the inventory yet");
	BindCoopClientMapInventory([](TacticalEntityId merc) { ToggledFor = merc; });
	CHECK(ToggleCoopClientMapInventory(healthy) && ToggledFor == healthy, "whoever has it is asked");
	if (width != 1280)
	{
		CHECK(middle(Part::Hand) == Part::Hand && CoopClientMapCharacterTip((place.left + place.right) / 2, (place.top + place.bottom) / 2,
			left, top), "the hand opens it, and says so");
	}
	BindCoopClientMapInventory(nullptr);

	// Stock's pre-battle panel empties the panel.
	++guiGameCycleCounter;
	CoopClientMapCharacterView covered;
	covered.changed = ShowCoopClientMapPeople({team.get(), list.get(), Now});
	covered.covered = true;
	CHECK(RenderCoopClientMapCharacter(covered) && !Shows(Look(places.Region), FaceColour) && middle(Part::Contract) == Part::Panel,
		"before a battle nobody is on it, and nothing works");

	CHECK(CoopClientMapMine(healthy) && !CoopClientMapMine({99, 1}), "whose mercs they are");
	CloseCoopClientMapPeople();
	CHECK(!CoopClientMapPeopleShown() && !CoopClientMapCharacterShown() && Buttons() == buttons && bSelectedInfoChar == -1 &&
		!gCharactersList[0].fValid && !Soldier(Healthy).roster().active() && !pVehicleList && !ubNumberOfVehicles &&
		GetWorldTotalMin() == 1440 && MapCharacterHostArrival(Soldier(OnTheRoad)) == 0, "at the end all is as before");

	// Stock's laptop takes the soldiers' places and the packs' contents for its copy of the campaign.
	std::puts("back from the laptop");
	ReleaseCoopClientStockPanels();
	CHECK(!CoopClientMercSheet(healthy) && GetCoopClientMercRecords().take(&PageOf), "nothing of the mercs was left, and their pages are news again");
	(void)show(Healthy, true);
	CHECK(Same(stock[Healthy], Look(places.Region), places.Region, Healthy), "the map's people come back as they were");
	CloseCoopClientMapPeople();

	// The map over a loaded sector, whose soldiers the battle's picture goes on changing.
	std::puts("the same over a loaded sector");
	{
		Ja2SoldierRepository& before = GetJa2SoldierRepository();
		const auto records = std::make_unique<std::array<TacticalActor, TOTAL_SOLDIERS>>();
		const auto slots = std::make_unique<std::array<TacticalActor*, TOTAL_SOLDIERS>>();
		Ja2SoldierRepository sector(records->data(), slots->data(), records->size());
		sector.initializeSlots();
		TacticalActor& fighter = *sector.resolve(Healthy);
		fighter.initialize();
		fighter.identity().id() = SoldierID{static_cast<UINT16>(Healthy)};
		fighter.identity().incarnation() = healthy.incarnation;
		fighter.roster().active() = fighter.roster().inSector() = TRUE;
		fighter.roster().team() = OUR_TEAM;
		fighter.vitals().health() = 33;
		fighter.position().gridNo() = 1234;
		BindJa2SoldierRepository(sector);
		GetCoopClientMercRecords().dress();
		const auto fights = [&] {
			return &GetJa2SoldierRepository() == &sector && fighter.roster().active() && fighter.inventory()[HANDPOS].exists() &&
				fighter.vitals().health() == 33 && fighter.position().gridNo() == 1234 && !pVehicleList && !ubNumberOfVehicles;
		};
		CHECK(fights(), "a soldier of the sector with a gun");
		const auto over = [&](std::size_t person) {
			for (std::size_t row = 0; row < list->count(); ++row)
				if (list->actor(row).slot == person) list->choose(static_cast<std::int32_t>(row));
			++guiGameCycleCounter;
			const CoopClientMapStage stage;
			CoopClientMapCharacterView panel;
			panel.changed = ShowCoopClientMapPeople({team.get(), list.get(), Now, nullptr, true});
			panel.contract = panel.step = true;
			const TacticalActor* const shown = CoopClientMapPerson(team->members[person].actor);
			CHECK(&GetJa2SoldierRepository() != &sector && shown && shown != &fighter && !fighter.inventory()[HANDPOS].exists(),
				"on the stage the map's own people have the places and the things");
			return RenderCoopClientMapCharacter(panel);
		};
		for (std::size_t person = 0; person < People; ++person)
			for (unsigned again = 0; again < 2; ++again)
			{
				CHECK(over(person) && Same(stock[person], Look(places.Region), places.Region, person), who[person]);
				CHECK(fights(), "and off it the sector has its soldier back");
			}
		CoopClientMapPeopleMakeRoom();
		CHECK(CoopClientMapPeopleShown(), "the battle's next picture finds nobody in its places");
		CloseCoopClientMapPeople();
		CHECK(!CoopClientMapPeopleShown() && !CoopClientMapCharacterShown() && Buttons() == buttons && fights() &&
			GetWorldTotalMin() == 1440, "and the map goes as it came");
		GetCoopClientMercRecords().undress();
		CHECK(!fighter.inventory()[HANDPOS].exists(), "the gun is the records' again");
		BindJa2SoldierRepository(before);
	}
	GetCoopClientMercRecords().clear();
	Levels();
	CHECK(GetGameContext().commands().empty() && GetGameContext().commandJournal().size() == 0, "nothing of all this is an order");
	return failures ? 1 : 0;
}

// One order for several mercs, as the server carries it out.
int Orders()
{
	CHECK(InitializeMemoryManager(), "memory");
	// What the militia cost goes into the campaign's book.
	Folder folder;
	{
		constexpr INT32 money = 5000;
		std::ofstream book(folder.root / "TEMP" / "finances.dat", std::ios::binary);
		book.write(reinterpret_cast<const char*>(&money), sizeof(money));
	}
	CHECK(InitializeFileManager(NULL) && Mount(folder.root), "files");
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	[[maybe_unused]] const auto screen = OverrideCurrentScreen(MAP_SCREEN);
	gTacticalStatus.fDidGameJustStart = FALSE;
	gTacticalStatus.fEnemyInSector = FALSE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	gGameOptions.fNewTraitSystem = FALSE;
	gGameExternalOptions.fDisease = FALSE;
	gGameOptions.ubSquadSize = 6;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	RestoreJa2CampaignClock(Now, Now);
	SetJa2TacticalWorldSector(0, 0, -1);
	SetPendingNewScreen(NO_PENDING_SCREEN);
	SetSelectedDestChar(-1);
	gusSelectedSoldier = NOBODY;
	for (auto& sector : SectorInfo) for (auto& terrain : sector.ubTraversability) terrain = ROAD;
	InitSquads();
	// Three of the first player's: two tired and wounded, one neither. The fourth is the other's.
	for (std::size_t slot = 0; slot < 4; ++slot)
	{
		TacticalActor& merc = Hire(slot, NO_ASSIGNMENT);
		const bool fresh = slot == 1;
		merc.vitals().health() = static_cast<INT8>(fresh ? 80 : 50);
		merc.vitals().maximumBreath() = merc.vitals().breath() = static_cast<INT8>(fresh ? 100 : 50);
		CHECK(AddCharacterToSquad(&merc, SQUAD_1), "in the first squad");
		merc.employment().mercenaryType() = MERC_TYPE__AIM_MERC;
		merc.employment().endTime() = static_cast<INT32>(Minutes + 500);
		gMercProfiles[merc.identity().profile()].sSalary = 1000;
		gMercProfiles[merc.identity().profile()].uiWeeklySalary = 6000;
		gMercProfiles[merc.identity().profile()].uiBiWeeklySalary = 11000;
	}
	const auto id = [](std::size_t slot) { return GetJa2TacticalEntityId(Soldier(slot)); };
	CoopBookView one, two;
	one.player = Player(1); two.player = Player(2);
	one.strategic = two.strategic = true;
	one.owners = two.owners = {{id(0), Player(1)}, {id(1), Player(1)}, {id(2), Player(1)}, {id(3), Player(2)}};

	const auto send = [&](const CoopBookView& view, const CoopMapGroupOrder& order) {
		CoopBookWriter written;
		WriteCoopMapGroupOrder(written, order);
		CoopBookOrder bytes;
		bytes.kind = CoopMapGroupOrderKind;
		bytes.bytes = written.bytes();
		return RunDedicatedCoopMapGroup(view, bytes);
	};
	const auto assign = [&](DedicatedCoopAssignmentKind kind, std::size_t first, std::vector<std::size_t> others) {
		CoopMapGroupOrder order;
		order.first = id(first);
		for (const std::size_t other : others) order.others.push_back(id(other));
		order.kind = static_cast<std::uint8_t>(kind);
		return order;
	};
	const auto some = [](CoopBookAnswer answer) { return SplitCoopMapGroupAnswer(answer.text); };
	const auto asleep = [](std::size_t slot) { return Soldier(slot).assignment().isAsleep() != FALSE; };
	const auto now = [](std::size_t slot) { return static_cast<int>(Soldier(slot).assignment().current()); };
	using Kind = DedicatedCoopAssignmentKind;

	std::puts("several go to sleep");
	CoopBookAnswer answer = send(one, assign(Kind::Rest, 0, {1, 2, 3}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer), "one of them is not tired: the player hears that some could not");
	CHECK(asleep(0) && !asleep(1) && asleep(2), "whoever can does it");
	CHECK(!asleep(3), "and the other player's merc never");
	answer = send(one, assign(Kind::Wake, 0, {2}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !some(answer) && !asleep(0) && !asleep(2), "all could wake up: nothing to tell");
	answer = send(one, assign(Kind::Rest, 1, {0}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !some(answer) && !asleep(1) && asleep(0),
		"the clicked one is not tired, and that keeps nobody up");
	answer = send(one, assign(Kind::Wake, 0, {}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !asleep(0), "one alone works too");

	std::puts("several are treated");
	answer = send(one, assign(Kind::Patient, 1, {0, 2}));
	CHECK(answer.outcome == CoopBookOutcome::Refused && now(0) == SQUAD_1 && now(2) == SQUAD_1, "the clicked one cannot: nobody does");
	answer = send(one, assign(Kind::Patient, 0, {1, 2, 3}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer) && now(0) == PATIENT && now(1) == SQUAD_1 && now(2) == PATIENT &&
		now(3) == SQUAD_1, "the healthy one and the other player's stay as they are");
	answer = send(one, assign(Kind::Squad, 0, {2}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !some(answer) && now(0) < ON_DUTY && now(2) < ON_DUTY, "and back to a squad");

	std::puts("a line of the assignment menu for several");
	CoopMapGroupOrder menu;
	menu.what = CoopMapGroupWork::Work;
	menu.first = id(2);
	menu.others = {id(0), id(1)};
	menu.work.merc = id(2);
	menu.work.x = 9; menu.work.y = 1;
	menu.work.work = CoopAssignWork::Patient;
	answer = send(one, menu);
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer) && now(2) == PATIENT && now(0) == PATIENT && now(1) == SQUAD_1,
		"the server decides it for each of them");

	std::puts("longer contracts for several");
	CoopMapGroupOrder contract;
	contract.what = CoopMapGroupWork::Contract;
	contract.first = id(0);
	contract.others = {id(1), id(3)};
	contract.kind = 2;
	LaptopSaveInfo.iCurrentBalance = 100;
	answer = send(one, contract);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail == 5 && Soldier(0).employment().endTime() == static_cast<INT32>(Minutes + 500) &&
		LaptopSaveInfo.iCurrentBalance == 100, "without the money nobody stays longer, and nothing is paid");
	contract.others = {id(1)};
	answer = send(two, contract);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail == 5,
		"the clicked one is asked as in an order for them alone, the other player's merc among the others is not");
	contract.others = {id(1), id(3)};

	std::puts("who trains together sleeps together");
	gGameExternalOptions.ubSmartTrainingSleep = gGameExternalOptions.ubSmartTrainingWake = 1;
	const auto lesson = [&](std::size_t slot, INT8 part) {
		Soldier(slot).assignment().current() = part;
		Soldier(slot).assignment().trainingStat() = STRENGTH;
	};
	lesson(0, TRAIN_TEAMMATE);
	lesson(2, TRAIN_BY_OTHER);
	answer = send(one, assign(Kind::Rest, 0, {}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && asleep(0) && asleep(2), "the pupil lies down with the teacher");
	answer = send(one, assign(Kind::Wake, 0, {}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !asleep(0) && !asleep(2), "and gets up with them");
	answer = send(one, assign(Kind::Rest, 1, {0}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && asleep(0) && !asleep(2), "but only when the teacher is the one who was clicked");
	answer = send(one, assign(Kind::Wake, 0, {}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && !asleep(0), "awake again");
	gGameExternalOptions.ubSmartTrainingSleep = gGameExternalOptions.ubSmartTrainingWake = 0;

	std::puts("militia in two sectors for one yes");
	gGameExternalOptions.iMinLoyaltyToTrain = 20;
	gGameExternalOptions.iMilitiaTrainingCost = 750;
	gGameExternalOptions.iMaxMilitiaPerSector = 20;
	gGameExternalOptions.iTrainingSquadSize = 5;
	for (const INT16 x : {INT16{9}, INT16{10}}) StrategicMap[CALCULATE_STRATEGIC_INDEX(x, 1)].bNameId = OMERTA;
	pTownNamesList[0] = OMERTA; pTownLocationsList[0] = CALCULATE_STRATEGIC_INDEX(9, 1); pTownNamesList[1] = 0;
	gfTownUsesLoyalty[OMERTA] = TRUE; gfMilitiaAllowedInTown[OMERTA] = TRUE;
	gTownLoyalty[OMERTA].fStarted = TRUE; gTownLoyalty[OMERTA].ubRating = 50;
	NUM_FACILITY_TYPES = 2;
	gFacilityTypes[1].ubTotalStaffLimit = gFacilityTypes[1].ubMilitiaTrainersAllowed = 4;
	for (const INT16 x : {INT16{9}, INT16{10}}) gFacilityLocations[SECTOR(x, 1)][1].fFacilityHere = TRUE;
	LaptopSaveInfo.iCurrentBalance = 5000;
	for (const std::size_t slot : {std::size_t{0}, std::size_t{2}})
	{
		Soldier(slot).assignment().current() = PATIENT;
		Soldier(slot).statistics().leadership() = 50;
	}
	Soldier(2).deployment().setSector(10, 1, 0);
	const auto paid = [](INT16 x) { return SectorInfo[SECTOR(x, 1)].fMilitiaTrainingPaid != FALSE; };
	CoopMapGroupOrder militia = assign(Kind::TrainMilitia, 0, {2});
	answer = send(one, militia);
	CHECK(answer.outcome == CoopBookOutcome::Refused && now(0) == PATIENT && now(2) == PATIENT && !paid(9) && !paid(10) &&
		LaptopSaveInfo.iCurrentBalance == 5000, "without a yes to the fee nobody trains, and nothing is paid");
	militia.parameter = 1;
	answer = send(one, militia);
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer) && now(0) == TRAIN_TOWN && now(2) == PATIENT && paid(9) && !paid(10) &&
		LaptopSaveInfo.iCurrentBalance == 4250, "a yes to the clicked merc's sector pays for no other");
	Soldier(0).assignment().current() = PATIENT;
	SectorInfo[SECTOR(9, 1)].fMilitiaTrainingPaid = FALSE;
	militia.parameter = CoopMapFeesOfAll;
	answer = send(one, militia);
	CHECK(answer.outcome == CoopBookOutcome::Applied && !some(answer) && now(0) == TRAIN_TOWN && now(2) == TRAIN_TOWN && paid(9) && paid(10) &&
		LaptopSaveInfo.iCurrentBalance == 2750, "a yes to the fees of all pays each sector once");
	answer = send(one, militia);
	CHECK(answer.outcome == CoopBookOutcome::Applied && LaptopSaveInfo.iCurrentBalance == 2750, "and the same order again pays nothing");
	Soldier(2).deployment().setSector(9, 1, 0);
	NUM_FACILITY_TYPES = 0;
	LaptopSaveInfo.iCurrentBalance = 100;

	std::puts("what is no order");
	CoopMapGroupOrder bad = assign(Kind::Unescort, 0, {1});
	CHECK(send(one, bad).outcome == CoopBookOutcome::Invalid, "somebody escorted is left behind alone");
	bad = assign(Kind::Rest, 0, {1});
	bad.first.incarnation += 1;
	CHECK(send(one, bad).outcome == CoopBookOutcome::Stale, "somebody who is gone");
	CoopBookView loading = one;
	loading.strategic = false;
	CHECK(send(loading, assign(Kind::Rest, 0, {1})).outcome == CoopBookOutcome::NotNow, "not while a sector loads");
	CoopBookOrder broken;
	broken.kind = CoopMapGroupOrderKind;
	broken.bytes = {1, 2, 3};
	CHECK(RunDedicatedCoopMapGroup(one, broken).outcome == CoopBookOutcome::Invalid, "nor broken bytes");

	std::puts("over a loaded sector");
	CHECK(send(one, assign(Kind::Squad, 0, {2})).outcome == CoopBookOutcome::Applied, "everybody back to a squad");
	std::vector<MAP_ELEMENT> tiles(static_cast<std::size_t>(WORLD_MAX));
	gpWorldLevelData = tiles.data();
	CHECK(RemoveCharacterFromSquads(&Soldier(2)), "one leaves the squad");
	Soldier(2).deployment().setSector(5, 5, 0);
	CHECK(AddCharacterToAnySquad(&Soldier(2)) && now(2) < ON_DUTY && now(2) != now(0), "and is somewhere else");
	SetJa2TacticalWorldSector(9, 1, 0);
	NotifyJa2TacticalWorldLoaded(1);
	CoopBookView over = one, others = two;
	over.strategic = others.strategic = false;
	over.tactical = others.tactical = true;
	over.mercs = {id(0), id(1)};
	const int squad = now(0);
	answer = send(over, assign(Kind::Patient, 0, {2}));
	CHECK(answer.outcome == CoopBookOutcome::NotNow && !answer.text.empty() && now(0) == squad && now(2) < ON_DUTY,
		"whoever stands in a battle does not lie down, and the player hears why");
	answer = send(over, assign(Kind::Patient, 2, {0}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer) && now(2) == PATIENT && now(0) == squad,
		"but whoever is somewhere else does, and the fighter keeps on");
	over.securedSector = others.securedSector = 4;
	Soldier(0).roster().inSector() = TRUE;
	answer = send(others, assign(Kind::Patient, 0, {}));
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && now(0) == squad, "in a won sector only their own player says so");
	Soldier(0).roster().inSector() = FALSE;
	answer = send(over, assign(Kind::Patient, 0, {1}));
	CHECK(answer.outcome == CoopBookOutcome::Applied && some(answer) && now(0) == PATIENT && now(1) == squad, "who does there what they can");
	answer = send(over, contract);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.detail == 5, "and a contract is looked at anywhere");
	{
		CoopBookPublisher book;
		CoopBookStore client;
		WriteDedicatedCoopMercSheets(over, book);
		for (unsigned frame = 0; frame < 40; ++frame)
			book.flush({}, 7, [&](const std::uint8_t* bytes, std::size_t size) { return client.receive(bytes, size, 7); });
		for (std::size_t slot = 0; slot < 4; ++slot)
		{
			const CoopBookPage* const written = client.page(CoopBookChapter::MercSheets, static_cast<std::uint8_t>(slot));
			CoopMercSheet sheet;
			CHECK(written && ReadCoopMercSheet(written->bytes, sheet) && sheet.merc == id(slot) && sheet.full,
				"the map over it shows everybody, wherever they are and whoever leads them");
		}
	}

	std::puts("the page");
	Soldier(3).employment().lifeInsurance() = 1;
	std::vector<CoopMapCharacter> rows;
	const auto page = [&](const CoopBookView& view) {
		CoopBookPublisher book;
		CoopBookStore client;
		WriteDedicatedCoopMapCharacter(view, book);
		for (unsigned frame = 0; frame < 4; ++frame)
			book.flush({}, 7, [&](const std::uint8_t* bytes, std::size_t size) { return client.receive(bytes, size, 7); });
		const CoopBookPage* const written = client.page(CoopBookChapter::MapCharacter, CoopMapCharacterPage);
		return written && ReadCoopMapCharacters(written->bytes, rows) && rows.size() == 4;
	};
	CHECK(page(one) && rows[0].mine && rows[1].mine && rows[2].mine && !rows[3].mine && rows[3].insured &&
		rows[0].salary[0] == 1000 && rows[0].salary[1] == 6000 && rows[0].salary[2] == 11000, "each player reads whose mercs they are");
	CHECK(page(two) && !rows[0].mine && rows[3].mine, "the other player the other way round");
	CHECK(page(over) && rows[0].mine && !rows[3].mine, "also over a loaded sector");
	CHECK(!page(loading), "but not while one loads");
	NotifyJa2TacticalWorldUnloaded();
	SetJa2TacticalWorldSector(0, 0, -1);
	gpWorldLevelData = nullptr;
	return failures ? 1 : 0;
}

int Run(int argc, char** argv)
{
	const bool orders = argc < 2 || std::strcmp(argv[1], "orders") == 0;
	// Once and before anybody asks for a number.
	if (orders) CHECK(InstallGameSimulationRandom(20261226) == GameSimulationRandomInstallError::None, "the game's own chance");
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() &&
		game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
	is_networked = is_client = is_server = false;
	gbPlayerNum = OUR_TEAM;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
	gGameExternalOptions.usHealthSubpointsToImprove = gGameExternalOptions.usStrengthSubpointsToImprove =
		gGameExternalOptions.usDexteritySubpointsToImprove = gGameExternalOptions.usAgilitySubpointsToImprove =
		gGameExternalOptions.usWisdomSubpointsToImprove = 50;
	gGameExternalOptions.usMarksmanshipSubpointsToImprove = gGameExternalOptions.usMedicalSubpointsToImprove =
		gGameExternalOptions.usMechanicalSubpointsToImprove = gGameExternalOptions.usLeadershipSubpointsToImprove =
		gGameExternalOptions.usExplosivesSubpointsToImprove = 25;
	gGameExternalOptions.usLevelSubpointsToImprove = 350;
	// A face shows what its owner gets done in an hour; stock divides by these, and no game has a 0 there.
	gGameExternalOptions.ubAssignmentUnitsPerDay = 24;
	gGameExternalOptions.ubTrainingSkillMax = 100;
	gGameExternalOptions.ubSelfTrainingDivisor = 1000;
	gGameExternalOptions.ubInstructedTrainingDivisor = 3000;
	gGameExternalOptions.ubDoctoringRateDivisor = 2400;
	gGameExternalOptions.ubRepairRateDivisor = 2500;
	gGameExternalOptions.ubCleaningRateDivisor = 500;
	APBPConstants[AP_MAXIMUM] = APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	const int result = orders ? Orders() : Pictures(std::atoi(argv[1]));
	std::printf("co-op character panel on the map, %s: %s\n", orders ? "orders" : argv[1], result ? "FAIL" : "PASS");
	return result;
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	int result = 1;
	try { result = Run(argc, argv); }
	catch (const std::exception& error) { std::printf("FAIL: %s\n", error.what()); }
	catch (...) { std::puts("FAIL: an exception"); }
	// Without the game's own end, which takes its window and its tables down in another order.
	std::_Exit(result);
}
