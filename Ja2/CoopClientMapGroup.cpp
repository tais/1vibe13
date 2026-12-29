#include "CoopClientMapGroup.h"

#include "CoopClientAssignments.h"
#include "CoopClientBook.h"
#include "CoopClientMapBoxes.h"
#include "CoopClientMapWays.h"
#include "CoopClientVehicles.h"
#include "FullEngineCoopClientMapContract.h"
#include "FullEngineCoopClientMapTeam.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientRuntime.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "message.h"

#include <Multiplayer/CoopMapCharacter.h>

#include <algorithm>
#include <array>
#include <vector>

// Stock's words about the map.
extern STR16 pMapErrorString[];

using namespace CoopSession;

namespace
{
// DedicatedCoopAssignmentKind's.
constexpr std::uint8_t TrainMilitia = 6, Rest = 7, Wake = 8, Unescort = 9;

const FullEngineCoopClientMapTeam* List = nullptr;
// What the order on its way asks for: the answer names only whether it went well.
CoopMapGroupOrder Sent;
CoopClientMapWays Ways;

CoopClientMapGroupSent Send(CoopMapGroupOrder order, const CoopCampaignTeam* contracts = nullptr) noexcept
{
	try
	{
		std::array<TacticalEntityId, MaximumCoopMapGroup> others{};
		const std::size_t count = List && List->several() ? List->othersThan(order.first, others.data(), others.size()) : 0;
		for (std::size_t at = 0; at < count; ++at)
		{
			const CoopCampaignTeamMember* const member = contracts ? FindCoopCampaignTeamMember(*contracts, others[at]) : nullptr;
			if (!contracts || (member && FullEngineCoopClientMapContract::Available(*member))) order.others.push_back(others[at]);
		}
		if (order.others.empty()) return CoopClientMapGroupSent::Alone;
		CoopBookWriter bytes;
		WriteCoopMapGroupOrder(bytes, order);
		if (!SendCoopClientBookOrder(CoopMapGroupOrderKind, bytes)) return CoopClientMapGroupSent::NotNow;
		Sent = std::move(order);
		return CoopClientMapGroupSent::Sent;
	}
	catch (...) { return CoopClientMapGroupSent::NotNow; }
}

void TellMessage(const wchar_t* text) noexcept
{
	(void)GetFullEngineCoopClientRuntime().addLocalMessage(FullEngineCoopClientLocalLine(text, FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
}

// NotifyPlayerOfAssignmentAttemptFailure, and HandleSelectedMercsBeingPutAsleep's box, which
// stock shows only to players who want to know.
void TellSomeCannot() noexcept
{
	if (Sent.what == CoopMapGroupWork::Assignment && (Sent.kind == Rest || Sent.kind == Wake))
	{
		if (gGameExternalOptions.fSleepDisplayFailNotification) TellCoopClientMapBox(pMapErrorString[Sent.kind == Wake ? 27 : 26]);
		return;
	}
	TellCoopClientMapBox(pMapErrorString[18]);
	if (Sent.what == CoopMapGroupWork::Assignment && Sent.kind == TrainMilitia) TellMessage(pMapErrorString[48]);
}
}

void FollowCoopClientMapGroup(const FullEngineCoopClientMapTeam* list) noexcept
{
	List = list;
	if (!list) Ways.clear();
}

void EndCoopClientMapWays(TacticalEntityId merc, StrategicGroupId gone, const CoopCampaignGroups& groups) noexcept
{
	try
	{
		std::vector<TacticalEntityId> others(MaximumCoopMapGroup);
		others.resize(List && List->several() ? List->othersThan(merc, others.data(), others.size()) : 0);
		Ways.end(groups, others, gone);
		if (CoopClientHelicopterCarries(merc)) return;
		const auto passenger = std::find_if(others.begin(), others.end(), &CoopClientHelicopterCarries);
		if (passenger != others.end()) Ways.endFlight(*passenger);
	}
	catch (...) {}
}

void SendCoopClientMapWays(const CoopCampaignGroups* groups) noexcept
{
	if (!Ways.waiting() || !groups || CoopClientBookOrderPending()) return;
	try
	{
		CoopRouteOrder order;
		CoopBookWriter bytes;
		if (!Ways.next(*groups, order))
		{
			// Nobody ends a way that is being drawn.
			const TacticalEntityId passenger = Ways.takeFlight();
			if (passenger.valid() && !CoopClientHelicopterPlotting()) (void)EndCoopClientHelicopterWay(passenger);
			return;
		}
		WriteCoopRouteOrder(order, bytes);
		if (SendCoopClientBookOrder(CoopRouteOrderKind, bytes)) Ways.sent();
	}
	catch (...) { Ways.clear(); }
}

CoopClientMapGroupSent SendCoopClientMapGroupAssignment(TacticalEntityId merc, std::uint8_t kind, std::uint8_t parameter) noexcept
{
	if (kind == 0 || kind >= Unescort) return CoopClientMapGroupSent::Alone;
	CoopMapGroupOrder order;
	order.what = CoopMapGroupWork::Assignment;
	order.first = merc;
	order.kind = kind;
	// The question about militia named the fees of all their sectors
	// (FullEngineCoopClientMapAssign::FeesOf).
	order.parameter = kind == TrainMilitia && parameter ? CoopMapFeesOfAll : parameter;
	return Send(std::move(order));
}

CoopClientMapGroupSent SendCoopClientMapGroupWork(const CoopAssignOrder& work) noexcept
{
	if (work.work == CoopAssignWork::PayFacilityDebt || work.work == CoopAssignWork::Operate) return CoopClientMapGroupSent::Alone;
	CoopMapGroupOrder order;
	order.what = CoopMapGroupWork::Work;
	order.first = work.merc;
	order.work = work;
	return Send(std::move(order));
}

CoopClientMapGroupSent SendCoopClientMapGroupContract(TacticalEntityId merc, std::uint8_t length,
	const CoopCampaignTeam& team) noexcept
{
	CoopMapGroupOrder order;
	order.what = CoopMapGroupWork::Contract;
	order.first = merc;
	order.kind = length;
	return Send(std::move(order), &team);
}

bool TakeCoopClientMapGroupAnswer(const CoopBookAnswer& given)
{
	if (given.kind != CoopMapGroupOrderKind) return false;
	CoopBookAnswer answer = given;
	const bool someCannot = SplitCoopMapGroupAnswer(answer.text);
	if (Sent.what == CoopMapGroupWork::Contract)
	{
		if (answer.outcome != CoopBookOutcome::Applied && answer.outcome != CoopBookOutcome::Refused) return false;
		// Who does not stay says so; the panel shows what the others now have.
		const wchar_t* const why = CoopClientContractRefusal(answer.detail);
		if (why) TellMessage(why);
		return why != nullptr || answer.outcome == CoopBookOutcome::Applied;
	}
	if (someCannot) TellSomeCannot();
	if (Sent.what == CoopMapGroupWork::Work)
	{
		// The first merc's own answer: the menu it came from waits for it, stock's
		// questions included.
		answer.kind = CoopAssignWorkOrder;
		return TakeCoopClientAssignmentAnswer(answer);
	}
	// What the loaded sector does not allow the server says in words.
	if (answer.outcome != CoopBookOutcome::Applied && !answer.text.empty())
	{
		TellCoopClientMapBox(answer.text.c_str());
		return true;
	}
	return answer.outcome == CoopBookOutcome::Applied;
}
