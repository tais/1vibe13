// Stock's own team and merc panel on the co-op client, drawn by stock, without an installed
// game: pictures of one colour each stand in for its files. What is where, what a button
// asks for, and that neither drawing nor clicking changes anything but the screen.
// Run as `640` (the old inventory), `1024` or `1280` (ten in a squad).
#include "CoopClientMercRecords.h"
#include "CoopClientStockPanels.h"
#include "CoopItemRecords.h"
#include "DedicatedCoopMercRecords.h"
#include "FullEngineCoopClientPresentationInventory.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "Button System.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "faces.h"
#include "FileMan.h"
#include "Font.h"
#include "Font Control.h"
#include "GameContext.h"
#include "gameloop.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "himage.h"
#include "input.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Interface.h"
#include "InterfaceItemImages.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "jascreens.h"
#include "local.h"
#include "MemMan.h"
#include "mousesystem.h"
#include "Overhead.h"
#include "Points.h"
#include "Radar Screen.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Sys Globals.h"
#include "sysutil.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Timer Control.h"
#include "timer.h"
#include "Vehicles.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "Weapons.h"
#include "worlddef.h"
#include "World Tile Map.h"
#include "worldman.h"
#include "connect.h"

#include <Multiplayer/CoopTurnProgress.h>

#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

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
#include <map>
#include <string>
#include <thread>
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

extern CHAR16 ItemNames[MAXITEMS][80];
extern MOUSE_REGION gSMInvRegion[];
extern MOUSE_REGION gTEAM_FaceRegions[];
extern MOUSE_REGION gTEAM_FirstHandInv[];
extern MOUSE_REGION gTEAM_SecondHandInv[];
extern MOUSE_REGION gTEAM_EnemyIndicator[];
extern MOUSE_REGION gSMInvCamoRegion, gSM_SELMERCMoneyRegion;
extern INT32 PROG_BAR_START_Y;
extern BOOLEAN gfPauseDueToPlayerGamePause;
extern BOOLEAN gfRenderFullThisFrame;

namespace
{
using namespace CoopSession;
using Action = TacticalPanelAction;

int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %d: %s\n", __LINE__, message); ++failures; } } while (false)

// The colours of the pictures that are looked for.
constexpr UINT32 FaceColour = FROMRGB(200, 40, 40), GunColour = FROMRGB(40, 200, 40), KitColour = FROMRGB(40, 40, 200),
	ClosedColour = FROMRGB(200, 200, 40), BarColour = FROMRGB(40, 200, 200), OthersColour = FROMRGB(200, 40, 200),
	PanelColour = FROMRGB(90, 90, 90), SkullColour = FROMRGB(240, 240, 240),
	WheelColour = FROMRGB(250, 140, 20), OtherColour = FROMRGB(120, 70, 20);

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
	std::filesystem::path root = std::filesystem::temp_directory_path() / ("ja2-stock-panels-" +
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
	auto* const profile = new vfs::CVirtualProfile(L"_PANELS_TEST", vfs::Path(root.c_str()), true);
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
	// What stock loads when it starts (InitializeTacticalInterface).
	for (const char* const name : {"newicons3", "door_op2", "hatch", "Silhouettes", "button_frame", "aimcubes", "aimbars",
		"burst1", "fish", "RoleIcons", "squadpanel", "portraiticons", "AssignmentIcons", "radio", "radio2", "communicationpopup",
		"communicationpopup_2", "itemgrid"})
		small(name);
	Picture(root / "INTERFACE" / "IN_TEXT.STI", 1, 16, 16, OtherColour, false);
	Picture(root / "INTERFACE" / "mdguns.sti", 4, 20, 12, GunColour);
	for (const char* const name : {"mdp1items", "mdp2items", "mdp3items"})
		Picture(root / "INTERFACE" / (std::string(name) + ".sti"), 4, 20, 12, KitColour);
	small("p_close", ClosedColour);
	small("p_dead", SkullColour);
	small("inventor", WheelColour);
	// And with each of the panels.
	for (const char* const name : {"inventory_gold_front", "inv_frn", "secondary_gun_hidden", "Bars", "inventory_buttons",
		"invadd-ons", "inventory_buttons_2", "backpack_buttons", "gold_front", "bottom_bar_buttons", "inventory_figure_large_male",
		"inventory_figure_large_male_H", "inventory_normal_male", "inventory_normal_male_H", "inventory_figure_female",
		"inventory_figure_female_H", "inventory_figure_Vehicle", "inventory_figure_Vehicle_h", "gold_key_button",
		"ItemInfoAdvancedIcons"})
		small(name);
	// These two lie under everything of theirs, as large as stock's: what is no longer there must be gone.
	// Each way to carry things has a picture of its own in there.
	const auto ground = [&](const char* name, int width, int height) {
		Picture(root / "INTERFACE" / (std::string(name) + ".sti"), 4, width, height, PanelColour, true, width);
	};
	ground("inventory_bottom_panel", 640, 200);
	ground("inventory_bottom_panel_800x600", 800, 200);
	ground("inventory_bottom_panel_1024x768", 1024, 200);
	ground("bottom_bar", 640, 120);
	for (const char* const name : {"bottom_bar_8_800x600", "bottom_bar_800x600"}) ground(name, 800, 120);
	for (const char* const name : {"bottom_bar_10_1024x768", "bottom_bar_8_1024x768", "bottom_bar_1024x768"}) ground(name, 1024, 120);
	for (const char* const size : {"", "_800x600", "_1024x768"})
	{
		small((std::string("rect") + size).c_str(), OthersColour);
		small((std::string("timebargreen") + size).c_str(), BarColour);
		small((std::string("timebaryellow") + size).c_str(), BarColour);
	}
	for (const char* const name : {"12", "13", "14", "15"})
		Picture(root / "FACES" / (std::string(name) + ".sti"), 8, 48, 43, FaceColour);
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

PIXEL At(int x, int y)
{
	UINT32 pitch = 0;
	const BYTE* const bytes = LockVideoSurface(FRAME_BUFFER, &pitch);
	PIXEL pixel{};
	if (bytes && x >= 0 && y >= 0 && x < SCREEN_WIDTH && y < SCREEN_HEIGHT)
		pixel = reinterpret_cast<const PIXEL*>(bytes + static_cast<std::size_t>(y) * pitch)[x];
	if (bytes) UnLockVideoSurface(FRAME_BUFFER);
	return pixel;
}
// Stock's shade tables darken a face by one step in 256, also in full light.
bool Shows(int x, int y, UINT32 colour)
{
	const auto there = static_cast<UINT32>(At(x, y)), wanted = static_cast<UINT32>(Get16BPPColor(colour));
	bool same = true;
	for (unsigned part = 0; part < 32; part += 8)
		same = same && std::abs(static_cast<int>(there >> part & 255) - static_cast<int>(wanted >> part & 255)) <= 1;
	if (!same) std::printf("     at %d,%d: %08x, not %08x\n", x, y, static_cast<unsigned>(At(x, y)),
		static_cast<unsigned>(Get16BPPColor(colour)));
	return same;
}
// A small picture in the middle of its place; what is written over it stands at the edges.
bool Shows(const MOUSE_REGION& region, UINT32 colour)
{
	return Shows((region.RegionTopLeftX + region.RegionBottomRightX) / 2, (region.RegionTopLeftY + region.RegionBottomRightY) / 2, colour);
}

void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (StackedObjectData& stack : object.objectStack) stack.data.objectStatus = condition;
}

void MakeItems()
{
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[SW38].usItemClass = IC_GUN;
	Item[SW38].ubGraphicType = 0;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[FIRSTAIDKIT].ubGraphicType = 1;
	Item[FIRSTAIDKIT].ubPerPocket = 4;
	for (std::size_t at = 0; at < 9; ++at) ItemNames[SW38][at] = L"Revolver"[at];
	Weapon[SW38].ubShotsPer4Turns = 10;
	Weapon[SW38].ubMagSize = 6;
	Weapon[SW38].usRange = 150;
	Weapon[SW38].ubImpact = 20;
	Weapon[SW38].ubShotsPerBurst = 3;
	APBPConstants[DEFAULT_APS] = 100;
	APBPConstants[DEFAULT_AIMSKILL] = 80;
	APBPConstants[AP_MAXIMUM] = 100;
	if (LoadBearingEquipment.empty()) LoadBearingEquipment.resize(1);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	if (LBEPocketType.size() < 4) LBEPocketType.resize(4);
	for (auto& type : LBEPocketType) if (type.ItemCapacityPerSize.size() < 2) type.ItemCapacityPerSize.assign(2, 4);
}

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
	page.chapter = chapter;
	page.number = static_cast<std::uint8_t>(number);
	page.bytes = std::move(bytes);
	++page.revision;
}

