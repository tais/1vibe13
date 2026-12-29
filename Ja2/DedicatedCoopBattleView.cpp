#include "DedicatedCoopBattleView.h"
#include "DedicatedCoopAttack.h"
#include "DedicatedCoopWorldUse.h"

#include "Animation Control.h"
#include "DEBUG.H"
#include "Drugs And Alcohol.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Handle Items.h"
#include "Handle UI.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "LOS.h"
#include "NPC.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "soldier profile type.h"
#include "Structure Wrap.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationSelection.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorRobotics.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorWeaponHandling.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "UI Cursors.h"
#include "Weapons.h"
#include "opplist.h"
#include "random.h"
#include "structure.h"
#include "worlddef.h"
#include "worldman.h"

#include <Multiplayer/CoopBattleView.h>

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace
{
using namespace CoopSession;

static_assert(MAX_SOLDIER_ROLE_SYMBOLS <= MaximumCoopBattleRoles, "every role picture must fit on the page");
static_assert(HELMETPOS == 0 && VESTPOS == 1 && LEGPOS == 2, "the page counts attachments by these places");

// The snapshot's own rule: strangers only while the side sees them.
bool SideSees(const TacticalActor& actor, std::uint16_t slot) noexcept
{
	return actor.roster().team() == gbPlayerNum ||
		(slot < TOTAL_SOLDIERS && gbPublicOpplist[gbPlayerNum][slot] == SEEN_CURRENTLY);
}

// The worn things a snapshot leaves out and a body shows (the filters of stock's logical
// body types): glasses, packs and holsters, and what hangs on helmet, vest and trousers.
// Stock draws such a body only for people with a profile.
void ReadGear(TacticalActor& actor, CoopBattlePerson& person)
{
	if (actor.identity().profile() == NO_PROFILE) return;
	static constexpr std::uint8_t places[]{HEAD1POS, HEAD2POS, VESTPOCKPOS, LTHIGHPOCKPOS, RTHIGHPOCKPOS,
		CPACKPOCKPOS, BPACKPOCKPOS, GUNSLINGPOCKPOS, KNIFEPOCKPOS};
	for (const std::uint8_t place : places)
		if (place < actor.inventory().size() && actor.inventory()[place].exists())
			person.gear.push_back({place, actor.inventory()[place].usItem});
	for (std::uint8_t worn = HELMETPOS; worn <= LEGPOS; ++worn)
	{
		if (worn >= actor.inventory().size() || !actor.inventory()[worn].exists() ||
			actor.inventory()[worn].objectStack.empty()) continue;
		for (std::uint8_t index = 0; index < 4; ++index)
		{
			const OBJECTTYPE* const attached = actor.inventory()[worn].objectStack.front().GetAttachmentAtIndex(index);
			if (attached && attached->exists())
				person.gear.push_back({static_cast<std::uint8_t>(CoopBattleGearAttachments + 4 * worn + index), attached->usItem});
		}
	}
}

CoopBattlePerson ReadPerson(TacticalActor& actor, TacticalEntityId id)
{
	CoopBattlePerson person;
	person.slot = id.slot;
	person.incarnation = id.incarnation;
	person.side = actor.roster().side();
	person.civilianGroup = actor.roster().civilianGroup();
	person.soldierClass = actor.roster().soldierClass();
	person.experience = actor.statistics().experienceLevel();
	person.dataProfile = actor.identity().dataProfile();
	person.camouflage[0] = actor.camouflage().jungleApplied();
	person.camouflage[1] = actor.camouflage().urbanApplied();
	person.camouflage[2] = actor.camouflage().desertApplied();
	person.camouflage[3] = actor.camouflage().snowApplied();
	const auto flag = [&](bool set, std::uint16_t value) {
		if (set) person.flags = static_cast<std::uint16_t>(person.flags | value);
	};
	flag(actor.aiBehavior().neutral() != 0, CoopBattleNeutral);
	flag(actor.skillState().hasCooldown(SOLDIER_COOLDOWN_CRYO), CoopBattleFrozen);
	flag(actor.status().hasAny(SOLDIER_UNDERAICONTROL), CoopBattleUnderAi);
	const UINT8 profile = actor.identity().profile();
	if (profile != NO_PROFILE && profile < NUM_PROFILES)
	{
		flag((gMercProfiles[profile].ubMiscFlags & PROFILE_MISC_FLAG_RECRUITED) != 0, CoopBattleRecruited);
		flag((gMercProfiles[profile].ubMiscFlags & PROFILE_MISC_FLAG_EPCACTIVE) != 0, CoopBattleEscorted);
	}
	if (actor.roster().team() == gbPlayerNum)
	{
		person.assignment = actor.assignment().current();
		person.drunk = static_cast<std::uint8_t>((std::max)(0, static_cast<int>(GetDrunkLevel(&actor))));
		// Only their own: a spy in the other team stays one.
		flag(actor.featureFlags().hasPrimary(SOLDIER_COVERT_CIV), CoopBattleCovertCivilian);
		flag(actor.featureFlags().hasPrimary(SOLDIER_COVERT_SOLDIER), CoopBattleCovertSoldier);
	}
	else
	{
		if (actor.roster().team() == ENEMY_TEAM || actor.roster().team() == CIV_TEAM)
		{
			UINT8 pictures[MAX_SOLDIER_ROLE_SYMBOLS]{};
			const UINT8 count = GetSoldierRoleSymbols(&actor, pictures);
			person.roles.assign(pictures, pictures + (std::min<unsigned>)(count, MAX_SOLDIER_ROLE_SYMBOLS));
		}
		// For the shade of an enemy the selected merc does not see.
		const SoldierID last = gTacticalStatus.Team[gbPlayerNum].bLastID;
		for (SoldierID watcher = gTacticalStatus.Team[gbPlayerNum].bFirstID; watcher <= last; ++watcher)
		{
			const TacticalEntityId own = GetJa2TacticalEntityDirectory().identity(watcher.i);
			const TacticalActor* const merc = own.valid() ? ResolveJa2TacticalEntity(own) : nullptr;
			if (merc && merc->roster().inSector() && merc->awareness().opponentKnowledge()[id.slot] == SEEN_CURRENTLY)
				person.setSeenByWatcher(watcher.i);
		}
	}
	ReadGear(actor, person);
	return person;
}

// --- The pointer ---------------------------------------------------------------------

struct PlayerPointer { PeerIdentity player{}; CoopBattlePointer pointer; };
std::vector<PlayerPointer> Pointers;
constexpr std::size_t MaximumPointers = 16;

// The merc when they can be asked about at all.
TacticalActor* LiveMerc(TacticalEntityId id) noexcept
{
	if (!id.valid() || !IsJa2TacticalWorldLoaded()) return nullptr;
	TacticalActor* const merc = ResolveJa2TacticalEntity(id);
	return merc && merc->roster().active() && merc->roster().inSector() && merc->roster().team() == gbPlayerNum &&
		merc->vitals().health() > 0 && merc->inventory().size() > HANDPOS &&
		!TileIsOutOfBounds(merc->position().gridNo()) && merc->position().level() >= 0 && merc->position().level() <= 1
		? merc : nullptr;
}

// Stock's lines of sight and fire remember whom they looked at.
struct TargetingScope
{
	explicit TargetingScope(TacticalActor& value) noexcept : merc(value), kept(value.targeting()) {}
	~TargetingScope() { merc.targeting() = kept; }
	TargetingScope(const TargetingScope&) = delete;
	TargetingScope& operator=(const TargetingScope&) = delete;
	TacticalActor& merc;
	const SoldierTargetingComponent kept;
};

void AddFlag(CoopBattlePointer& pointer, bool set, std::uint8_t flag) noexcept
{
	if (set) pointer.flags = static_cast<std::uint8_t>(pointer.flags | flag);
}

void AddPath(CoopBattlePointer& pointer, TacticalActor& merc, INT32 grid, UINT16 mode)
{
	if (TileIsOutOfBounds(grid) || grid == merc.position().gridNo()) return;
	std::vector<PlottedFootstep> plotted;
	if (!PreviewPlotPathSteps(merc, grid, mode, plotted)) return;
	for (const PlottedFootstep& step : plotted)
	{
		if (pointer.steps.size() == MaximumCoopBattleSteps) break;
		pointer.steps.push_back({step.grid, step.entering, step.leaving, step.colour});
	}
}

void AddWalkUp(CoopBattlePointer& pointer, TacticalActor& merc, INT32 grid)
{
	if (TileIsOutOfBounds(grid) || grid == merc.position().gridNo()) return;
	pointer.actionGrid = grid;
	AddPath(pointer, merc, grid, merc.movement().mode());
}

// HandleNonActivatedTargetCursor's check: the gun is empty, and whether there is
// anything to load it with.
void AddAmmunition(CoopBattlePointer& pointer, TacticalActor& merc)
{
	const std::uint16_t item = merc.inventory()[HANDPOS].usItem;
	if (Item[item].usItemClass == IC_THROWING_KNIFE) return;
	const bool second = TacticalActorWeaponHandling::isValidSecondHandShotForReloading(merc) &&
		!ItemIsTwoHanded(merc.inventory()[SECONDHANDPOS].usItem);
	if (EnoughAmmo(&merc, FALSE, HANDPOS) && (!second || EnoughAmmo(&merc, FALSE, SECONDHANDPOS))) return;
	AddFlag(pointer, true, CoopPointerEmpty);
	AddFlag(pointer, FindAmmoToReload(&merc, HANDPOS, NO_SLOT) != NO_SLOT, CoopPointerReload);
}

// Stock's hand and fist only answer to what the player sees. A price for anything else
// would tell where somebody hides or something is buried.
bool PileInSight(const TacticalActor& merc, INT32 grid) noexcept
{
	ITEM_POOL* pile = nullptr;
	if (!GetItemPool(grid, &pile, static_cast<UINT8>(merc.position().level()))) return false;
	for (; pile; pile = pile->pNext)
		if (ITEMPOOL_VISIBLE(pile)) return true;
	return false;
}
bool SomebodyInSight(const TacticalActor& merc, INT32 grid) noexcept
{
	const SoldierID there = WhoIsThere2(grid, merc.position().level());
	if (there == NOBODY || there == merc.identity().id()) return false;
	const TacticalEntityId id = GetJa2TacticalEntityDirectory().identity(there.i);
	const TacticalActor* const person = id.valid() ? ResolveJa2TacticalEntity(id) : nullptr;
	return person && SideSees(*person, id.slot);
}

// UIHandleLCOnTerrain: the turn, or raising the weapon when the merc looks there already,
// which stock's cursor always flashes. False for a pose nobody turns from.
bool LookPrice(TacticalActor& merc, INT32 grid, INT32& cost, bool& flashes)
{
	if (merc.animationPlayback().state() >= NUMANIMATIONSTATES) return false;
	const UINT8 height = gAnimControl[merc.animationPlayback().state()].ubEndHeight;
	if (height != ANIM_STAND && height != ANIM_CROUCH && height != ANIM_PRONE) return false;
	flashes = GetDirectionFromGridNo(grid, &merc) == merc.position().direction();
	if (!flashes)
	{
		cost = GetAPsToLook(&merc);
		return true;
	}
	const UINT16 ready = TacticalActorAnimationSelection::pickReady(merc, false,
		merc.attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD &&
			gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3);
	cost = ready != INVALID_ANIMATION ? GetAPsToReadyWeapon(&merc, ready) : 0;
	return true;
}

INT32 StrikeGrid(TacticalActor& merc, INT32 grid, INT16& cost, INT16 aim = 0)
{
	UINT8 direction = 0;
	INT32 struck = NOWHERE;
	const std::uint16_t item = DedicatedCoopMeleeWeapon(merc);
	return FindMeleeActionGrid(merc, grid, item < MAXITEMS && Item[item].usItemClass == IC_BLADE, direction, struck, cost, aim);
}

// The aim a shot was priced at; none where it has no price.
std::uint8_t PricedAim(const CoopTacticalPreviewResult& answered) noexcept
{
	return answered.computed ? answered.aim
		: answered.request.aim == CoopTacticalPreviewHighestAim ? std::uint8_t{0} : answered.request.aim;
}

// What the locked shot or blow costs with one aim more; false when there is none.
bool NextAimPrice(const CoopTacticalPreviewResult& answered, TacticalActor& merc, INT32 grid, INT32& points)
{
	const INT16 aim = PricedAim(answered);
	const std::uint16_t weapon = DedicatedCoopMeleeWeapon(merc);
	if (weapon < MAXITEMS)
	{
		const std::uint32_t kind = Item[weapon].usItemClass;
		// A blow has one level, which counts as half of stock's number (PreviewMeleeAttack).
		INT16 cost = 0;
		if (aim != 0 || TileIsOutOfBounds(StrikeGrid(merc, grid, cost,
				static_cast<INT16>((kind == IC_BLADE ? REFINE_KNIFE_2 : REFINE_PUNCH_2) / 2)))) return false;
		points = cost;
		return true;
	}
	if (aim >= AllowedAimingLevels(&merc, grid)) return false;
	points = CalcTotalAPsToAttack(&merc, grid, TRUE, static_cast<INT16>(aim + 1));
	// The preview's own price counts the rounds of full auto.
	if (answered.computed) points += answered.actionPoints - CalcTotalAPsToAttack(&merc, grid, TRUE, aim);
	return true;
}

void BuildPointer(const CoopTacticalPreviewResult& answered, TacticalActor& merc, CoopBattlePointer& pointer)
{
	const CoopTacticalPreviewRequest& request = answered.request;
	const TargetingScope targeting(merc);
	switch (request.kind)
	{
		case CoopTacticalPreviewKind::AimedFire:
		{
			// HandleActivatedTargetCursor.
			// Without a target it is a locked tile, or the last one of a drawn burst.
			const bool person = request.target.valid();
			TacticalActor* const target = person ? ResolveJa2TacticalEntity(request.target) : nullptr;
			// Nothing about somebody the side has lost, not even whether a wall is between.
			if (person && (!target || !SideSees(*target, request.target.slot))) return;
			const INT32 grid = target ? target->position().gridNo() : request.destination;
			const INT8 level = target ? target->position().level() : static_cast<INT8>(request.level);
			if (TileIsOutOfBounds(grid)) return;
			AddAmmunition(pointer, merc);
			AddFlag(pointer, (target ? SoldierToSoldierBodyPartChanceToGetThrough(&merc, target, request.bodyPart)
				: SoldierToLocationChanceToGetThrough(&merc, grid, level, merc.targeting().cubeLevel(), NOBODY)) <
				OK_CHANCE_TO_GET_THROUGH, CoopPointerBlocked);
			AddFlag(pointer, !InRange(&merc, grid), CoopPointerOutOfRange);
			merc.targeting().level() = level;
			// The preview's own price counts the rounds of full auto.
			AddFlag(pointer, PricedAim(answered) == 0 && answered.computed ? answered.actionPoints > answered.availablePoints
				: !EnoughPoints(&merc, CalcTotalAPsToAttack(&merc, grid, TRUE, 0), 0, FALSE), CoopPointerTooDear);
			INT32 next = 0;
			AddFlag(pointer, NextAimPrice(answered, merc, grid, next) && !EnoughPoints(&merc, static_cast<INT16>(next), 0, FALSE),
				CoopPointerNextAimTooDear);
			return;
		}
		case CoopTacticalPreviewKind::Move:
		{
			// UIOKMoveDestination, on the merc's own level: what is hidden there stays so.
			BOOLEAN visible = FALSE;
			const bool secret = DoesGridNoContainHiddenStruct(request.destination, &visible) && !visible;
			// Whoever drives moves the vehicle: its way, not that of the merc inside.
			TacticalEntityId body = request.shooter;
			std::uint16_t gait = CoopMoveGait(request.aim);
			TacticalActor* const mover = TacticalMoverFor(request.shooter, body, gait) ? ResolveJa2TacticalEntity(body) : nullptr;
			if (!secret && (!mover || !NewOKDestination(mover, request.destination, FALSE, mover->position().level()) ||
					(merc.status().hasAny(SOLDIER_ROBOT) && !TacticalActorRobotics::canBeControlled(merc))))
				AddFlag(pointer, true, CoopPointerCannotMove);
			// No price means no way: do not look for it a second time.
			else if (mover && answered.computed)
			{
				const WalkBackwardsScope way((request.aim & CoopMoveBackwards) != 0);
				AddPath(pointer, *mover, request.destination, gait);
			}
			return;
		}
		case CoopTacticalPreviewKind::FirstAid:
		{
			TacticalActor* const patient = ResolveJa2TacticalEntity(request.target);
			if (!patient || !answered.computed || answered.outcome != CoopTacticalPreviewOutcome::Ready) return;
			UINT8 direction = 0;
			INT32 treated = NOWHERE;
			INT16 walk = 0;
			AddWalkUp(pointer, merc, FindFirstAidActionGrid(merc, patient->position().gridNo(), direction, treated, walk));
			return;
		}
		case CoopTacticalPreviewKind::Pointer:
			break;
		default:
			return;
	}
	const INT32 grid = request.destination;
	// What has no price is nothing to walk to, nor to be said about.
	if (!answered.computed) return;
	const bool tooDear = answered.outcome == CoopTacticalPreviewOutcome::Refused;
	switch (static_cast<CoopPointerAsk>(request.aim))
	{
		case CoopPointerAsk::Pickup:
		{
			INT32 from = NOWHERE;
			UINT16 cost = 0;
			if (FindItemPickupAction(merc, grid, from, cost)) AddWalkUp(pointer, merc, from);
			return;
		}
		case CoopPointerAsk::Door:
		{
			UINT8 direction = 0;
			INT32 walk = 0;
			AddWalkUp(pointer, merc, FindDoorActionGrid(merc, grid, direction, walk));
			return;
		}
		case CoopPointerAsk::Talk:
			// UIHandleTOnTerrain.
			AddFlag(pointer, !SoldierTo3DLocationLineOfSightTest(&merc, grid, merc.position().level(), 3, TRUE,
				CALC_FROM_ALL_DIRS), CoopPointerUnheard);
			return;
		case CoopPointerAsk::ShotGround:
		case CoopPointerAsk::ShotRoof:
		{
			// HandleNonActivatedTargetCursor.
			const INT8 level = static_cast<CoopPointerAsk>(request.aim) == CoopPointerAsk::ShotRoof ? 1 : 0;
			AddAmmunition(pointer, merc);
			AddFlag(pointer, SoldierToLocationChanceToGetThrough(&merc, grid, level, merc.targeting().cubeLevel(), NOBODY) <
				OK_CHANCE_TO_GET_THROUGH, CoopPointerBlocked);
			AddFlag(pointer, !InRange(&merc, grid), CoopPointerOutOfRange);
			return;
		}
		case CoopPointerAsk::Strike:
		{
			INT16 cost = 0;
			AddWalkUp(pointer, merc, StrikeGrid(merc, grid, cost));
			AddFlag(pointer, tooDear, CoopPointerTooDear);
			return;
		}
		case CoopPointerAsk::Look:
		{
			// The tile the merc faces already is marked.
			INT32 cost = 0;
			bool facing = false;
			if (LookPrice(merc, grid, cost, facing) && facing) pointer.actionGrid = grid;
			return;
		}
		default:
		{
			INT32 from = NOWHERE, cost = 0;
			if (PriceDedicatedCoopWorldUse(merc, static_cast<CoopPointerAsk>(request.aim), grid, from, cost)) AddWalkUp(pointer, merc, from);
			return;
		}
	}
}
}

