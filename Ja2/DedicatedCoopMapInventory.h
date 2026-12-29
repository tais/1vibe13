#ifndef DEDICATED_COOP_MAP_INVENTORY_H
#define DEDICATED_COOP_MAP_INVENTORY_H

#include <Multiplayer/CoopBookServer.h>

#include <cstddef>

// Stock's sector inventory and the mercs' own on the strategic map, on the co-op server
// (Multiplayer/CoopMapInventory.h). The items stay where stock keeps them: in the loaded
// world, or in its list of what lies in the sectors that are not. Every order takes them
// from there, lets stock's own functions do what its map screen would, and puts them
// back; what does not work out leaves everything as it was.

// The chapter's pages and orders (rows in DedicatedCoopBook.cpp).
void WriteDedicatedCoopMapInventory(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer OpenDedicatedCoopSectorPool(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer MoveDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer DiscardDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer SellDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ConvertDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TidyDedicatedCoopSectorPool(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer MarkDedicatedCoopPoolItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer UseDedicatedCoopHandsKey(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer UnloadDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer MoveAllDedicatedCoopMapItems(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ApplyDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ChangeDedicatedCoopMapItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer SplitDedicatedCoopMapMoney(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer EquipDedicatedCoopMapMerc(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer FillDedicatedCoopMagazines(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// Whose sector stays open for whom goes with the campaign it was opened in.
void ForgetDedicatedCoopSectorPools() noexcept;

// Lines of stock's text tables, which this file has no names for (their enumerations are
// in the game's text header). tests/native_coop_map_inventory_tests.cpp holds them to it.
namespace DedicatedCoopPoolWords
{
inline constexpr std::size_t TacticalNotPossible = 70;      // TacticalStr: CANNOT_DO_INV_STUFF_STR
inline constexpr std::size_t TacticalPickedUp = 210;        // TacticalStr: "%s picked up %s"
inline constexpr std::size_t MessagePassed = 48;            // pMessageStrings: MSG_ITEM_PASSED_TO_MERC
inline constexpr std::size_t MessageNoRoom = 49;            // pMessageStrings: MSG_NO_ROOM_TO_PASS_ITEM
inline constexpr std::size_t MessageDeleted = 18;           // New113Message: MSG113_DELETED
inline constexpr std::size_t MessageDeletedAll = 19;
inline constexpr std::size_t MessageSold = 20;
inline constexpr std::size_t MessageSoldAll = 21;
inline constexpr std::size_t LateNotReachable = 38;         // gzLateLocalizedString
inline constexpr std::size_t PoolNotThatMerc = 1;           // pMapInventoryErrorString
inline constexpr std::size_t PoolNotThereToTake = 2;
inline constexpr std::size_t PoolBattleTake = 3;
inline constexpr std::size_t PoolBattleDrop = 4;
inline constexpr std::size_t PoolNotThereToDrop = 5;
inline constexpr std::size_t RobotWeaponStays = 0;          // szRobotText
inline constexpr std::size_t ResourcesGained = 0;           // szSMilitiaResourceText
}

#endif