constexpr std::size_t Mercs = 4;
constexpr TacticalEntityId Id(std::size_t merc) { return {static_cast<std::uint16_t>(merc), static_cast<std::uint32_t>(101 + merc)}; }
// The third is the teammate's, the fourth is in another squad.
constexpr std::array<TacticalEntityId, 3> Mine{{Id(0), Id(1), Id(3)}};

void Dress(TacticalActor& soldier, std::size_t merc, INT32 grid)
{
	soldier.initialize();
	soldier.identity().id() = SoldierID{static_cast<UINT16>(merc)};
	soldier.identity().incarnation() = Id(merc).incarnation;
	soldier.identity().profile() = static_cast<UINT8>(12 + merc);
	soldier.identity().bodyType() = REGMALE;
	soldier.roster().active() = soldier.roster().inSector() = TRUE;
	soldier.roster().team() = OUR_TEAM;
	soldier.animationPlayback().state() = STANDING;
	soldier.position().gridNo() = grid;
	soldier.position().direction() = SOUTH;
	soldier.vitals().health() = soldier.vitals().maximumHealth() = 80;
	soldier.vitals().breath() = soldier.vitals().maximumBreath() = 100;
	soldier.actionPoints().current() = 60;
	soldier.renderBindings().faceIndex() = -1;
	soldier.assignment().current() = merc == 3 ? SQUAD_2 : SQUAD_1;
}

TacticalWorldSnapshot Battle(INT32 grid, std::uint8_t team, std::int16_t firstLife = 80, bool fight = true)
{
	std::vector<TacticalActorSnapshot> actors;
	for (std::size_t merc = 0; merc < Mercs; ++merc)
	{
		TacticalActorSnapshot actor;
		actor.id = Id(merc);
		actor.profile = static_cast<std::uint16_t>(12 + merc);
		actor.team = OUR_TEAM;
		actor.grid = grid + static_cast<INT32>(merc);
		actor.direction = 2;
		actor.stance = TacticalStance::Standing;
		actor.actionPoints = 60;
		actor.life = merc == 0 ? firstLife : 80;
		actor.maximumLife = 80;
		actor.breath = actor.maximumBreath = 100;
		actor.active = actor.inSector = true;
		actors.push_back(actor);
	}
	TacticalTurnSnapshot turn;
	turn.turnBased = turn.inCombat = fight;
	turn.activeTeam = team;
	turn.serial = 7;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(1, {static_cast<std::uint16_t>(WORLD_COLS), static_cast<std::uint16_t>(WORLD_ROWS)}, {9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}}, turn,
		std::move(actors), std::vector<TacticalDoorSnapshot>{}, snapshot) == TacticalSnapshotCreateError::None, "a picture of the battle");
	return snapshot;
}

