#include "CoopClientBattleView.h"

#include "CoopClientBook.h"
#include "FullEngineCoopClientRuntime.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "Drugs And Alcohol.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Interface Control.h"
#include "Interface Cursors.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "NPC.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Soldier Find.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "soldier profile type.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationGeometry.h"
#include "TacticalActorStateFlags.h"
#include "TacticalWorldAdapter.h"
#include "Timer Control.h"
#include "lighting.h"
#include "renderworld.h"
#include "structure.h"
#include "tiledef.h"
#include "video.h"
#include "worlddef.h"
#include "worldman.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

void GetSoldierScreenRect(TacticalActor* pSoldier, SGPRect* pRect);
void UpdateFlashingCursorFrames(UINT32 uiCursorIndex);

namespace
{
using namespace CoopSession;

constexpr CoopBookChapter Chapter = CoopBookChapter::BattleView;
constexpr std::uint64_t GlowMs = 100;        // GLOW_ENEMYS
constexpr std::uint64_t CursorFrameMs = 150; // CURSORCOUNTER
constexpr std::uint64_t CursorFlashMs = 250; // CURSORFLASHUPDATE
static_assert(CoopClientFadeDark == SHADE_MIN - 3, "people fade between the ground's shade and stock's darkest");
static_assert(MAX_SOLDIER_ROLE_SYMBOLS == MaximumCoopBattleRoles, "the page holds as many role pictures as stock draws");

// --- People --------------------------------------------------------------------------

struct Facts { bool known = false; CoopBattlePerson person; };
struct FadeState { std::uint8_t mode = 0; std::uint32_t incarnation = 0; std::uint64_t since = 0; };

struct People
{
	std::uint64_t world = 0;
	std::vector<Facts> facts;            // by slot
	std::vector<FadeState> fades;        // by slot: 1 out, 2 in, as in the game
	std::array<std::uint64_t, CoopBattlePeoplePages> revisions{};
	std::vector<TacticalActorSnapshot> strangers; // of the last revision
	std::vector<TacticalActorSnapshot> leaving;
	TacticalEntityId selected;
	bool changed = true;
	bool active = false;                 // stand-ins are in the world
};
People& Persons() noexcept
{
	static People people;
	return people;
}

TacticalActor* StandIn(TacticalEntityId id) noexcept
{
	if (!Persons().active || !id.valid() || id.slot >= TOTAL_SOLDIERS) return nullptr;
	TacticalActor* const actor = GetJa2SoldierRepository().resolve(id.slot);
	return actor && actor->roster().active() && actor->identity().incarnation() == id.incarnation &&
		!TileIsOutOfBounds(actor->position().gridNo()) ? actor : nullptr;
}

const CoopBattlePerson* FactsOf(TacticalEntityId id) noexcept
{
	const People& people = Persons();
	return id.slot < people.facts.size() && people.facts[id.slot].known &&
		people.facts[id.slot].person.incarnation == id.incarnation ? &people.facts[id.slot].person : nullptr;
}

// The pages into the table. A person who is not on them any more keeps their last facts:
// they may still fade out, and a snapshot can be ahead of the page.
void ReadPeoplePages(std::uint64_t world)
{
	People& people = Persons();
	for (std::uint8_t number = 0; number < CoopBattlePeoplePages; ++number)
	{
		const CoopBookPage* const page = CoopClientBookPage(Chapter, number);
		const std::uint64_t revision = page ? page->revision : 0;
		if (revision == people.revisions[number]) continue;
		CoopBattlePeople read;
		if (page && (!ReadCoopBattlePeople(page->bytes, read) || read.worldGeneration != world))
		{
			// The page of another world: read it again when that world is here.
			if (read.worldGeneration == world) people.revisions[number] = revision;
			continue;
		}
		people.revisions[number] = revision;
		for (CoopBattlePerson& person : read.people)
			if (person.slot < people.facts.size())
			{
				Facts& facts = people.facts[person.slot];
				facts.known = true;
				facts.person = std::move(person);
				people.changed = true;
			}
	}
}

void Wear(TacticalActor& merc, std::size_t slot, std::uint16_t item, std::int16_t condition)
{
	if (slot >= merc.inventory().size()) return;
	OBJECTTYPE& object = merc.inventory()[slot];
	if (!object.exists() && item == NOTHING) return;
	object.initialize();
	if (item == NOTHING || item >= MAXITEMS || object.objectStack.empty()) return;
	object.usItem = item;
	object.ubNumberOfObjects = 1;
	object.objectStack.front().data.objectStatus = condition > 0 ? condition : 100;
}

void ApplyGear(TacticalActor& merc, const TacticalActorSnapshot& shown, const CoopBattlePerson* facts)
{
	Wear(merc, HELMETPOS, shown.loadout.helmet.item, shown.loadout.helmet.condition);
	Wear(merc, VESTPOS, shown.loadout.vest.item, shown.loadout.vest.condition);
	Wear(merc, LEGPOS, shown.loadout.legs.item, shown.loadout.legs.condition);
	Wear(merc, HANDPOS, shown.loadout.primaryHand.item, shown.loadout.primaryHand.condition);
	Wear(merc, SECONDHANDPOS, shown.loadout.secondaryHand.item, shown.loadout.secondaryHand.condition);
	std::array<bool, KNIFEPOCKPOS + 1> worn{};
	if (facts)
		for (const CoopBattleGear& gear : facts->gear)
		{
			if (gear.place < CoopBattleGearAttachments)
			{
				if (gear.place >= worn.size() || gear.place <= LEGPOS || gear.place == HANDPOS || gear.place == SECONDHANDPOS) continue;
				Wear(merc, gear.place, gear.item, 100);
				worn[gear.place] = true;
				continue;
			}
			const std::size_t slot = (gear.place - CoopBattleGearAttachments) / 4;
			const std::size_t index = (gear.place - CoopBattleGearAttachments) % 4;
			if (slot > LEGPOS || slot >= merc.inventory().size() || gear.item >= MAXITEMS) continue;
			OBJECTTYPE& object = merc.inventory()[slot];
			if (!object.exists() || object.objectStack.empty()) continue;
			attachmentList& attached = object.objectStack.front().attachments;
			while (attached.size() <= index) attached.emplace_back();
			OBJECTTYPE& piece = *std::next(attached.begin(), static_cast<std::ptrdiff_t>(index));
			piece.initialize();
			piece.usItem = gear.item;
			piece.ubNumberOfObjects = 1;
			if (!piece.objectStack.empty()) piece.objectStack.front().data.objectStatus = 100;
		}
	for (std::size_t slot = HEAD1POS; slot < worn.size(); ++slot)
		if (!worn[slot] && slot != HANDPOS && slot != SECONDHANDPOS) Wear(merc, slot, NOTHING, 0);
}

void ApplyFacts(TacticalActor& merc, const TacticalActorSnapshot& shown, const TacticalSectorSnapshot& sector)
{
	const CoopBattlePerson* const facts = FactsOf(shown.id);
	const bool own = shown.team == gbPlayerNum;
	merc.roster().side() = facts ? facts->side : static_cast<UINT8>(shown.hostileToPlayerTeam ? 1 : 0);
	merc.aiBehavior().neutral() = (facts ? facts->has(CoopBattleNeutral) : !own && !shown.hostileToPlayerTeam) ? TRUE : FALSE;
	merc.vitals().bleeding() = static_cast<INT8>((std::max)(0, (std::min)(127, static_cast<int>(shown.bleeding))));
	merc.movement().stealthMode() = shown.stealth ? TRUE : FALSE;
	merc.deployment().sectorX() = sector.x;
	merc.deployment().sectorY() = sector.y;
	merc.deployment().sectorZ() = sector.z;
	merc.status().clear(SOLDIER_UNDERAICONTROL | SOLDIER_PC);
	merc.featureFlags().clearPrimary(SOLDIER_COVERT_CIV | SOLDIER_COVERT_SOLDIER);
	merc.featureFlags().secondaryFlags() &= ~static_cast<UINT32>(SOLDIER_HUNGOVER);
	merc.drugState().alcoholLevel() = 0.0f;
	merc.skillState().clearCooldown(SOLDIER_COOLDOWN_CRYO);
	if (facts)
	{
		merc.roster().civilianGroup() = facts->civilianGroup;
		merc.roster().soldierClass() = facts->soldierClass;
		merc.statistics().experienceLevel() = facts->experience;
		merc.identity().dataProfile() = facts->dataProfile;
		merc.camouflage().jungleApplied() = facts->camouflage[0];
		merc.camouflage().urbanApplied() = facts->camouflage[1];
		merc.camouflage().desertApplied() = facts->camouflage[2];
		merc.camouflage().snowApplied() = facts->camouflage[3];
		if (facts->has(CoopBattleUnderAi)) merc.status().set(SOLDIER_UNDERAICONTROL);
		if (facts->has(CoopBattleFrozen)) merc.skillState().cooldown(SOLDIER_COOLDOWN_CRYO) = 1;
		if (own)
		{
			// Riding is told with the vehicles; here that person belongs to the squad.
			if (facts->assignment >= 0 && facts->assignment < NUM_ASSIGNMENTS && facts->assignment != VEHICLE)
				merc.assignment().current() = facts->assignment;
			// A disguise colours the name of a merc under orders.
			const UINT32 disguise = (facts->has(CoopBattleCovertCivilian) ? SOLDIER_COVERT_CIV : 0) |
				(facts->has(CoopBattleCovertSoldier) ? SOLDIER_COVERT_SOLDIER : 0);
			if (disguise)
			{
				merc.featureFlags().setPrimary(disguise);
				merc.status().set(SOLDIER_PC);
			}
			switch (facts->drunk)
			{
				case FEELING_GOOD: merc.drugState().alcoholLevel() = 0.5f; break;
				case BORDERLINE: merc.drugState().alcoholLevel() = 1.5f; break;
				case DRUNK: merc.drugState().alcoholLevel() = 3.0f; break;
				case HUNGOVER: merc.featureFlags().setSecondary(SOLDIER_HUNGOVER); break;
				default: break;
			}
		}
	}
	ApplyGear(merc, shown, facts);
	(void)TacticalActorAnimationGeometry::refreshBoundingBox(merc);
}

void ApplyPeople(const TacticalWorldSnapshot& snapshot, TacticalEntityId selected)
{
	People& people = Persons();
	for (const TacticalActorSnapshot& shown : snapshot.actors())
		if (TacticalActor* const merc = StandIn(shown.id)) ApplyFacts(*merc, shown, snapshot.sector());
	for (const TacticalActorSnapshot& shown : people.leaving)
		if (TacticalActor* const merc = StandIn(shown.id)) ApplyFacts(*merc, shown, snapshot.sector());
	// Whom the selected merc sees themselves: the others look faint.
	if (TacticalActor* const merc = StandIn(selected))
	{
		INT8* const known = merc->awareness().opponentKnowledge();
		for (const TacticalActorSnapshot& shown : snapshot.actors())
			if (shown.id.slot < MAX_NUM_SOLDIERS)
			{
				const CoopBattlePerson* const facts = FactsOf(shown.id);
				known[shown.id.slot] = !facts || selected.slot >= CoopBattleWatchers || facts->seenByWatcher(selected.slot)
					? SEEN_CURRENTLY : NOT_HEARD_OR_SEEN;
			}
	}
	people.selected = selected;
	people.changed = false;
}

void ApplyFades(std::uint64_t now)
{
	People& people = Persons();
	const auto apply = [&](std::size_t slot) {
		FadeState& fade = people.fades[slot];
		if (!fade.mode) return;
		TacticalActor* const merc = StandIn({static_cast<std::uint16_t>(slot), fade.incarnation});
		if (!merc) { fade.mode = 0; return; }
		const LEVELNODE* const land = GetMapElement(merc->position().gridNo()).pLandHead;
		const UINT8 ground = land ? land->ubShadeLevel : static_cast<UINT8>(DEFAULT_SHADE_LEVEL);
		const CoopClientFade step = CoopClientFadeAt(fade.mode == 1, ground, now - fade.since);
		if (step.fading)
		{
			merc->renderState().beginFade(fade.mode, static_cast<UINT8>(step.level | (fade.mode == 1 ? ground & 0x30 : 0)),
				merc->position().gridNo());
			return;
		}
		merc->renderState().finishFade();
		if (step.gone) merc->awareness().setVisibilityAndRendered(-1);
		else fade.mode = 0;
	};
	for (std::size_t slot = 0; slot < people.fades.size(); ++slot) apply(slot);
}

// --- Marks in the world --------------------------------------------------------------

enum class Layer : std::uint8_t { Object, Roof, OnRoof, Topmost, Step };
struct Mark { INT32 grid = -1; UINT16 index = 0; Layer layer = Layer::Topmost; };

struct World
{
	bool open = false;
	std::vector<Mark> marks;
	LEVELNODE* lit = nullptr;
	UINT8 litShade = 0;
	bool litDynamic = false;
	// Stock's globals as they were.
	UINT8 team = 0;
	BOOLEAN aboveGuy = FALSE;
	SoldierID guy = NOBODY;
	BOOLEAN blackNumber = FALSE;
	BOOLEAN bodies = FALSE;
};
World& Scene() noexcept
{
	static World world;
	return world;
}

struct PointerState
{
	CoopClientBattlePointer shown;
	bool number = false;
	std::int16_t cost = 0;
	bool dark = false;
	std::uint64_t page = 0;
	bool answered = false;
	CoopSession::CoopBattlePointer answer;
	std::uint64_t frames = 0, flashes = 0, glow = 0;
	UINT32 picture = VIDEO_NO_CURSOR;
};
PointerState& Pointer() noexcept
{
	static PointerState state;
	return state;
}

void Shade(LEVELNODE* node) noexcept
{
	if (!node) return;
	node->ubShadeLevel = DEFAULT_SHADE_LEVEL;
	node->ubNaturalShadeLevel = DEFAULT_SHADE_LEVEL;
}

void Put(INT32 grid, UINT16 index, Layer layer, bool head = false)
{
	if (TileIsOutOfBounds(grid)) return;
	Scene().marks.push_back({grid, index, layer});
	switch (layer)
	{
		case Layer::Object:
			if (AddObjectToHead(grid, index)) Shade(GetMapElement(grid).pObjectHead);
			break;
		case Layer::Roof:
			if (AddRoofToHead(grid, index)) Shade(GetMapElement(grid).pRoofHead);
			break;
		case Layer::OnRoof:
			if (AddOnRoofToHead(grid, index)) Shade(GetMapElement(grid).pOnRoofHead);
			break;
		case Layer::Topmost:
			if (!head) Shade(AddTopmostToTail(grid, index));
			else if (AddTopmostToHead(grid, index)) Shade(GetMapElement(grid).pTopmostHead);
			break;
		case Layer::Step:
			break;
	}
}

LEVELNODE* PutElement(INT32 grid, UINT16 index, INT8 x, INT8 y)
{
	if (TileIsOutOfBounds(grid)) return nullptr;
	Scene().marks.push_back({grid, index, Layer::Topmost});
	LEVELNODE* node = nullptr;
	if (!AddUIElem(grid, index, x, y, &node)) return nullptr;
	Shade(node);
	return node;
}

// The mark in the player's own style, flat or raised (TOPTION_3D_CURSOR).
UINT16 PointerPicture(std::uint8_t number) noexcept
{
	return GetSnapCursorIndex(static_cast<UINT16>(FIRSTPOINTERS1 + number - 1));
}

// DrawUICursor and DrawSnappingCursor.
void PutCursor(const CoopClientBattlePointer& pointer)
{
	if (pointer.cursor >= NUM_UI_CURSORS || pointer.cursor == NO_UICURSOR || TileIsOutOfBounds(pointer.grid)) return;
	const UICursor& row = gUICursors[pointer.cursor];
	const std::uint8_t additional = row.usAdditionalData >= FIRSTPOINTERS1 && row.usAdditionalData <= FIRSTPOINTERS14
		? static_cast<std::uint8_t>(row.usAdditionalData - FIRSTPOINTERS1 + 1) : 2;
	const CoopClientTileMark mark = ChooseCoopClientTileMark(row.uiFlags, additional, pointer.roofView,
		pointer.stealth, pointer.noPoints);
	if (mark.ground)
		Put(pointer.grid, mark.below ? static_cast<UINT16>(FIRSTPOINTERS14) : PointerPicture(mark.ground), Layer::Topmost);
	if (mark.roof) Put(pointer.grid, PointerPicture(mark.roof), Layer::OnRoof);
	if (!(row.uiFlags & UICURSOR_SNAPPING)) return;
	const INT8 up = pointer.roofView ? static_cast<INT8>(-WALL_HEIGHT - 8) : static_cast<INT8>(0);
	const std::uint16_t gait = pointer.cursor >= ALL_MOVE_RUN_UICURSOR && pointer.cursor <= ALL_MOVE_VEHICLE_UICURSOR
		? static_cast<std::uint16_t>(pointer.cursor - ALL_MOVE_RUN_UICURSOR + CONFIRM_MOVE_RUN_UICURSOR) : pointer.cursor;
	switch (gait)
	{
		case CONFIRM_MOVE_RUN_UICURSOR: (void)PutElement(pointer.grid, GOODRUN1, 0, up); break;
		case CONFIRM_MOVE_WALK_UICURSOR: (void)PutElement(pointer.grid, GOODWALK1, 0, up); break;
		case CONFIRM_MOVE_SWAT_UICURSOR: (void)PutElement(pointer.grid, GOODSWAT1, 0, up); break;
		case CONFIRM_MOVE_PRONE_UICURSOR: (void)PutElement(pointer.grid, GOODPRONE1, 0, static_cast<INT8>(up - 6)); break;
		case CONFIRM_MOVE_VEHICLE_UICURSOR: (void)PutElement(pointer.grid, VEHICLEMOVE1, 0, up); break;
		case CANNOT_MOVE_UICURSOR:
			if (pointer.roofView) (void)PutElement(pointer.grid, BADMARKER1, 0, up);
			else Put(pointer.grid, BADMARKER1, Layer::Topmost, true);
			if (gGameSettings.fOptions[TOPTION_3D_CURSOR]) Put(pointer.grid, FIRSTPOINTERS13, Layer::Topmost, true);
			if (pointer.roofView) Put(pointer.grid, FIRSTPOINTERS14, Layer::OnRoof);
			return;
		default: return;
	}
	const PointerState& state = Pointer();
	if (!state.number) return;
	// The price stands on the tile: the picture stock keeps for it is an empty floor.
	if (LEVELNODE* const node = PutElement(pointer.grid, MOCKFLOOR1, 18,
			pointer.roofView ? static_cast<INT8>(9 - WALL_HEIGHT - 10) : static_cast<INT8>(9)))
	{
		node->uiFlags |= LEVELNODE_DISPLAY_AP;
		node->uiAPCost = static_cast<UINT32>(state.cost);
	}
}

// The door or the crate under the hand lights up (SetUpInterface).
void LightInteractive(std::int32_t grid)
{
	if (TileIsOutOfBounds(grid)) return;
	for (STRUCTURE* part = GetMapElement(grid).pStructureHead; part; part = part->pNext)
	{
		if ((part->fFlags & (STRUCTURE_PERSON | STRUCTURE_CORPSE)) ||
			!(part->fFlags & (STRUCTURE_ANYDOOR | STRUCTURE_OPENABLE))) continue;
		const STRUCTURE* const base = FindBaseStructure(part);
		if (!base || TileIsOutOfBounds(base->sGridNo)) continue;
		for (LEVELNODE* node = GetMapElement(base->sGridNo).pStructHead; node; node = node->pNext)
			if (node->pStructureData == base)
			{
				World& scene = Scene();
				scene.lit = node;
				scene.litShade = node->ubShadeLevel;
				scene.litDynamic = (node->uiFlags & LEVELNODE_DYNAMIC) != 0;
				node->ubShadeLevel = 0;
				node->uiFlags |= LEVELNODE_DYNAMIC;
				ResetSpecificLayerOptimizing(TILES_DYNAMIC_STRUCTURES);
				return;
			}
	}
}

void PutPointer(const TacticalWorldSnapshot& snapshot, bool ownTurn)
{
	const CoopClientBattlePointer& pointer = Pointer().shown;
	if (pointer.worldGeneration != snapshot.epoch()) return;
	const TacticalActorSnapshot* const merc = snapshot.find(pointer.selected);
	if (pointer.path && merc && pointer.answer.level == merc->level)
		for (const CoopBattleStep& step : pointer.answer.steps)
		{
			if (TileIsOutOfBounds(step.grid)) continue;
			Scene().marks.push_back({step.grid, 0, Layer::Step});
			DrawPlottedFootstep({step.grid, step.entering, step.leaving, step.colour}, pointer.answer.level ? 1 : 0);
		}
	PutCursor(pointer);
	if (!ownTurn) return;
	const TacticalActorSnapshot* const under = snapshot.find(pointer.hovered);
	if (pointer.ring != CoopClientRing::None && under)
		Put(under->grid, pointer.ring == CoopClientRing::Other ? GOODRING1 : FIRSTPOINTERS2,
			under->level > 0 ? Layer::Roof : Layer::Object);
	if (merc && pointer.path && pointer.answer.actionGrid >= 0 && pointer.answer.actionGrid != merc->grid)
		Put(pointer.answer.actionGrid, PointerPicture(pointer.actionLocked ? 4 : pointer.stealth ? 9 : 2), Layer::Topmost, true);
	LightInteractive(pointer.interactive);
}

void TakeMarksAway() noexcept
{
	World& scene = Scene();
	if (gpWorldLevelData != nullptr)
		for (const Mark& mark : scene.marks)
			switch (mark.layer)
			{
				case Layer::Object: (void)RemoveObject(mark.grid, mark.index); break;
				case Layer::Roof: (void)RemoveRoof(mark.grid, mark.index); break;
				case Layer::OnRoof: (void)RemoveOnRoof(mark.grid, mark.index); break;
				case Layer::Topmost: (void)RemoveTopmost(mark.grid, mark.index); break;
				case Layer::Step: ErasePlottedFootsteps(mark.grid); break;
			}
	scene.marks.clear();
	if (scene.lit)
	{
		scene.lit->ubShadeLevel = scene.litShade;
		if (!scene.litDynamic) scene.lit->uiFlags &= ~static_cast<UINT32>(LEVELNODE_DYNAMIC);
		scene.lit = nullptr;
	}
}

UINT8 ReplicatedRoles(TacticalActor* pSoldier, UINT8 (&ubSymbols)[MAX_SOLDIER_ROLE_SYMBOLS])
{
	const CoopBattlePerson* const facts = FactsOf({static_cast<std::uint16_t>(pSoldier->identity().id().i),
		pSoldier->identity().incarnation()});
	if (!facts) return 0;
	UINT8 count = 0;
	for (const std::uint8_t role : facts->roles)
		if (count < MAX_SOLDIER_ROLE_SYMBOLS && role <= 12) ubSymbols[count++] = role;
	return count;
}

// Stock reads these while it draws a name.
struct LabelScope
{
	LabelScope() noexcept : aboveGuy(gfUIHandleSelectionAboveGuy), guy(gsSelectedGuy), squad(iCurrentTacticalSquad),
		offer(gfUIMouseOnValidCatcher), taker(gubUIValidCatcherID),
		tooltips(gGameSettings.fOptions[TOPTION_ALLOW_SOLDIER_TOOLTIPS])
	{
		SetSoldierRoleSymbolSource(&ReplicatedRoles);
		StartViewportOverlays();
	}
	~LabelScope()
	{
		EndViewportOverlays();
		SetSoldierRoleSymbolSource(NULL);
		gfUIHandleSelectionAboveGuy = aboveGuy;
		gsSelectedGuy = guy;
		iCurrentTacticalSquad = squad;
		gfUIMouseOnValidCatcher = offer;
		gubUIValidCatcherID = taker;
		gGameSettings.fOptions[TOPTION_ALLOW_SOLDIER_TOOLTIPS] = tooltips;
	}
	LabelScope(const LabelScope&) = delete;
	LabelScope& operator=(const LabelScope&) = delete;
	const BOOLEAN aboveGuy;
	const SoldierID guy;
	const INT32 squad;
	const BOOLEAN offer;
	const SoldierID taker;
	const BOOLEAN tooltips;
};

// Stock gives hired, recruited and escorted people bars, and others a word for their health.
// The campaign's record says who was recruited or is escorted; whoever else stands on the
// players' side was hired, and the client has no list of whom one can hire.
struct ProfileScope
{
	explicit ProfileScope(TacticalEntityId id) noexcept
	{
		const TacticalActor* const merc = StandIn(id);
		const CoopBattlePerson* const facts = FactsOf(id);
		if (!merc || !facts || merc->identity().profile() == NO_PROFILE || merc->identity().profile() >= NUM_PROFILES) return;
		profile = &gMercProfiles[merc->identity().profile()];
		kept = profile->ubMiscFlags;
		type = profile->Type;
		profile->ubMiscFlags &= ~(PROFILE_MISC_FLAG_RECRUITED | PROFILE_MISC_FLAG_EPCACTIVE);
		if (facts->has(CoopBattleRecruited)) profile->ubMiscFlags |= PROFILE_MISC_FLAG_RECRUITED;
		if (facts->has(CoopBattleEscorted)) profile->ubMiscFlags |= PROFILE_MISC_FLAG_EPCACTIVE;
		if (type == PROFILETYPE_NONE && merc->roster().team() == gbPlayerNum &&
			!facts->has(CoopBattleRecruited) && !facts->has(CoopBattleEscorted)) profile->Type = PROFILETYPE_AIM;
	}
	~ProfileScope()
	{
		if (!profile) return;
		profile->ubMiscFlags = kept;
		profile->Type = type;
	}
	ProfileScope(const ProfileScope&) = delete;
	ProfileScope& operator=(const ProfileScope&) = delete;
	MERCPROFILESTRUCT* profile = nullptr;
	decltype(MERCPROFILESTRUCT::ubMiscFlags) kept = 0;
	decltype(MERCPROFILESTRUCT::Type) type = 0;
};
}