void WriteDedicatedCoopBattlePeople(const CoopBookView& view, CoopBookPublisher& book)
{
	std::vector<CoopBattlePeople> pages;
	if (view.tactical && view.worldGeneration && IsJa2TacticalWorldLoaded() && gbPlayerNum < MAXTEAMS)
	{
		const TacticalEntityDirectory& directory = GetJa2TacticalEntityDirectory();
		const std::size_t slots = (std::min)(directory.maximumSlots(), static_cast<std::size_t>(TOTAL_SOLDIERS));
		for (std::size_t slot = 0; slot < slots; ++slot)
		{
			const TacticalEntityId id = directory.identity(static_cast<std::uint16_t>(slot));
			TacticalActor* const actor = id.valid() ? ResolveJa2TacticalEntity(id) : nullptr;
			if (!actor || !actor->roster().active() || !actor->roster().inSector() ||
				!SideSees(*actor, id.slot)) continue;
			if (pages.empty() || pages.back().people.size() == MaximumCoopBattlePeoplePerPage)
			{
				if (pages.size() == CoopBattlePeoplePages) break;
				pages.emplace_back();
				pages.back().worldGeneration = view.worldGeneration;
			}
			pages.back().people.push_back(ReadPerson(*actor, id));
		}
	}
	for (std::size_t page = 0; page < pages.size(); ++page)
	{
		CoopBookWriter bytes;
		WriteCoopBattlePeople(bytes, pages[page]);
		(void)book.write(CoopBookChapter::BattleView, static_cast<std::uint8_t>(page), bytes.bytes());
	}
	for (std::size_t page = pages.size(); page < CoopBattlePeoplePages; ++page)
		(void)book.write(CoopBookChapter::BattleView, static_cast<std::uint8_t>(page), {});
}

