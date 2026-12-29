#include "types.h"
#include "CoopLaptopSeen.h"

#include "GameSettings.h"
#include "laptop.h"
#include "LaptopSave.h"
#include "mercs.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"

#include <algorithm>
#include <iterator>

using Seen = CoopSession::CoopLaptopSeenOrder;

namespace
{
constexpr std::uint8_t LastVisitKind = 3; // MERC_SITE_THIRD_OR_MORE_VISITS
static_assert(TEXT_NUM_LAPTOP_BOOKMARKS <= 32);

bool Mourned(std::size_t profile)
{
	return (gMercProfiles[profile].ubMiscFlags3 & PROFILE_MISC_FLAG3_MERC_MERC_IS_DEAD_AND_QUOTE_SAID) != 0;
}
// Stock's laptop takes the mark of a site away that this machine's settings do not have.
// Another player's settings close no site of the campaign: its mail comes only once.
bool SiteClosed(INT32 bookmark)
{
	const GAME_EXTERNAL_OPTIONS& options = gGameExternalOptions;
	switch (bookmark)
	{
		case CAMPAIGNHISTORY_BOOKMARK: return !options.fCampaignHistoryWebSite;
		case MERCCOMPARE_BOOKMARK: return !options.fDynamicOpinions;
		case WHO_BOOKMARK: return !options.fDisease || !options.fDiseaseStrategic;
		case INTELMARKET_BOOKMARK: return !options.fIntelResource;
		case PRODUCTION_BOOKMARK: return !options.fFactories;
		default: return true;
	}
}
std::uint32_t Bookmarks()
{
	std::uint32_t marked = 0;
	for (const INT32 bookmark : LaptopSaveInfo.iBookMarkList)
	{
		if (bookmark < 0) break;
		if (bookmark < TEXT_NUM_LAPTOP_BOOKMARKS) marked |= 1u << bookmark;
	}
	return marked;
}
}

CoopLaptopMemory RememberCoopLaptop()
{
	CoopLaptopMemory now;
	const auto told = [&](std::uint32_t bit, bool value) { if (value) now.told |= bit; };
	told(Seen::MercOpening, LaptopSaveInfo.fSaidGenericOpeningInMercSite != FALSE);
	told(Seen::NewMercs, !LaptopSaveInfo.fNewMercsAvailableAtMercSite);
	told(Seen::LostMercs, !LaptopSaveInfo.ubSpeckCanSayPlayersLostQuote);
	// TRUE = went down and nobody was told; the page makes it 2.
	told(Seen::ServerDown, LaptopSaveInfo.fFirstVisitSinceServerWentDown != TRUE);
	told(Seen::FirstDeath, LaptopSaveInfo.fHasAMercDiedAtMercSite != FALSE);
	told(Seen::FloMarried, LaptopSaveInfo.fSpeckSaidFloMarriedCousinQuote != FALSE);
	told(Seen::Debt, !(LaptopSaveInfo.uiSpeckQuoteFlags & SPECK_QUOTE__SENT_EMAIL_ABOUT_LACK_OF_PAYMENT));
	told(Seen::Larry, (LaptopSaveInfo.uiSpeckQuoteFlags & SPECK_QUOTE__ALREADY_TOLD_PLAYER_THAT_LARRY_RELAPSED) != 0);
	told(Seen::BobbyRayClosed,
		LaptopSaveInfo.ubHaveBeenToBobbyRaysAtLeastOnceWhileUnderConstruction != BOBBYR_NEVER_BEEN_TO_SITE);
	now.bookmarks = Bookmarks();
	now.mercVisits = LaptopSaveInfo.ubPlayerBeenToMercSiteStatus;
	now.mourned.resize(NUM_PROFILES);
	for (std::size_t profile = 0; profile < now.mourned.size(); ++profile) now.mourned[profile] = Mourned(profile);
	return now;
}

