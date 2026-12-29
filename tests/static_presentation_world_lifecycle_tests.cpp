#define SDL_MAIN_HANDLED

#include <SDL3/SDL.h>

#include "types.h"
#include "Animation Data.h"
#include "Buildings.h"
#include "CoopSectorTiles.h"
#include "DedicatedCoopSectorPicture.h"
#include "CoopClientBattleEvents.h"
#include "FileMan.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Item Types.h"
#include "Isometric Utils.h"
#include "FullEngineCoopClientPresentationStaticGeometry.h"
#include "MemMan.h"
#include "PATHAI.H"
#include "Render Fun.h"
#include "Rotting Corpses.h"
#include "SmokeEffects.h"
#include "TacticalWorldAdapter.h"
#include "Tile Animation.h"
#include "Tile Cache.h"
#include "TileDat.h"
#include "Timer Control.h"
#include "Tile Surface.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "WorldDat.h"
#include "ai.h"
#include "environment.h"
#include "himage.h"
#include "imgfmt.h"
#include "lighting.h"
#include "renderworld.h"
#include "structure.h"
#include "tiledef.h"
#include "vobject.h"
#include "worlddef.h"
#include "worldman.h"

#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>

#include <Multiplayer/CoopBattleEvents.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

// The application shell normally owns these. This focused executable links
// the production JA2 archives without sgp.cpp, matching the other headless
// engine tests.
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE;
BOOLEAN gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE;
BOOLEAN gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = { 0 };
extern BOOLEAN RandomSector[256];

extern UINT8 *gubGridNoMarkers;
extern INT32 dirDelta[8];
extern INT16 DirIncrementer[8];
extern INT8 gbNewTileSurfaceLoaded[NUMBEROFTILETYPES];

void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

namespace
{
int failures = 0;
int movementCostCallbacks = 0;

void Check(bool condition, const char* message)
{
	if (condition)
		std::printf("ok    %s\n", message);
	else
	{
		++failures;
		std::printf("FAIL  %s\n", message);
	}
	std::fflush(stdout);
}

void CountMovementCostCallback()
{
	++movementCostCallbacks;
}

bool DirectionTablesUseColumnStride(INT32 columns)
{
	const std::array<INT32, 8> expected{
		-columns, 1 - columns, 1, 1 + columns,
		columns, columns - 1, -1, -columns - 1};
	for (std::size_t direction = 0; direction < expected.size(); ++direction)
		if (dirDelta[direction] != expected[direction] ||
			DirIncrementer[direction] != expected[direction])
			return false;
	return true;
}

LEVELNODE* AllocateNode()
{
	LEVELNODE* const node = static_cast<LEVELNODE*>(MemAlloc(sizeof(LEVELNODE)));
	if (node) std::memset(node, 0, sizeof(*node));
	return node;
}

template <typename Value>
void Append(std::vector<std::uint8_t>& bytes, const Value& value)
{
	const std::size_t offset = bytes.size();
	bytes.resize(offset + sizeof(value));
	std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void AppendZeroes(std::vector<std::uint8_t>& bytes, std::size_t count)
{
	bytes.resize(bytes.size() + count, 0);
}

TacticalSectorSnapshot PresentationSector()
{
	TacticalSectorSnapshot sector{9, 10, 0, true};
	Check(AssignTacticalMapAssetKey(
		sector.mapAssetKey, "A9.dat", sizeof("A9.dat")),
		"synthetic presentation plan has a valid exact map identity");
	return sector;
}

std::vector<std::uint8_t> CompleteStaticPresentationMap(
	bool invalidLandTile = false, bool legacyRooms = false)
{
	std::vector<std::uint8_t> bytes;
	const float major = legacyRooms ? 5.0f : 8.0f;
	const std::uint8_t minor = legacyRooms ? 25 : 31;
	const std::int32_t rows = legacyRooms ? OLD_WORLD_ROWS : 1;
	const std::int32_t columns = legacyRooms ? OLD_WORLD_COLS : 2;
	const std::size_t cells = static_cast<std::size_t>(rows) * columns;
	Append(bytes, major);
	Append(bytes, minor);
	if (!legacyRooms)
	{
		Append(bytes, rows);
		Append(bytes, columns);
	}
	const std::uint32_t flags = 0x00000084u; // ambient + map lights
	const std::int32_t tileset = 0;
	const std::uint32_t legacySoldierSize = 0;
	Append(bytes, flags);
	Append(bytes, tileset);
	Append(bytes, legacySoldierSize);
	const std::size_t heights = bytes.size();
	AppendZeroes(bytes, cells * 2);
	bytes[heights] = 7;
	bytes[heights + 1] = 27; // value present in installed A9.DAT
	bytes[heights + 2] = 11;
	// Cell 0: saved map flags 0x3 and one entry in every static layer.
	const std::size_t counts = bytes.size();
	AppendZeroes(bytes, cells * 4);
	bytes[counts] = 0x31;
	bytes[counts + 1] = 0x11;
	bytes[counts + 2] = 0x11;
	bytes[counts + 3] = 0x01;
	const std::uint8_t type = 0;
	const std::uint8_t subIndex = invalidLandTile ? 2 : 1;
	Append(bytes, type);
	Append(bytes, subIndex); // land
	Append(bytes, type);
	const std::uint16_t objectSubIndex = 1;
	Append(bytes, objectSubIndex);
	for (std::size_t layer = 0; layer < 4; ++layer)
	{
		Append(bytes, type);
		const std::uint8_t one = 1;
		Append(bytes, one);
	}
	if (legacyRooms)
	{
		const std::size_t rooms = bytes.size();
		AppendZeroes(bytes, cells);
		bytes[rooms] = 30;
		bytes[rooms + 1] = 40;
	}
	else
	{
		const std::size_t rooms = bytes.size();
		AppendZeroes(bytes, cells * 2);
		const std::uint16_t firstRoom = 300;
		const std::uint16_t secondRoom = 400;
		std::memcpy(bytes.data() + rooms, &firstRoom, sizeof(firstRoom));
		std::memcpy(bytes.data() + rooms + sizeof(firstRoom),
			&secondRoom, sizeof(secondRoom));
	}
	const std::uint8_t basement = 1;
	const std::uint8_t caves = 0;
	const std::uint8_t staleMapAmbient = 4;
	Append(bytes, basement);
	Append(bytes, caves);
	Append(bytes, staleMapAmbient);
	const std::uint8_t lightColors = 1;
	const SGPPaletteEntry mapLightColor{17, 9, 3, 0};
	const std::uint16_t mapLights = 0;
	Append(bytes, lightColors);
	Append(bytes, mapLightColor);
	Append(bytes, mapLights);
	const std::size_t mapInfo = bytes.size();
	AppendZeroes(bytes, legacyRooms ? 100 : 32);
	if (legacyRooms)
	{
		const std::int16_t legacyNowhere = -1;
		for (std::size_t index = 0; index < 4; ++index)
			std::memcpy(bytes.data() + mapInfo + index * 2,
				&legacyNowhere, sizeof(legacyNowhere));
		std::memcpy(bytes.data() + mapInfo + 12,
			&legacyNowhere, sizeof(legacyNowhere));
		std::memcpy(bytes.data() + mapInfo + 14,
			&legacyNowhere, sizeof(legacyNowhere));
		bytes[mapInfo + 9] = 25;
	}
	else
	{
		for (std::size_t index = 0; index < 6; ++index)
		{
			const std::int32_t nowhere = -1;
			std::memcpy(bytes.data() + mapInfo + index * sizeof(nowhere),
				&nowhere, sizeof(nowhere));
		}
		bytes[mapInfo + 26] = 31;
	}
	return bytes;
}

FullEngineCoopClientPresentationMapPlan PresentationPlan(
	bool invalidLandTile = false, bool legacyRooms = false)
{
	FullEngineCoopClientPresentationMapPlan plan;
	auto bytes = CompleteStaticPresentationMap(invalidLandTile, legacyRooms);
	Check(ParseFullEngineCoopClientPresentationMap(
		PresentationSector(), legacyRooms
			? TacticalWorldDimensions{OLD_WORLD_COLS, OLD_WORLD_ROWS}
			: TacticalWorldDimensions{2, 1},
		std::move(bytes), {}, plan) ==
		FullEngineCoopClientPresentationMapPlanResult::Success,
		"synthetic complete map parses into a retained replay plan");
	return plan;
}

bool NodeHasAuthorityShade(const LEVELNODE* node, std::uint8_t shade)
{
	return node != nullptr && node->ubNaturalShadeLevel == shade &&
		node->ubShadeLevel == shade;
}

std::vector<std::uint32_t> CaptureStaticGeometryCells()
{
	std::vector<std::uint32_t> values;
	values.push_back(WORLD_ROWS);
	values.push_back(WORLD_COLS);
	values.push_back(ubAmbientLightLevel);
	for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
	{
		const auto& cell = GetMapElement(grid);
		values.push_back(static_cast<std::uint8_t>(cell.sHeight));
		values.push_back(cell.ubAdjacentSoldierCnt);
		values.push_back(cell.uiFlags);
		values.push_back(gusWorldRoomInfo[grid]);
		const std::array<const LEVELNODE*, 6> layers{{cell.pLandHead,
			cell.pObjectHead, cell.pStructHead, cell.pShadowHead,
			cell.pRoofHead, cell.pOnRoofHead}};
		for (const LEVELNODE* node : layers)
		{
			for (; node; node = node->pNext)
			{
				values.push_back(node->usIndex);
				values.push_back(node->ubNaturalShadeLevel);
				values.push_back(node->ubShadeLevel);
				values.push_back(node->uiFlags);
			}
			values.push_back(UINT32_MAX);
		}
	}
	return values;
}

// One lamp just east of a tile with land, a roof and a structure, and a light
// file that reaches one tile west.
struct LampFixture
{
	LampFixture(FullEngineCoopClientPresentationStaticGeometry& world, INT32 grid) :
		piece(StructureOn(grid)), lamps(std::make_unique<CoopSession::CoopLamps>()), world_(world), grid_(grid)
	{
		static LIGHT_NODE nodes[] = {{0, 0, 0, 6}, {-1, 0, 0, 5}};
		static UINT16 rays[] = {0, 1, LIGHT_NEW_RAY};
		static CHAR8 name[] = "TEST.LHT";
		pLightList[File] = nodes; usTemplateSize[File] = 2;
		pLightRayList[File] = rays; usRaySize[File] = 3;
		pLightNames[File] = name;
		lamps->shapeCount = 1; lamps->count = 1;
		std::strcpy(lamps->shapes[0].data(), "test.lht");
		lamps->lamps[0] = {static_cast<std::uint16_t>(grid % WORLD_COLS + 1), static_cast<std::uint16_t>(grid / WORLD_COLS), 0, false};
		if (piece) { flags_ = piece->fFlags; orientation_ = piece->ubWallOrientation; }
	}
	~LampFixture()
	{
		if (piece) { piece->fFlags = flags_; piece->ubWallOrientation = orientation_; }
		pLightList[File] = nullptr; pLightRayList[File] = nullptr; pLightNames[File] = nullptr;
		usTemplateSize[File] = usRaySize[File] = 0;
	}
	LampFixture(const LampFixture&) = delete;
	LampFixture& operator=(const LampFixture&) = delete;
	// What stands on the tile's east side.
	void stands(UINT32 flags)
	{
		if (piece) { piece->fFlags = STRUCTURE_BASE_TILE | flags; piece->ubWallOrientation = OUTSIDE_TOP_RIGHT; }
	}
	bool drawn() { return world_.synchronizeLamps(*lamps) == FullEngineCoopClientPresentationStaticGeometryResult::Success; }
	bool shades(int land, int roof) const
	{
		const auto& cell = GetMapElement(grid_);
		return cell.pLandHead->ubShadeLevel == land && cell.pRoofHead->ubShadeLevel == roof;
	}

	STRUCTURE* const piece;
	const std::unique_ptr<CoopSession::CoopLamps> lamps;

private:
	// The one that stands there, or a new one for the tile's own picture.
	static STRUCTURE* StructureOn(INT32 grid)
	{
		static DB_STRUCTURE definition{};
		static DB_STRUCTURE_REF reference{};
		static DB_STRUCTURE_TILE tile{};
		static DB_STRUCTURE_TILE* tiles[] = {&tile};
		definition.ubHitPoints = 100;
		definition.ubNumberOfTiles = 1;
		definition.fFlags = STRUCTURE_GENERIC;
		reference.pDBStructure = &definition;
		reference.ppTile = tiles;
		auto& cell = GetMapElement(grid);
		if (cell.pStructureHead == nullptr && cell.pStructHead != nullptr)
			AddStructureToWorld(grid, 0, &reference, cell.pStructHead);
		return cell.pStructureHead;
	}

	static constexpr INT32 File = MAX_LIGHT_TEMPLATES - 1;
	FullEngineCoopClientPresentationStaticGeometry& world_;
	const INT32 grid_;
	UINT32 flags_ = 0;
	UINT8 orientation_ = 0;
};

// Everything that lies on these tiles, and how it is lit.
struct SeenPiece
{
	const LEVELNODE* node;
	std::uint32_t flags;
	std::uint16_t picture;
	std::uint8_t sum, most, shade, natural;
	bool operator==(const SeenPiece& other) const
	{
		return node == other.node && flags == other.flags && picture == other.picture && sum == other.sum && most == other.most &&
			shade == other.shade && natural == other.natural;
	}
};
std::vector<SeenPiece> SeenPieces()
{
	std::vector<SeenPiece> seen;
	for (const INT32 grid : {0, 1})
		for (UINT32 layer = 0; layer < 9; ++layer)
			for (const LEVELNODE* node = GetMapElement(grid).pLevelNodes[layer]; node; node = layer == 1 ? nullptr : node->pNext)
				seen.push_back({node, node->uiFlags, node->usIndex, node->ubSumLights, node->ubMaxLights, node->ubShadeLevel, node->ubNaturalShadeLevel});
	return seen;
}

// The battle events come out of the server's book, are drawn as guests on the world, and
// leave it as it was. The world is loaded.
void CheckBattleEventsLeaveNoTrace()
{
	using namespace CoopSession;
	constexpr std::uint64_t World = 900;
	constexpr std::uint64_t Epoch = 3;
	static UINT16 frames[] = {1, 2, 3};
	static TILE_ANIMATION_DATA moving{};
	moving.pusFrames = frames; moving.ubNumFrames = 3;
	static SGPVObject surface{};
	const INT32 savedCount = giNumberOfTiles;
	const TILE_ELEMENT saved[] = {gTileDatabase[1], gTileDatabase[BULLETTILE1], gTileDatabase[BULLETTILE2]};
	giNumberOfTiles = (std::max)(INT32{BULLETTILE1}, INT32{BULLETTILE2}) + 1;
	gTileDatabase[1] = {}; gTileDatabase[1].pAnimData = &moving;
	gTileDatabase[BULLETTILE1] = {}; gTileDatabase[BULLETTILE1].hTileSurface = &surface;
	gTileDatabase[BULLETTILE2] = {}; gTileDatabase[BULLETTILE2].hTileSurface = &surface;

	const auto store = std::make_unique<CoopBookStore>();
	CoopBattleEventLog log;
	CoopBookPublisher book;
	TransportPeer line;
	line.value = 1;
	log.begin(World);
	const auto send = [&] {
		bool received = log.write(book, [](const CoopBattleEvent&) { return true; });
		book.flush(line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
			received = store->receive(bytes, size, Epoch) && received;
			return true;
		});
		return received;
	};
	const auto now = [] {
		return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count());
	};
	const auto frame = [&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		ServeCoopClientBattleEvents(store.get());
		ShowCoopClientBattleEvents(World);
	};
	const auto happens = [&] {
		const std::uint64_t at = now();
		CoopBattleEvent burst;
		burst.kind = CoopBattleEventKind::Tile;
		burst.at = at; burst.grid = 0; burst.level = ANI_STRUCT_LEVEL; burst.what = 1; burst.delay = 40;
		burst.tileFlags = CoopBattleTileForward; burst.light = CoopBattleLight::Large;
		log.add(burst);
		burst.grid = 1; burst.level = ANI_SHADOW_LEVEL; burst.tileFlags = CoopBattleTileBackward; burst.frame = 2;
		log.add(burst);
		CoopBattleEvent shot;
		shot.kind = CoopBattleEventKind::MoverStart;
		shot.at = at; shot.mover = 1; shot.look = CoopBattleMoverLook::Bullet; shot.flags = CoopBattleFlag::Tracer;
		shot.x = 5; shot.y = 5; shot.z = 30;
		log.add(shot);
		shot.kind = CoopBattleEventKind::MoverEnd;
		shot.flags = 0; shot.at = at + 200; shot.x = 15;
		log.add(shot);
		CoopBattleEvent hurt;
		hurt.kind = CoopBattleEventKind::Life;
		hurt.at = at; hurt.actorSlot = 3; hurt.actorIncarnation = 8; hurt.amount = 14;
		log.add(hurt);
		CoopBattleEvent look;
		look.kind = CoopBattleEventKind::CameraToPlace;
		look.at = at; look.grid = 1; look.flags = CoopBattleFlag::Slide;
		log.add(look);
		return send();
	};

