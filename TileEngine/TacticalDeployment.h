#ifndef JA2_TACTICAL_DEPLOYMENT_H
#define JA2_TACTICAL_DEPLOYMENT_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstdint>
#include <vector>

// Whom stock's placement screen lists for the prepared battle, and the side they come from
// (an insertion code: north, east, south, west, or the centre in an ambush), in its order.
// Asked before the sector is entered; whoever lands in it is not placed. False: somebody
// comes from where no player can place them.
struct NativePlacementMerc { TacticalEntityId merc; std::uint8_t side = 0; };
bool ListHeadlessPreBattlePlacements(std::vector<NativePlacementMerc>& mercs);
// The tiles players chose, for the next entry only. Each is a click on stock's screen: the
// merc gets the entry point nearest to it. The others are spread.
struct NativePlacementWish { TacticalEntityId merc; std::int32_t tile = -1; };
void WishHeadlessPreBattlePlacements(std::vector<NativePlacementWish> wishes) noexcept;

// The words of stock's placement screen, for a client that draws it itself.
enum class NativePlacementWord : std::uint8_t
{
	Clear, Spread, Group, Done, ClearHelp, SpreadHelp, GroupHelp, DoneHelp, DoneHelpWhileUnplaced,
	Sector, ChooseEntryPositions, NoWayIn, InvalidPlace, Ok
};
const wchar_t* TacticalPlacementWord(NativePlacementWord word) noexcept;

// The native Spread action, without overhead-map widgets or a local click.
// Called only within an explicitly requested headless pre-battle world entry.
// Uses the same side fallback, RNG, sweet-spot placement and facing as the GUI.
// Failure after placement starts is not recoverable by replaying the operation.
bool SpreadHeadlessPreBattleMercs();

#endif
