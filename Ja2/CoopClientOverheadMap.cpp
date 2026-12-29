#include "CoopClientOverheadMap.h"

#include "CoopClientRadar.h"
#include "CoopClientRadarPolicy.h"
#include "CoopClientSectorPicture.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "types.h"
#include "input.h"
#include "mousesystem.h"
#include "overhead map.h"

#include <array>
#include <utility>
#include <vector>

namespace
{
CoopClientOverheadPicture Picture;
std::uint64_t World = 0;
// What the map shows now, so that it is handed over only when it changed.
std::vector<CoopClientKnownItem> Items;

bool Fighting(const FullEngineCoopClientPresentationView& view) noexcept
{
	return view.snapshot->turn().turnBased && view.snapshot->turn().inCombat;
}

bool Talking() noexcept
{
	CoopSession::CoopConversation conversation;
	return GetFullEngineCoopClientRuntime().conversation(conversation) && conversation.conversation != 0;
}

bool Current(FullEngineCoopClientPresentationView& view) noexcept
{
	return GetFullEngineCoopClientPresentationReadiness().ready() &&
		GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot != nullptr && !view.resynchronizing;
}

// The items on the ground: what the team sees lying about, and what the server told this
// player's mercs of the piles beside them.
void ShowItems(const FullEngineCoopClientPresentationView& view, bool always)
{
	std::array<const CoopSession::CoopOwnerInventorySnapshot*, CoopSession::MaximumCoopTacticalAssignedActors> owners{};
	std::size_t count = 0;
	for (std::size_t index = 0; index < view.assignedActorCount && index < owners.size(); ++index)
		owners[count++] = view.inventoryFor(view.assignedActors[index]);
	const TacticalWorldDimensions dimensions = view.snapshot->dimensions();
	std::vector<CoopClientKnownItem> known, seen;
	if (const auto* const picture = CoopClientSectorPicture(*view.snapshot, view.state.worldGeneration))
		for (const auto& [key, page] : picture->pages())
			for (const CoopSession::CoopSectorItem& item : page.items)
				seen.push_back({static_cast<std::int32_t>(item.row) * dimensions.columns + item.column,
					static_cast<std::uint8_t>(item.onRoof ? 1 : 0), item.count, item.item});
	CollectCoopClientKnownItems(owners.data(), count, dimensions.columns, dimensions.rows, seen, known);
	if (!always && known == Items) return;
	std::vector<OVERHEAD_MAP_ITEM> shown;
	shown.reserve(known.size());
	for (const CoopClientKnownItem& item : known)
		shown.push_back({item.grid, item.level, item.item, item.count});
	SetOverheadMapItemsForStaticPresentation(shown.data(), static_cast<UINT32>(shown.size()));
	Items = std::move(known);
}
}

bool CoopClientOverheadMapOpen() noexcept
{
	return World != 0;
}

bool OpenCoopClientOverheadMap() noexcept
{
	FullEngineCoopClientPresentationView view;
	if (World != 0 || !Current(view) || Talking()) return false;
	try
	{
		if (!OpenOverheadMapForStaticPresentation(CoopClientNight() ? TRUE : FALSE)) return false;
		World = view.state.worldGeneration;
		Picture.open(view.state.revision, Fighting(view), FullEngineCoopClientMessageClock());
		ShowItems(view, true);
		return true;
	}
	catch (...)
	{
		CloseCoopClientOverheadMap();
		return false;
	}
}

void CloseCoopClientOverheadMap() noexcept
{
	World = 0;
	Items.clear();
	CloseOverheadMapForStaticPresentation();
}

bool CoopClientOverheadMapPoint(std::int32_t& worldX, std::int32_t& worldY) noexcept
{
	INT16 x = 0, y = 0;
	if (World == 0 || !WorldCenterFromOverheadMapForStaticPresentation(&x, &y)) return false;
	worldX = x;
	worldY = y;
	return true;
}

bool RenderCoopClientOverheadMap() noexcept
{
	if (World == 0) return false;
	FullEngineCoopClientPresentationView view;
	if (!Current(view) || view.state.worldGeneration != World || Talking() || Picture.interrupted(Fighting(view)))
	{
		CloseCoopClientOverheadMap();
		return false;
	}
	try
	{
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		if (Picture.stale(view.state.revision, now)) DirtyOverheadMapForStaticPresentation();
		ShowItems(view, false);
		// A map larger than the screen follows the arrow keys, as in stock.
		ScrollOverheadMap();
		RenderOverheadMapForStaticPresentation(!CoopClientRadarAt(gusMouseXPos, gusMouseYPos) ? TRUE : FALSE,
			CoopClientRadarFlash(now) ? TRUE : FALSE);
		return true;
	}
	catch (...)
	{
		CloseCoopClientOverheadMap();
		return false;
	}
}

void ReleaseCoopClientOverheadMap() noexcept
{
	CloseCoopClientOverheadMap();
	TrashOverheadMap();
}
