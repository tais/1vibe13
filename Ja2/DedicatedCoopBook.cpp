#include "DedicatedCoopBook.h"

#include "DedicatedCoopScenes.h"
#include <Multiplayer/CoopScenes.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Scenes, 250, &WriteDedicatedCoopScenes},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopScenePlayOrder, &PlayDedicatedCoopScene},
		{CoopSession::CoopSceneSeenOrder, &SeenDedicatedCoopScene},
		{CoopSession::CoopSceneAnswerOrder, &AnswerDedicatedCoopScene},
	};
	return rows;
}
