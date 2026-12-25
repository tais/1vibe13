#include "DedicatedCoopBook.h"

#include "DedicatedCoopAutoResolve.h"

#include <Multiplayer/CoopAutoResolve.h>

using CoopSession::CoopAutoResolveOrder;
using CoopSession::CoopAutoResolveOrderKind;
using CoopSession::CoopBookChapter;

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopBookChapter::AutoResolve, 0, WriteDedicatedCoopAutoResolve},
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
	};
	return rows;
}
