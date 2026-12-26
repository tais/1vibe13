#include "CoopClientCountry.h"

#include "CoopClientBook.h"
#include "CoopClientPlaceNames.h"
#include "FullEngineCoopClientMapLanding.h"

#include <cstdint>
#include <utility>

using CoopSession::CoopBookChapter;

namespace
{
CoopSession::CoopCampaignKnowledge Country;
std::uint64_t CountryChanges = 0;
CoopSession::CoopBookAnswer LandingAnswer;
}

const CoopSession::CoopCampaignKnowledge* CoopClientCountry() noexcept
{
	try
	{
		const CoopSession::CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Country);
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Country);
		if (page == nullptr)
		{
			Country = {};
			CountryChanges = changes;
			return nullptr;
		}
		// Read once for each page; one that cannot be read shows nothing.
		if (CountryChanges != changes)
		{
			Country = {};
			CountryChanges = changes;
			if (CoopSession::ReadCoopCampaignKnowledge(page->bytes, Country))
			{
				Country.sessionEpoch = page->sessionEpoch;
				TellStockWhatTheTeamKnows(Country);
			}
		}
	}
	catch (...) { Country = {}; }
	return Country.available ? &Country : nullptr;
}

bool OrderCoopClientLandingZone(const CoopSession::CoopCampaignLandingMove& move) noexcept
{
	try
	{
		CoopSession::CoopBookWriter order;
		return CoopSession::WriteCoopCampaignLandingMove(move, order) &&
			SendCoopClientBookOrder(CoopSession::CoopCampaignLandingOrder, order);
	}
	catch (...) { return false; }
}

bool TakeCoopClientCountryAnswer(const CoopSession::CoopBookAnswer& answer)
{
	if (FullEngineCoopClientMapLanding::answered(answer) == FullEngineCoopClientMapLanding::Note::None) return false;
	LandingAnswer = answer;
	return true;
}

bool CoopClientCountryAnswer(CoopSession::CoopBookAnswer& answer)
{
	if (LandingAnswer.outcome == CoopSession::CoopBookOutcome::None) return false;
	answer = std::exchange(LandingAnswer, CoopSession::CoopBookAnswer{});
	return true;
}