const wchar_t* TurnWords(CoopClientTurnBar bar, std::uint8_t)
{
	return bar == CoopClientTurnBar::Others ? L"ENEMY TURN" : L"PLAYER TURN";
}

CoopClientStockPanelsView View;
bool Frame()
{
	++guiGameCycleCounter;
	gfRenderFullThisFrame = FALSE;
	PrepareCoopClientStockPanels(View);
	const bool drawn = RenderCoopClientStockPanels();
	RenderCoopClientStockPanelTips();
	return drawn;
}

CoopClientPanelPress Click(int x, int y, bool right = false)
{
	InputAtom event{};
	event.uiParam = static_cast<UINT32>(y) << 16 | static_cast<UINT32>(x);
	CoopClientPanelPress press;
	(right ? gfRightButtonState : gfLeftButtonState) = TRUE;
	event.usEvent = right ? RIGHT_BUTTON_DOWN : LEFT_BUTTON_DOWN;
	(void)HandleCoopClientStockPanelsInput(event, press);
	CHECK(press.action == Action::None, "a button says something when it is let go, not before");
	(right ? gfRightButtonState : gfLeftButtonState) = FALSE;
	event.usEvent = right ? RIGHT_BUTTON_UP : LEFT_BUTTON_UP;
	(void)HandleCoopClientStockPanelsInput(event, press);
	return press;
}

bool Works(Action action, TacticalEntityId merc)
{
	CoopClientPanelButton button;
	if (!CoopClientStockPanelButton(action, button))
	{
		std::printf("     no button %u\n", static_cast<unsigned>(action));
		return false;
	}
	const bool inside = button.left >= 0 && button.right < SCREEN_WIDTH && button.top >= gsVIEWPORT_WINDOW_END_Y &&
		button.bottom < SCREEN_HEIGHT;
	const CoopClientPanelPress press = Click((button.left + button.right) / 2, (button.top + button.bottom) / 2);
	const bool good = inside && button.enabled && press.action == action && press.merc == merc;
	if (!good) std::printf("     button %u: at %d,%d %s, pressed %u for %u\n", static_cast<unsigned>(action), button.left, button.top,
		button.enabled ? "enabled" : "disabled", static_cast<unsigned>(press.action), press.merc.slot);
	return good;
}

// Everything of the campaign the panels could have touched.
std::vector<std::uint8_t> Campaign()
{
	std::vector<std::uint8_t> bytes;
	const auto add = [&](const std::vector<std::uint8_t>& more) { bytes.insert(bytes.end(), more.begin(), more.end()); };
	auto& repository = GetJa2SoldierRepository();
	for (std::size_t merc = 0; merc < Mercs; ++merc)
	{
		TacticalActor& soldier = *repository.resolve(merc);
		add(WriteCoopMercSheet(CaptureCoopMercSheet(soldier, true, true)));
		for (const auto& page : WriteCoopMercItems(CaptureCoopMercItems(soldier, true), BIGPOCK1POS)) add(page);
		bytes.push_back(static_cast<std::uint8_t>(soldier.vitals().health()));
		bytes.push_back(static_cast<std::uint8_t>(soldier.actionPoints().current()));
		bytes.push_back(static_cast<std::uint8_t>(soldier.animationPlayback().state()));
		Put32(bytes, static_cast<std::size_t>(soldier.position().gridNo()));
	}
	Put32(bytes, LBEArray.size());
	Put32(bytes, GetGameContext().commands().empty() ? 0 : 1);
	Put32(bytes, GetGameContext().commandJournal().size());
	return bytes;
}

int Buttons() { return static_cast<int>(std::count_if(ButtonList.begin(), ButtonList.end(), [](const GUI_BUTTON* button) { return button != nullptr; })); }