void WriteDedicatedCoopBattlePointer(const CoopBookView& view, CoopBookPublisher& book)
{
	CoopBookWriter bytes;
	// Off the battlefield the last question is over; a player who joins again counts from one.
	if (!view.tactical)
		Pointers.erase(std::remove_if(Pointers.begin(), Pointers.end(),
			[&](const PlayerPointer& entry) { return entry.player == view.player; }), Pointers.end());
	for (const PlayerPointer& entry : Pointers)
		if (entry.player == view.player && entry.pointer.requestId) WriteCoopBattlePointer(bytes, entry.pointer);
	(void)book.write(CoopBookChapter::BattleView, CoopBattlePointerPage, bytes.bytes());
}

void AnswerDedicatedCoopPointer(const CoopTacticalPreviewRequest& request, CoopTacticalPreviewResult& result) noexcept
{
	try
	{
		TacticalActor* const merc = LiveMerc(request.shooter);
		const INT32 grid = request.destination;
		if (!merc || TileIsOutOfBounds(grid)) return;
		// A preview never moves the campaign's random numbers.
		ScopedReconstructionRandom privateRandom;
		if (!privateRandom.active()) return;
		const TargetingScope targeting(*merc);
		INT32 cost = 0;
		bool refused = false;
		switch (static_cast<CoopPointerAsk>(request.aim))
		{
			case CoopPointerAsk::Pickup:
			{
				INT32 from = NOWHERE;
				UINT16 points = 0;
				if (!PileInSight(*merc, grid) || !FindItemPickupAction(*merc, grid, from, points)) return;
				cost = points;
				break;
			}
			case CoopPointerAsk::Door:
			{
				// DrawUIMovementPath's MOVEUI_TARGET_INTTILES.
				UINT8 direction = 0;
				INT32 walk = 0;
				if (TileIsOutOfBounds(FindDoorActionGrid(*merc, grid, direction, walk))) return;
				cost = walk + GetAPsToOpenDoor(merc) + GetAPsToChangeStance(merc, ANIM_STAND);
				break;
			}
			case CoopPointerAsk::Talk:
				cost = APBPConstants[AP_TALK];
				break;
			case CoopPointerAsk::ShotGround:
			case CoopPointerAsk::ShotRoof:
			{
				CoopBattlePointer empty;
				AddAmmunition(empty, *merc);
				merc->targeting().level() = static_cast<CoopPointerAsk>(request.aim) == CoopPointerAsk::ShotRoof ? 1 : 0;
				cost = empty.has(CoopPointerReload) ? GetAPsToAutoReload(merc, false)
					: empty.has(CoopPointerEmpty) ? 0 : CalcTotalAPsToAttack(merc, grid, TRUE, 0);
				break;
			}
			case CoopPointerAsk::Strike:
			{
				INT16 points = 0;
				if (!SomebodyInSight(*merc, grid) || TileIsOutOfBounds(StrikeGrid(*merc, grid, points))) return;
				cost = points;
				break;
			}
			case CoopPointerAsk::Look:
				if (!LookPrice(*merc, grid, cost, refused)) return;
				break;
			default:
			{
				INT32 from = NOWHERE;
				if (!PriceDedicatedCoopWorldUse(*merc, static_cast<CoopPointerAsk>(request.aim), grid, from, cost)) return;
				break;
			}
		}
		if (cost < 0 || cost > (std::numeric_limits<std::int16_t>::max)()) return;
		result.computed = true;
		result.actionPoints = static_cast<std::int16_t>(cost);
		result.availablePoints = static_cast<std::int16_t>((std::max)(0, static_cast<int>(merc->actionPoints().current())));
		result.outcome = !refused && EnoughPoints(merc, result.actionPoints, 0, FALSE)
			? CoopTacticalPreviewOutcome::Ready : CoopTacticalPreviewOutcome::Refused;
	}
	catch (...) {}
}

void RememberDedicatedCoopPointer(const PeerIdentity& player, const CoopTacticalPreviewResult& answered) noexcept
{
	try
	{
		CoopBattlePointer pointer;
		pointer.requestId = answered.request.requestId;
		// Not their merc, or another world: nothing to say about it.
		const bool theirs = answered.outcome != CoopTacticalPreviewOutcome::Stale &&
			answered.outcome != CoopTacticalPreviewOutcome::NotYours;
		TacticalActor* const merc = theirs ? LiveMerc(answered.request.shooter) : nullptr;
		if (merc && (answered.request.destination < 0 || !TileIsOutOfBounds(answered.request.destination)))
		{
			pointer.level = static_cast<std::uint8_t>(merc->position().level());
			ScopedReconstructionRandom privateRandom;
			if (privateRandom.active()) BuildPointer(answered, *merc, pointer);
		}
		for (PlayerPointer& entry : Pointers)
			if (entry.player == player) { entry.pointer = std::move(pointer); return; }
		if (Pointers.size() >= MaximumPointers) Pointers.erase(Pointers.begin());
		Pointers.push_back({player, std::move(pointer)});
	}
	catch (...) {}
}
