#include "CoopInventoryAuthority.h"

#include "GameSettings.h"
#include "Handle Items.h"
#include "Items.h"
#include "Overhead.h"
#include "Points.h"
#include "Simulation Commands.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "worlddef.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

namespace
{
void Mix(std::uint64_t& fingerprint, std::uint64_t value) noexcept
{
	for (unsigned byte = 0; byte < 8; ++byte)
	{
		fingerprint ^= static_cast<std::uint8_t>(value);
		fingerprint *= 1099511628211ull;
		value >>= 8;
	}
}

bool CaptureOrdinarySlotMetrics(const OBJECTTYPE& object,
	CoopSession::CoopInventorySlotSummary& slot) noexcept
{
	using Kind = CoopSession::CoopInventoryStatusKind;
	// The ordinary-object proof has already rejected traps, alternate union
	// payloads and attachment graphs that are not ordinary themselves. Never
	// invent semantic details for opaque graphs; attachments are not summarized.
	// Every class the proof admits must be handled here: a false return fails
	// the whole inventory capture.
	switch (Item[object.usItem].usItemClass)
	{
		case IC_AMMO: slot.statusKind = Kind::AmmoRounds; break;
		case IC_MEDKIT: slot.statusKind = Kind::MedicalKitPoints; break;
		case IC_KIT: slot.statusKind = Kind::ToolKitPoints; break;
		case IC_MONEY:
			slot.statusKind = Kind::Money;
			slot.resourceTotal = object.objectStack.front().data.money.uiMoneyAmount;
			return slot.count == 1 && slot.firstCondition >= 0 && slot.firstCondition <= 100 && slot.resourceTotal != 0;
		case IC_MISC: case IC_APPLIABLE:
			// Plain misc objects can move without using them. Their first-status
			// union may mean remaining drink, food or something else; keep the
			// existing raw value without inventing condition or resource points.
			slot.statusKind = Kind::Unknown;
			return true;
		case IC_GUN: case IC_BLADE: case IC_THROWING_KNIFE: case IC_PUNCH:
		case IC_ARMOUR: case IC_FACE:
		case IC_LAUNCHER: case IC_THROWN: case IC_GRENADE: case IC_BOMB: case IC_KEY: case IC_LBEGEAR:
			slot.statusKind = Kind::Condition;
			return slot.firstCondition >= 0 && slot.firstCondition <= 100;
		default: return false;
	}
	std::uint64_t total = 0;
	for (const StackedObjectData& stack : object.objectStack)
	{
		if (slot.statusKind == Kind::AmmoRounds)
			// Ammo uses the unsigned member of the native first-status union;
			// a large native magazine must not become a negative round count.
			total += stack.data.ubShotsLeft;
		else
		{
			if (stack.data.objectStatus < 0 || stack.data.objectStatus > 100)
				return false;
			total += static_cast<std::uint16_t>(stack.data.objectStatus);
		}
	}
	if (total > (std::numeric_limits<std::uint32_t>::max)()) return false;
	slot.resourceTotal = static_cast<std::uint32_t>(total);
	return true;
}

std::uint16_t StatusOf(const OBJECTTYPE& object, const StackedObjectData& one) noexcept
{
	return Item[object.usItem].usItemClass == IC_AMMO ? one.data.ubShotsLeft :
		static_cast<std::uint16_t>(one.data.objectStatus);
}

// Every object of a stack, and what is attached to each, for stock's stack popup
// and item box. The object's own fingerprint covers both, so they need no other
// revision. What a vest or pack holds is not told; its pouches do not come off.
void CaptureSlotDetails(const OBJECTTYPE& object, std::uint8_t slot,
	CoopSession::CoopOwnerInventorySnapshot& candidate)
{
	using namespace CoopSession;
	const std::size_t count = object.ubNumberOfObjects;
	if (count > 1 && candidate.stackObjects.size() + count <= MaximumCoopStackObjects)
	{
		std::uint8_t number = 0;
		for (const StackedObjectData& one : object.objectStack)
			candidate.stackObjects.push_back({slot, number++, StatusOf(object, one)});
	}
	if (Item[object.usItem].usItemClass == IC_LBEGEAR) return;
	std::uint8_t number = 0;
	for (const StackedObjectData& one : object.objectStack)
	{
		std::size_t place = 0;
		for (const OBJECTTYPE& attached : one.attachments)
		{
			if (place > UINT8_MAX) break;
			if (attached.exists() && attached.usItem != NOTHING && attached.usItem < MAXITEMS &&
				!attached.objectStack.empty() && candidate.attachments.size() < MaximumCoopAttachments)
				candidate.attachments.push_back({slot, number, static_cast<std::uint8_t>(place), attached.usItem,
					StatusOf(attached, attached.objectStack.front())});
			++place;
		}
		++number;
	}
}

// Stock's height of an item pool in pixels, as the nearest quarter of a wall
// (0, 12, 25, 37 or 50 pixels). A map file can hold any number there; an odd one
// must not cost the merc its inventory.
std::uint8_t LootHeight(INT8 pixels) noexcept
{
	constexpr int heights[] = {0, 12, 25, 37, 50};
	std::uint8_t nearest = 0;
	for (std::uint8_t level = 1; level <= CoopSession::MaximumCoopLootHeight; ++level)
		if (std::abs(pixels - heights[level]) < std::abs(pixels - heights[nearest])) nearest = level;
	return nearest;
}

bool CaptureGroundPool(std::int32_t grid, std::int8_t level, ITEM_POOL*& head) noexcept
{
	head = nullptr;
	GetItemPool(grid, &head, static_cast<UINT8>(level));
	std::size_t visited = 0;
	ITEM_POOL* previous = nullptr;
	for (ITEM_POOL* pool = head; pool; previous = pool, pool = pool->pNext)
	{
		// A native pool cannot contain more nodes than world-item storage.
		// Bound corrupted cycles; never silently publish a partial good view.
		if (++visited > gWorldItems.size() || pool->pPrev != previous || pool->iItemIndex < 0 ||
			static_cast<std::size_t>(pool->iItemIndex) >= gWorldItems.size() ||
			pool->sGridNo != grid || pool->ubLevel != level) return false;
		// Observe only: the legacy GetJa2TacticalWorldItemId helper may repair
		// or adopt identities, which is forbidden in read-only projection.
		const auto id = GetJa2TacticalWorldItemDirectory().identity(
			static_cast<std::uint32_t>(pool->iItemIndex));
		const WORLDITEM* const item = ResolveJa2TacticalWorldItem(id);
		if (!item || !item->fExists || item->sGridNo != grid || item->ubLevel != level)
			return false;
	}
	return true;
}

bool CaptureGroundItems(TacticalEntityId actor, const TacticalActor& native,
	CoopSession::CoopOwnerInventorySnapshot& candidate, std::uint64_t& fingerprint)
{
	using namespace CoopSession;
	const auto grid = native.position().gridNo();
	const auto level = native.position().level();
	// An arriving/departing actor may not yet occupy a native tile. Keep its
	// carried inventory available, but do not mistake absent ground context for
	// an authoritative empty pile at some guessed location.
	if (grid >= 0 && grid < WORLD_MAX && level >= 0 && level <= 1 &&
		gpWorldLevelData && static_cast<UINT32>(grid) < GetWorldTileMapSize())
	{
		candidate.groundGrid = grid;
		candidate.groundLevel = level;
		std::vector<std::pair<CoopGroundItemSummary, std::uint64_t>> selected;
		selected.reserve(MaximumCoopGroundItems);
		// The merc's own tile first, then what lies beside it on something nobody
		// can stand on, in stock's order.
		for (const CoopGroundReach reach : {CoopGroundReach::OwnTile, CoopGroundReach::North, CoopGroundReach::East,
			CoopGroundReach::South, CoopGroundReach::West})
		{
			if (candidate.groundItemsTruncated) break;
			const auto tile = CoopGroundReachGrid(grid, reach, static_cast<std::uint16_t>(WORLD_COLS),
				static_cast<std::uint16_t>(WORLD_ROWS));
			if (tile < 0 || static_cast<UINT32>(tile) >= GetWorldTileMapSize()) continue;
			ITEM_POOL* head = nullptr;
			if (!CaptureGroundPool(tile, level, head)) return false;
			if (!head || !ItemPoolWithinReach(const_cast<TacticalActor*>(&native), tile)) continue;
			// Stock takes from the top of the furniture before what lies under it.
			const INT8 top = GetLargestZLevelOfItemPool(head);
			const std::size_t before = selected.size();
			for (const INT8 height : {top, INT8(0)})
			{
				if (selected.size() != before || candidate.groundItemsTruncated) break;
				for (ITEM_POOL* pool = head; pool; pool = pool->pNext)
				{
					if (pool->bRenderZHeightAboveLevel != height) continue;
					const auto id = GetJa2TacticalWorldItemDirectory().identity(
						static_cast<std::uint32_t>(pool->iItemIndex));
					const WORLDITEM* const item = ResolveJa2TacticalWorldItem(id);
					if (!item) return false;
					TacticalCoopGroundItemCandidate proof;
					if (!CaptureCoopPickupGroundItem(actor, id, proof)) continue;
					if (proof.item != id || proof.grid != tile || proof.level != level ||
						proof.objectStateFingerprint == 0) return false;
					if (selected.size() == MaximumCoopGroundItems)
					{
						candidate.groundItemsTruncated = true;
						// The native proof has already traversed and validated the whole
						// pool. No need to fingerprint an unbounded number of omitted items.
						break;
					}
					CoopGroundItemSummary ground;
					ground.id = id;
					ground.reach = reach;
					ground.knownTrapped = proof.knownTrapped;
					ground.summary.item = item->object.usItem;
					ground.summary.count = item->object.ubNumberOfObjects;
					ground.summary.firstCondition = item->object.objectStack.front().data.objectStatus;
					ground.summary.support = CoopInventorySlotSupport::OrdinarySwappable;
					if (!CaptureOrdinarySlotMetrics(item->object, ground.summary)) return false;
					selected.emplace_back(ground, proof.objectStateFingerprint);
				}
			}
		}
		std::sort(selected.begin(), selected.end(), [](const auto& left, const auto& right) {
			return left.first.id < right.first.id;
		});
		candidate.groundItems.reserve(selected.size());
		for (auto& item : selected)
		{
			if (!candidate.groundItems.empty() && candidate.groundItems.back().id == item.first.id)
				return false;
			item.first.summary.slot = static_cast<std::uint16_t>(candidate.groundItems.size());
			Mix(fingerprint, item.first.id.slot);
			Mix(fingerprint, item.first.id.incarnation);
			Mix(fingerprint, item.second);
			Mix(fingerprint, static_cast<std::uint8_t>(item.first.reach));
			Mix(fingerprint, item.first.knownTrapped);
			candidate.groundItems.push_back(item.first);
		}
	}
	Mix(fingerprint, static_cast<std::uint32_t>(candidate.groundGrid));
	Mix(fingerprint, static_cast<std::uint8_t>(candidate.groundLevel));
	Mix(fingerprint, candidate.groundItemsTruncated);
	Mix(fingerprint, candidate.groundItems.size());
	return true;
}

// The flagged mines the merc can work on without a step: a flag stands on
// something nobody walks onto, so from beside it. One that nobody has found, or
// whose flag the players took away, is none.
void CaptureMinesInReach(const TacticalActor& native, CoopSession::CoopOwnerInventorySnapshot& candidate) noexcept
{
	using namespace CoopSession;
	if (candidate.groundGrid < 0 || candidate.groundLevel != 0) return;
	for (const CoopGroundReach reach : {CoopGroundReach::OwnTile, CoopGroundReach::North, CoopGroundReach::East,
		CoopGroundReach::South, CoopGroundReach::West})
	{
		const auto tile = CoopGroundReachGrid(candidate.groundGrid, reach, static_cast<std::uint16_t>(WORLD_COLS),
			static_cast<std::uint16_t>(WORLD_ROWS));
		if (tile >= 0 && BlueFlagStandsOn(tile) &&
			FindWorldItemForBombInGridNo(tile, static_cast<INT8>(candidate.groundLevel)) >= 0 &&
			ItemPoolWithinReach(const_cast<TacticalActor*>(&native), tile))
			candidate.minesInReach = static_cast<std::uint8_t>(candidate.minesInReach | (1u << static_cast<unsigned>(reach)));
	}
}

// What the map shows around the merc. It is no part of the revision: an order
// names what the merc carries and what lies in reach, and a pile that somebody
// else takes ten tiles away changes neither.
bool CaptureNearbyLoot(TacticalEntityId actor,
	CoopSession::CoopOwnerInventorySnapshot& candidate)
{
	using namespace CoopSession;
	static_assert(CoopNearbyLootRadius == TacticalCoopNearbyLootRadius,
		"private marker and native nearby-item policies must use the same radius");
	if (candidate.groundGrid >= 0)
	{
		constexpr int radius = CoopNearbyLootRadius;
		constexpr std::size_t maximumTiles = (2 * radius + 1) * (2 * radius + 1);
		std::array<std::int32_t, maximumTiles> tiles{};
		std::size_t tileCount = 0;
		const int originRow = candidate.groundGrid / WORLD_COLS;
		const int originColumn = candidate.groundGrid % WORLD_COLS;
		for (int row = std::max(0, originRow - radius); row <= std::min(WORLD_ROWS - 1, originRow + radius); ++row)
			for (int column = std::max(0, originColumn - radius); column <= std::min(WORLD_COLS - 1, originColumn + radius); ++column)
			{
				const auto grid = row * WORLD_COLS + column;
				if (static_cast<UINT32>(grid) < GetWorldTileMapSize()) tiles[tileCount++] = grid;
			}
		const auto distance = [&](std::int32_t grid) {
			const auto row = grid / WORLD_COLS - originRow;
			const auto column = grid % WORLD_COLS - originColumn;
			return row * row + column * column;
		};
		// Keep the closest tiles under pressure, then serialize in canonical
		// grid order. This is a display cap, never an alternate pickup identity.
		std::sort(tiles.begin(), tiles.begin() + tileCount, [&](auto left, auto right) {
			return distance(left) != distance(right) ? distance(left) < distance(right) : left < right;
		});
		candidate.nearbyLoot.reserve(MaximumCoopNearbyLootMarkers);
		for (std::size_t index = 0; index < tileCount; ++index)
		{
			const auto grid = tiles[index];
			ITEM_POOL* head = nullptr;
			if (!CaptureGroundPool(grid, candidate.groundLevel, head)) return false;
			bool found = false;
			bool medical = false;
			// As in reach: the marker speaks for the top of the furniture, and for
			// what lies under it once the top holds nothing a merc could take.
			const INT8 top = GetLargestZLevelOfItemPool(head);
			INT8 height = top;
			bool inContainer = false;
			for (;; height = 0)
			{
				for (ITEM_POOL* pool = head; pool; pool = pool->pNext)
				{
					if (pool->bRenderZHeightAboveLevel != height) continue;
					const auto id = GetJa2TacticalWorldItemDirectory().identity(
						static_cast<std::uint32_t>(pool->iItemIndex));
					const WORLDITEM* const item = ResolveJa2TacticalWorldItem(id);
					if (!item) return false;
					// Once ordinary loot is proven, only a usable ordinary medkit
					// can improve this marker. Avoid rescanning large nonmedical piles.
					const bool medkit = item->object.usItem < MAXITEMS && item->object.usItem < gMAXITEMS_READ &&
						Item[item->object.usItem].usItemClass == IC_MEDKIT;
					if (found && !medkit) continue;
					if (found && medkit)
					{
						// Empty kits cannot improve an already proven loot marker.
						// Bound this cheap scan before the full native pool proof so a
						// large pile of empty medkits does not cause quadratic work.
						if (item->object.ubNumberOfObjects == 0 ||
							item->object.objectStack.size() != item->object.ubNumberOfObjects ||
							std::none_of(item->object.objectStack.begin(), item->object.objectStack.end(),
								[](const auto& stack) { return stack.data.objectStatus > 0; })) continue;
					}
					TacticalCoopGroundItemCandidate proof;
					if (!CaptureCoopNearbyLootItem(actor, id, proof)) continue;
					if (proof.item != id || proof.grid != grid || proof.level != candidate.groundLevel ||
						proof.objectStateFingerprint == 0) return false;
					found = true;
					// Stock keeps what lies in a container out of the picture.
					inContainer = ((item->usFlags | pool->usFlags) & WORLD_ITEM_DONTRENDER) != 0;
					if (medkit)
					{
						CoopInventorySlotSummary summary;
						summary.firstCondition = item->object.objectStack.front().data.objectStatus;
						if (!CaptureOrdinarySlotMetrics(item->object, summary)) return false;
						medical = summary.resourceTotal != 0;
						if (medical) break;
					}
				}
				if (found || height == 0) break;
			}
			if (!found) continue;
			if (candidate.nearbyLoot.size() == MaximumCoopNearbyLootMarkers)
			{
				candidate.nearbyLootTruncated = true;
				break;
			}
			candidate.nearbyLoot.push_back({grid, candidate.groundLevel, medical, LootHeight(height), inContainer});
		}
		std::sort(candidate.nearbyLoot.begin(), candidate.nearbyLoot.end(), [](const auto& left, const auto& right) {
			return left.grid < right.grid;
		});
	}
	return true;
}
}

