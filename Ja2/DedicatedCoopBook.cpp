#include "DedicatedCoopBook.h"

#include "DedicatedCoopSpeech.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Speech, 0, &WriteDedicatedCoopSpeech},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopEndLineOrder, &RunDedicatedCoopEndLine},
		{CoopSession::CoopMuteMercOrder, &RunDedicatedCoopMuteMerc},
	};
	return rows;
}
