#include "DedicatedCoopBook.h"
#include "DedicatedCoopAssignments.h"

#include <Multiplayer/CoopAssignments.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Assignments, 250, WriteDedicatedCoopAssignments},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopAssignWorkOrder, RunDedicatedCoopAssignOrder},
		{CoopSession::CoopAssignReplyOrder, RunDedicatedCoopAssignReply},
	};
	return rows;
}