	const auto before = SeenPieces();
	Check(!before.empty() && pAniTileHead == nullptr, "the tiles before the battle");
	Check(send(), "an empty battle arrives");
	frame();
	Check(CoopClientBattleLifeIsTold(World) && !CoopClientBattleLifeIsTold(World + 1), "from the first page on the server tells the numbers");
	Check(happens(), "the battle arrives");
	std::size_t most = 0;
	bool bulletOnFirst = false, bulletOnSecond = false;
	for (int i = 0; i < 80; ++i)
	{
		frame();
		most = (std::max)(most, SeenPieces().size());
		for (const INT32 grid : {0, 1})
			for (const LEVELNODE* node = GetMapElement(grid).pStructHead; node; node = node->pNext)
				if (node->usIndex == BULLETTILE1) (grid ? bulletOnSecond : bulletOnFirst) = true;
	}
	Check(most > before.size() && bulletOnFirst && bulletOnSecond, "the burst is seen, and the bullet on every tile of its way");
	Check(SeenPieces() == before && pAniTileHead == nullptr, "when all is over every tile is as it was");
	CoopClientBattleLife life;
	CoopClientBattleCamera camera;
	Check(TakeCoopClientBattleLife(life) && life.actor == TacticalEntityId{3, 8} && life.lost == 14 && !life.hidden &&
		!TakeCoopClientBattleLife(life), "the number floats once");
	Check(TakeCoopClientBattleCamera(camera) && camera.to == CoopClientBattleCamera::To::Place && camera.grid == 1 && camera.slide &&
		!TakeCoopClientBattleCamera(camera), "and the camera goes there once");

	// The player's own setting decides whether they are taken to their misses.
	const BOOLEAN savedMisses = gGameSettings.fOptions[TOPTION_SHOW_MISSES];
	const BOOLEAN savedBullets = gGameSettings.fOptions[TOPTION_ALTERNATE_BULLET_GRAPHICS];
	const auto looks = [&](CoopBattleEventKind kind, std::uint8_t flags) {
		CoopBattleEvent look;
		look.kind = kind; look.at = now(); look.grid = 1; look.flags = flags;
		look.actorSlot = 3; look.actorIncarnation = 8;
		log.add(look);
	};
	for (const BOOLEAN wants : {FALSE, TRUE})
	{
		gGameSettings.fOptions[TOPTION_SHOW_MISSES] = wants;
		looks(CoopBattleEventKind::CameraToPlace, CoopBattleFlag::Own);
		Check(send(), "a miss arrives");
		for (int i = 0; i < 40; ++i) frame();
		Check(TakeCoopClientBattleCamera(camera) == (wants != FALSE), "the camera shows a miss to who wants to see it");
	}
	looks(CoopBattleEventKind::CameraToSelected, CoopBattleFlag::Slide);
	looks(CoopBattleEventKind::CameraToPlace, 0);
	looks(CoopBattleEventKind::CameraToPerson, 0);
	Check(send(), "a turn begins");
	for (int i = 0; i < 40; ++i) frame();
	Check(TakeCoopClientBattleCamera(camera) && camera.to == CoopClientBattleCamera::To::Selected && TakeCoopClientBattleCamera(camera) &&
		camera.to == CoopClientBattleCamera::To::Person && !TakeCoopClientBattleCamera(camera),
		"the merc of the turn is pointed at, and of the rest the last one counts");

	// Stock's other picture of a bullet is a line; the pieces of a burst have none.
	gGameSettings.fOptions[TOPTION_ALTERNATE_BULLET_GRAPHICS] = TRUE;
	for (const std::uint8_t flags : {std::uint8_t{0}, CoopBattleFlag::Fragment})
	{
		CoopBattleEvent shot;
		shot.kind = CoopBattleEventKind::MoverStart;
		shot.at = now(); shot.mover = 50u + flags; shot.look = CoopBattleMoverLook::Bullet; shot.flags = flags;
		shot.x = 1; shot.y = 5; shot.z = 30;
		log.add(shot);
		shot.kind = CoopBattleEventKind::MoverEnd;
		shot.flags = 0; shot.at += 200; shot.x = 19;
		log.add(shot);
		Check(send(), "a bullet arrives");
		std::size_t longest = 0;
		for (int i = 0; i < 60; ++i)
		{
			frame();
			std::size_t pieces = 0;
			for (const INT32 grid : {0, 1})
				for (const LEVELNODE* node = GetMapElement(grid).pStructHead; node; node = node->pNext) pieces += node->usIndex == BULLETTILE1;
			longest = (std::max)(longest, pieces);
		}
		Check(flags ? longest == 1 : longest > 1, "a bullet draws a line behind it, a piece of a burst does not");
	}
	gGameSettings.fOptions[TOPTION_ALTERNATE_BULLET_GRAPHICS] = savedBullets;
	gGameSettings.fOptions[TOPTION_SHOW_MISSES] = savedMisses;
	Check(SeenPieces() == before, "the line goes with it");

	Check(happens(), "it goes on");
	for (int i = 0; i < 100 && SeenPieces().size() <= before.size(); ++i) frame();
	Check(SeenPieces().size() > before.size(), "something is drawn");
	ClearCoopClientBattleEvents();
	Check(SeenPieces() == before && pAniTileHead == nullptr, "the world may go away in the middle of it");
	ServeCoopClientBattleEvents(nullptr);
	Check(!CoopClientBattleLifeIsTold(World), "without a connection nothing is told");
	frame();
	for (int i = 0; i < 30; ++i) frame();
	Check(SeenPieces() == before, "and after a new one the old battle is not seen again");
	ServeCoopClientBattleEvents(nullptr);
	ClearCoopClientBattleEvents();

	gTileDatabase[1] = saved[0]; gTileDatabase[BULLETTILE1] = saved[1]; gTileDatabase[BULLETTILE2] = saved[2];
	giNumberOfTiles = savedCount;
}