void TeamPanel(INT32 grid)
{
	std::puts("the team panel");
	TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	const std::vector<std::uint8_t> before = Campaign();
	CHECK(Frame() && CoopClientStockPanelsShown() && !CoopClientMercPanelShown(), "stock draws its team panel");
	CHECK(gsVIEWPORT_WINDOW_END_Y == SCREEN_HEIGHT - 120, "and takes its own height from the world");
	for (std::size_t merc = 0; merc < 3; ++merc)
	{
		std::int32_t x = 0, y = 0;
		CoopClientPanelPart part{};
		CHECK(CoopClientStockPanelMercPoint(Id(merc), x, y) && Shows(x, y, FaceColour) &&
			CoopClientStockPanelMercAt(x, y, part) == Id(merc) && part == CoopClientPanelPart::Face, "the squad, each in the own place");
		CHECK(CoopClientStockPanelsAt(x, y), "which is on the panel");
	}
	std::int32_t x = 0, y = 0;
	CHECK(!CoopClientStockPanelMercPoint(Id(3), x, y), "whoever is in another squad is not here");
	CHECK(Shows(gTEAM_FirstHandInv[0], GunColour) && Shows(gTEAM_FirstHandInv[2], GunColour), "what they hold, the teammate's merc too");
	CoopClientPanelPart part{};
	CHECK(CoopClientStockPanelMercAt((gTEAM_FirstHandInv[0].RegionTopLeftX + gTEAM_FirstHandInv[0].RegionBottomRightX) / 2,
		(gTEAM_FirstHandInv[0].RegionTopLeftY + gTEAM_FirstHandInv[0].RegionBottomRightY) / 2, part) == Id(0) &&
		part == CoopClientPanelPart::FirstHand, "the hand is the hand's place");
	CHECK(Shows(gTEAM_FaceRegions[3].RegionTopLeftX + 2, gTEAM_FaceRegions[3].RegionTopLeftY + 2, ClosedColour), "an empty place is closed");
	CHECK(!CoopClientStockPanelsAt(10, 10) && !CoopClientStockPanelMercAt(10, 10, part).valid(), "the world is not on the panel");

	CHECK(gTacticalStatus.combatUI.fInTopMessage && gsVIEWPORT_WINDOW_START_Y > 0 && Shows(xResOffset + 2, 2, BarColour),
		"stock's bar at the top says whose turn it is");
	CHECK(gTEAM_FirstHandInv[0].FastHelpText && std::wcsstr(gTEAM_FirstHandInv[0].FastHelpText, L"Revolver"), "and stock's tooltip what the gun is");

	CHECK(Works(Action::EndTurn, {}) && Works(Action::Map, {}) && Works(Action::Squads, {}), "every button of the team panel tells its own");
	CHECK(!CoopClientSquadListShown() && CoopClientStockPanelsNextSquad() == Id(3), "the next squad is the one of my fourth merc");
	CHECK(CoopClientStockPanelMercPoint(Id(0), x, y) && Click(x, y).action == Action::None && Click(x, y, true).action == Action::None,
		"a face is no button: the client finds who it is itself");

	CHECK(Frame() && CoopClientStockPanelsShown(), "once more");
	++guiGameCycleCounter;
	PrepareCoopClientStockPanels(View);
	CHECK(CoopClientStockPanelsStay(), "with nothing new the panel stays as it is");
	CHECK(RenderCoopClientStockPanels() && Shows(gTEAM_FirstHandInv[0], GunColour), "and is still there");

	// Stock's word over the face of a merc who can go on.
	CHECK(CoopClientStockPanelMercPoint(Id(1), x, y) && Shows(x, y, FaceColour), "a face");
	const FACETYPE& face = gFacesData[GetJa2SoldierRepository().resolve(1)->renderBindings().faceIndex()];
	View.goesOn = Id(1);
	View.goesOnWord = L"Cont";
	CHECK(Frame() && !Shows(x, y, FaceColour) && face.fDisplayTextOver == FACE_DRAW_TEXT_OVER && face.zDisplayText[3] == L't' &&
		CoopClientStockPanelMercPoint(Id(0), x, y) && Shows(x, y, FaceColour), "says so, and no other");
	++guiGameCycleCounter;
	PrepareCoopClientStockPanels(View);
	CHECK(CoopClientStockPanelsStay(), "once is enough");
	View.goesOn = {};
	CHECK(Frame() && CoopClientStockPanelMercPoint(Id(1), x, y) && Shows(x, y, FaceColour) && face.fDisplayTextOver != FACE_DRAW_TEXT_OVER,
		"and not when the mouse is gone");

	TacticalWorldSnapshot theirs = Battle(grid, ENEMY_TEAM);
	View.snapshot = &theirs;
	++View.revision;
	CHECK(Frame() && Shows(xResOffset + 2, 2, OthersColour), "the enemy's turn has another bar");
	const auto reaches = [](int percent) {
		return At((SCREEN_WIDTH - xResSize) / 2 + 5 + (xResSize - 13) * percent / 100, PROG_BAR_START_Y + 4) == Get16BPPColor(OthersColour);
	};
	CHECK(!reaches(30), "nobody of them has begun, as far as this player knows");
	View.progress = {4, 3};
	CHECK(Frame() && reaches(30) && !reaches(90), "the third of four is at it: the bar goes past the half");
	View.progress = {4, 4};
	CHECK(Frame() && reaches(70), "and on with the next");
	View.progress = {};
	CHECK(Frame() && reaches(70), "without a word it stays");
	CoopClientPanelButton button;
	CHECK(CoopClientStockPanelButton(Action::EndTurn, button) && !button.enabled &&
		Click((button.left + button.right) / 2, (button.top + button.bottom) / 2).action == Action::None, "and nobody can end it");
	View.snapshot = &battle;
	++View.revision;
	CHECK(Frame(), "our turn again");
	CHECK(Campaign() == before, "all this changed nobody and nothing");
}

