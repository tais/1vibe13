#include "DedicatedCoopBook.h"

#include "DedicatedCoopSectorPicture.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::SectorTerrain, 500, &WriteDedicatedCoopSectorPicture},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
	};
	return rows;
}