const CoopBattlePointer* CoopClientBattlePointerAnswer() noexcept
{
	PointerState& state = Pointer();
	const CoopBookPage* const page = CoopClientBookPage(Chapter, CoopBattlePointerPage);
	const std::uint64_t revision = page ? page->revision : 0;
	if (revision != state.page)
	{
		state.page = revision;
		try { state.answered = page && ReadCoopBattlePointer(page->bytes, state.answer); }
		catch (...) { state.answered = false; }
	}
	return state.answered ? &state.answer : nullptr;
}

bool CoopClientBattleHeightsDiffer(std::int32_t left, std::int32_t right) noexcept
{
	return gpWorldLevelData != nullptr && !TileIsOutOfBounds(left) && !TileIsOutOfBounds(right) &&
		GetMapElement(left).sHeight != GetMapElement(right).sHeight;
}

bool CoopClientBattleInTalkRange(std::int32_t left, std::int32_t right) noexcept
{
	return gpWorldLevelData != nullptr && !TileIsOutOfBounds(left) && !TileIsOutOfBounds(right) &&
		PythSpacesAway(left, right) <= NPC_TALK_RADIUS;
}

bool CoopClientBattleThrowingKnife(std::uint16_t item) noexcept
{
	return item < MAXITEMS && Item[item].usItemClass == IC_THROWING_KNIFE;
}