void SquadList(INT32 grid)
{
	std::puts("the squad list");
	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	View.merc = {};
	View.selected = Id(0);
	++View.revision;
	const std::vector<std::uint8_t> before = Campaign();
	const int x = RADAR_WINDOW_TM_X + 4, first = RADAR_WINDOW_TM_Y + 3;
	CHECK(Frame() && !CoopClientSquadListShown() && !CoopClientStockPanelsAt(x, first), "the radar's place is the radar's");
	ToggleCoopClientSquadList();
	CHECK(Frame() && CoopClientSquadListShown() && CoopClientStockPanelsAt(x, first) && fRenderRadarScreen == TRUE,
		"the squads stand there instead, and stock's own flag stays");
	RenderCoopClientSquadList();
	int second = first;
	while (second < SCREEN_HEIGHT && SquadListRowForStaticPresentation(2, static_cast<INT16>(x), static_cast<INT16>(second)) != 1) ++second;
	CHECK(second < SCREEN_HEIGHT, "a row for each of the two squads here");
	CoopClientPanelPress press = Click(x, second + 2);
	CHECK(press.action == Action::Squads && press.target == Id(3) && !CoopClientSquadListShown(),
		"a click on one leads to its first merc, and the list goes");
	ToggleCoopClientSquadList();
	CHECK(Frame() && CoopClientSquadListShown(), "once more");
	ToggleCoopClientSquadList();
	CHECK(!CoopClientSquadListShown(), "the button sends it away too");

	CHECK(CoopClientStockPanelsStep(Id(0), true, true) == Id(1) && CoopClientStockPanelsStep(Id(1), true, true) == Id(3) &&
		CoopClientStockPanelsStep(Id(0), false, true) == Id(1), "Space leads past the teammate's merc, the wheel back round the squad");
	CHECK(CoopClientStockPanelsSquadByKey(1) == Id(3) && !CoopClientStockPanelsSquadByKey(2).valid() &&
		CoopClientStockPanelsSquadOf(Id(3)) == 1 && CoopClientStockPanelsFace(2) == Id(2), "the keys for squads and faces");
	std::int32_t faceX = 0, faceY = 0, otherX = 0, otherY = 0;
	MoveCoopClientStockPanelsFace(Id(0), true);
	CHECK(Frame() && CoopClientStockPanelMercPoint(Id(0), faceX, faceY) && CoopClientStockPanelMercPoint(Id(1), otherX, otherY) &&
		otherX < faceX && CoopClientStockPanelsFace(0) == Id(1), "Ctrl and an arrow: the two have changed places");
	MoveCoopClientStockPanelsFace(Id(1), false);
	CHECK(CoopClientStockPanelsFace(0) == Id(1), "at the end of the row there is nowhere to go");
	SortCoopClientStockPanelsFaces(0);
	CHECK(Frame() && CoopClientStockPanelsFace(0) == Id(0), "and back in stock's order");

	// Stock's number of the enemies a merc sees.
	const MOUSE_REGION& number = gTEAM_EnemyIndicator[0];
	const int numberX = (number.RegionTopLeftX + number.RegionBottomRightX) / 2,
		numberY = (number.RegionTopLeftY + number.RegionBottomRightY) / 2;
	CoopClientPanelPart part{};
	CHECK(CoopClientStockPanelMercAt(numberX, numberY, part) == Id(0) && part == CoopClientPanelPart::Face, "nobody in sight: a part of the face");
	GetJa2SoldierRepository().resolve(0)->awareness().opponentCount() = 2;
	CHECK(CoopClientStockPanelMercAt(numberX, numberY, part) == Id(0) && part == CoopClientPanelPart::Enemies, "two in sight: their number");
	GetJa2SoldierRepository().resolve(0)->awareness().opponentCount() = 0;

	// Under the overhead map, and in a pause.
	const BOOLEAN pause = gfPauseDueToPlayerGamePause;
	View.covered = View.paused = true;
	CoopClientPanelButton button;
	CHECK(Frame() && CoopClientStockPanelButton(Action::EndTurn, button) && !button.enabled &&
		CoopClientStockPanelButton(Action::Squads, button) && !button.enabled, "with something over the battle the buttons are off");
	CHECK(gfPauseDueToPlayerGamePause == pause, "only stock's clock is told of the pause");
	View.covered = View.paused = false;
	CHECK(Frame() && CoopClientStockPanelButton(Action::EndTurn, button) && button.enabled, "and on again");
	CHECK(Campaign() == before, "nothing of the campaign has changed");
}

// The second merc drives, the teammate's sits beside, and what they sit in is the fourth.
void Riders(INT32 grid)
{
	std::puts("two of them ride");
	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	View.merc = {};
	View.selected = Id(1);
	++View.revision;
	const std::vector<std::uint8_t> before = Campaign();
	const auto sheetOf = [](std::size_t merc) { return *GetCoopClientMercRecords().sheet(Id(merc)); };
	const auto put = [](std::size_t merc, const CoopMercSheet& sheet) {
		Put(CoopBookChapter::MercSheets, static_cast<unsigned>(merc), WriteCoopMercSheet(sheet));
		CHECK(GetCoopClientMercRecords().take(&PageOf), "news of the merc");
	};
	const std::array<CoopMercSheet, 3> afoot{{sheetOf(1), sheetOf(2), sheetOf(3)}};
	const BOOLEAN traits = gGameOptions.fNewTraitSystem;
	gGameOptions.fNewTraitSystem = TRUE;
	constexpr int Kind = 5, Number = 2;
	for (std::size_t at = 0; at < 6; ++at) gNewVehicle[Kind].VehicleSeats[0].zSeatName[at] = L"Wheel"[at];
	CoopMercSheet driver = afoot[0], beside = afoot[1], truck = afoot[2];
	driver.status |= SOLDIER_DRIVER;
	beside.status |= SOLDIER_PASSENGER;
	truck.status |= SOLDIER_VEHICLE;
	driver.assignment = beside.assignment = VEHICLE;
	driver.vehicle = beside.vehicle = truck.vehicle = Number;
	driver.vehicleType = beside.vehicleType = Kind;
	driver.seat = 0;
	beside.seat = 1;

	put(1, driver);
	put(2, beside);
	CHECK(Frame() && CoopClientStockPanelsFace(0) == Id(1) && !CoopClientStockPanelsFace(1).valid() &&
		Shows(gTEAM_FirstHandInv[0], GunColour), "before the vehicle is here a driver is somebody in no squad");
	put(3, truck);
	CHECK(Frame() && CoopClientStockPanelsFace(0) == Id(3) && CoopClientStockPanelsFace(1) == Id(1) && CoopClientStockPanelsFace(2) == Id(2),
		"the squad of the vehicle: itself, and the ones inside by their seats");
	const auto pictured = [](const MOUSE_REGION& region) { return Shows(region.RegionTopLeftX + 2, region.RegionTopLeftY + 2, WheelColour); };
	CHECK(pictured(gTEAM_FirstHandInv[1]) && pictured(gTEAM_SecondHandInv[1]), "stock's wheel for the driver, and the way out");
	CHECK(Shows(gTEAM_FirstHandInv[2], GunColour) && pictured(gTEAM_SecondHandInv[2]), "a passenger keeps the gun");
	const auto tip = [](const MOUSE_REGION& region) { return std::wstring(region.FastHelpText ? region.FastHelpText : L""); };
	CHECK(!tip(gTEAM_FirstHandInv[1]).empty() && tip(gTEAM_FirstHandInv[1]).find(L"Revolver") == std::wstring::npos &&
		tip(gTEAM_FirstHandInv[2]).find(L"Revolver") != std::wstring::npos, "the wheel's tooltip is the vehicle's");
	CHECK(!tip(gTEAM_SecondHandInv[1]).empty() && tip(gTEAM_SecondHandInv[1]) == tip(gTEAM_SecondHandInv[2]), "both can get out");
	CHECK(tip(gTEAM_FaceRegions[1]).find(L"Wheel") != std::wstring::npos && tip(gTEAM_FaceRegions[2]).find(L"Wheel") == std::wstring::npos,
		"and the face says which seat it is");
	const auto& soldiers = GetJa2SoldierRepository();
	CHECK(!soldiers.resolve(1)->status().hasAny(SOLDIER_DRIVER) && soldiers.resolve(1)->deployment().vehicleId() == -1 &&
		soldiers.resolve(3)->vehicleState().tacticalVehicleId() == 0, "the marks were only lent");

	put(1, afoot[0]);
	put(2, afoot[1]);
	put(3, afoot[2]);
	CHECK(Frame() && CoopClientStockPanelsFace(0) == Id(0) && CoopClientStockPanelsFace(1) == Id(1) && Shows(gTEAM_FirstHandInv[1], GunColour),
		"on foot again");
	gGameOptions.fNewTraitSystem = traits;

	// The mouse is on one of them in the world.
	const auto framed = [&](std::size_t merc) {
		return (gFacesData[soldiers.resolve(merc)->renderBindings().faceIndex()].uiFlags & FACE_SHOW_WHITE_HILIGHT) != 0;
	};
	View.underMouse = Id(1);
	CHECK(Frame() && framed(1) && !framed(0) && !gfUIHandleSelectionAboveGuy, "a white frame round the face of who is under the mouse");
	View.underMouse = {};
	CHECK(Frame() && !framed(1), "and only as long");
	View.selected = Id(0);
	CHECK(Campaign() == before, "nothing of the campaign has changed");
}

