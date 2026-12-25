#include "DedicatedCoopBook.h"

#include "DedicatedCoopAutoResolve.h"
#include "DedicatedCoopPlacement.h"

#include <Multiplayer/CoopAutoResolve.h>
#include <Multiplayer/CoopPlacement.h>

using CoopSession::CoopAutoResolveOrder;
using CoopSession::CoopAutoResolveOrderKind;
using CoopSession::CoopBookChapter;
using CoopSession::CoopPlacementOrder;
using CoopSession::CoopPlacementOrderKind;

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopBookChapter::AutoResolve, 0, WriteDedicatedCoopAutoResolve},
		{CoopBookChapter::Placement, 0, WriteDedicatedCoopPlacement},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Start), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Pause), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Play), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Fast), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Finish), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::RetreatAll), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::RetreatMerc), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Surrender), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Bandage), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Done), OrderDedicatedCoopAutoResolve},
		{CoopPlacementOrderKind(CoopPlacementOrder::Begin), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Place), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::PlaceGroup), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Spread), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Clear), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Done), OrderDedicatedCoopPlacement},
	};
	return rows;
}