bool ShowCoopClientBattlePointer(const CoopClientBattlePointer& pointer) noexcept
{
	PointerState& state = Pointer();
	try { state.shown = pointer; }
	catch (...) { state.shown = {}; return false; }
	state.number = false;
	if (pointer.cursor >= NUM_UI_CURSORS) return false;
	const UICursor& row = gUICursors[pointer.cursor];
	const UINT32 picture = pointer.cursor != NO_UICURSOR && (row.uiFlags & UICURSOR_FREEFLOWING)
		? row.usFreeCursorName : static_cast<UINT32>(VIDEO_NO_CURSOR);
	if (picture == VIDEO_NO_CURSOR)
	{
		// Something in the world stands for the mouse (a tile's mark, or the person's name
		// and mostly a ring), or the picture stays.
		state.picture = VIDEO_NO_CURSOR;
		return (pointer.cursor == NO_UICURSOR ? Persons().active && StandIn(pointer.hovered) != nullptr
			: Persons().active && !TileIsOutOfBounds(pointer.grid)) && HidePresentationCursor();
	}
	if (pointer.aimed)
	{
		// The end of HandleActivatedTargetCursor.
		RemoveCursorFlags(picture, CURSOR_TO_FLASH);
		RemoveCursorFlags(picture, CURSOR_TO_PLAY_SOUND);
		if (pointer.blocked) SetCursorSpecialFrame(picture, 1);
		else if (pointer.outOfRange)
		{
			SetCursorFlags(picture, CURSOR_TO_FLASH);
			SetCursorFlags(picture, CURSOR_TO_PLAY_SOUND);
		}
		else SetCursorSpecialFrame(picture, 0);
	}
	// HandleAnimatedCursors, on the client's own clock.
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (now - state.frames >= CursorFrameMs)
	{
		state.frames = now;
		UpdateAnimatedCursorFrames(picture);
	}
	if (now - state.flashes >= CursorFlashMs)
	{
		state.flashes = now;
		UpdateFlashingCursorFrames(picture);
	}
	state.picture = picture;
	return SetPresentationCursorFromDatabase(picture) != FALSE;
}