void MercPanel(INT32 grid)
{
	std::puts("the merc panel");
	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	View.merc = Id(0);
	++View.revision;
	const std::vector<std::uint8_t> before = Campaign();
	CHECK(Frame() && CoopClientMercPanelShown() && gsVIEWPORT_WINDOW_END_Y == INV_INTERFACE_START_Y, "stock's merc panel");
	std::int32_t x = 0, y = 0;
	CHECK(CoopClientStockPanelMercPoint(Id(0), x, y) && Shows(x, y, FaceColour), "with the merc's face");

	// The client's own order of the inventory goes by the same places.
	FullEngineCoopClientPresentationInventoryLayout layout;
	CHECK(BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT, static_cast<std::uint16_t>(INTERFACE_WIDTH),
		UsingNewInventorySystem(), layout), "the client knows the panel");
	int compared = 0;
	for (std::size_t slot = 0; slot < layout.slots.size() && slot < NUM_INV_SLOTS; ++slot)
	{
		const auto& mine = layout.slots[slot];
		if (!mine.valid()) continue;
		++compared;
		const MOUSE_REGION& stock = gSMInvRegion[slot];
		if (stock.RegionTopLeftX != mine.left || stock.RegionTopLeftY != mine.top || stock.RegionBottomRightX != mine.right ||
			stock.RegionBottomRightY != mine.bottom)
		{
			std::printf("     slot %u: stock %d,%d-%d,%d client %d,%d-%d,%d\n", static_cast<unsigned>(slot), stock.RegionTopLeftX,
				stock.RegionTopLeftY, stock.RegionBottomRightX, stock.RegionBottomRightY, mine.left, mine.top, mine.right, mine.bottom);
			CHECK(false, "a slot lies where stock has it");
		}
	}
	CHECK(compared >= 19, "all of them");
	const auto same = [](const MOUSE_REGION& stock, const FullEngineCoopClientPassiveUiRect& mine) {
		return stock.RegionTopLeftX == mine.left && stock.RegionTopLeftY == mine.top &&
			stock.RegionBottomRightX == mine.right && stock.RegionBottomRightY == mine.bottom;
	};
	CHECK(same(gSMInvCamoRegion, layout.body) && same(gSM_SELMERCMoneyRegion, layout.money), "and the body and the money button");
	CHECK(layout.covered.top == gsVIEWPORT_WINDOW_END_Y, "the panel takes the clicks where stock's panel is, and none above it");
	CHECK(Shows(gSMInvRegion[HANDPOS], GunColour) && Shows(gSMInvRegion[SMALLPOCK1POS], KitColour), "what the merc carries is in its place");
	CHECK(gSMInvRegion[HANDPOS].FastHelpText && std::wcsstr(gSMInvRegion[HANDPOS].FastHelpText, L"Revolver"), "with stock's tooltip");

	for (const Action action : {Action::EndTurn, Action::Map, Action::Options, Action::StanceDown, Action::Climb, Action::Stealth,
		Action::FireMode, Action::Look, Action::HandCursor, Action::Talk, Action::Mute, Action::ViewLevel, Action::PreviousMerc,
		Action::NextMerc})
		CHECK(Works(action, Id(0)), "every button of the merc panel tells its own, and of whom");
	CoopClientPanelButton arrow;
	CHECK(CoopClientStockPanelButton(Action::NextMerc, arrow) &&
		Click((arrow.left + arrow.right) / 2, (arrow.top + arrow.bottom) / 2).target == Id(1), "and an arrow where it leads");
	CoopClientPanelButton button;
	CHECK(CoopClientStockPanelButton(Action::StanceUp, button) && !button.enabled, "nobody stands up who stands");
	Weapon[SW38].ubShotsPerBurst = 0;
	++View.revision;
	CHECK(Frame() && CoopClientStockPanelButton(Action::FireMode, button) && !button.enabled, "a revolver has one way to fire");
	Weapon[SW38].ubShotsPerBurst = 3;
	++View.revision;
	CHECK(Frame() && CoopClientStockPanelButton(Action::FireMode, button) && button.enabled, "a gun with a burst has more");
	const MOUSE_REGION& hand = gSMInvRegion[HANDPOS];
	CHECK(Click((hand.RegionTopLeftX + hand.RegionBottomRightX) / 2, (hand.RegionTopLeftY + hand.RegionBottomRightY) / 2).action == Action::None &&
		GetJa2SoldierRepository().resolve(0)->inventory()[HANDPOS].exists() && !gpItemPointer, "stock takes nothing out of a slot");

	// The gun hangs on the cursor.
	View.heldSlot = HANDPOS;
	CHECK(Frame() && !(At((hand.RegionTopLeftX + hand.RegionBottomRightX) / 2, (hand.RegionTopLeftY + hand.RegionBottomRightY) / 2) ==
		Get16BPPColor(GunColour)) && GetJa2SoldierRepository().resolve(0)->inventory()[HANDPOS].exists(),
		"what hangs on the cursor is gone from the picture, not from the merc");
	CHECK(!gpItemPointer, "and stock's own cursor item was only lent");
	View.heldSlot = 65535;
	CHECK(Frame() && Shows(gSMInvRegion[HANDPOS], GunColour), "and back");

	// One of two kits: the other still lies in the pocket.
	View.holder = Id(0);
	View.heldSlot = SMALLPOCK1POS;
	View.heldCount = 1;
	const OBJECTTYPE& kits = GetJa2SoldierRepository().resolve(0)->inventory()[SMALLPOCK1POS];
	CHECK(Frame() && Shows(gSMInvRegion[SMALLPOCK1POS], KitColour) && kits.ubNumberOfObjects == 2 && !gpItemPointer,
		"what is left of a stack is still shown, and the merc has them all");
	View.heldCount = 2;
	CHECK(Frame() && kits.ubNumberOfObjects == 2 && !gpItemPointer && CoopClientMercPanelInReach(), "and all of them in the hand");
	// The panel of another merc behind the cursor.
	View.merc = Id(1);
	CHECK(Frame() && CoopClientMercPanelShown() && CoopClientMercPanelInReach() && !gpItemPointer, "the one beside takes it");
	GetJa2SoldierRepository().resolve(1)->position().gridNo() = grid + 25;
	++View.revision;
	CHECK(Frame() && CoopClientMercPanelShown() && !CoopClientMercPanelInReach() && !gpItemPointer, "one far away does not");
	GetJa2SoldierRepository().resolve(1)->position().gridNo() = grid + 1;
	++View.revision;
	View.holder = {};
	View.heldSlot = 65535;
	View.heldCount = 0;
	CHECK(Frame() && CoopClientMercPanelInReach(), "with nothing held nobody is too far away");

	View.merc = Id(1);
	CHECK(Frame() && CoopClientMercPanelShown() && CoopClientStockPanelMercPoint(Id(1), x, y) && !CoopClientStockPanelMercPoint(Id(0), x, y) &&
		Works(Action::NextMerc, Id(1)), "the next merc in the same panel");

	// The client's soldiers are exchanged under the open panel with every picture of the battle.
	GetCoopClientMercRecords().undress();
	for (std::size_t merc = 0; merc < Mercs; ++merc)
		Dress(*GetJa2SoldierRepository().resolve(merc), merc, grid + static_cast<INT32>(merc));
	GetCoopClientMercRecords().dress();
	++View.revision;
	CHECK(Frame() && CoopClientStockPanelMercPoint(Id(1), x, y) && Shows(x, y, FaceColour) && Shows(gSMInvRegion[HANDPOS], GunColour),
		"new soldiers, the same panel");
	CHECK(Campaign() == before, "and nothing of the campaign has changed");
	View.merc = {99, 1};
	CHECK(Frame() && !CoopClientMercPanelShown() && CoopClientMercPanelMissing(),
		"for somebody without a panel stock's team panel stays, and the client knows that nothing is open");
	View.merc = {};
	CHECK(Frame() && !CoopClientMercPanelShown() && !CoopClientMercPanelMissing() &&
		gsVIEWPORT_WINDOW_END_Y == SCREEN_HEIGHT - 120, "back to the team");
}

