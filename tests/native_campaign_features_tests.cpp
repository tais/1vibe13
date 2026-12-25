// A new co-op campaign's options in the real game: the 1.13 features as stock's features
// screen sets them and as the campaign's own save keeps them, and the choices of the
// server's owner over the player's own single-player settings.
#include "types.h"
#include "CampaignFeatures.h"
#include "DedicatedCoopCampaignStart.h"
#include "DedicatedServerOptions.h"
#include "FileMan.h"
#include "GameContext.h"
#include "GameInitOptionsScreen.h"
#include "GameSettings.h"
#include "local.h"
#include <Multiplayer/CoopCampaignStart.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1);
}
extern BOOLEAN gfEditMode;
extern UINT8 MaxDifficultySettingsValues;
extern STR16 z113FeaturesToggleText[];

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

std::uint64_t Bit(CampaignFeature feature) { return CampaignFeatureBit(feature); }

// Stock's screen writes the flags and calls UpdateFeatureFlags. Each feature must be
// read back from exactly the options that this sets, and set the same way.
void TheFeaturesAreStocks()
{
	std::memset(gGameSettings.fFeatures, 0, sizeof(gGameSettings.fFeatures));
	gGameSettings.fFeatures[FF_FEATURES_SCREEN] = TRUE;
	UpdateFeatureFlags();
	CHECK(ReadCampaignFeatures() == 0, "with every box off no feature is on");
	for (std::size_t row = 0; row < CampaignFeatureCount; ++row)
	{
		const auto feature = static_cast<CampaignFeature>(row);
		const int flag = CampaignFeatureFlag(feature);
		gGameSettings.fFeatures[flag] = TRUE;
		UpdateFeatureFlags();
		if (ReadCampaignFeatures() != Bit(feature))
			std::printf("feature %s\n", std::string(CampaignFeatureNames[row]).c_str());
		CHECK(ReadCampaignFeatures() == Bit(feature), "stock's box switches the feature of the same name and no other");
		gGameSettings.fFeatures[flag] = FALSE;
		ApplyCampaignFeatures(0);
		CHECK(ReadCampaignFeatures() == 0, "it can be switched off again");
		ApplyCampaignFeatures(Bit(feature));
		CHECK(ReadCampaignFeatures() == Bit(feature), "and on without stock's screen");
		ApplyCampaignFeatures(0);
	}
	ApplyCampaignFeatures(Bit(CampaignFeature::Intel));
	CHECK(gGameExternalOptions.bExtraCivilians && gGameExternalOptions.bExtraMerchants, "intel brings its people along, as in stock");
	ApplyCampaignFeatures(0);
	ReturnPlayersOwnFeatures();
}

void FinerValuesStay()
{
	gGameExternalOptions.sSuppressionEffectiveness = 75;
	ApplyCampaignFeatures(ReadCampaignFeatures() | Bit(CampaignFeature::Food));
	CHECK(gGameExternalOptions.sSuppressionEffectiveness == 75 && gGameExternalOptions.fFoodSystem,
		"a finer value from Ja2_Options.INI stands as long as its feature stays on");
	ApplyCampaignFeatures(Bit(CampaignFeature::Disease), Bit(CampaignFeature::Disease));
	CHECK(gGameExternalOptions.fDisease && gGameExternalOptions.fFoodSystem && gGameExternalOptions.sSuppressionEffectiveness == 75,
		"what was not asked for stays as it was");
	ApplyCampaignFeatures(0);
	CHECK(gGameExternalOptions.sSuppressionEffectiveness == 0, "off is off");
	ReturnPlayersOwnFeatures();
}