void TestProductionStaticGeometryReplay()
{
	TrashStaticPresentationWorld();
	const UINT8 savedSetCount = gubNumSets;
	const INT32 savedTileTypes = giNumberOfTileTypes;
	const INT32 savedTileCount = giNumberOfTiles;
	const INT32 savedTileset = giCurrentTilesetID;
	const UINT16 savedDatabaseSize = gTileDatabaseSize;
	const UINT16 savedTypeStart = gTileTypeStartIndex[0];
	const UINT16 savedTypeCount = gNumTilesPerType[0];
	const TILE_ELEMENT savedTile = gTileDatabase[0];
	const UINT8 savedAmbient = ubAmbientLightLevel;
	SGPPaletteEntry savedLightColors[2]{};
	const UINT8 savedLightColorCount = LightGetColors(savedLightColors);
	const BOOLEAN savedBasement = gfBasement;
	const BOOLEAN savedCaves = gfCaves;
	const UINT32 savedRenderFlags = GetRenderFlags();
	const LIGHT_SPRITE savedFirstLight = LightSprites[0];

	gubNumSets = 1;
	giNumberOfTileTypes = 1;
	giNumberOfTiles = 1;
	gTileDatabaseSize = 1;
	gTileTypeStartIndex[0] = 0;
	gNumTilesPerType[0] = 1;
	gTileDatabase[0] = {};
	gTileDatabase[0].fType = 0;
	giCurrentTilesetID = 0; // keep this headless test independent of image data
	ubAmbientLightLevel = 6;
	gfBasement = FALSE;
	gfCaves = TRUE;
	RenderSetShadows(TRUE);
	LightSprites[0] = {};
	LightSprites[0].iX = 77;
	LightSprites[0].uiFlags = LIGHT_SPR_ACTIVE | LIGHT_SPR_ON;
	const UINT32 presentationRenderFlagsBefore = GetRenderFlags();

	UINT8 (*const movementCostsBefore)[MAXDIR][2] = gubWorldMovementCosts;
	UINT32* const pathingDataBefore = guiPathingData;
	UINT8* const gridMarkersBefore = gubGridNoMarkers;
	INT16* const coverBefore = gsCoverValue;
	UINT8* const buildingInfoBefore = gubBuildingInfo;
	const TacticalWorldSession::Snapshot sessionBefore =
		CaptureJa2TacticalWorld();

	FullEngineCoopClientPresentationMapPlan plan = PresentationPlan();
	FullEngineCoopClientPresentationStaticGeometry geometry;
	Check(gMapTrn.SetTrnPar(1, 1, 2, 2) &&
		geometry.load(plan, TacticalWorldLightingSnapshot{12}) ==
			FullEngineCoopClientPresentationStaticGeometryResult::
				MapTranslationActive &&
		!geometry.loaded() && !IsWorldPreparedForStaticPresentation(),
		"stale legacy map translation fails closed before direct-grid replay");
	gMapTrn.DisableTrn();
	Check(geometry.load(plan, TacticalWorldLightingSnapshot{0}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::
			InvalidAuthorityLighting &&
		!IsWorldPreparedForStaticPresentation(),
		"invalid authority lighting fails before world mutation");

	const auto loaded = geometry.load(
		plan, TacticalWorldLightingSnapshot{12});
	const MAP_ELEMENT& first = GetMapElement(0);
	Check(loaded ==
		FullEngineCoopClientPresentationStaticGeometryResult::Success &&
		geometry.loaded() &&
		IsWorldPreparedForStaticPresentation() &&
		WORLD_ROWS == 1 && WORLD_COLS == 2,
		"production replay commits exact authority dimensions");
	Check(gTopLeftWorldLimitX == CELL_X_SIZE &&
		gTopLeftWorldLimitY == (WORLD_ROWS / 2) * CELL_X_SIZE &&
		gBottomRightWorldLimitX == WORLD_COLS * CELL_Y_SIZE &&
		gCenterWorldX == (WORLD_ROWS / 2) * CELL_X_SIZE &&
		gCenterWorldY == (WORLD_COLS / 2) * CELL_Y_SIZE,
		"renderer bounds and center refresh from the published presentation dimensions");
	Check(first.sHeight == 7 && first.ubAdjacentSoldierCnt == 0 &&
		GetMapElement(1).sHeight == 11 &&
		(first.uiFlags & 0x000f) == 0x0003 &&
		gusWorldRoomInfo[0] == 300 && gusWorldRoomInfo[1] == 400,
		"height low bytes and static metadata replay while saved actor adjacency is ignored");
	Check(first.pLandHead && first.pLandHead->usIndex == 0 &&
		first.pObjectHead && first.pObjectHead->usIndex == 0 &&
		first.pStructHead && first.pStructHead->usIndex == 0 &&
		first.pShadowHead && first.pShadowHead->usIndex == 0 &&
		first.pRoofHead && first.pRoofHead->usIndex == 0 &&
		first.pOnRoofHead && first.pOnRoofHead->usIndex == 0,
		"all six retained static layers replay through checked TileEngine insertions");
	Check(NodeHasAuthorityShade(first.pLandHead, 12) &&
		NodeHasAuthorityShade(first.pObjectHead, 12) &&
		NodeHasAuthorityShade(first.pStructHead, 12) &&
		NodeHasAuthorityShade(first.pRoofHead, 12) &&
		NodeHasAuthorityShade(first.pOnRoofHead, 12) &&
		ubAmbientLightLevel == 12 && gubNumLightColors == 1 &&
		gpLightColors[0].peRed == 17 && gpLightColors[0].peGreen == 9 &&
		gpLightColors[0].peBlue == 3 && gfBasement && !gfCaves,
		"map tile colour and replicated ambient initialize passive renderer shading");
	Check(geometry.synchronizeLighting(TacticalWorldLightingSnapshot{8}) ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success &&
		NodeHasAuthorityShade(first.pLandHead, 8) &&
		NodeHasAuthorityShade(first.pStructHead, 8) &&
		ubAmbientLightLevel == 8 &&
		LightSprites[0].iX == 77 &&
		LightSprites[0].uiFlags == (LIGHT_SPR_ACTIVE | LIGHT_SPR_ON),
		"a later committed ambient refreshes natural tile shades without local light sprites");
	Check(geometry.synchronizeLighting(TacticalWorldLightingSnapshot{0}) ==
			FullEngineCoopClientPresentationStaticGeometryResult::
				InvalidAuthorityLighting &&
		ubAmbientLightLevel == 8 && NodeHasAuthorityShade(first.pLandHead, 8),
		"an invalid later ambient is rejected without changing the rendered world");
	Check(gubWorldRoomHidden[300] && gubWorldRoomHidden[400],
		"replayed rooms begin hidden for ordinary roof rendering");
	{
		// The fixture's first tile is room 300 with a roof; the map is so small
		// that stock's walk around the room's edge reaches over the map's.
		CoopSession::CoopRevealedRooms seen;
		Check(geometry.revealRooms(seen) ==
				FullEngineCoopClientPresentationStaticGeometryResult::Success &&
			gubWorldRoomHidden[300] && (first.pRoofHead->uiFlags & LEVELNODE_HIDDEN) == 0 &&
			(first.uiFlags & MAPELEMENT_REVEALED) == 0,
			"no room seen: every roof stays");
		seen.count = 2; seen.rooms[0] = 300; seen.rooms[1] = 65533;
		Check(geometry.revealRooms(seen) ==
				FullEngineCoopClientPresentationStaticGeometryResult::Success &&
			!gubWorldRoomHidden[300] && gubWorldRoomHidden[400] &&
			first.pRoofHead != nullptr && (first.pRoofHead->uiFlags & LEVELNODE_HIDDEN) != 0 &&
			(first.pLandHead->uiFlags & LEVELNODE_HIDDEN) == 0 &&
			(first.uiFlags & MAPELEMENT_REVEALED) != 0 &&
			(GetMapElement(1).uiFlags & MAPELEMENT_REVEALED) == 0,
			"a seen room loses its roof and no other room does");
	}
	// A crate shows open or closed as the authority has it; nothing else moves.
	{
		static DB_STRUCTURE definitions[2]{};
		static DB_STRUCTURE_REF references[2]{};
		static DB_STRUCTURE_TILE tile{};
		static DB_STRUCTURE_TILE* tiles[] = {&tile};
		for (int open = 0; open < 2; ++open)
		{
			definitions[open].ubHitPoints = 100;
			definitions[open].ubNumberOfTiles = 1;
			definitions[open].fFlags = STRUCTURE_OPENABLE | STRUCTURE_GENERIC | (open ? STRUCTURE_OPEN : 0);
			definitions[open].bPartnerDelta = open ? -1 : 1;
			references[open].pDBStructure = &definitions[open];
			references[open].ppTile = tiles;
		}
		const INT32 grid = 1;
		LEVELNODE* const box = GetMapElement(grid).pStructHead == nullptr ? AllocateNode() : nullptr;
		Check(box != nullptr, "the crate has a tile of its own");
		if (box != nullptr)
		{
			GetMapElement(grid).pStructHead = box;
			box->usIndex = 40;
			Check(AddStructureToWorld(grid, 0, &references[0], box) != FALSE, "a closed crate from the map file");
			const auto shows = [&](std::vector<TacticalDoorSnapshot> doors) {
				return geometry.synchronizeDoors(doors) ==
					FullEngineCoopClientPresentationStaticGeometryResult::Success ? box->usIndex : 0;
			};
			const INT32 recompileBefore[] = {gsRecompileAreaTop, gsRecompileAreaLeft, gsRecompileAreaRight, gsRecompileAreaBottom};
			Check(shows({{grid, 7, false, true}}) == 40 && shows({{grid, 7, true, false}}) == 40 && shows({}) == 40,
				"as it is, for a door there, and for none it stays closed");
			Check(shows({{0, 6, true, true}, {grid, 7, true, true}, {900, 8, true, true}}) == 41 && box->pStructureData != nullptr &&
				(box->pStructureData->fFlags & STRUCTURE_OPEN) != 0 && shows({{grid, 7, true, true}}) == 41,
				"opened by the authority it shows open, and a crate this map does not have is left out");
			Check(shows({{grid, 8, false, true}}) == 40 && (box->pStructureData->fFlags & STRUCTURE_OPEN) == 0,
				"and closed again");
			definitions[1].fFlags &= ~STRUCTURE_OPEN;
			Check(shows({{grid, 8, true, true}}) == 41 && shows({{grid, 8, true, true}}) == 41 && shows({{grid, 8, false, true}}) == 40,
				"a crate whose open picture lacks the flag does the same");
			definitions[1].fFlags |= STRUCTURE_OPEN;
			// A switch on a wall is thrown the same way.
			TacticalDoorSnapshot lever{grid, 9, true};
			lever.wallSwitch = true;
			Check(shows({lever}) == 40, "a switch is not looked for in a crate");
			for (DB_STRUCTURE& definition : definitions)
				definition.fFlags = (definition.fFlags & ~STRUCTURE_GENERIC) | STRUCTURE_SWITCH | STRUCTURE_ON_LEFT_WALL;
			box->pStructureData->fFlags = (box->pStructureData->fFlags & ~STRUCTURE_GENERIC) | STRUCTURE_SWITCH | STRUCTURE_ON_LEFT_WALL;
			Check(shows({{grid, 9, true, true}}) == 40 && shows({lever}) == 41 && shows({lever}) == 41 &&
				(box->pStructureData->fFlags & STRUCTURE_OPEN) != 0, "a switch somebody threw shows thrown");
			lever.open = false;
			Check(shows({lever}) == 40 && (box->pStructureData->fFlags & STRUCTURE_OPEN) == 0, "and thrown back");
			Check(recompileBefore[0] == gsRecompileAreaTop && recompileBefore[1] == gsRecompileAreaLeft &&
				recompileBefore[2] == gsRecompileAreaRight && recompileBefore[3] == gsRecompileAreaBottom,
				"without a step into the movement costs");
		}
	}
	// So does a door, whose other picture stands in stock's lists.
	{
		static DB_STRUCTURE definitions[2]{};
		static DB_STRUCTURE_REF references[2]{};
		static DB_STRUCTURE_TILE tile{};
		static DB_STRUCTURE_TILE* tiles[] = {&tile};
		for (int open = 0; open < 2; ++open)
		{
			definitions[open].ubHitPoints = 100;
			definitions[open].ubNumberOfTiles = 1;
			definitions[open].fFlags = STRUCTURE_DOOR | STRUCTURE_OPENABLE | (open ? STRUCTURE_OPEN : 0);
			definitions[open].bPartnerDelta = open ? -1 : 1;
			references[open].pDBStructure = &definitions[open];
			references[open].ppTile = tiles;
		}
		const INT32 grid = 0;
		LEVELNODE* const node = AllocateNode();
		Check(node != nullptr, "the door has a picture");
		if (node != nullptr)
		{
			node->pNext = GetMapElement(grid).pStructHead;
			GetMapElement(grid).pStructHead = node;
			node->usIndex = FIRSTDOOR6;
			Check(AddStructureToWorld(grid, 0, &references[0], node) != FALSE, "a closed door from the map file");
			const auto shows = [&](std::vector<TacticalDoorSnapshot> doors) {
				const bool done = geometry.synchronizeDoors(doors) ==
					FullEngineCoopClientPresentationStaticGeometryResult::Success && node->pStructureData != nullptr;
				return std::pair<int, bool>(done ? node->usIndex : 0,
					done && (node->pStructureData->fFlags & STRUCTURE_OPEN) != 0);
			};
			using Shown = std::pair<int, bool>;
			const INT32 recompileBefore[] = {gsRecompileAreaTop, gsRecompileAreaLeft, gsRecompileAreaRight, gsRecompileAreaBottom};
			Check(shows({}) == Shown(FIRSTDOOR6, false) && shows({{grid, 7, false}}) == Shown(FIRSTDOOR6, false) &&
				shows({{grid, 7, true, true}}) == Shown(FIRSTDOOR6, false),
				"a door nobody reports, a closed one and a crate on its tile leave it closed");
			Check(shows({{grid, 7, true}}) == Shown(FIRSTDOOR10, true) && shows({{grid, 7, true}}) == Shown(FIRSTDOOR10, true) &&
				shows({}) == Shown(FIRSTDOOR10, true), "an open door looks open, and stays so when nobody sees it any more");
			node->usIndex = FIRSTDOOR6;
			Check(shows({{grid, 7, true}}) == Shown(FIRSTDOOR10, true), "a map that mixes the two up is put right, as in stock");
			Check(shows({{grid, 7, false}}) == Shown(FIRSTDOOR6, false), "closed again it looks closed");
			node->usIndex = 40;
			Check(shows({{grid, 7, true}}) == Shown(40, true) && shows({{grid, 7, false}}) == Shown(40, false),
				"a door with one picture keeps it");
			definitions[0].bPartnerDelta = NO_PARTNER_STRUCTURE;
			Check(shows({{grid, 7, true}}) == Shown(40, false), "a door that cannot open is left alone");
			definitions[0].bPartnerDelta = 1;
			Check(recompileBefore[0] == gsRecompileAreaTop && recompileBefore[1] == gsRecompileAreaLeft &&
				recompileBefore[2] == gsRecompileAreaRight && recompileBefore[3] == gsRecompileAreaBottom,
				"no step into the movement costs for a door either");
		}
	}
	// The blue flags over the mines the team has found: only the client's picture
	// of the map gets them, and they go when the authority's go.
	{
		const auto flags = std::make_unique<CoopSession::CoopMineFlags>();
		const auto standing = [](INT32 grid) {
			int count = 0;
			for (const LEVELNODE* node = GetMapElement(grid).pStructHead; node != nullptr; node = node->pNext)
				count += node->usIndex == BLUEFLAG_GRAPHIC && (node->uiFlags & LEVELNODE_SHOW_THROUGH) != 0;
			return count;
		};
		const auto shown = [&] {
			return geometry.synchronizeMineFlags(*flags) == FullEngineCoopClientPresentationStaticGeometryResult::Success;
		};
		const auto marks = GetMapElement(1).uiFlags;
		flags->worldGeneration = 1;
		Check(shown() && standing(0) == 0 && standing(1) == 0, "no mine found, no flag");
		flags->count = 2;
		flags->flags[0] = {0, 0};
		flags->flags[1] = {1, 0};
		Check(shown() && standing(0) == 1 && standing(1) == 1 && shown() && standing(0) == 1 && standing(1) == 1,
			"a flag for each mine, and no second one for the same news");
		flags->count = 1;
		flags->flags[0] = {1, 0};
		flags->flags[1] = {};
		Check(shown() && standing(0) == 0 && standing(1) == 1, "a disarmed mine loses its flag, the other keeps it");
		flags->flags[0] = {1999, 1999};
		Check(shown() && standing(1) == 0 && GetMapElement(1).uiFlags == marks,
			"a flag outside the map is left out, and stock's own mark is never set here");
		flags->count = 0;
		flags->flags[0] = {};
		Check(shown() && standing(0) == 0 && standing(1) == 0, "and all are gone");
	}
	// The lamps the authority says burn, drawn with stock's own light: tile 0
	// lies west of a lamp on tile 1, and what stands between them stops it.
	{
		LampFixture fixture(geometry, 0);
		Check(fixture.piece != nullptr && fixture.shades(8, 8), "the ground before any lamp is as dark as the authority's sky");
		fixture.stands(STRUCTURE_GENERIC);
		Check(fixture.drawn() && fixture.shades(3, 8), "a lamp lights the ground beside it and no roof");
		Check(first.pLandHead->ubNaturalShadeLevel == 8 && fixture.drawn() && fixture.shades(3, 8),
			"drawn again it is no brighter");
		Check(geometry.synchronizeLighting(TacticalWorldLightingSnapshot{8}) ==
				FullEngineCoopClientPresentationStaticGeometryResult::Success && fixture.shades(3, 8) &&
			geometry.synchronizeLighting(TacticalWorldLightingSnapshot{12}) ==
				FullEngineCoopClientPresentationStaticGeometryResult::Success && fixture.shades(7, 12) &&
			geometry.synchronizeLighting(TacticalWorldLightingSnapshot{8}) ==
				FullEngineCoopClientPresentationStaticGeometryResult::Success && fixture.shades(3, 8),
			"the lamp keeps burning when the sky grows dark and light again");
		// Lightning makes it brighter for a moment, as stock never quite to nothing, and the
		// server's light may change under it.
		{
			using Shown = FullEngineCoopClientPresentationStaticGeometryResult;
			Check(geometry.synchronizeLightning(6) == Shown::Success && ubAmbientLightLevel == 2 &&
				geometry.synchronizeLightning(15) == Shown::Success && ubAmbientLightLevel == 1 &&
				geometry.synchronizeLighting(TacticalWorldLightingSnapshot{12}) == Shown::Success && ubAmbientLightLevel == 1 &&
				geometry.synchronizeLightning(6) == Shown::Success && ubAmbientLightLevel == 6 &&
				geometry.synchronizeLighting(TacticalWorldLightingSnapshot{8}) == Shown::Success && ubAmbientLightLevel == 2 &&
				geometry.synchronizeLightning(0) == Shown::Success && ubAmbientLightLevel == 8 && fixture.shades(3, 8),
				"a flash of lightning lights the world and goes, and the lamp still burns");
		}
		auto& lamps = *fixture.lamps;
		lamps.lamps[0].onRoof = true;
		Check(fixture.drawn() && fixture.shades(8, 3), "a light on a roof lights roofs only");
		lamps.lamps[0] = {1, 0, 1, false}; lamps.shapeCount = 2;
		std::strcpy(lamps.shapes[1].data(), "nowhere.lht");
		Check(fixture.drawn() && fixture.shades(8, 8), "a light file this game does not have is left out");
		lamps.lamps[0] = {2, 0, 0, false};
		Check(fixture.drawn() && fixture.shades(8, 8), "so is a lamp outside the map");
		lamps.lamps[0] = {1, 0, 0, false};
		Check(fixture.drawn() && fixture.shades(3, 8), "the lamp burns again");
		{
			// A shot lights the ground for a moment, over the lamp and without it.
			const STATIC_PRESENTATION_LIGHT shot{"TEST.LHT", 1, 0, FALSE};
			const auto lit = SeenPieces();
			Check(LightShowFlashesForStaticPresentation(&shot, 1) && first.pLandHead->ubShadeLevel <= 3 &&
				LightShowFlashesForStaticPresentation(&shot, 1) && LightShowFlashesForStaticPresentation(nullptr, 0) &&
				SeenPieces() == lit, "a flash over a lamp goes without a trace");
			lamps.count = 0;
			Check(fixture.drawn() && fixture.shades(8, 8), "the lamp is out");
			const auto dark = SeenPieces();
			Check(LightShowFlashesForStaticPresentation(&shot, 1) && fixture.shades(3, 8) &&
				LightShowFlashesForStaticPresentation(&shot, 1) && fixture.shades(3, 8), "a shot lights the ground");
			Check(LightShowFlashesForStaticPresentation(nullptr, 0) && SeenPieces() == dark, "for a moment");
			Check(LightShowFlashesForStaticPresentation(&shot, 1) &&
				geometry.synchronizeLighting(TacticalWorldLightingSnapshot{12}) ==
					FullEngineCoopClientPresentationStaticGeometryResult::Success && fixture.shades(12, 12) &&
				LightShowFlashesForStaticPresentation(&shot, 1) && fixture.shades(7, 12) &&
				LightShowFlashesForStaticPresentation(nullptr, 0) && fixture.shades(12, 12), "also while the sky changes");
			Check(geometry.synchronizeLighting(TacticalWorldLightingSnapshot{8}) ==
					FullEngineCoopClientPresentationStaticGeometryResult::Success && SeenPieces() == dark, "and back");
			// What a merc carries in the dark: it stays while nothing changes and leaves no trace.
			const CoopClientPersonalLight carried[]{{"TEST.LHT", 1, false}, {"TEST.LHT", -1, false}, {nullptr, 1, false}};
			SetCoopClientPersonalLights(carried, 3);
			ShowCoopClientBattleEvents(900);
			ShowCoopClientBattleEvents(900);
			Check(fixture.shades(3, 8), "a merc's own light lights the ground");
			SetCoopClientPersonalLights(nullptr, 0);
			ShowCoopClientBattleEvents(900);
			Check(SeenPieces() == dark, "and goes with them");
			ClearCoopClientBattleEvents();
			lamps.count = 1;
			Check(fixture.drawn() && fixture.shades(3, 8), "the lamp is on again");
		}
		fixture.stands(STRUCTURE_WALL);
		Check(fixture.drawn() && fixture.shades(8, 8), "no light comes through a wall, not even on the edge of the map");
		lamps.count = 0;
		fixture.stands(STRUCTURE_GENERIC);
		Check(fixture.drawn() && fixture.shades(8, 8), "and goes out");
	}
	CheckBattleEventsLeaveNoTrace();
	Check(gubWorldMovementCosts == movementCostsBefore &&
		guiPathingData == pathingDataBefore &&
		gubGridNoMarkers == gridMarkersBefore &&
		gsCoverValue == coverBefore && gubBuildingInfo == buildingInfoBefore &&
		!IsJa2TacticalWorldLoaded() &&
		CaptureJa2TacticalWorld().worldGeneration ==
			sessionBefore.worldGeneration &&
		CaptureJa2TacticalWorld().turnSerial == sessionBefore.turnSerial &&
		LightSprites[0].iX == 77 &&
		LightSprites[0].uiFlags == (LIGHT_SPR_ACTIVE | LIGHT_SPR_ON),
		"replay leaves navigation, simulation generation, and local light sprites untouched");
	LEVELNODE* const retainedLand = first.pLandHead;
	Check(geometry.load(plan, TacticalWorldLightingSnapshot{12}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::AlreadyLoaded &&
		GetMapElement(0).pLandHead == retainedLand,
		"an accidental second load cannot replace committed geometry");

	geometry.teardown();
	Check(geometry.revealRooms({}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::NotLoaded &&
		geometry.synchronizeDoors({}) == FullEngineCoopClientPresentationStaticGeometryResult::NotLoaded,
		"no roof, door or crate is touched without a loaded presentation world");
	Check(geometry.synchronizeLamps({}) == FullEngineCoopClientPresentationStaticGeometryResult::NotLoaded &&
		!LightDrawAllForStaticPresentation(nullptr, 0), "and no lamp is lit");
	Check(geometry.synchronizeMineFlags(*std::make_unique<CoopSession::CoopMineFlags>()) ==
		FullEngineCoopClientPresentationStaticGeometryResult::NotLoaded, "nor a flag put up");
	Check(!geometry.loaded() &&
		!IsWorldPreparedForStaticPresentation() &&
		GetMapElement(0).pLandHead == nullptr &&
		gusWorldRoomInfo[0] == 0 && gusWorldRoomInfo[1] == 0 &&
		ubAmbientLightLevel == 6 &&
		gubNumLightColors == savedLightColorCount &&
		gpLightColors[0].peRed == savedLightColors[0].peRed &&
		gpLightColors[0].peGreen == savedLightColors[0].peGreen &&
		gpLightColors[0].peBlue == savedLightColors[0].peBlue &&
		!gfBasement && gfCaves &&
		GetRenderFlags() == presentationRenderFlagsBefore,
		"teardown revokes geometry and restores the prior presentation environment");
	geometry.teardown();
	Check(!IsWorldPreparedForStaticPresentation(),
		"production static-geometry teardown is idempotent");

	FullEngineCoopClientPresentationMapPlan legacyRoomPlan =
		PresentationPlan(false, true);
	Check(geometry.load(legacyRoomPlan,
		TacticalWorldLightingSnapshot{9}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::Success &&
		gusWorldRoomInfo[0] == 30 && gusWorldRoomInfo[1] == 40 &&
		GetMapElement(0).sHeight == 7 &&
		GetMapElement(1).sHeight == 11 && ubAmbientLightLevel == 9,
		"legacy UINT8 rooms replay alongside exact heights and authority ambient");
	const auto legacyGeometry = CaptureStaticGeometryCells();
	// Doors count for the light inside the map's border only, as in stock, so
	// the one built tile moves to the middle of this full-sized world.
	{
		const INT32 middle = 80 * WORLD_COLS + 80;
		std::swap(GetMapElement(0), GetMapElement(middle));
		const auto height = GetMapElement(middle).sHeight;
		GetMapElement(middle).sHeight = GetMapElement(middle + 1).sHeight;
		{
			LampFixture fixture(geometry, middle);
			fixture.stands(STRUCTURE_WALL);
			Check(GridNoOnVisibleWorldTile(middle) && fixture.piece != nullptr && fixture.drawn() && fixture.shades(9, 9),
				"no light comes through a wall in the middle of the map");
			fixture.stands(STRUCTURE_DOOR);
			Check(fixture.drawn() && fixture.shades(9, 9), "nor through a closed door");
			fixture.stands(STRUCTURE_DOOR | STRUCTURE_OPEN);
			Check(fixture.drawn() && fixture.shades(4, 9), "through an open one it does");
		}
		DeleteStructureFromWorld(GetMapElement(middle).pStructureHead);
		GetMapElement(middle).sHeight = height;
		std::swap(GetMapElement(0), GetMapElement(middle));
	}
	geometry.teardown();

	for (unsigned variant = 0; variant < 2; ++variant)
	{
		auto legacyBytes = CompleteStaticPresentationMap(false, true);
		const std::uint32_t flagsWithEdgepoints = 0x000000c4u;
		std::memcpy(legacyBytes.data() + FullEngineCoopClientLegacyMapHeaderBytes,
			&flagsWithEdgepoints, sizeof(flagsWithEdgepoints));
		for (unsigned array = 0; array < 8; ++array)
		{
			const std::uint16_t count = array == 0 ? 1 : 0;
			const std::uint16_t middle = UINT16_MAX;
			Append(legacyBytes, count);
			Append(legacyBytes, middle);
			if (count) Append(legacyBytes, static_cast<std::int16_t>(42));
		}
		if (variant != 0)
			for (unsigned byte = 0; byte < 498; ++byte)
				legacyBytes.push_back(static_cast<std::uint8_t>(byte * 37 + 1));
		FullEngineCoopClientPresentationMapPlan legacyPlan;
		Check(ParseFullEngineCoopClientPresentationMap(PresentationSector(),
			TacticalWorldDimensions{OLD_WORLD_COLS, OLD_WORLD_ROWS},
			std::move(legacyBytes), {}, legacyPlan) ==
			FullEngineCoopClientPresentationMapPlanResult::Success,
			"legacy native split metadata and nonzero editor remainder form a bounded plan");
		Check(geometry.load(legacyPlan, TacticalWorldLightingSnapshot{9}) ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success &&
			CaptureStaticGeometryCells() == legacyGeometry,
			"unused legacy edgepoint splits and editor bytes produce identical geometry in every cell and layer");
		Check(gubWorldMovementCosts == movementCostsBefore &&
			guiPathingData == pathingDataBefore &&
			!IsJa2TacticalWorldLoaded() &&
			CaptureJa2TacticalWorld().worldGeneration == sessionBefore.worldGeneration &&
			CaptureJa2TacticalWorld().turnSerial == sessionBefore.turnSerial,
			"legacy compatibility does not import edgepoint gameplay state or create a tactical world");
		geometry.teardown();
	}

	FullEngineCoopClientPresentationMapPlan invalidTilePlan =
		PresentationPlan(true);
	Check(geometry.load(invalidTilePlan,
		TacticalWorldLightingSnapshot{10}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::
			InvalidTileReference &&
		!geometry.loaded() && !IsWorldPreparedForStaticPresentation() &&
		GetMapElement(0).pLandHead == nullptr && ubAmbientLightLevel == 6 &&
		!gfBasement && gfCaves,
		"an unavailable type/subindex rolls back the whole presentation transaction");

	DB_STRUCTURE invalidDefinition{};
	DB_STRUCTURE_REF invalidReference{};
	DB_STRUCTURE_TILE invalidTiles[2]{};
	DB_STRUCTURE_TILE* invalidTilePointers[2] = {
		&invalidTiles[0], &invalidTiles[1]};
	invalidDefinition.ubNumberOfTiles = 2;
	invalidDefinition.fFlags = STRUCTURE_OBSTACLE;
	invalidDefinition.ubHitPoints = 100;
	invalidTiles[1].sPosRelToBase = 1;
	invalidTiles[1].bXPosRelToBase = 2;
	invalidReference.pDBStructure = &invalidDefinition;
	invalidReference.ppTile = invalidTilePointers;
	gTileDatabase[0].pDBStructureRef = &invalidReference;
	Check(geometry.load(plan, TacticalWorldLightingSnapshot{10}) ==
		FullEngineCoopClientPresentationStaticGeometryResult::Success &&
		geometry.loaded() && geometry.structuresLeftOut() > 0 &&
		GetMapElement(0).pLandHead != nullptr &&
		GetMapElement(0).pObjectHead != nullptr &&
		GetMapElement(0).pStructHead == nullptr &&
		GetMapElement(0).pStructureHead == nullptr,
		"an object that cannot stand there is left out, as the native loader does, and the map is shown");
	geometry.teardown();
	Check(geometry.structuresLeftOut() == 0 && !geometry.loaded(),
		"teardown forgets the objects left out");
	gTileDatabase[0].pDBStructureRef = nullptr;

	LightSprites[0] = savedFirstLight;
	ubAmbientLightLevel = savedAmbient;
	gfBasement = savedBasement;
	gfCaves = savedCaves;
	ClearRenderFlags(~static_cast<UINT32>(0));
	SetRenderFlags(savedRenderFlags);
	gTileDatabase[0] = savedTile;
	gTileTypeStartIndex[0] = savedTypeStart;
	gNumTilesPerType[0] = savedTypeCount;
	gTileDatabaseSize = savedDatabaseSize;
	giNumberOfTileTypes = savedTileTypes;
	giNumberOfTiles = savedTileCount;
	giCurrentTilesetID = savedTileset;
	gubNumSets = savedSetCount;
}

// A picture file with this many frames in each of its eight directions.
void WriteFrames(const std::filesystem::path& path, std::uint8_t frames)
{
	const std::uint16_t images = static_cast<std::uint16_t>(frames * 8);
	std::filesystem::create_directories(path.parent_path());
	STCIHeader header{};
	std::memcpy(header.cID, "STCI", 4);
	header.uiOriginalSize = images; header.uiStoredSize = images * 3;
	header.fFlags = STCI_INDEXED | STCI_ETRLE_COMPRESSED;
	header.usWidth = header.usHeight = 1;
	header.Indexed.uiNumberOfColours = 256;
	header.Indexed.usNumberOfSubImages = images;
	header.Indexed.ubRedDepth = header.Indexed.ubGreenDepth = header.Indexed.ubBlueDepth = 8;
	header.ubDepth = 8; header.uiAppDataSize = images * sizeof(AuxObjectData);
	std::ofstream file(path, std::ios::binary);
	file.write(reinterpret_cast<const char*>(&header), STCI_HEADER_SIZE); // the struct is longer
	const std::array<STCIPaletteElement, 256> palette{};
	file.write(reinterpret_cast<const char*>(palette.data()), sizeof(palette));
	for (unsigned i = 0; i < images; ++i)
	{
		STCISubImage image{};
		image.uiDataOffset = i * 3; image.uiDataLength = 3;
		image.usHeight = image.usWidth = 1;
		file.write(reinterpret_cast<const char*>(&image), sizeof(image));
	}
	const char pixel[3] = {1, 1, 0};
	for (unsigned i = 0; i < images; ++i) file.write(pixel, sizeof(pixel));
	AuxObjectData aux{}; aux.ubNumberOfFrames = frames;
	for (unsigned i = 0; i < images; ++i) file.write(reinterpret_cast<const char*>(&aux), sizeof(aux));
	Check(file.good(), "a picture for the test is written");
}

void WriteSectorPictureFiles(const std::filesystem::path& root)
{
	WriteFrames(root / "TILECACHE" / "TEARGAS.STI", 5);
	WriteFrames(root / "ANIMS" / "CORPSES" / "S_D_JFK.STI", 1);
	WriteFrames(root / "ANIMS" / "CORPSES" / "M_D_JFK_NB.STI", 1);
	WriteFrames(root / "ANIMS" / "CORPSES" / "TK_WREK.STI", 2);
}

// The authority's pages of what became of a sector, drawn over the map file's
// own picture, and what the server reads from its world to make them.
void TestSectorPicture()
{
	using Layer = CoopSession::CoopSectorLayer;
	using Kind = CoopSession::CoopSectorPageKind;
	using Shown = std::vector<std::uint16_t>;
	using Result = FullEngineCoopClientPresentationStaticGeometryResult;
	enum : std::uint16_t { Grass, Crater, Shed, ShedShadow, Rubble, Debris, Blood, Roof, BrokenRoof, Sandbags, Rifle, Knife,
		Crate, OpenCrate, CrateShadow, OpenCrateShadow, Known };

	TrashStaticPresentationWorld();
	const std::vector<TILE_ELEMENT> savedTiles(gTileDatabase, gTileDatabase + Known);
	const UINT8 savedSetCount = gubNumSets;
	const INT32 savedTileTypes = giNumberOfTileTypes, savedTileCount = giNumberOfTiles, savedTileset = giCurrentTilesetID;
	const UINT16 savedDatabaseSize = gTileDatabaseSize;
	const UINT16 savedTypeStart = gTileTypeStartIndex[0], savedTypeCount = gNumTilesPerType[0];
	const UINT16 savedItemStart = gTileTypeStartIndex[P1ITEMS];
	const UINT32 savedItemCount = gMAXITEMS_READ;
	const UINT8 savedGraphicType[] = {Item[5].ubGraphicType, Item[6].ubGraphicType};
	const auto savedGraphicNum = std::make_pair(Item[5].ubGraphicNum, Item[6].ubGraphicNum);
	const auto savedBlood = gGameSettings.fOptions[TOPTION_BLOOD_N_GORE];
	const auto savedSmoke = gGameSettings.fOptions[TOPTION_ANIMATE_SMOKE];
	const TacticalWorldSession::Snapshot savedSession = CaptureJa2TacticalWorld();

	static DB_STRUCTURE definition{};
	static DB_STRUCTURE_REF reference{};
	static DB_STRUCTURE_TILE piece{};
	static DB_STRUCTURE_TILE* pieces[] = {&piece};
	definition.ubHitPoints = 100; definition.ubNumberOfTiles = 1; definition.fFlags = STRUCTURE_OBSTACLE;
	reference.pDBStructure = &definition; reference.ppTile = pieces;
	const std::uint16_t types[Known] = {FIRSTTEXTURE, FIRSTTEXTURE, FIRSTOSTRUCT, FIRSTSHADOW, FIRSTOSTRUCT, DEBRISROCKS,
		HUMANBLOOD, FIRSTROOF, FIRSTROOF, FIRSTOSTRUCT, P1ITEMS, P1ITEMS, FIRSTOSTRUCT, FIRSTOSTRUCT, FIRSTSHADOW, FIRSTSHADOW};
	for (std::uint16_t tile = 0; tile < Known; ++tile)
	{
		gTileDatabase[tile] = {};
		gTileDatabase[tile].fType = types[tile];
		gTileDatabase[tile].sBuddyNum = -1;
	}
	gTileDatabase[Grass].ubFullTile = gTileDatabase[Crater].ubFullTile = 1;
	gTileDatabase[Shed].pDBStructureRef = &reference;
	gTileDatabase[Shed].uiFlags = HAS_SHADOW_BUDDY;
	gTileDatabase[Shed].sBuddyNum = ShedShadow;
	// A crate, and its lid that reaches over the next tile when it is open.
	static DB_STRUCTURE lids[2]{};
	static DB_STRUCTURE_REF crates[2]{};
	static DB_STRUCTURE_TILE beside{};
	static DB_STRUCTURE_TILE* wide[] = {&piece, &beside};
	beside.sPosRelToBase = beside.bXPosRelToBase = 1;
	for (int lid = 0; lid < 2; ++lid)
	{
		lids[lid].ubHitPoints = 100; lids[lid].ubNumberOfTiles = lid ? 2 : 1;
		lids[lid].fFlags = STRUCTURE_OPENABLE | STRUCTURE_GENERIC | (lid ? STRUCTURE_OPEN : 0);
		lids[lid].bPartnerDelta = lid ? -1 : 1;
		crates[lid].pDBStructure = &lids[lid]; crates[lid].ppTile = lid ? wide : pieces;
		gTileDatabase[Crate + lid].pDBStructureRef = &crates[lid];
		gTileDatabase[Crate + lid].uiFlags = HAS_SHADOW_BUDDY;
		gTileDatabase[Crate + lid].sBuddyNum = static_cast<INT16>(CrateShadow + lid);
	}
	gubNumSets = 1; giCurrentTilesetID = 0;
	giNumberOfTileTypes = 1; giNumberOfTiles = Known; gTileDatabaseSize = Known;
	gTileTypeStartIndex[0] = 0; gNumTilesPerType[0] = 1; gTileTypeStartIndex[P1ITEMS] = Rifle;
	gMAXITEMS_READ = 10;
	Item[5].ubGraphicType = Item[6].ubGraphicType = 1; Item[5].ubGraphicNum = 0; Item[6].ubGraphicNum = 1;
	gGameSettings.fOptions[TOPTION_BLOOD_N_GORE] = TRUE;
	gGameSettings.fOptions[TOPTION_ANIMATE_SMOKE] = TRUE;
	Check(InitTileCache() != FALSE, "the cache for clouds and corpses starts");

	FullEngineCoopClientPresentationStaticGeometry geometry;
	const FullEngineCoopClientPresentationMapPlan plan = PresentationPlan(false, true);
	const auto dark = std::make_unique<CoopSession::CoopLamps>();
	const INT32 seen = 80 * WORLD_COLS + 80, unseen = seen + 9, open = seen + 4, edge = 40 * WORLD_COLS + 120;
	// What this map file has: a shed under a roof in two rooms, and grass.
	const auto load = [&] {
		bool done = geometry.load(plan, TacticalWorldLightingSnapshot{9}) == Result::Success;
		giNumberOfTileTypes = NUMBEROFTILETYPES; // the items' among them, without a picture file
		gfBasement = FALSE; // stock puts no shadows in one
		for (const INT32 grid : {seen, unseen, open, edge}) done = AddLandToHead(grid, Grass) && done;
		for (const INT32 grid : {seen, unseen})
			done = AddStructToTailForStaticPresentation(grid, Shed) && AddRoofToTail(grid, Roof) && done;
		gusWorldRoomInfo[seen] = 55; gusWorldRoomInfo[unseen] = 56;
		gubWorldRoomHidden[55] = gubWorldRoomHidden[56] = TRUE;
		CoopSession::CoopRevealedRooms rooms;
		rooms.count = 1; rooms.rooms[0] = 55;
		done = geometry.revealRooms(rooms) == Result::Success && geometry.synchronizeLamps(*dark) == Result::Success && done;
		InvalidateWorldRedundency();
		return done;
	};
	const auto close = [&] { giNumberOfTileTypes = 1; geometry.teardown(); };
	const auto shows = [](INT32 grid, Layer layer) {
		CoopSectorLayerPictures pictures{};
		const std::size_t count = ReadCoopSectorTileLayer(grid, layer, pictures);
		return Shown(pictures.begin(), pictures.begin() + static_cast<std::ptrdiff_t>(count));
	};
	Check(load() && WORLD_COLS == 160 && shows(seen, Layer::Structures) == Shown{Shed} &&
		shows(seen, Layer::Shadows) == Shown{ShedShadow} && GetMapElement(seen).pStructureHead != nullptr,
		"a map with two sheds");
	// The blue flag beside a found mine comes with the mines, not with the map.
	{
		const TILE_ELEMENT savedLever = gTileDatabase[BLUEFLAG_GRAPHIC - 1], savedFlag = gTileDatabase[BLUEFLAG_GRAPHIC];
		gTileDatabase[BLUEFLAG_GRAPHIC - 1].fType = gTileDatabase[BLUEFLAG_GRAPHIC].fType = FIRSTSWITCHES;
		giNumberOfTiles = BLUEFLAG_GRAPHIC + 1;
		LEVELNODE lever{}, flag{};
		lever.usIndex = BLUEFLAG_GRAPHIC - 1; flag.usIndex = BLUEFLAG_GRAPHIC;
		std::uint16_t told = 0;
		Check(CoopSectorTilePicture(seen, Layer::Structures, lever, told) && told == BLUEFLAG_GRAPHIC - 1 &&
			!CoopSectorTilePicture(seen, Layer::Structures, flag, told), "a lever is part of the map, a mine's flag is not");
		giNumberOfTiles = Known;
		gTileDatabase[BLUEFLAG_GRAPHIC - 1] = savedLever; gTileDatabase[BLUEFLAG_GRAPHIC] = savedFlag;
	}
	const auto mapFile = CaptureStaticGeometryCells();
	RememberDedicatedCoopSectorMap();

	// From the server's list of pages to the client's, as they come and go.
	CoopSession::CoopSectorWorld world;
	world.generation = 4; world.x = 9; world.y = 10; world.columns = world.rows = 160;
	CoopSession::CoopSectorPictureBytes server;
	CoopSession::CoopBookPublisher book;
	CoopSession::CoopBookStore copy;
	CoopSession::CoopSectorPicture picture;
	CoopSession::TransportPeer line;
	line.value = 3;
	const auto tell = [&](CoopSession::CoopSectorPageBuilder& pages) {
		if (!server.set(world, pages.finish())) return false;
		server.write(book);
		book.flush(line, 1, [&](const std::uint8_t* bytes, std::size_t size) { return copy.receive(bytes, size, 1); });
		return picture.read(copy, world) && geometry.synchronizeSectorPicture(picture, {}) == Result::Success;
	};
	const auto at = [](auto entry, INT32 grid) {
		entry.column = static_cast<std::uint16_t>(grid % WORLD_COLS);
		entry.row = static_cast<std::uint16_t>(grid / WORLD_COLS);
		return entry;
	};
	CoopSession::CoopSectorTerrain blown = at(CoopSession::CoopSectorTerrain{}, seen);
	blown.layers = 63;
	blown.pictures = {{{Crater, Grass}, {Debris, Blood}, {Rubble}, {}, {BrokenRoof}, {Sandbags}}};
	CoopSession::CoopSectorTerrain bloody = at(CoopSession::CoopSectorTerrain{}, edge);
	bloody.layers = 2; bloody.pictures[1] = {Blood};
	CoopSession::CoopSectorCloud gas = at(CoopSession::CoopSectorCloud{}, open);
	gas.type = TEARGAS_SMOKE_EFFECT;
	CoopSession::CoopSectorCorpse fallen = at(CoopSession::CoopSectorCorpse{}, open);
	fallen.x = fallen.column * CoopSession::CoopSectorCellUnits + 70; fallen.y = fallen.row * CoopSession::CoopSectorCellUnits + 90;
	fallen.type = 1; fallen.body = REGMALE; fallen.direction = 3; fallen.height = 2;
	std::memcpy(fallen.vest.data(), "REDVEST", 7);
	CoopSession::CoopSectorItem rifle = at(CoopSession::CoopSectorItem{}, open), knife = rifle;
	rifle.item = 5; knife.item = 6; knife.height = 12;
	const auto everything = [&](CoopSession::CoopSectorPageBuilder& pages) {
		pages.add(bloody); pages.add(blown); pages.add(gas); pages.add(fallen); pages.add(rifle); pages.add(knife);
	};
	const auto lies = [&](INT32 grid) {
		std::vector<INT32> items;
		ITEM_POOL* pool = nullptr;
		if (GetItemPool(grid, &pool, 0))
			for (; pool != nullptr; pool = pool->pNext) items.push_back(pool->pLevelNode->usIndex);
		return items;
	};

	CoopSession::CoopSectorPageBuilder pages(world);
	everything(pages);
	Check(tell(pages) && geometry.sectorPictureLeftOut() == 0, "a shed is blown up under its roof");
	const MAP_ELEMENT& ruin = GetMapElement(seen);
	Check(shows(seen, Layer::Land) == Shown{Crater, Grass} && ruin.pLandStart == ruin.pLandHead &&
		shows(seen, Layer::Objects) == Shown{Debris, Blood} && shows(seen, Layer::Structures) == Shown{Rubble} &&
		shows(seen, Layer::Shadows).empty() && shows(seen, Layer::Roof) == Shown{BrokenRoof} &&
		shows(seen, Layer::OnRoof) == Shown{Sandbags} && ruin.pStructureHead == nullptr,
		"a crater, debris, blood and rubble lie where it stood, without its shadow");
	Check((ruin.pRoofHead->uiFlags & LEVELNODE_HIDDEN) != 0 && NodeHasAuthorityShade(ruin.pLandHead, 9) &&
		NodeHasAuthorityShade(ruin.pObjectHead, 9) && NodeHasAuthorityShade(ruin.pStructHead, 9),
		"the room stays open to the eye, and what is new has the light of the place");
	Check(shows(unseen, Layer::Structures) == Shown{Shed} && GetMapElement(unseen).pStructureHead != nullptr &&
		shows(edge, Layer::Objects) == Shown{Blood}, "the other shed stands, and blood lies far off");
	ANITILE* const cloud = GetCachedAniTileOfType(open, ANI_STRUCT_LEVEL, ANITILE_SMOKE_EFFECT);
	Check(cloud != nullptr && cloud->usNumFrames == 5 && (GetMapElement(open).ubExtFlags[0] & ANY_SMOKE_EFFECT) == 0,
		"tear gas is drawn, and is gas to nobody");
	Check(giNumRottingCorpse == 1 && gRottingCorpse[0].fActivated && gRottingCorpse[0].pAniTile != nullptr &&
		gRottingCorpse[0].pAniTile->sCurrentFrame == gOneCDirection[3] && gRottingCorpse[0].def.sGridNo == open &&
		(gRottingCorpse[0].pAniTile->pLevelNode->uiFlags & LEVELNODE_ROTTINGCORPSE) != 0 &&
		GetMapElement(open).pStructureHead == nullptr, "the fallen one lies as they fell, in nobody's way");
	ITEM_POOL* pile = nullptr;
	Check(lies(open) == std::vector<INT32>({Rifle, Knife}) && GetItemPool(open, &pile, 0) && pile != nullptr &&
		!gWorldItems[pile->iItemIndex].fExists && gWorldItems[pile->iItemIndex].bVisible == VISIBLE,
		"a rifle and a knife lie in sight, and cannot be anybody's");

	// Time goes by for smoke, and for nothing that could do more.
	if (cloud != nullptr)
	{
		ANITILE_PARAMS explosion{};
		explosion.sGridNo = open; explosion.ubLevelID = ANI_ONROOF_LEVEL; explosion.sDelay = 50;
		explosion.uiFlags = ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_LOOPING | ANITILE_EXPLOSION;
		std::strcpy(explosion.zCachedFile, "TILECACHE\\TEARGAS.STI");
		ANITILE* const bomb = CreateAnimationTile(&explosion);
		std::array<bool, 5> frames{};
		const UINT32 savedClock = guiBaseJA2NoPauseClock;
		for (int step = 0; step < 12; ++step)
		{
			if (cloud->sCurrentFrame >= 0 && cloud->sCurrentFrame < 5) frames[static_cast<std::size_t>(cloud->sCurrentFrame)] = true;
			guiBaseJA2NoPauseClock += 1000;
			geometry.animateSectorPicture();
		}
		// Stock's clouds go round from the picture they began with.
		Check(cloud->sStartFrame >= 0 && cloud->sStartFrame < 4 &&
			std::all_of(frames.begin() + cloud->sStartFrame, frames.end(), [](bool drawn) { return drawn; }) &&
			cloud->sCurrentFrame < 5 && cloud->pLevelNode->sCurrentFrame == cloud->sCurrentFrame,
			"the smoke moves on, round and round");
		Check(bomb != nullptr && bomb->sCurrentFrame == 0 && gRottingCorpse[0].pAniTile->sCurrentFrame == gOneCDirection[3],
			"an explosion does not, and the dead lie still");
		guiBaseJA2NoPauseClock = savedClock;
		if (bomb != nullptr)
		{
			bomb->uiFlags &= ~static_cast<UINT32>(ANITILE_EXPLOSION);
			DeleteAniTile(bomb);
		}
	}

	// The server reads its own world as this one was drawn.
	{
		TacticalWorldSession::Snapshot session = savedSession;
		session.loaded = true; session.worldGeneration = 91;
		RestoreJa2TacticalWorldSession(session);
		CoopSession::CoopSectorWorld loaded;
		CoopSession::CoopSectorPages captured;
		GetMapElement(open).ubExtFlags[0] |= MAPELEMENT_EXT_TEARGAS;
		const auto read = [&] { return CaptureDedicatedCoopSectorPicture(loaded, captured) == nullptr; };
		Check(read() && loaded.generation == 91 && loaded.columns == 160 && loaded.rows == 160, "the server reads its world");
		// Its items are none of this: the drawn ones do not exist.
		CoopSession::CoopSectorPageBuilder expected(world);
		expected.add(bloody); expected.add(blown); expected.add(gas); expected.add(fallen);
		const auto bytes = [&](CoopSession::CoopSectorPages all) {
			std::vector<std::vector<std::uint8_t>> written;
			for (auto& [key, page] : all)
			{
				CoopSession::CoopBookWriter output;
				page.world = world;
				if (!WriteCoopSectorPage(page, output)) output.u8(0);
				written.push_back(output.bytes());
			}
			return written;
		};
		Check(captured.size() == 4 && bytes(captured) == bytes(expected.finish()),
			"every change since the map file, the cloud and the corpse, as they were told");

		const auto count = [&](Kind kind) {
			std::size_t all = 0;
			for (const auto& [key, page] : captured) if (key.kind == kind) all += page.count();
			return all;
		};
		Check(AddObjectToTail(unseen, Blood) != nullptr, "somebody bleeds in the other shed");
		GetMapElement(unseen).ubExtFlags[0] |= MAPELEMENT_EXT_SMOKE;
		GetMapElement(unseen).ubExtFlags[1] |= MAPELEMENT_EXT_SMOKE;
		gRottingCorpse[0].def.bVisible = -1;
		Check(read() && count(Kind::Terrain) == 2 && count(Kind::Clouds) == 2 && count(Kind::Corpses) == 0,
			"nobody is told what is in a room nobody has looked into, nor of a corpse nobody has seen");
		gubWorldRoomHidden[56] = FALSE;
		gRottingCorpse[0].def.bVisible = 1;
		Check(read() && count(Kind::Terrain) == 3 && count(Kind::Clouds) == 3 && count(Kind::Corpses) == 1,
			"once somebody has, it is told");
		gubWorldRoomHidden[56] = TRUE;
		(void)RemoveLevelNodeForStaticPresentation(unseen, 2, GetMapElement(unseen).pObjectHead);
		for (const INT32 grid : {open, unseen})
			for (int level = 0; level < 2; ++level) GetMapElement(grid).ubExtFlags[level] &= ~ANY_SMOKE_EFFECT;
		RestoreJa2TacticalWorldSession(savedSession);
		Check(read() && !loaded.generation && captured.empty(), "no world, no picture");
	}

	// The player's own choice, without a word from the server.
	gGameSettings.fOptions[TOPTION_BLOOD_N_GORE] = FALSE;
	Check(geometry.sectorPictureOptionsChanged() && geometry.synchronizeSectorPicture(picture, {}) == Result::Success &&
		!geometry.sectorPictureOptionsChanged() && shows(seen, Layer::Objects) == Shown{Debris} &&
		shows(edge, Layer::Objects).empty() && gRottingCorpse[0].fActivated, "without blood there is none");
	gGameSettings.fOptions[TOPTION_BLOOD_N_GORE] = TRUE;
	Check(geometry.sectorPictureOptionsChanged() && geometry.synchronizeSectorPicture(picture, {}) == Result::Success &&
		shows(seen, Layer::Objects) == Shown{Debris, Blood} && shows(edge, Layer::Objects) == Shown{Blood},
		"and with it there is again");

	// A picture this installation does not have leaves the rest of its tile.
	blown.pictures[1] = {Debris, 5000};
	everything(pages);
	Check(tell(pages) && geometry.sectorPictureLeftOut() == 1 && shows(seen, Layer::Objects) == Shown{Debris} &&
		shows(seen, Layer::Structures) == Shown{Rubble}, "an unknown picture is left out");
	// The knife is picked up, the gas is gone.
	pages.add(bloody); pages.add(fallen); pages.add(rifle);
	Check(tell(pages) && lies(open) == std::vector<INT32>({Rifle}) && gRottingCorpse[0].fActivated &&
		GetCachedAniTileOfType(open, ANI_STRUCT_LEVEL, ANITILE_SMOKE_EFFECT) == nullptr &&
		shows(seen, Layer::Structures) == Shown{Shed} && GetMapElement(seen).pStructureHead != nullptr,
		"what is not told any more is drawn no more, and a tile that is not told looks like the map file");
	Check(tell(pages) && !gRottingCorpse[0].fActivated && lies(open).empty() && CaptureStaticGeometryCells() == mapFile,
		"with nothing to tell every tile is the map file's again");

	// Somebody who comes late draws the same pages over a new world.
	blown.pictures[1] = {Debris, Blood};
	everything(pages);
	Check(tell(pages), "the shed is blown up again");
	close();
	Check(pAniTileHead == nullptr && giNumRottingCorpse == 0 && GetMapElement(open).pStructHead == nullptr &&
		geometry.synchronizeSectorPicture(picture, {}) == Result::NotLoaded,
		"nothing drawn outlives its world");
	Check(load() && CaptureStaticGeometryCells() == mapFile &&
		geometry.synchronizeSectorPicture(picture, {}) == Result::Success && geometry.sectorPictureLeftOut() == 0 &&
		shows(seen, Layer::Structures) == Shown{Rubble} && shows(seen, Layer::Land) == Shown{Crater, Grass} &&
		giNumRottingCorpse == 1 && lies(open) == std::vector<INT32>({Rifle, Knife}),
		"the next world shows the whole picture at once");
	Check(tell(pages) && CaptureStaticGeometryCells() == mapFile, "and gives it back");

	// A wreck goes on burning: from its first step on it is drawn every frame.
	{
		CoopSession::CoopSectorCorpse wreck = at(CoopSession::CoopSectorCorpse{}, edge);
		wreck.x = wreck.column * CoopSession::CoopSectorCellUnits; wreck.y = wreck.row * CoopSession::CoopSectorCellUnits;
		wreck.type = TANK1_DEAD; wreck.body = TANK_NW; wreck.direction = 1; wreck.wreck = true;
		pages.add(wreck);
		Check(tell(pages) && giNumRottingCorpse == 1 && gRottingCorpse[0].fActivated && gRottingCorpse[0].pAniTile != nullptr,
			"a tank was shot to pieces");
		if (giNumRottingCorpse == 1 && gRottingCorpse[0].fActivated && gRottingCorpse[0].pAniTile != nullptr)
		{
			const ANITILE& fire = *gRottingCorpse[0].pAniTile;
			const INT16 firstFrame = static_cast<INT16>(2 * gOneCDirection[1]);
			Check(fire.usNumFrames == 2 && fire.sCurrentFrame == firstFrame && firstFrame != 0 &&
				(fire.pLevelNode->uiFlags & LEVELNODE_DYNAMIC) == 0, "it begins with the first picture of its direction");
			// The renderer takes this mark away once it has drawn a still picture.
			fire.pLevelNode->uiFlags &= ~static_cast<UINT32>(LEVELNODE_LASTDYNAMIC);
			const UINT32 savedClock = guiBaseJA2NoPauseClock;
			for (int step = 1; step <= 4; ++step)
			{
				ClearRenderFlags(RENDER_FLAG_FULL);
				guiBaseJA2NoPauseClock += 1000;
				geometry.animateSectorPicture();
				Check(fire.sCurrentFrame == firstFrame + step % 2 &&
					(fire.pLevelNode->uiFlags & (LEVELNODE_DYNAMIC | LEVELNODE_LASTDYNAMIC)) == LEVELNODE_DYNAMIC &&
					((GetRenderFlags() & RENDER_FLAG_FULL) != 0) == (step == 1),
					"its fire moves, and the still picture is wiped away once");
			}
			guiBaseJA2NoPauseClock = savedClock;
		}
		Check(tell(pages) && giNumRottingCorpse == 1 && !gRottingCorpse[0].fActivated && CaptureStaticGeometryCells() == mapFile,
			"and it can be taken away");
	}

	// What only stands open is no change of the map: that comes with the doors.
	{
		Check(CoopSectorDoorPicture(FIRSTDOOR6, true) == FIRSTDOOR10 && CoopSectorDoorPicture(FIRSTDOOR10, false) == FIRSTDOOR6 &&
			CoopSectorDoorPicture(FIRSTDOOR6, false) == FIRSTDOOR6 && CoopSectorDoorPicture(Rubble, true) == Rubble,
			"a door has two pictures, rubble has one");
		LEVELNODE* const box = AddStructToTailForStaticPresentation(edge, Crate);
		Check(box != nullptr && box->pStructureData != nullptr && shows(edge, Layer::Structures) == Shown{Crate} &&
			shows(edge, Layer::Shadows) == Shown{CrateShadow}, "a crate in the map file");
		const std::vector<TacticalDoorSnapshot> lifted{{edge, 7, true, true}};
		// This map can still have something where the lid would go.
		LEVELNODE* const barrel = AddLandToHead(edge + 1, Grass) ? AddStructToTailForStaticPresentation(edge + 1, Shed) : nullptr;
		Check(barrel != nullptr && barrel->pStructureData != nullptr, "something beside the crate");
		for (int snapshot = 0; snapshot < 2; ++snapshot)
			Check(geometry.synchronizeDoors(lifted) == Result::Success && box != nullptr && box->usIndex == Crate &&
				box->pStructureData != nullptr && box->pStructureData == FindStructure(edge, STRUCTURE_OPENABLE) &&
				(box->pStructureData->fFlags & STRUCTURE_OPEN) == 0,
				"a crate without room to open stays shut, and the sector stays on the screen");
		if (barrel != nullptr) (void)RemoveLevelNodeForStaticPresentation(edge + 1, 3, barrel);
		Check(GetMapElement(edge + 1).pStructureHead == nullptr, "now there is room");
		RememberDedicatedCoopSectorMap();
		TacticalWorldSession::Snapshot session = savedSession;
		session.loaded = true; session.worldGeneration = 93;
		RestoreJa2TacticalWorldSession(session);
		CoopSession::CoopSectorWorld loaded;
		CoopSession::CoopSectorPages captured;
		const auto told = [&] {
			return CaptureDedicatedCoopSectorPicture(loaded, captured) == nullptr && captured.size() == 1 &&
				captured.begin()->second.terrain.size() == 1 ? captured.begin()->second.terrain[0].pictures : decltype(blown.pictures){};
		};
		Check(geometry.synchronizeDoors(lifted) == Result::Success && box != nullptr && box->usIndex == OpenCrate &&
			GetMapElement(edge + 1).pStructureHead != nullptr &&
			GetMapElement(edge).pShadowHead != nullptr && GetMapElement(edge).pShadowHead->usIndex == OpenCrateShadow &&
			CaptureDedicatedCoopSectorPicture(loaded, captured) == nullptr && captured.empty(),
			"an open crate is not told, nor is its shadow");
		if (box != nullptr && box->usIndex == OpenCrate)
		{
			// Stock can fail to put the other half of a crate where the first one was,
			// and leaves the picture with the name of a structure that is gone.
			STRUCTURE* const lid = box->pStructureData;
			DeleteStructureFromWorldForStaticPresentation(lid);
			const auto pictures = told();
			Check(pictures[2] == Shown{OpenCrate} && pictures[3] == Shown{OpenCrateShadow}, "a picture without a crate is only a picture");
			box->pStructureData = nullptr;
			Check(AddStructureToWorld(edge, 0, &crates[1], box) != FALSE && CaptureDedicatedCoopSectorPicture(loaded, captured) == nullptr &&
				captured.empty(), "the open crate stands there again");
			LEVELNODE* const rubble = AddStructToTailForStaticPresentation(edge, Rubble);
			const auto wrecked = told();
			Check(rubble != nullptr && wrecked[2] == Shown{Crate, Rubble} && wrecked[3] == Shown{CrateShadow},
				"with rubble beside it both are told, the crate as if it were shut");
			if (rubble != nullptr) (void)RemoveLevelNodeForStaticPresentation(edge, 3, rubble);
			RestoreJa2TacticalWorldSession(savedSession);
			// A page takes the crate away and another brings it back. That one stands
			// shut, and the doors of the snapshot open it.
			CoopSession::CoopSectorTerrain corner = at(CoopSession::CoopSectorTerrain{}, edge);
			corner.layers = 12; corner.pictures[2] = {Rubble};
			pages.add(corner);
			Check(tell(pages) && shows(edge, Layer::Structures) == Shown{Rubble} && shows(edge, Layer::Shadows).empty(),
				"only rubble where the crate was");
			corner.pictures[2] = {Crate, Rubble}; corner.pictures[3] = {CrateShadow};
			pages.add(corner);
			Check(server.set(world, pages.finish()), "the page of the crate");
			server.write(book);
			book.flush(line, 1, [&](const std::uint8_t* bytes, std::size_t size) { return copy.receive(bytes, size, 1); });
			Check(picture.read(copy, world) && geometry.synchronizeSectorPicture(picture, lifted) == Result::Success &&
				shows(edge, Layer::Structures) == Shown{Crate, Rubble} && GetMapElement(edge).pStructHead->usIndex == OpenCrate &&
				GetMapElement(edge).pShadowHead != nullptr && GetMapElement(edge).pShadowHead->usIndex == OpenCrateShadow,
				"the crate is open in the picture of a player, too");
			Check(tell(pages) && shows(edge, Layer::Structures) == Shown{Crate} && shows(edge, Layer::Shadows) == Shown{CrateShadow},
				"and the rubble goes away");
		}
		RestoreJa2TacticalWorldSession(savedSession);
	}

	// The server's items: those in sight, the first ones of a pile.
	{
		TacticalWorldSession::Snapshot session = savedSession;
		session.loaded = true; session.worldGeneration = 92;
		RestoreJa2TacticalWorldSession(session);
		const auto savedItems = gWorldItems;
		const UINT32 savedCount = guiNumWorldItems;
		const INT8 visible[] = {HIDDEN_ITEM, VISIBLE, VISIBLE, INVISIBLE, VISIBLE, VISIBLE};
		constexpr std::size_t Lying = std::size(visible);
		std::array<ITEM_POOL, Lying> pool{};
		gWorldItems.assign(Lying, WORLDITEM());
		guiNumWorldItems = Lying;
		LEVELNODE* const node = AddStructToTailForStaticPresentation(open, Rifle);
		for (std::size_t i = 0; i < Lying; ++i)
		{
			gWorldItems[i].fExists = TRUE; gWorldItems[i].bVisible = visible[i]; gWorldItems[i].sGridNo = open;
			gWorldItems[i].object.usItem = static_cast<UINT16>(i + 1);
			pool[i].iItemIndex = static_cast<INT32>(i); pool[i].sGridNo = open;
			pool[i].bRenderZHeightAboveLevel = static_cast<INT8>(i);
			pool[i].pNext = i + 1 < Lying ? &pool[i + 1] : nullptr;
			pool[i].pLevelNode = node;
		}
		if (node != nullptr) { node->uiFlags |= LEVELNODE_ITEM; node->pItemPool = &pool[0]; }
		CoopSession::CoopSectorWorld loaded;
		CoopSession::CoopSectorPages captured;
		Check(node != nullptr && CaptureDedicatedCoopSectorPicture(loaded, captured) == nullptr && captured.size() == 1 &&
			captured.begin()->first.kind == Kind::Items && captured.begin()->second.items.size() == 3,
			"three items of a pile are told");
		if (captured.size() == 1 && captured.begin()->second.items.size() == 3)
		{
			const auto& items = captured.begin()->second.items;
			Check(items[0].item == 2 && items[1].item == 3 && items[2].item == 5 && items[2].height == 4,
				"and none that nobody has found");
		}
		// The same through the shared book, as the runtime writes it for each player.
		CoopSession::CoopBookPublisher written;
		CoopSession::CoopBookStore received;
		CoopSession::CoopSectorPicture shown;
		const auto deliver = [&] {
			WriteDedicatedCoopSectorPicture({}, written);
			written.flush(line, 1, [&](const std::uint8_t* bytes, std::size_t size) { return received.receive(bytes, size, 1); });
			return shown.read(received, loaded);
		};
		Check(deliver() && shown.pages().size() == 1 && shown.pages().begin()->second.items.size() == 3 && !shown.leftOut(),
			"a player's book has them");
		session.loaded = false;
		RestoreJa2TacticalWorldSession(session);
		Check(!deliver(), "and has no sector when none is loaded");
		if (node != nullptr) (void)RemoveLevelNodeForStaticPresentation(open, 3, node);
		gWorldItems = savedItems;
		guiNumWorldItems = savedCount;
		RestoreJa2TacticalWorldSession(savedSession);
	}

	close();
	DeleteTileCache();
	gGameSettings.fOptions[TOPTION_BLOOD_N_GORE] = savedBlood;
	gGameSettings.fOptions[TOPTION_ANIMATE_SMOKE] = savedSmoke;
	Item[5].ubGraphicType = savedGraphicType[0]; Item[6].ubGraphicType = savedGraphicType[1];
	Item[5].ubGraphicNum = savedGraphicNum.first; Item[6].ubGraphicNum = savedGraphicNum.second;
	gMAXITEMS_READ = savedItemCount;
	gTileTypeStartIndex[P1ITEMS] = savedItemStart;
	gTileTypeStartIndex[0] = savedTypeStart; gNumTilesPerType[0] = savedTypeCount;
	gTileDatabaseSize = savedDatabaseSize;
	giNumberOfTileTypes = savedTileTypes; giNumberOfTiles = savedTileCount;
	giCurrentTilesetID = savedTileset; gubNumSets = savedSetCount;
	std::copy(savedTiles.begin(), savedTiles.end(), gTileDatabase);
}

void TestTransactionalStaticShadeTables()
{
	TrashStaticPresentationWorld();
	const INT32 savedTileTypes = giNumberOfTileTypes;
	TILE_IMAGERY* const savedSurface = gTileSurfaceArray[0];
	std::array<INT8, NUMBEROFTILETYPES> savedNewSurfaceFlags{};
	std::memcpy(savedNewSurfaceFlags.data(), gbNewTileSurfaceLoaded,
		savedNewSurfaceFlags.size());
	const UINT32 savedRenderFlags = GetRenderFlags();
	SGPPaletteEntry savedOriginalColors[2]{};
	const UINT8 savedColorCount = LightGetColors(savedOriginalColors);
	SGPPaletteEntry savedDerivedColors[3]{};
	std::memcpy(savedDerivedColors, gpLightColors,
		sizeof(savedDerivedColors));

	std::array<SGPPaletteEntry, 256> palette{};
	for (std::size_t index = 0; index < palette.size(); ++index)
	{
		palette[index].peRed = static_cast<UINT8>(index);
		palette[index].peGreen = static_cast<UINT8>(255 - index);
		palette[index].peBlue = static_cast<UINT8>(index / 2);
	}
	SGPVObject object{};
	object.pPaletteEntry = palette.data();
	TILE_IMAGERY imagery{};
	imagery.vo = &object;
	giNumberOfTileTypes = 1;
	gTileSurfaceArray[0] = &imagery;

	const SGPPaletteEntry twoColors[2]{
		{13, 7, 3, 0}, {2, 11, 17, 0}};
	Check(PrepareWorldForStaticPresentation(1, 1) &&
		LightSetColorsForStaticPresentation(twoColors, 2),
		"two-colour static lighting builds a complete staged palette set");
	bool allTwoColorSlotsPresent = object.pShadeCurrent == object.pShades[4] &&
		object.pGlow == object.pShades[0];
	std::array<PIXEL*, HVOBJECT_SHADE_TABLES> committedShades{};
	for (std::size_t shade = 0; shade < committedShades.size(); ++shade)
	{
		committedShades[shade] = object.pShades[shade];
		allTwoColorSlotsPresent = allTwoColorSlotsPresent &&
			object.pShades[shade] != nullptr;
	}
	Check(allTwoColorSlotsPresent,
		"two-colour static lighting validates all 48 renderer shade slots");

	// A source-object failure is detected before any installed palette is
	// destroyed.  The same prepared world can then retry after its asset owner
	// becomes valid again.
	imagery.vo = nullptr;
	const SGPPaletteEntry retryColor{29, 19, 5, 0};
	const bool rejected = !LightSetColorsForStaticPresentation(&retryColor, 1);
	SGPPaletteEntry colorsAfterFailure[2]{};
	const UINT8 countAfterFailure = LightGetColors(colorsAfterFailure);
	bool installedTablesPreserved = object.pShadeCurrent == object.pShades[4] &&
		object.pGlow == object.pShades[0];
	for (std::size_t shade = 0; shade < committedShades.size(); ++shade)
		installedTablesPreserved = installedTablesPreserved &&
			object.pShades[shade] == committedShades[shade];
	Check(rejected && IsWorldPreparedForStaticPresentation() &&
		countAfterFailure == 2 &&
		std::memcmp(colorsAfterFailure, twoColors, sizeof(twoColors)) == 0 &&
		installedTablesPreserved,
		"failed static colour replacement preserves installed metadata and palettes");

	imagery.vo = &object;
	const bool retrySucceeded =
		LightSetColorsForStaticPresentation(&retryColor, 1) != FALSE;
	bool oneColorSlotsComplete = object.pShadeCurrent == object.pShades[4] &&
		object.pGlow == object.pShades[0];
	for (std::size_t shade = 0; shade < 16; ++shade)
		oneColorSlotsComplete = oneColorSlotsComplete &&
			object.pShades[shade] != nullptr;
	for (std::size_t shade = 16; shade < committedShades.size(); ++shade)
		oneColorSlotsComplete = oneColorSlotsComplete &&
			object.pShades[shade] == nullptr;
	Check(retrySucceeded && oneColorSlotsComplete,
		"static colour setup retries cleanly and replaces all prior colour slots");

	Check(LightSetColorsForStaticPresentation(
		savedOriginalColors, savedColorCount),
		"static shade-table test restores the prior lighting metadata");
	std::memcpy(gpLightColors, savedDerivedColors,
		sizeof(savedDerivedColors));
	(void)DestroyObjectPaletteTables(&object);
	TrashStaticPresentationWorld();
	gTileSurfaceArray[0] = savedSurface;
	giNumberOfTileTypes = savedTileTypes;
	std::memcpy(gbNewTileSurfaceLoaded, savedNewSurfaceFlags.data(),
		savedNewSurfaceFlags.size());
	ClearRenderFlags(~static_cast<UINT32>(0));
	SetRenderFlags(savedRenderFlags);
}

void TestFailedStaticTilesetLoadEntersRetryableColdState()
{
	TrashStaticPresentationWorld();
	const UINT8 savedSetCount = gubNumSets;
	const INT32 savedTileTypes = giNumberOfTileTypes;
	const INT32 savedTileCount = giNumberOfTiles;
	const TILESET_CALLBACK savedCallback = gTilesets[1].MovementCostFnc;
	std::array<CHAR8, 32> savedFilename{};
	std::memcpy(savedFilename.data(),
		gTilesets[1].TileSurfaceFilenames[0], savedFilename.size());

	gubNumSets = 2;
	// LoadTileSurfaces' legacy progress calculation requires at least two
	// configured types; the first missing asset still deterministically fails.
	giNumberOfTileTypes = 2;
	giNumberOfTiles = 1;
	giCurrentTilesetID = 0;
	gTileDatabaseSize = 1;
	gTileDatabase[0] = {};
	gTileDatabase[0].hTileSurface =
		reinterpret_cast<HVOBJECT>(static_cast<std::uintptr_t>(1));
	gTileTypeStartIndex[0] = 77;
	gbDefaultSurfaceUsed[0] = TRUE;
	gbSameAsDefaultSurfaceUsed[0] = TRUE;
	gbNewTileSurfaceLoaded[0] = TRUE;
	std::snprintf(gTilesets[1].TileSurfaceFilenames[0],
		sizeof(gTilesets[1].TileSurfaceFilenames[0]),
		"missing-static-tileset.sti");
	gTilesets[1].MovementCostFnc = &CountMovementCostCallback;
	movementCostCallbacks = 0;

	Check(PrepareWorldForStaticPresentation(1, 1) &&
		!LoadMapTilesetForStaticPresentation(1) &&
		IsWorldPreparedForStaticPresentation() &&
		giCurrentTilesetID == -1 && gTileDatabaseSize == 0 &&
		gTileDatabase[0].hTileSurface == nullptr &&
		gTileTypeStartIndex[0] == 0 && gTileSurfaceArray[0] == nullptr &&
		!gbDefaultSurfaceUsed[0] && !gbSameAsDefaultSurfaceUsed[0] &&
		!gbNewTileSurfaceLoaded[0] && movementCostCallbacks == 0,
		"failed passive tileset load publishes a pointer-free cold resource state");

	// A zero-type synthetic retry exercises the state transition without
	// requiring installed game assets; most importantly, the old id cannot
	// trigger InternalLoadMapTileset's same-id fast path.
	giNumberOfTileTypes = 0;
	giNumberOfTiles = 0;
	Check(LoadMapTilesetForStaticPresentation(1) &&
		giCurrentTilesetID == 1 && gTileDatabaseSize == 0 &&
		movementCostCallbacks == 0,
		"cold passive tileset state retries the same request without simulation callbacks");

	TrashStaticPresentationWorld();
	std::memcpy(gTilesets[1].TileSurfaceFilenames[0], savedFilename.data(),
		savedFilename.size());
	gTilesets[1].MovementCostFnc = savedCallback;
	gubNumSets = savedSetCount;
	giNumberOfTileTypes = savedTileTypes;
	giNumberOfTiles = savedTileCount;
	// Tile resources intentionally remain in the coherent cold state established
	// by the failure; restoring only an old id would recreate the bug under test.
	giCurrentTilesetID = -1;
}
}

int main()
{
	std::printf("== static_presentation_world_lifecycle_tests ==\n");
	const std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-static-presentation-" + std::to_string(
			static_cast<unsigned long long>(SDL_GetTicksNS())));
	std::error_code error;
	std::filesystem::create_directories(root, error);
	Check(!error, "temporary VFS root is available");
	WriteSectorPictureFiles(root);

	vfs_init::VfsConfig config;
	vfs_init::Profile* profile = new vfs_init::Profile();
	profile->m_name = L"static-presentation-world-tests";
	profile->m_root = vfs::Path(root.generic_u8string());
	profile->m_writable = true;
	config.addProfile(profile, true);
	Check(vfs_init::initVirtualFileSystem(config),
		"writable VFS profile initializes");
	Check(InitializeMemoryManager(), "memory manager initializes");
	Check(InitializeFileManager(NULL) && InitializeVideoObjectManager(), "FileMan and image readers initialize");

	TrashStaticPresentationWorld();
	ReleaseWorldTileMap();
	if (gusWorldRoomInfo)
	{
		MemFree(gusWorldRoomInfo);
		gusWorldRoomInfo = nullptr;
	}
	guiWorldRows = OLD_WORLD_ROWS;
	guiWorldCols = OLD_WORLD_COLS;
	ShutDownPathAI();

	MAP_ELEMENT* const initialWorld = gpWorldLevelData;
	UINT16* const initialRooms = gusWorldRoomInfo;
	const UINT32 initialStorageSize = GetWorldTileMapSize();
	Check(!PrepareWorldForStaticPresentation(0, 4) &&
		!PrepareWorldForStaticPresentation(4, 0) &&
		!PrepareWorldForStaticPresentation(WORLD_ROWS_MAX + 1, 4) &&
		!PrepareWorldForStaticPresentation(4, WORLD_COLS_MAX + 1) &&
		!IsWorldPreparedForStaticPresentation() &&
		gpWorldLevelData == initialWorld &&
		gusWorldRoomInfo == initialRooms &&
		GetWorldTileMapSize() == initialStorageSize &&
		WORLD_ROWS == OLD_WORLD_ROWS && WORLD_COLS == OLD_WORLD_COLS,
		"invalid authority dimensions fail without publishing partial storage");

	const TacticalWorldSession::Snapshot coldSession = CaptureJa2TacticalWorld();
	TacticalWorldSession::Snapshot loadedSession = coldSession;
	loadedSession.loaded = true;
	loadedSession.worldGeneration = 91;
	loadedSession.turnSerial = 1;
	RestoreJa2TacticalWorldSession(loadedSession);
	Check(!PrepareWorldForStaticPresentation(3, 4) &&
		!IsWorldPreparedForStaticPresentation() &&
		gpWorldLevelData == initialWorld && gusWorldRoomInfo == initialRooms,
		"a loaded gameplay world excludes passive presentation ownership");
	RestoreJa2TacticalWorldSession(coldSession);

	UINT8 (*const movementCostsBefore)[MAXDIR][2] = gubWorldMovementCosts;
	UINT32* const pathingDataBefore = guiPathingData;
	UINT8* const gridMarkersBefore = gubGridNoMarkers;
	INT16* const coverBefore = gsCoverValue;
	UINT8* const buildingInfoBefore = gubBuildingInfo;
	Check(PrepareWorldForStaticPresentation(3, 4) &&
		IsWorldPreparedForStaticPresentation() &&
		WORLD_ROWS == 3 && WORLD_COLS == 4 &&
		DirectionTablesUseColumnStride(4) &&
		GetWorldTileMapSize() == 12 && gpWorldLevelData != nullptr &&
		gusWorldRoomInfo != nullptr &&
		gubWorldMovementCosts == movementCostsBefore &&
		guiPathingData == pathingDataBefore &&
		gubGridNoMarkers == gridMarkersBefore &&
		gsCoverValue == coverBefore &&
		gubBuildingInfo == buildingInfoBefore &&
		!IsJa2TacticalWorldLoaded(),
		"presentation setup publishes rectangular renderer strides without navigation or gameplay arrays");

	MAP_ELEMENT* const preparedWorld = gpWorldLevelData;
	UINT16* const preparedRooms = gusWorldRoomInfo;
	preparedRooms[11] = 73;
	LEVELNODE* const retainedNode = AllocateNode();
	if (retainedNode)
	{
		GetMapElement(2).pObjectHead = retainedNode;
	}
	Check(retainedNode != nullptr &&
		PrepareWorldForStaticPresentation(3, 4) &&
		gpWorldLevelData == preparedWorld && gusWorldRoomInfo == preparedRooms &&
		GetMapElement(2).pObjectHead == retainedNode && preparedRooms[11] == 73,
		"repeating the exact prepare is idempotent and preserves replayed geometry");
	Check(!PrepareWorldForStaticPresentation(4, 3) &&
		gpWorldLevelData == preparedWorld && gusWorldRoomInfo == preparedRooms &&
		WORLD_ROWS == 3 && WORLD_COLS == 4 &&
		GetMapElement(2).pObjectHead == retainedNode && preparedRooms[11] == 73,
		"an active presentation rejects replacement dimensions transactionally");

	const UINT8 savedSetCount = gubNumSets;
	const INT32 savedTileTypes = giNumberOfTileTypes;
	const INT32 savedTileCount = giNumberOfTiles;
	const INT32 savedTileset = giCurrentTilesetID;
	const TILESET_CALLBACK savedCallback = gTilesets[0].MovementCostFnc;
	gubNumSets = 1;
	giNumberOfTileTypes = 0;
	giNumberOfTiles = 0;
	gTilesets[0].MovementCostFnc = &CountMovementCostCallback;
	giCurrentTilesetID = -1;
	movementCostCallbacks = 0;
	const bool presentationTilesetLoaded =
		LoadMapTilesetForStaticPresentation(0) != FALSE;
	const int presentationCallbackCount = movementCostCallbacks;
	giCurrentTilesetID = -1;
	const bool ordinaryTilesetLoaded = LoadMapTileset(0) != FALSE;
	Check(presentationTilesetLoaded && presentationCallbackCount == 0 &&
		ordinaryTilesetLoaded && movementCostCallbacks == 1,
		"presentation tilesets skip movement callbacks while ordinary loads retain them");
	gTilesets[0].MovementCostFnc = savedCallback;
	gubNumSets = savedSetCount;
	giNumberOfTileTypes = savedTileTypes;
	giNumberOfTiles = savedTileCount;
	giCurrentTilesetID = savedTileset;

	DB_STRUCTURE definition{};
	DB_STRUCTURE_REF reference{};
	DB_STRUCTURE_TILE tile{};
	DB_STRUCTURE_TILE* tilePointers[1] = { &tile };
	definition.ubHitPoints = 100;
	definition.ubNumberOfTiles = 1;
	definition.fFlags = STRUCTURE_OBSTACLE;
	reference.pDBStructure = &definition;
	reference.ppTile = tilePointers;
	LEVELNODE* const structureNode = AllocateNode();
	bool structureInstalled = false;
	if (structureNode)
	{
		GetMapElement(5).pStructHead = structureNode;
		structureInstalled = AddStructureToWorld(
			5, 0, &reference, structureNode) != FALSE;
	}
	gsRecompileAreaTop = 7;
	gsRecompileAreaLeft = 8;
	gsRecompileAreaRight = 9;
	gsRecompileAreaBottom = 10;
	const std::uint64_t generationBeforeTrash =
		CaptureJa2TacticalWorld().worldGeneration;
	TrashStaticPresentationWorld();
	Check(structureInstalled && !IsWorldPreparedForStaticPresentation() &&
		gpWorldLevelData == preparedWorld && gusWorldRoomInfo == preparedRooms &&
		GetWorldTileMapSize() == 12 && WORLD_ROWS == 3 && WORLD_COLS == 4 &&
		DirectionTablesUseColumnStride(4) &&
		GetMapElement(2).pObjectHead == nullptr &&
		GetMapElement(5).pStructHead == nullptr &&
		GetMapElement(5).pStructureHead == nullptr &&
		preparedRooms[11] == 0 &&
		gsRecompileAreaTop == 7 && gsRecompileAreaLeft == 8 &&
		gsRecompileAreaRight == 9 && gsRecompileAreaBottom == 10 &&
		!IsJa2TacticalWorldLoaded() &&
		CaptureJa2TacticalWorld().worldGeneration == generationBeforeTrash,
		"static teardown preserves rectangular renderer strides while freeing renderer/structure state");
	TrashStaticPresentationWorld();
	Check(gpWorldLevelData == preparedWorld && gusWorldRoomInfo == preparedRooms &&
		GetWorldTileMapSize() == 12 && GetMapElement(5).pStructureHead == nullptr,
		"static presentation teardown is idempotent and retains safe zeroed fallback storage");
	Check(!LoadMapTilesetForStaticPresentation(0),
		"presentation tileset loading is unavailable outside its explicit lifecycle");

	TestProductionStaticGeometryReplay();
	TestSectorPicture();
	TestTransactionalStaticShadeTables();
	TestFailedStaticTilesetLoadEntersRetryableColdState();

	gsRecompileAreaTop = 0;
	gsRecompileAreaLeft = 0;
	gsRecompileAreaRight = 0;
	gsRecompileAreaBottom = 0;
	ReleaseWorldTileMap();
	if (gusWorldRoomInfo)
	{
		MemFree(gusWorldRoomInfo);
		gusWorldRoomInfo = nullptr;
	}
	guiWorldRows = OLD_WORLD_ROWS;
	guiWorldCols = OLD_WORLD_COLS;
	ShutdownFileManager();
	ShutdownMemoryManager();
	std::filesystem::remove_all(root, error);
	std::printf("\n%s (%d failure%s)\n",
		failures == 0 ? "STATIC PRESENTATION WORLD TESTS PASSED" :
			"STATIC PRESENTATION WORLD TESTS FAILED",
		failures, failures == 1 ? "" : "s");
	return failures == 0 ? 0 : 1;
}