// Stock's skull hangs in the place of a merc who dies, and then the place is free.
void Death(INT32 grid)
{
	std::puts("a merc dies");
	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM, 0);
	GetJa2SoldierRepository().resolve(0)->vitals().health() = 0;
	View.snapshot = &battle;
	View.selected = Id(1);
	++View.revision;
	std::int32_t x = 0, y = 0;
	CHECK(Frame() && CoopClientStockPanelMercPoint(Id(0), x, y), "the merc is still there");
	bool skull = false, gone = false;
	for (int frame = 0; frame < 900 && !gone; ++frame)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		CHECK(Frame(), "the panel goes on");
		gone = !CoopClientStockPanelMercPoint(Id(0), x, y);
		skull = skull || (!gone && At(gTEAM_FaceRegions[0].RegionTopLeftX + 2, gTEAM_FaceRegions[0].RegionTopLeftY + 2) == Get16BPPColor(SkullColour));
	}
	CHECK(skull && gone && CoopClientStockPanelMercPoint(Id(1), x, y) && x < gTEAM_FaceRegions[1].RegionTopLeftX,
		"stock's skull, and the others close up");
	CHECK(GetJa2SoldierRepository().resolve(0)->roster().active(), "the soldier himself is the server's business");
}

// Stock's laptop fills stock's data with the campaign's own options, soldiers and packs. What the
// panels had there goes before it, and is made anew for the next battle.
void BackFromTheLaptop(INT32 grid)
{
	std::puts("back from the laptop");
	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM, 0);
	View.snapshot = &battle;
	View.merc = {};
	View.selected = Id(1);
	++View.revision;
	ReleaseCoopClientStockPanels();
	CHECK(!CoopClientStockPanelsShown() && !TacticalPanelHosted() && CoopClientMercSheet(Id(1)) == nullptr &&
		!GetJa2SoldierRepository().resolve(1)->inventory()[HANDPOS].exists(), "nothing of the panels is left in stock's data");
	gGameOptions.ubSquadSize = 10;
	CHECK(GetCoopClientMercRecords().take(&PageOf), "the same pages are news again");
	std::int32_t x = 0, y = 0;
	CHECK(Frame() && CoopClientStockPanelMercPoint(Id(1), x, y) && Shows(x, y, FaceColour) && Shows(gTEAM_FirstHandInv[0], GunColour),
		"the panel, with the face and the gun of the one who stands first now");
	// Stock gives 1024x768 the ten places too (_1280x720 comes before it in Ja2/local.h).
	CHECK(gGameOptions.ubSquadSize == (SCREEN_WIDTH == 640 ? 6 : 10), "as many places as this screen has room for");
}

