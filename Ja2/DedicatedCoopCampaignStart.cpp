#include "DedicatedCoopCampaignStart.h"

#include "types.h"
#include "CampaignFeatures.h"
#include "DedicatedServerOptions.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "GameInitOptionsScreen.h"
#include "GameSettings.h"
#include "LaptopSave.h"
#include "local.h"
#include "random.h"

#include <Multiplayer/CoopCampaignStart.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace
{
CoopSession::CoopCampaignStartReadiness Readiness;
bool Choosing = false;

// Stock loads a campaign with large squads only on a screen that has room for them
// (LoadSavedGame), so it may not start with them on a smaller one either.
bool SquadSizeFits(unsigned size) noexcept
{
	return size == 6 || (size == 8 && iResolution >= _800x600) || (size == 10 && iResolution >= _1280x720);
}

bool Refuse(const char* reason) noexcept
{
	std::fprintf(stderr, "[dedicated] the new campaign cannot start: %s\n", reason);
	std::fflush(stderr);
	return false;
}

// Stock's new-game screen lets nobody go outside these either.
UINT8 BobbyRayLevel(unsigned level) noexcept
{
	return static_cast<UINT8>((std::max)(unsigned{BR_GOOD}, (std::min)(level, unsigned{BR_AWESOME})));
}
}

bool ChooseDedicatedCoopCampaignOptions() noexcept
{
	try
	{
		const DedicatedServerOptions& options = GetDedicatedServerOptions();
		const DedicatedCoopCampaignChoices& choices = options.campaignChoices;
		// Stock's new-game screen shows the player's own settings first (ja2_sp.ini). The
		// test programs' campaign keeps the fixed ones it always had.
		if (options.campaignOpening == DedicatedCoopCampaignOpening::Laptop) GameInitOptionsScreenInit();

		if (choices.difficulty)
		{
			if (*choices.difficulty > MaxDifficultySettingsValues) return Refuse("there is no such difficulty level");
			gGameOptions.ubDifficultyLevel = *choices.difficulty;
		}
		// As stock's Start button: never outside the levels there are.
		gGameOptions.ubDifficultyLevel = static_cast<UINT8>((std::max)(1,
			(std::min)(int{gGameOptions.ubDifficultyLevel}, int{MaxDifficultySettingsValues})));

		if (choices.newTraits)
		{
			if (*choices.newTraits && !gGameExternalOptions.fReadProfileDataFromXML)
				return Refuse("the new traits need READ_PROFILE_DATA_FROM_XML in Ja2_Options.INI");
			gGameOptions.fNewTraitSystem = *choices.newTraits ? TRUE : FALSE;
		}

		if (choices.newInventory) gGameOptions.ubInventorySystem = *choices.newInventory ? INVENTORY_NEW : INVENTORY_OLD;
		if (choices.newAttachments)
		{
			gGameOptions.ubAttachmentSystem = *choices.newAttachments ? ATTACHMENT_NEW : ATTACHMENT_OLD;
			if (*choices.newAttachments && !choices.newInventory) gGameOptions.ubInventorySystem = INVENTORY_NEW;
		}
		// Stock has new attachments only with the new inventory.
		if (gGameOptions.ubInventorySystem == INVENTORY_OLD) gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
		if (gGameOptions.ubInventorySystem == INVENTORY_NEW && !IsNIVModeValid(true))
			return Refuse("the new inventory needs the 1.13 data and a screen of at least 800x600");

		if (choices.squadSize)
		{
			if (!SquadSizeFits(*choices.squadSize))
				return Refuse("squads of 8 need a screen of at least 800x600, squads of 10 one of at least 1280x720");
			gGameOptions.ubSquadSize = *choices.squadSize;
		}
		// The player's own setting may be for another screen, or be no size stock has.
		if (!SquadSizeFits(gGameOptions.ubSquadSize)) gGameOptions.ubSquadSize = gGameOptions.ubSquadSize > 8 && SquadSizeFits(8) ? 8 : 6;

		if (choices.style) gGameOptions.ubGameStyle = *choices.style;
		if (gGameOptions.ubGameStyle > STYLE_PLATINUM) gGameOptions.ubGameStyle = STYLE_SCIFI;
		if (choices.itemProgress) gGameOptions.ubProgressSpeedOfItemsChoices = *choices.itemProgress;
		if (gGameOptions.ubProgressSpeedOfItemsChoices > ITEM_PROGRESS_VERY_FAST)
			gGameOptions.ubProgressSpeedOfItemsChoices = ITEM_PROGRESS_VERY_FAST;
		if (choices.bobbyRayQuality) gGameOptions.ubBobbyRayQuality = *choices.bobbyRayQuality;
		if (choices.bobbyRayQuantity) gGameOptions.ubBobbyRayQuantity = *choices.bobbyRayQuantity;
		// A 0 in the player's own file would be divided by when Bobby Ray restocks.
		gGameOptions.ubBobbyRayQuality = BobbyRayLevel(gGameOptions.ubBobbyRayQuality);
		gGameOptions.ubBobbyRayQuantity = BobbyRayLevel(gGameOptions.ubBobbyRayQuantity);
		if (choices.tonsOfGuns) gGameOptions.fGunNut = *choices.tonsOfGuns ? TRUE : FALSE;
		if (choices.extraDifficulty) gGameOptions.ubIronManMode = *choices.extraDifficulty;
		if (gGameOptions.ubIronManMode > 3) gGameOptions.ubIronManMode = 0;
		gGameOptions.fIronManMode = gGameOptions.ubIronManMode != 0 ? TRUE : FALSE;

		// First what goes off and then what goes on, each as stock's features screen does it.
		std::uint64_t features = ReadCampaignFeatures();
		for (const bool on : {false, true})
			for (std::size_t row = 0; row < CampaignFeatureCount; ++row)
			{
				const CampaignFeature feature = static_cast<CampaignFeature>(row);
				if ((choices.featuresNamed & CampaignFeatureBit(feature)) != 0 &&
					((choices.featuresOn & CampaignFeatureBit(feature)) != 0) == on)
					features = SwitchCampaignFeature(features, feature, on);
			}
		ApplyCampaignFeatures(features);
		KeepCampaignFeatures();
		return true;
	}
	catch (...)
	{
		return Refuse("its settings could not be read");
	}
}

