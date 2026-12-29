#include "CoopClientBook.h"
#include "CoopClientBattleEvents.h"
#include "CoopClientSquadOrders.h"
#include "CoopClientSkills.h"
#include "CoopClientMapBoxes.h"
#include "CoopClientMapGroup.h"
#include "CoopClientMapInventory.h"

#include "CoopClientAutoResolve.h"
#include "CoopClientPlacement.h"
#include "CoopClientVehicles.h"
#include "CoopClientCountry.h"
#include "CoopClientCampaignStart.h"
#include "CoopClientAssignments.h"
#include "FullEngineCoopClientMapRoutes.h"
#include "CoopClientSpeech.h"
#include "CoopClientBattleMenus.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientSectorExit.h"

#include <algorithm>

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookOutcome;

const std::vector<CoopClientBookAnswerRow>& CoopClientBookAnswers()
{
	static const std::vector<CoopClientBookAnswerRow> rows{
		{CoopSession::CoopBookChapter::AutoResolve, TakeCoopClientAutoResolveAnswer},
		{CoopSession::CoopBookChapter::Placement, TakeCoopClientPlacementAnswer},
		{CoopSession::CoopBookChapter::SectorExit, &TakeCoopClientSectorExitAnswer},
		{CoopSession::CoopBookChapter::Vehicles, TakeCoopClientVehicleAnswer},
		{CoopSession::CoopBookChapter::Country, TakeCoopClientCountryAnswer},
		{CoopSession::CoopBookChapter::SquadOrders, &TakeCoopClientSquadAnswer},
		{CoopSession::CoopBookChapter::CampaignStart, TakeCoopClientCampaignStartAnswer},
		{CoopSession::CoopBookChapter::Assignments, TakeCoopClientAssignmentAnswer},
		{CoopSession::CoopBookChapter::Skills, &TakeCoopClientSkillAnswer},
		{CoopSession::CoopBookChapter::Routes, TakeFullEngineCoopClientMapRoutesAnswer},
		{CoopSession::CoopBookChapter::Speech, &TakeCoopClientSpeechAnswer},
		{CoopSession::CoopBookChapter::BattleMenus, TakeCoopClientBattleMenusAnswer},
		{CoopSession::CoopBookChapter::MapBoxes, &TakeCoopClientMapBoxAnswer},
		{CoopSession::CoopBookChapter::MapCharacter, &TakeCoopClientMapGroupAnswer},
		{CoopSession::CoopBookChapter::MapInventory, &TakeCoopClientMapInventoryAnswer},
	};
	return rows;
}

const CoopSession::CoopBookPage* CoopClientBookPage(CoopSession::CoopBookChapter chapter, std::uint8_t number) noexcept
{
	const CoopSession::CoopBookStore* const book = GetFullEngineCoopClientRuntime().book();
	return book ? book->page(chapter, number) : nullptr;
}

std::uint64_t CoopClientBookChanges(CoopSession::CoopBookChapter chapter) noexcept
{
	const CoopSession::CoopBookStore* const book = GetFullEngineCoopClientRuntime().book();
	return book ? book->changes(chapter) : 0;
}

bool SendCoopClientBookOrder(std::uint16_t kind, const CoopSession::CoopBookWriter& order, std::uint64_t seen) noexcept
{
	return GetFullEngineCoopClientRuntime().sendBookOrder(kind, seen, order.bytes()) ==
		CoopSession::FullEngineCoopClientResult::Success;
}

bool CoopClientBookOrderPending() noexcept
{
	const CoopSession::CoopBookStore* const book = GetFullEngineCoopClientRuntime().book();
	return book && book->pending();
}

const wchar_t* CoopClientBookAnswerText(const CoopBookAnswer& answer) noexcept
{
	if (!answer.text.empty()) return answer.text.c_str();
	switch (answer.outcome)
	{
		case CoopBookOutcome::Refused:
		case CoopBookOutcome::Invalid: return L"That is not possible.";
		case CoopBookOutcome::NotNow: return L"That is not possible right now.";
		case CoopBookOutcome::Stale: return L"That changed in the meantime. Look again and try once more.";
		case CoopBookOutcome::Lost: return L"The connection broke before that reached the server. Try again.";
		case CoopBookOutcome::None:
		case CoopBookOutcome::Applied: break;
	}
	return nullptr;
}

void ServeCoopClientBook(void (*tell)(const wchar_t* text)) noexcept
{
	ServeCoopClientBattleEvents(GetFullEngineCoopClientRuntime().book());
	try
	{
		CoopBookAnswer answer;
		if (!GetFullEngineCoopClientRuntime().takeBookAnswer(answer)) return;
		const auto& rows = CoopClientBookAnswers();
		const auto row = std::find_if(rows.begin(), rows.end(), [&](const CoopClientBookAnswerRow& candidate) {
			return candidate.chapter == CoopSession::CoopBookOrderChapter(answer.kind);
		});
		if (row != rows.end() && row->take && row->take(answer)) return;
		if (const wchar_t* const text = CoopClientBookAnswerText(answer); text && tell) tell(text);
	}
	catch (...) {}
}