void ShowCoopClientBattleTileNumber(std::int16_t number, bool dark) noexcept
{
	PointerState& state = Pointer();
	state.number = true;
	state.cost = number;
	state.dark = dark;
}

bool AddCoopClientLeavingPeople(const TacticalWorldSnapshot& snapshot, TacticalWorldSnapshot& output) noexcept
{
	People& people = Persons();
	try
	{
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		const auto stranger = [](const TacticalActorSnapshot& actor) {
			return actor.team != gbPlayerNum && actor.active && actor.inSector && actor.id.slot < TOTAL_SOLDIERS;
		};
		std::vector<TacticalActorSnapshot> strangers;
		for (const TacticalActorSnapshot& actor : snapshot.actors())
			if (stranger(actor)) strangers.push_back(actor);
		if (people.world != snapshot.epoch() || people.facts.size() != TOTAL_SOLDIERS)
		{
			// Whoever stands there at first is simply there.
			people = {};
			people.world = snapshot.epoch();
			people.facts.resize(TOTAL_SOLDIERS);
			people.fades.resize(TOTAL_SOLDIERS);
			people.strangers = std::move(strangers);
			return false;
		}
		const auto among = [](const std::vector<TacticalActorSnapshot>& list, TacticalEntityId id) {
			return std::any_of(list.begin(), list.end(), [id](const TacticalActorSnapshot& actor) { return actor.id == id; });
		};
		for (const TacticalActorSnapshot& actor : strangers)
			if (!among(people.strangers, actor.id)) people.fades[actor.id.slot] = {2, actor.id.incarnation, now};
		for (const TacticalActorSnapshot& actor : people.strangers)
			if (!snapshot.find(actor.id) && actor.life > 0)
			{
				people.leaving.push_back(actor);
				people.fades[actor.id.slot] = {1, actor.id.incarnation, now};
			}
		// Back in sight, their slot taken, or faded away.
		people.leaving.erase(std::remove_if(people.leaving.begin(), people.leaving.end(), [&](const TacticalActorSnapshot& actor) {
			const FadeState& fade = people.fades[actor.id.slot];
			return fade.mode != 1 || fade.incarnation != actor.id.incarnation ||
				CoopClientFadeAt(true, 0, now - fade.since).gone ||
				std::any_of(snapshot.actors().begin(), snapshot.actors().end(),
					[&](const TacticalActorSnapshot& other) { return other.id.slot == actor.id.slot; });
		}), people.leaving.end());
		people.strangers = std::move(strangers);
		if (people.leaving.empty()) return false;
		std::vector<TacticalActorSnapshot> actors(snapshot.actors().begin(), snapshot.actors().end());
		actors.insert(actors.end(), people.leaving.begin(), people.leaving.end());
		std::vector<TacticalDoorSnapshot> doors(snapshot.doors().begin(), snapshot.doors().end());
		return TacticalWorldSnapshot::create(snapshot.epoch(), snapshot.dimensions(), snapshot.sector(), snapshot.turn(),
			std::move(actors), std::move(doors), output, TacticalWorldSnapshot::DefaultMaximumActors,
			TacticalWorldSnapshot::DefaultMaximumDoors, snapshot.lighting()) == TacticalSnapshotCreateError::None;
	}
	catch (...)
	{
		people.leaving.clear();
		return false;
	}
}