Seen CoopLaptopSeenSince(const CoopLaptopMemory& before)
{
	const CoopLaptopMemory now = RememberCoopLaptop();
	Seen seen;
	seen.told = now.told & ~before.told;
	seen.bookmarks = now.bookmarks & ~before.bookmarks;
	seen.removedBookmarks = before.bookmarks & ~now.bookmarks;
	if (now.mercVisits > before.mercVisits) seen.mercVisits = now.mercVisits;
	for (std::size_t profile = 0; profile < (std::min)(now.mourned.size(), before.mourned.size()); ++profile)
		if (now.mourned[profile] && !before.mourned[profile] && seen.mourned.size() < Seen::MaximumMourned)
			seen.mourned.push_back(static_cast<std::uint8_t>(profile));
	return seen;
}

void ApplyCoopLaptopSeen(const Seen& seen)
{
	const auto told = [&](std::uint32_t bit) { return (seen.told & bit) != 0; };
	const bool biffDead = gMercProfiles[BIFF].bMercStatus == MERC_IS_DEAD;
	if (told(Seen::MercOpening)) LaptopSaveInfo.fSaidGenericOpeningInMercSite = TRUE;
	if (told(Seen::NewMercs)) LaptopSaveInfo.fNewMercsAvailableAtMercSite = FALSE;
	if (told(Seen::LostMercs)) LaptopSaveInfo.ubSpeckCanSayPlayersLostQuote = 0;
	if (told(Seen::ServerDown) && LaptopSaveInfo.fFirstVisitSinceServerWentDown == TRUE)
		LaptopSaveInfo.fFirstVisitSinceServerWentDown = 2;
	if (told(Seen::FirstDeath)) LaptopSaveInfo.fHasAMercDiedAtMercSite = TRUE;
	if (told(Seen::FloMarried) && !LaptopSaveInfo.fSpeckSaidFloMarriedCousinQuote)
	{
		LaptopSaveInfo.fSpeckSaidFloMarriedCousinQuote = TRUE;
		if (!biffDead) MakeBiffAwayForCoupleOfDays();
	}
	if (told(Seen::Debt)) LaptopSaveInfo.uiSpeckQuoteFlags &= ~SPECK_QUOTE__SENT_EMAIL_ABOUT_LACK_OF_PAYMENT;
	if (told(Seen::Larry)) LaptopSaveInfo.uiSpeckQuoteFlags |= SPECK_QUOTE__ALREADY_TOLD_PLAYER_THAT_LARRY_RELAPSED;
	if (told(Seen::BobbyRayClosed) &&
		LaptopSaveInfo.ubHaveBeenToBobbyRaysAtLeastOnceWhileUnderConstruction == BOBBYR_NEVER_BEEN_TO_SITE)
		LaptopSaveInfo.ubHaveBeenToBobbyRaysAtLeastOnceWhileUnderConstruction = BOBBYR_BEEN_TO_SITE_ONCE;
	const std::uint8_t visits = (std::min)(seen.mercVisits, LastVisitKind);
	if (visits > LaptopSaveInfo.ubPlayerBeenToMercSiteStatus) LaptopSaveInfo.ubPlayerBeenToMercSiteStatus = visits;
	for (INT32 bookmark = 0; bookmark < TEXT_NUM_LAPTOP_BOOKMARKS; ++bookmark)
	{
		if (seen.bookmarks & (1u << bookmark)) SetBookMark(bookmark);
		if ((seen.removedBookmarks & (1u << bookmark)) && SiteClosed(bookmark)) (void)RemoveBookMark(bookmark);
	}
	for (const std::uint8_t profile : seen.mourned)
	{
		// Only of the dead.
		if (profile >= NUM_PROFILES || gMercProfiles[profile].bMercStatus != MERC_IS_DEAD || Mourned(profile)) continue;
		gMercProfiles[profile].ubMiscFlags3 |= PROFILE_MISC_FLAG3_MERC_MERC_IS_DEAD_AND_QUOTE_SAID;
		// Biff takes some days off for his cousin.
		if (profile == FLO && !biffDead) MakeBiffAwayForCoupleOfDays();
	}
}