int Run(int argc, char** argv)
{
	const int width = argc > 1 ? std::atoi(argv[1]) : 1024;
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() &&
		game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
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
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = width == 640 ? INVENTORY_OLD : INVENTORY_NEW;
	gGameOptions.ubAttachmentSystem = width == 640 ? ATTACHMENT_OLD : ATTACHMENT_NEW;
	gGameOptions.ubSquadSize = width == 1280 ? 10 : 6;
	gGameExternalOptions.ubNumPItems = 3;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
	MakeItems();
	if (!Start()) return 1;
	SetCurrentScreen(GAME_SCREEN);

	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a world");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts) return 1;
	std::memset(gubWorldMovementCosts, 0, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	gbPlayerNum = OUR_TEAM;
	const INT32 grid = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;

	// The team as the server tells of it; in the same process the campaign's things go first.
	for (std::size_t merc = 0; merc < Mercs; ++merc)
	{
		TacticalActor& soldier = *repository.resolve(merc);
		Dress(soldier, merc, grid + static_cast<INT32>(merc));
		// Without it the merc has no identity, and the page would name nobody.
		CHECK(AdoptJa2TacticalEntity(soldier), "a merc of the campaign");
		gMercProfiles[12 + merc].ubFaceIndex = static_cast<UINT8>(12 + merc);
		// Stock writes over a face only when it has eyes and a mouth.
		gMercProfiles[12 + merc].usEyesX = gMercProfiles[12 + merc].usEyesY = gMercProfiles[12 + merc].usMouthX = 8;
		gMercProfiles[12 + merc].usMouthY = 24;
		OBJECTTYPE& gun = soldier.inventory()[HANDPOS];
		MakeObject(gun, SW38, 1, 77);
		gun[0]->data.gun.ubGunShotsLeft = 5;
		MakeObject(soldier.inventory()[SMALLPOCK1POS], FIRSTAIDKIT, 2, 50);
		CoopMercSheet sheet = CaptureCoopMercSheet(soldier, merc != 2, true);
		sheet.name = L"Merc";
		if (sheet.full) sheet.can = CoopMercSheet::Climb | CoopMercSheet::LowerStance;
		Put(CoopBookChapter::MercSheets, static_cast<unsigned>(merc), WriteCoopMercSheet(sheet));
		auto pages = WriteCoopMercItems(CaptureCoopMercItems(soldier, merc != 2), BIGPOCK1POS);
		for (unsigned part = 0; part < pages.size(); ++part)
			Put(CoopBookChapter::MercItems, static_cast<unsigned>(merc) * CoopItemPagesPerMerc + part, std::move(pages[part]));
		Dress(soldier, merc, grid + static_cast<INT32>(merc));
	}
	CHECK(GetCoopClientMercRecords().take(&PageOf), "the client knows the team");

	const UINT32 flags = gTacticalStatus.uiFlags;
	const INT16 windowEnd = gsVIEWPORT_WINDOW_END_Y;
	const int buttons = Buttons();
	View.world = 1;
	View.revision = 1;
	View.own = Mine.data();
	View.ownCount = Mine.size();
	View.selected = Id(0);
	View.worldSeconds = 86400 + 8 * 3600;
	View.turnWords = TurnWords;
	gusSelectedSoldier = SoldierID{0};
	TeamPanel(grid);
	SquadList(grid);
	Riders(grid);
	MercPanel(grid);
	Death(grid);
	BackFromTheLaptop(grid);

	CloseCoopClientStockPanels();
	CHECK(!CoopClientStockPanelsShown() && !CoopClientStockPanelsAt(SCREEN_WIDTH / 2, SCREEN_HEIGHT - 5) && !TacticalPanelHosted() &&
		Buttons() == buttons && gTacticalStatus.uiFlags == flags && gsVIEWPORT_WINDOW_END_Y == windowEnd &&
		!gTacticalStatus.combatUI.fInTopMessage && gTeamPanel[0].ubID == NOBODY, "at the end all is as before");
	GetCoopClientMercRecords().clear();
	CHECK(game.commands().empty() && game.commandJournal().size() == 0, "nothing of all this is an order");
	std::printf("co-op client on stock's panels, %d wide: %s\n", width, failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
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