void CoopClientBattlePeopleChanged() noexcept
{
	Persons().active = true;
	Persons().changed = true;
}

void BeginCoopClientBattleWorld(const TacticalWorldSnapshot& snapshot, TacticalEntityId selected, bool bodies) noexcept
{
	EndCoopClientBattleWorld();
	People& people = Persons();
	if (!people.active || people.world != snapshot.epoch() || gpWorldLevelData == nullptr) return;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	World& scene = Scene();
	bool ready = false;
	try
	{
		ReadPeoplePages(snapshot.epoch());
		if (people.changed || people.selected != selected) ApplyPeople(snapshot, selected);
		ApplyFades(now);
		scene.marks.reserve(MaximumCoopBattleSteps + 16);
		ready = true;
	}
	catch (...) {}

	const TacticalTurnSnapshot& turn = snapshot.turn();
	const bool fight = turn.turnBased && turn.inCombat;
	const CoopClientBattlePointer& pointer = Pointer().shown;
	scene.open = true;
	scene.team = GetJa2TacticalCurrentTeam();
	scene.aboveGuy = gfUIHandleSelectionAboveGuy;
	scene.guy = gsSelectedGuy;
	scene.blackNumber = gfUIDisplayActionPointsBlack;
	scene.bodies = gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES];
	SetJa2TacticalCurrentTeam(static_cast<std::uint8_t>(fight ? turn.activeTeam : gbPlayerNum));
	const bool hovered = pointer.worldGeneration == snapshot.epoch() && StandIn(pointer.hovered) != nullptr;
	gfUIHandleSelectionAboveGuy = hovered ? TRUE : FALSE;
	gsSelectedGuy = hovered ? SoldierID{pointer.hovered.slot} : NOBODY;
	gfUIDisplayActionPointsBlack = Pointer().dark ? TRUE : FALSE;
	// Layers are drawn from what a person wears, so only once that is known.
	if (bodies && ready && !people.changed && people.revisions[0] != 0)
		gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] = TRUE;
	// The client has no game clock to run this counter down.
	if (now - Pointer().glow >= GlowMs)
	{
		Pointer().glow = now;
		giTimerCounters[GLOW_ENEMYS] = 0;
	}
	try { if (ready) PutPointer(snapshot, !fight || turn.activeTeam == gbPlayerNum); }
	catch (...) {}
}

