#include "DedicatedCoopBook.h"
#include "DedicatedCoopVehicles.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Vehicles, 500, WriteDedicatedCoopVehicles},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopVehicleBoardOrder, RunDedicatedCoopVehicleBoarding},
		{CoopSession::CoopHelicopterFlyOrder, RunDedicatedCoopHelicopterFlight},
		{CoopSession::CoopVehicleAnswerOrder, RunDedicatedCoopVehicleAnswer},
	};
	return rows;
}