bool Ja2CoopInventoryAuthority::capture(TacticalEntityId actor,
	std::uint64_t worldGeneration,
	CoopSession::CoopOwnerInventorySnapshot& output) noexcept
{
	using namespace CoopSession;
	std::int32_t grid = -1;
	const auto refuse = [&](const char* step) noexcept {
		refusedActor_ = actor;
		refusedStep_ = step;
		refusedGrid_ = grid;
		return false;
	};
	const auto world = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!actor.valid() || actor.slot >= entries_.size() || !world ||
		worldGeneration == 0 || world.worldGeneration != worldGeneration ||
		!IsJa2TacticalWorldIntegrityValid()) return refuse("world");
	const TacticalActor* const native = ResolveJa2TacticalEntity(actor);
	if (native) grid = native->position().gridNo();
	if (!native || !native->roster().active() || !native->roster().inSector() ||
		native->roster().team() != gbPlayerNum || native->inventory().size() == 0 ||
		native->inventory().size() > MaximumCoopInventorySlots) return refuse("merc");
	try
	{
		CoopOwnerInventorySnapshot candidate;
		candidate.actor = actor;
		candidate.worldGeneration = worldGeneration;
		candidate.usesNewInventory = UsingNewInventorySystem();
		candidate.slots.reserve(native->inventory().size());
		std::uint64_t fingerprint = 1469598103934665603ull;
		Mix(fingerprint, candidate.usesNewInventory);
		for (std::size_t index = 0; index < native->inventory().size(); ++index)
		{
			const OBJECTTYPE& object = native->inventory()[index];
			CoopInventorySlotSummary slot;
			slot.slot = static_cast<std::uint16_t>(index);
			const auto objectState = CaptureInventorySwapObjectState(
				actor, static_cast<std::uint8_t>(index));
			if (object.usItem != NOTHING || object.ubNumberOfObjects != 0)
			{
				// A list longer than its count is no reason to stop: such a pocket
				// is shown, and takes no orders (its state is 0).
				if (object.usItem == NOTHING || object.usItem >= MAXITEMS ||
					object.usItem >= gMAXITEMS_READ || object.ubNumberOfObjects == 0 ||
					object.objectStack.size() < object.ubNumberOfObjects) return refuse("pocket object");
				slot.item = object.usItem;
				slot.count = object.ubNumberOfObjects;
				slot.firstCondition = object.objectStack.front().data.objectStatus;
				slot.support = objectState != 0
					? CoopInventorySlotSupport::OrdinarySwappable
					: CoopInventorySlotSupport::UnsupportedComplex;
				if (objectState != 0 && !CaptureOrdinarySlotMetrics(object, slot))
					return refuse("pocket status");
				if (objectState != 0) CaptureSlotDetails(object, static_cast<std::uint8_t>(index), candidate);
			}
			else if (objectState == 0) return refuse("empty pocket"); // Never advertise malformed native storage as an empty slot.
			Mix(fingerprint, index);
			Mix(fingerprint, slot.item);
			Mix(fingerprint, slot.count);
			Mix(fingerprint, static_cast<std::uint16_t>(slot.firstCondition));
			Mix(fingerprint, static_cast<std::uint8_t>(slot.support));
			Mix(fingerprint, static_cast<std::uint8_t>(slot.statusKind));
			Mix(fingerprint, slot.resourceTotal);
			Mix(fingerprint, objectState);
			candidate.slots.push_back(slot);
		}
		if (!IsValidCoopInventorySlots(candidate.slots) || !IsValidCoopInventoryDetails(candidate)) return refuse("pockets");
		if (!CaptureGroundItems(actor, *native, candidate, fingerprint)) return refuse("items on the tile");
		if (!CaptureNearbyLoot(actor, candidate)) return refuse("items nearby");
		candidate.disarmPoints = static_cast<std::uint8_t>(std::clamp<int>(
			GetAPsToDisarmMine(const_cast<TacticalActor*>(native)), 0, UINT8_MAX));
		CaptureMinesInReach(*native, candidate);
		Mix(fingerprint, candidate.disarmPoints);
		Mix(fingerprint, candidate.minesInReach);
		if (!IsValidCoopGroundItems(candidate)) return refuse("ground list");
		if (worldGeneration_ != worldGeneration)
		{
			for (auto& entry : entries_) entry = Entry{};
			worldGeneration_ = worldGeneration;
		}
		Entry& entry = entries_[actor.slot];
		const bool sameIdentity = entry.actor == actor && entry.revision != 0;
		const bool unchanged = sameIdentity && entry.fingerprint == fingerprint &&
			entry.usesNewInventory == candidate.usesNewInventory && entry.slots == candidate.slots &&
			entry.groundGrid == candidate.groundGrid && entry.groundLevel == candidate.groundLevel &&
			entry.groundItemsTruncated == candidate.groundItemsTruncated &&
			entry.groundItems == candidate.groundItems &&
			entry.disarmPoints == candidate.disarmPoints && entry.minesInReach == candidate.minesInReach;
		if (!unchanged && sameIdentity && entry.revision ==
			(std::numeric_limits<std::uint64_t>::max)()) return refuse("revision");
		candidate.inventoryRevision = !sameIdentity ? 1 :
			(unchanged ? entry.revision : entry.revision + 1);
		// Allocate the return value before committing a revision. Neither partial
		// allocation nor a failed capture can advertise an unseen new revision.
		CoopOwnerInventorySnapshot copied = candidate;
		entry.actor = actor;
		entry.revision = candidate.inventoryRevision;
		entry.fingerprint = fingerprint;
		entry.usesNewInventory = candidate.usesNewInventory;
		entry.slots = std::move(candidate.slots);
		entry.groundGrid = candidate.groundGrid;
		entry.groundLevel = candidate.groundLevel;
		entry.groundItemsTruncated = candidate.groundItemsTruncated;
		entry.groundItems = std::move(candidate.groundItems);
		entry.disarmPoints = candidate.disarmPoints;
		entry.minesInReach = candidate.minesInReach;
		output = std::move(copied);
		return true;
	}
	catch (...) { return refuse("memory"); }
}