void EndCoopClientBattleWorld() noexcept
{
	World& scene = Scene();
	if (!scene.open) return;
	scene.open = false;
	TakeMarksAway();
	SetJa2TacticalCurrentTeam(scene.team);
	gfUIHandleSelectionAboveGuy = scene.aboveGuy;
	gsSelectedGuy = scene.guy;
	gfUIDisplayActionPointsBlack = scene.blackNumber;
	gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] = scene.bodies;
}

bool DrawCoopClientBattleLabels(const TacticalWorldSnapshot& snapshot, TacticalEntityId hovered) noexcept
{
	const People& people = Persons();
	if (!people.active || people.world != snapshot.epoch() || people.changed) return false;
	try
	{
		const CoopClientBattlePointer& pointer = Pointer().shown;
		const TacticalActor* const merc = StandIn(people.selected);
		TacticalActor* const under = StandIn(hovered);
		const LabelScope labels;
		gGameSettings.fOptions[TOPTION_ALLOW_SOLDIER_TOOLTIPS] = FALSE;
		gfUIHandleSelectionAboveGuy = FALSE;
		gsSelectedGuy = NOBODY;
		gfUIMouseOnValidCatcher = 0;
		gubUIValidCatcherID = NOBODY;
		if (merc && merc->assignment().current() < ON_DUTY) iCurrentTacticalSquad = merc->assignment().current();
		// Everybody first, for their role pictures; then the selected merc, and on top the
		// one under the mouse.
		for (const TacticalActorSnapshot& shown : snapshot.actors())
			if (shown.id != people.selected && shown.id != hovered && StandIn(shown.id))
				DrawSelectedUIAboveGuy(SoldierID{shown.id.slot});
		if (merc && people.selected != hovered)
		{
			const ProfileScope profile(people.selected);
			DrawSelectedUIAboveGuy(merc->identity().id());
		}
		if (!under) return false;
		const ProfileScope profile(hovered);
		gfUIHandleSelectionAboveGuy = TRUE;
		gsSelectedGuy = under->identity().id();
		if (pointer.offer && pointer.hovered == hovered)
		{
			gfUIMouseOnValidCatcher = pointer.offer;
			gubUIValidCatcherID = under->identity().id();
		}
		DrawSelectedUIAboveGuy(under->identity().id());
		return true;
	}
	catch (...) { return false; }
}