void ACampaignKeepsItsFeatures()
{
	const std::uint64_t started = Bit(CampaignFeature::Disease) | Bit(CampaignFeature::DropAllDamaged) |
		Bit(CampaignFeature::TransportGroups) | Bit(CampaignFeature::Zombies);
	gGameSettings.fOptions[TOPTION_ZOMBIES] = FALSE;
	ApplyCampaignFeatures(started);
	KeepCampaignFeatures();
	const GAME_OPTIONS saved = gGameOptions;
	ReturnPlayersOwnFeatures();
	CHECK(!gGameSettings.fOptions[TOPTION_ZOMBIES], "the player's own zombies switch is not the campaign's");

	// The next evening: another options file, then the save.
	ApplyCampaignFeatures(Bit(CampaignFeature::Food) | Bit(CampaignFeature::Rain));
	std::memset(&gGameOptions, 0, sizeof(gGameOptions));
	gGameOptions = saved;
	CHECK(RestoreCampaignFeatures() && ReadCampaignFeatures() == started, "the campaign plays with what it started with");
	ReturnPlayersOwnFeatures();
	CHECK(!gGameSettings.fOptions[TOPTION_ZOMBIES], "and still leaves the player's switch alone");

	// A save from before this, and one from before some feature.
	ApplyCampaignFeatures(Bit(CampaignFeature::Food) | Bit(CampaignFeature::Rain));
	std::memset(&gGameOptions, 0, sizeof(gGameOptions));
	CHECK(!RestoreCampaignFeatures() && ReadCampaignFeatures() == (Bit(CampaignFeature::Food) | Bit(CampaignFeature::Rain)),
		"an old save plays with what the files say, as it always did");
	gGameOptions.ubCampaignFeatureCount = static_cast<UINT8>(CampaignFeature::Disease);
	std::memset(gGameOptions.ubCampaignFeatures, 0, sizeof(gGameOptions.ubCampaignFeatures));
	ApplyCampaignFeatures(Bit(CampaignFeature::Food) | Bit(CampaignFeature::Disease));
	CHECK(RestoreCampaignFeatures() && ReadCampaignFeatures() == Bit(CampaignFeature::Disease),
		"a feature the save does not know yet stays as the files say");
	ApplyCampaignFeatures(0);
	ReturnPlayersOwnFeatures();
}