void PrintDedicatedCoopCampaignSettings() noexcept
{
	try
	{
		std::printf("[dedicated] the new campaign's settings:\n");
		for (const std::wstring& line : DescribeCampaignSettings())
		{
			std::string plain;
			for (const wchar_t unit : line) plain.push_back(unit >= 32 && unit < 127 ? static_cast<char>(unit) : '?');
			std::printf("[dedicated]   %s\n", plain.c_str());
		}
	}
	catch (...) {}
	std::fflush(stdout);
}

void ObserveDedicatedCoopCampaignStart(const std::vector<CoopSession::PeerIdentity>& present, std::size_t hired,
	std::uint64_t nowMilliseconds)
{
	Choosing = true;
	Readiness.observe(present, hired, nowMilliseconds);
}

bool DedicatedCoopFirstTeamLands() noexcept
{
	return Choosing && Readiness.landing();
}

void DedicatedCoopFirstTeamHired(const CoopSession::PeerIdentity& player) noexcept
{
	if (Choosing) (void)Readiness.say(player, false);
}

void LeaveDedicatedCoopFirstLaptop()
{
	if (!LaptopSaveInfo.fIMPCompletedFlag && !LaptopSaveInfo.fSentImpWarningAlready)
		(void)AddFutureDayStrategicEvent(EVENT_HAVENT_MADE_IMP_CHARACTER_EMAIL, (8 + Random(4)) * 60, 0, 1);
}

void EndDedicatedCoopCampaignStart() noexcept
{
	Choosing = false;
	Readiness.clear();
}

void WriteDedicatedCoopCampaignStart(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopBookWriter page;
	// No page once the campaign has begun.
	if (Choosing) (void)CoopSession::WriteCoopCampaignStartPage(Readiness.page(view.player), page);
	(void)book.write(CoopSession::CoopBookChapter::CampaignStart, 0, page.bytes());
}

void WriteDedicatedCoopCampaignSettings(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopBookWriter page;
	(void)CoopSession::WriteCoopCampaignSettings(DescribeCampaignSettings(), page);
	(void)book.write(CoopSession::CoopBookChapter::CampaignStart, CoopSession::CoopCampaignSettingsPage, page.bytes());
}

CoopSession::CoopBookAnswer RunDedicatedCoopReadyToLand(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order)
{
	using Outcome = CoopSession::CoopBookOutcome;
	bool ready = false;
	if (!CoopSession::ReadCoopCampaignStartReady(order.bytes, ready)) return CoopSession::MakeCoopBookAnswer(Outcome::Invalid);
	if (!Choosing || !view.strategic) return CoopSession::MakeCoopBookAnswer(Outcome::NotNow);
	if (!Readiness.say(view.player, ready))
		return ready && !Readiness.anybodyHired()
			? CoopSession::MakeCoopBookAnswer(Outcome::Refused, nullptr, CoopSession::CoopCampaignStartNobodyHired)
			: CoopSession::MakeCoopBookAnswer(Outcome::NotNow);
	std::printf("[dedicated] a player is %s to land\n", ready ? "ready" : "not ready");
	std::fflush(stdout);
	return CoopSession::MakeCoopBookAnswer(Outcome::Applied);
}