bool CoopClientBattleSees(TacticalEntityId merc, TacticalEntityId enemy) noexcept
{
	const CoopBattlePerson* const facts = FactsOf(enemy);
	return facts && merc.valid() && !facts->has(CoopBattleNeutral) && facts->seenByWatcher(merc.slot);
}

void CoopClientBattlePictureBox(const TacticalActorSnapshot& actor, FullEngineCoopClientActorScreenBox& box) noexcept
{
	TacticalActor* const merc = StandIn(actor.id);
	if (!merc) return;
	// A stand-in made anew this frame has no box yet: the mouse must not lose who is there.
	if (Persons().changed) (void)TacticalActorAnimationGeometry::refreshBoundingBox(*merc);
	if (merc->renderState().boundingBoxWidth() <= 0 || merc->renderState().boundingBoxHeight() <= 0) return;
	SGPRect picture{};
	GetSoldierScreenRect(merc, &picture);
	if (picture.iRight <= picture.iLeft || picture.iBottom <= picture.iTop) return;
	box.left = picture.iLeft;
	box.top = picture.iTop;
	box.right = picture.iRight + 1;
	box.bottom = picture.iBottom + 1;
}

void ResetCoopClientBattleView() noexcept
{
	EndCoopClientBattleWorld();
	Persons() = {};
	Pointer() = {};
}
