#include "DedicatedCoopBook.h"
#include "DedicatedCoopSquadOrders.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::SquadOrders, 0, &WriteDedicatedCoopSquadOrders},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopSquadOrder::Group, &RunDedicatedCoopGroupOrder},
		{CoopSession::CoopSquadOrder::Exchange, &RunDedicatedCoopExchange},
		{CoopSession::CoopSquadOrder::MilitiaAsk, &AskDedicatedCoopMilitia},
		{CoopSession::CoopSquadOrder::Militia, &RunDedicatedCoopMilitia},
		{CoopSession::CoopSquadOrder::TurnMode, &RunDedicatedCoopTurnMode},
		{CoopSession::CoopSquadOrder::Pause, &RunDedicatedCoopPlayerPause},
		{CoopSession::CoopSquadOrder::EndTurnQuietly, &RunDedicatedCoopEndTurnQuietly},
	};
	return rows;
}