struct Files
{
	std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-campaign-features-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	void own(const char* settings)
	{
		std::ofstream(root / "ja2_sp.ini", std::ios::binary | std::ios::trunc) <<
			"[JA2 Singleplayer Initial Settings]\r\n" << settings;
	}
	// The new inventory is only for a game with the 1.13 data, which stock tells by this name.
	Files()
	{
		std::filesystem::create_directories(root);
		own("DIFFICULTY_LEVEL = 2\r\nBOBBY_RAY_QUALITY = 4\r\nBOBBY_RAY_QUANTITY = 1\r\n"
			"PROGRESS_SPEED_OF_ITEM_CHOICES = 3\r\nSKILL_TRAITS = 1\r\nINVENTORY_ATTACHMENTS = 2\r\nGAME_STYLE = 1\r\n"
			"EXTRA_DIFFICULTY = 1\r\nAVAILABLE_ARSENAL = 1\r\nSQUAD_SIZE = 8\r\n");
		auto* profile = new vfs::CVirtualProfile(L"v1.13", vfs::Path(root.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
		CHECK(tree->init(), "private game folder opened");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "private game folder mounted");
	}
	~Files()
	{
		vfs::CVirtualFileSystem::shutdownVFS();
		std::error_code ignored; std::filesystem::remove_all(root, ignored);
	}
};

DedicatedServerOptions Campaign()
{
	DedicatedServerOptions options;
	options.enabled = true;
	options.mode = DedicatedServerMode::Coop;
	options.campaignAction = DedicatedCampaignAction::Create;
	return options;
}

bool Choose(const DedicatedServerOptions& options)
{
	InstallDedicatedServerOptions(options);
	return ChooseDedicatedCoopCampaignOptions();
}

void TheOwnersChoices()
{
	Files files;
	gGameExternalOptions.fReadProfileDataFromXML = TRUE;
	MaxDifficultySettingsValues = 4;
	iResolution = _1280x720;

	CHECK(Choose(Campaign()) && gGameOptions.ubDifficultyLevel == 3 && gGameOptions.ubBobbyRayQuality == 4 &&
		gGameOptions.ubBobbyRayQuantity == 1 && gGameOptions.ubProgressSpeedOfItemsChoices == ITEM_PROGRESS_FAST &&
		gGameOptions.fNewTraitSystem && UsingNewInventorySystem() && UsingNewAttachmentSystem() &&
		gGameOptions.ubGameStyle == STYLE_SCIFI && gGameOptions.fGunNut && gGameOptions.ubSquadSize == 8 &&
		gGameOptions.ubIronManMode == 1 && gGameOptions.fIronManMode &&
		gGameOptions.ubCampaignFeatureCount == CampaignFeatureCount,
		"without a word from the owner the campaign has the player's own single-player settings");

	auto options = Campaign();
	auto& choices = options.campaignChoices;
	choices.difficulty = std::uint8_t{4};
	choices.newTraits = false;
	choices.newAttachments = false;
	choices.squadSize = std::uint8_t{10};
	choices.style = std::uint8_t{0};
	choices.itemProgress = std::uint8_t{0};
	choices.bobbyRayQuantity = std::uint8_t{10};
	choices.tonsOfGuns = false;
	choices.extraDifficulty = std::uint8_t{2};
	choices.featuresNamed = Bit(CampaignFeature::EnemyMedics) | Bit(CampaignFeature::Food);
	choices.featuresOn = Bit(CampaignFeature::EnemyMedics);
	gGameExternalOptions.fFoodSystem = TRUE;
	CHECK(Choose(options) && gGameOptions.ubDifficultyLevel == 4 && !gGameOptions.fNewTraitSystem && UsingNewInventorySystem() &&
		!UsingNewAttachmentSystem() && gGameOptions.ubSquadSize == 10 && gGameOptions.ubGameStyle == STYLE_REALISTIC &&
		gGameOptions.ubProgressSpeedOfItemsChoices == ITEM_PROGRESS_VERY_SLOW && gGameOptions.ubBobbyRayQuality == 4 &&
		gGameOptions.ubBobbyRayQuantity == 10 && !gGameOptions.fGunNut && gGameOptions.ubIronManMode == 2 &&
		gGameOptions.fIronManMode, "every choice stands, and the rest stays the player's own");
	CHECK(gGameExternalOptions.fEnemyMedics && gGameExternalOptions.fEnemyRoles && !gGameExternalOptions.fFoodSystem,
		"a chosen feature brings along what it needs");

	auto oldWays = Campaign();
	oldWays.campaignChoices.newInventory = false;
	CHECK(Choose(oldWays) && !UsingNewInventorySystem() && !UsingNewAttachmentSystem(),
		"the old inventory takes the old attachments along");
	oldWays.campaignChoices.newInventory.reset();
	oldWays.campaignChoices.newAttachments = true;
	CHECK(Choose(oldWays) && UsingNewInventorySystem() && UsingNewAttachmentSystem(), "new attachments bring the new inventory");

	// What this server cannot play is refused when asked for, and fitted when it was only a setting.
	auto wrong = Campaign();
	wrong.campaignChoices.difficulty = std::uint8_t{5};
	CHECK(!Choose(wrong), "no such difficulty");
	iResolution = _800x600;
	wrong = Campaign();
	wrong.campaignChoices.squadSize = std::uint8_t{10};
	CHECK(!Choose(wrong), "no squads the server's screen has no room for");
	wrong.campaignChoices.squadSize = std::uint8_t{8};
	CHECK(Choose(wrong) && gGameOptions.ubSquadSize == 8, "eight fit");
	iResolution = _640x480;
	CHECK(Choose(Campaign()) && gGameOptions.ubSquadSize == 6 && !UsingNewInventorySystem() && !UsingNewAttachmentSystem(),
		"on a small screen the player's own settings give way, as in stock");
	wrong = Campaign();
	wrong.campaignChoices.newInventory = true;
	CHECK(!Choose(wrong), "but the owner's word is not quietly changed");
	iResolution = _1280x720;
	gGameExternalOptions.fReadProfileDataFromXML = FALSE;
	wrong = Campaign();
	wrong.campaignChoices.newTraits = true;
	CHECK(!Choose(wrong) && Choose(Campaign()) && !gGameOptions.fNewTraitSystem, "new traits need their data");
	gGameExternalOptions.fReadProfileDataFromXML = TRUE;

	// A file with values stock's screen does not have: Bobby Ray's chances are divided by them.
	files.own("DIFFICULTY_LEVEL = 9\r\nBOBBY_RAY_QUALITY = 0\r\nBOBBY_RAY_QUANTITY = 99\r\nPROGRESS_SPEED_OF_ITEM_CHOICES = 40\r\n"
		"GAME_STYLE = 7\r\nEXTRA_DIFFICULTY = 12\r\nSQUAD_SIZE = 3\r\n");
	CHECK(Choose(Campaign()) && gGameOptions.ubDifficultyLevel == 4 && gGameOptions.ubBobbyRayQuality == BR_GOOD &&
		gGameOptions.ubBobbyRayQuantity == BR_AWESOME && gGameOptions.ubProgressSpeedOfItemsChoices == ITEM_PROGRESS_VERY_FAST &&
		gGameOptions.ubGameStyle == STYLE_SCIFI && !gGameOptions.ubIronManMode && gGameOptions.ubSquadSize == 6,
		"no campaign starts with settings that stock does not have");

	// The test programs' campaign does not depend on anybody's settings.
	auto starters = Campaign();
	starters.campaignOpening = DedicatedCoopCampaignOpening::Starters;
	std::memset(&gGameOptions, 0, sizeof(gGameOptions));
	gGameOptions.ubDifficultyLevel = 2;
	gGameOptions.ubSquadSize = 6;
	CHECK(Choose(starters) && gGameOptions.ubDifficultyLevel == 2 && gGameOptions.ubSquadSize == 6 &&
		!UsingNewInventorySystem() && !gGameOptions.fNewTraitSystem, "the four starters' campaign keeps the options it always had");
}

CoopSession::PeerIdentity Player(std::uint8_t number)
{
	CoopSession::PeerIdentity player{};
	player[0] = number;
	return player;
}

// The order "I am ready to land" and the page before the landing, as the server runs them.
void ReadyToLand()
{
	using namespace CoopSession;
	const PeerIdentity ann = Player(1), bob = Player(2);
	const auto say = [](const PeerIdentity& player, bool ready, bool strategic = true) {
		CoopBookView view;
		view.player = player;
		view.strategic = strategic;
		CoopBookOrder order;
		CoopBookWriter bytes;
		bytes.flag(ready);
		order.kind = CoopCampaignStartReadyOrder;
		order.bytes = bytes.bytes();
		return RunDedicatedCoopReadyToLand(view, order);
	};
	const auto hasPage = [&](CoopBookPublisher& book) {
		CoopBookView view;
		view.player = ann;
		WriteDedicatedCoopCampaignStart(view, book);
		std::size_t bytes = 0;
		book.flush(TransportPeer{}, 1, [&](const std::uint8_t* wire, std::size_t size) {
			CoopBookPage page;
			CHECK(DecodeCoopBookPage(wire, size, page), "the page can be read");
			bytes = page.bytes.size();
			return true;
		});
		return bytes == CoopCampaignStartPageWireSize;
	};
	EndDedicatedCoopCampaignStart();
	CHECK(say(ann, true).outcome == CoopBookOutcome::NotNow, "later in the campaign there is nothing to land");
	ObserveDedicatedCoopCampaignStart({ann, bob}, 0, 1000);
	const auto nobody = say(ann, true);
	CHECK(nobody.outcome == CoopBookOutcome::Refused && nobody.detail == CoopCampaignStartNobodyHired,
		"with nobody hired the client shows stock's box");
	ObserveDedicatedCoopCampaignStart({ann, bob}, 1, 1010);
	const auto stranger = say(Player(3), true);
	CHECK(stranger.outcome == CoopBookOutcome::NotNow && stranger.detail == 0,
		"who is not at the table yet is not told that nobody is hired");
	CHECK(say(ann, true, false).outcome == CoopBookOutcome::NotNow, "nor while a sector is loaded");
	CHECK(say(ann, true).outcome == CoopBookOutcome::Applied && !DedicatedCoopFirstTeamLands(), "one of two waits");
	CHECK(say(bob, true).outcome == CoopBookOutcome::Applied && DedicatedCoopFirstTeamLands(), "both land");
	DedicatedCoopFirstTeamHired(bob);
	CHECK(!DedicatedCoopFirstTeamLands(), "whoever hires again is not ready any more");
	CoopBookOrder broken;
	broken.kind = CoopCampaignStartReadyOrder;
	broken.bytes = {7};
	CoopBookView view;
	view.player = bob;
	view.strategic = true;
	CHECK(RunDedicatedCoopReadyToLand(view, broken).outcome == CoopBookOutcome::Invalid, "broken bytes are no order");
	CoopBookPublisher book;
	CHECK(hasPage(book), "before the landing there is a page");
	EndDedicatedCoopCampaignStart();
	CHECK(!hasPage(book) && !DedicatedCoopFirstTeamLands(), "and none once the campaign has begun");
}

// V prints this for the players.
void ThePlayersAreTold()
{
	std::memset(&gGameOptions, 0, sizeof(gGameOptions));
	gGameOptions.ubDifficultyLevel = 1;
	gGameOptions.ubSquadSize = 8;
	gGameOptions.fNewTraitSystem = TRUE;
	ApplyCampaignFeatures(AllCampaignFeatures & ~Bit(CampaignFeature::DropAll) & ~Bit(CampaignFeature::AggressiveAi));
	zDiffSetting[2].szDiffName[0] = L'X';
	const auto lines = DescribeCampaignSettings();
	// Every choice of the new-game screen has one line of its own.
	const auto told = [&](void (*choose)()) {
		const GAME_OPTIONS before = gGameOptions;
		choose();
		const auto changed = DescribeCampaignSettings();
		gGameOptions = before;
		std::size_t differ = 0;
		for (std::size_t i = 0; i < lines.size() && i < changed.size(); ++i) differ += changed[i] != lines[i];
		return changed.size() == lines.size() && differ == 1;
	};
	CHECK(told([] { gGameOptions.ubDifficultyLevel = 2; }) && told([] { gGameOptions.fNewTraitSystem = FALSE; }) &&
		told([] { gGameOptions.ubInventorySystem = INVENTORY_NEW; }) &&
		told([] { gGameOptions.ubInventorySystem = INVENTORY_NEW; gGameOptions.ubAttachmentSystem = ATTACHMENT_NEW; }) &&
		told([] { gGameOptions.ubSquadSize = 10; }) && told([] { gGameOptions.ubIronManMode = 3; }) &&
		told([] { gGameOptions.fGunNut = TRUE; }) && told([] { gGameOptions.ubGameStyle = STYLE_SCIFI; }) &&
		told([] { gGameOptions.ubProgressSpeedOfItemsChoices = ITEM_PROGRESS_FAST; }) &&
		told([] { gGameOptions.ubBobbyRayQuality = 10; }) && told([] { gGameOptions.ubBobbyRayQuantity = 10; }),
		"every choice of the new-game screen is told");
	const auto named = [&](CampaignFeature feature) {
		for (const auto& line : lines)
			if (line.find(z113FeaturesToggleText[CampaignFeatureFlag(feature)]) != std::wstring::npos) return true;
		return false;
	};
	CHECK(named(CampaignFeature::Disease) && named(CampaignFeature::TransportGroups), "and every feature that is on");
	bool fits = !lines.empty() && lines.size() <= 32;
	for (const auto& line : lines) fits = fits && !line.empty() && line.size() <= 240;
	CHECK(fits, "with every feature on it all fits the page the client takes");
	ApplyCampaignFeatures(0);
	ReturnPlayersOwnFeatures();
}
}

int main()
{
	std::setbuf(stdout, nullptr);
	auto& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning()) return 1;
	gfEditMode = TRUE; // the settings' progress line asks for a loaded campaign otherwise
	TheFeaturesAreStocks();
	FinerValuesStay();
	ACampaignKeepsItsFeatures();
	TheOwnersChoices();
	ReadyToLand();
	ThePlayersAreTold();
	std::printf("native campaign features: %d failures\n", failures);
	return failures ? 1 : 0;
}
