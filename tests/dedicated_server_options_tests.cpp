#include "Ja2/DedicatedServerOptions.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace
{
#ifdef _WIN32
constexpr const char* StateRoot = "C:\\ja2-dedicated-state";
#else
constexpr const char* StateRoot = "/tmp/ja2-dedicated-state";
#endif

void Check(bool condition, const char* message)
{
	if (!condition)
	{
		std::fprintf(stderr, "FAIL: %s\n", message);
		std::exit(1);
	}
}

DedicatedServerOptionParseResult Parse(
	std::initializer_list<const char*> arguments)
{
	std::vector<const char*> argv(arguments);
	return ParseDedicatedServerOptions(
		static_cast<int>(argv.size()), argv.data());
}

// A new co-op campaign with one option more.
DedicatedServerOptionParseResult New(std::initializer_list<const char*> more)
{
	std::vector<const char*> argv{"JA2", "--dedicated", "--dedicated-mode=coop", "--campaign=one",
		"--campaign-action=new", "--campaign-seed=1", "--dedicated-state-dir", StateRoot};
	argv.insert(argv.end(), more);
	return ParseDedicatedServerOptions(static_cast<int>(argv.size()), argv.data());
}

// What stock asks on its new-game screen (docs/COOP_PLAYING.md lists the words).
void NewCampaignChoices()
{
	using Error = DedicatedServerOptionError;
	{
		const auto plain = New({});
		Check(plain && plain.options.campaignOpening == DedicatedCoopCampaignOpening::Laptop &&
			!AnyDedicatedCoopCampaignChoice(plain.options.campaignChoices),
			"a new campaign begins at the laptop with the player's own settings");
	}
	Check(New({"--campaign-start=starters"}).options.campaignOpening == DedicatedCoopCampaignOpening::Starters &&
		New({"--campaign-start", "LAPTOP"}).options.campaignOpening == DedicatedCoopCampaignOpening::Laptop,
		"four mercs who land by themselves only when asked for");
	Check(New({"--campaign-start=helicopter"}).error == Error::InvalidCampaignOpening &&
		New({"--campaign-start="}).error == Error::MissingValue &&
		New({"--campaign-start=laptop", "--campaign-start=laptop"}).error == Error::DuplicateOption,
		"no other opening, and only one");
	{
		const auto all = New({"--campaign-difficulty=expert", "--campaign-traits=new", "--campaign-inventory", "NEW",
			"--campaign-attachments=new", "--campaign-squad-size=10", "--campaign-style=realistic",
			"--campaign-item-progress=very-fast", "--campaign-bobby-ray-quality=awesome", "--campaign-bobby-ray-quantity=3",
			"--campaign-arsenal=tons-of-guns", "--campaign-extra-difficulty=iron-man",
			"--campaign-features=disease:on,food:off,enemy-medics:on"});
		const DedicatedCoopCampaignChoices& choices = all.options.campaignChoices;
		Check(all && choices.difficulty == std::uint8_t{3} && choices.newTraits == true && choices.newInventory == true &&
			choices.newAttachments == true && choices.squadSize == std::uint8_t{10} && choices.style == std::uint8_t{0} &&
			choices.itemProgress == std::uint8_t{4} && choices.bobbyRayQuality == std::uint8_t{10} &&
			choices.bobbyRayQuantity == std::uint8_t{3} && choices.tonsOfGuns == true && choices.extraDifficulty == std::uint8_t{1},
			"every choice of stock's screen has its option");
		Check(choices.featuresNamed == (CampaignFeatureBit(CampaignFeature::Disease) | CampaignFeatureBit(CampaignFeature::Food) |
			CampaignFeatureBit(CampaignFeature::EnemyMedics)) &&
			choices.featuresOn == (CampaignFeatureBit(CampaignFeature::Disease) | CampaignFeatureBit(CampaignFeature::EnemyMedics)),
			"and the features those that were named");
	}
	{
		const auto old = New({"--campaign-traits=old", "--campaign-inventory=old", "--campaign-attachments=old",
			"--campaign-arsenal=reduced", "--campaign-extra-difficulty=none", "--campaign-style=scifi", "--campaign-difficulty=6"});
		const DedicatedCoopCampaignChoices& choices = old.options.campaignChoices;
		Check(old && choices.newTraits == false && choices.newInventory == false && choices.newAttachments == false &&
			choices.tonsOfGuns == false && choices.extraDifficulty == std::uint8_t{0} && choices.style == std::uint8_t{1} &&
			choices.difficulty == std::uint8_t{6} && AnyDedicatedCoopCampaignChoice(choices),
			"the old ways can be chosen too, and a mod's own difficulty by its number");
	}
	for (const std::string_view name : DedicatedCoopCampaignChoiceOptions)
	{
		const std::string option(name);
		const std::string broken = option + "=nonsense", empty = option + "=";
		Check(New({broken.c_str()}).error == Error::InvalidCampaignChoice, "a word stock's screen does not have is refused");
		Check(New({empty.c_str()}).error == Error::MissingValue && New({option.c_str()}).error == Error::MissingValue,
			"a choice needs its word");
		DedicatedServerOptions known;
		for (const char* const word : {"expert", "new", "6", "scifi", "slow", "great", "reduced", "iron-man", "snow:on"})
		{
			const std::string once = option + "=" + word;
			if (New({once.c_str()}))
			{
				Check(New({once.c_str(), once.c_str()}).error == Error::DuplicateOption, "a choice is made once");
				known.enabled = true;
			}
		}
		Check(known.enabled, "every option takes one of its words");
	}
	for (const char* const wrong : {"--campaign-squad-size=7", "--campaign-difficulty=0", "--campaign-difficulty=256",
			"--campaign-bobby-ray-quality=11", "--campaign-bobby-ray-quantity=0", "--campaign-features=disease",
			"--campaign-features=disease:maybe", "--campaign-features=mini-events:on", "--campaign-features=food:on,",
			"--campaign-features=food:on,food:on", "--campaign-features=drop-all:on,drop-all-damaged:on",
			"--campaign-features=lightning:on,rain:off", "--campaign-features=aggressive-ai:on,aggressive-ai-2:on"})
		Check(New({wrong}).error == Error::InvalidCampaignChoice, "what cannot be is refused");
	Check(New({"--campaign-inventory=old", "--campaign-attachments=new"}).error == Error::CampaignChoicesDoNotFit &&
		New({"--campaign-attachments=new"}), "new attachments bring the new inventory, but not against the owner's word");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop", "--campaign=one", "--campaign-action=resume",
		"--campaign-difficulty=insane", "--dedicated-state-dir", StateRoot}).error == Error::CoopResumeChoiceForbidden,
		"a campaign that exists keeps what it started with");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop", "--campaign=one", "--campaign-action=resume",
		"--campaign-start=starters", "--dedicated-state-dir", StateRoot}).error == Error::None,
		"a resumed campaign that has not landed yet may still be told how");
	Check(Parse({"JA2", "--dedicated", "--campaign-difficulty=insane"}).error == Error::PvpCampaignOption &&
		Parse({"JA2", "--dedicated", "--campaign-start=laptop"}).error == Error::PvpCampaignOption,
		"PvP has no campaign to choose");
	Check(Parse({"JA2", "--campaign-difficulty=insane"}).error == Error::DedicatedOptionWithoutDedicated,
		"and a choice alone starts no server");
	for (const Error error : {Error::InvalidCampaignOpening, Error::InvalidCampaignChoice, Error::CampaignChoicesDoNotFit,
			Error::CoopResumeChoiceForbidden})
		Check(std::string(DedicatedServerOptionErrorName(error)) != "unknown dedicated option error", "every refusal has its words");
}
}

int main()
{
	NewCampaignChoices();
	Check(IsDedicatedCoopCanonicalLoopbackBindAddress("127.0.0.1") &&
		IsDedicatedCoopCanonicalLoopbackBindAddress("::1") &&
		IsDedicatedCoopCanonicalLoopbackBindAddress("0:0:0:0:0:0:0:1"),
		"canonical numeric IPv4 and IPv6 loopback binds are private");
	for (const char* exposedOrUnverified : {
			"0.0.0.0", "::", "0:0:0:0:0:0:0:0", "*", "localhost",
			"192.168.1.10"})
	{
		Check(!IsDedicatedCoopCanonicalLoopbackBindAddress(exposedOrUnverified),
			"wildcard, LAN, and externally resolved binds require an exposure warning");
	}
	{
		const auto parsed = Parse({"JA2", "-VFS_CONFIG_INI", "vfs.ini"});
		Check(parsed && !parsed.options.enabled,
			"ordinary game arguments leave dedicated mode disabled");
	}
	{
		const auto parsed = Parse({"JA2", "--dedicated"});
		Check(parsed && parsed.options.enabled &&
			parsed.options.mode == DedicatedServerMode::Pvp &&
			parsed.options.campaignAction == DedicatedCampaignAction::None,
			"legacy --dedicated remains a PvP host");
	}
	{
		const auto parsed = Parse({"JA2", "--dedicated",
			"--dedicated-mode=COOP", "--campaign", "shared_01",
			"--campaign-action", "resume", "--checkpoint-seconds=600",
			"--checkpoint-autosave-seconds", "900",
			"--dedicated-coop-bind", "127.0.0.1",
			"--dedicated-coop-port=60123",
			"--dedicated-state-dir", StateRoot});
		Check(parsed && parsed.options.mode == DedicatedServerMode::Coop &&
			parsed.options.campaignId == "shared_01" &&
			parsed.options.campaignAction == DedicatedCampaignAction::Resume &&
			parsed.options.stateDirectory == StateRoot &&
			parsed.options.checkpointSeconds == 600 &&
			parsed.options.autosaveSeconds == 900 &&
			parsed.options.coopBindAddress == "127.0.0.1" &&
			parsed.options.coopPort == 60123,
			"co-op resume options parse in split and equals forms");
	}
	{
		const auto parsed = Parse({"JA2", "--dedicated",
			"--dedicated-mode", "coop", "--campaign", "Alpha-1",
			"--campaign-action", "new", "--campaign-seed", "0",
			"--dedicated-state-dir", StateRoot});
		Check(parsed &&
			parsed.options.campaignAction == DedicatedCampaignAction::Create &&
			parsed.options.campaignId == "alpha-1" &&
			parsed.options.campaignSeed == 0 &&
			parsed.options.coopBindAddress == "127.0.0.1" &&
			parsed.options.coopPort == 60005,
			"new co-op campaign has an explicit seed, lowercase canonical id, and private listener");
	}
	{
		const auto parsed = Parse({"JA2", "--dedicated",
			"--dedicated-mode=coop", "--campaign=max-seed",
			"--campaign-action=new",
			"--campaign-seed=18446744073709551615",
			"--dedicated-state-dir", StateRoot});
		Check(parsed && parsed.options.campaignSeed ==
			UINT64_C(18446744073709551615),
			"the complete unsigned 64-bit campaign-seed domain parses exactly");
	}

	Check(Parse({"JA2", "--dedicated-mode=coop"}).error ==
		DedicatedServerOptionError::DedicatedOptionWithoutDedicated,
		"dedicated-only options require --dedicated");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop"}).error ==
		DedicatedServerOptionError::CoopCampaignRequired,
		"co-op requires a campaign id");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::CoopCampaignActionRequired,
		"co-op requires an explicit new/resume decision");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new"}).error ==
		DedicatedServerOptionError::CoopStateDirectoryRequired,
		"co-op requires an explicit isolated state root");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::CoopCreateSeedRequired,
		"new co-op campaigns require an explicit seed even when it is zero");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=resume",
		"--campaign-seed=1", "--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::CoopResumeSeedForbidden,
		"resume obtains its seed from durable campaign identity, not the operator");
	Check(Parse({"JA2", "--dedicated", "--campaign=one"}).error ==
		DedicatedServerOptionError::PvpCampaignOption,
		"PvP cannot silently acquire campaign state");
	Check(Parse({"JA2", "--dedicated", "--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::PvpCampaignOption,
		"PvP cannot silently acquire the campaign state root");
	Check(Parse({"JA2", "--dedicated", "--campaign-seed=1"}).error ==
		DedicatedServerOptionError::PvpCampaignOption,
		"PvP cannot acquire a campaign random root");
	Check(Parse({"JA2", "--dedicated",
		"--dedicated-coop-port=60006"}).error ==
		DedicatedServerOptionError::PvpCoopNetworkOption,
		"PvP cannot silently acquire the isolated co-op listener endpoint");
	Check(Parse({"JA2", "--dedicated-coop-bind=127.0.0.1"}).error ==
		DedicatedServerOptionError::DedicatedOptionWithoutDedicated,
		"co-op listener binding cannot enable dedicated mode implicitly");
	Check(Parse({"JA2", "--campaign-seed=1"}).error ==
		DedicatedServerOptionError::DedicatedOptionWithoutDedicated,
		"a campaign seed cannot enable dedicated mode implicitly");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new", "--campaign-seed"}).error ==
		DedicatedServerOptionError::MissingValue,
		"a campaign-seed option requires a decimal value");
	for (const char* invalidSeed : {"-1", "+1", "0x1", "1x",
		"18446744073709551616"})
	{
		std::string option = "--campaign-seed=";
		option += invalidSeed;
		Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
			"--campaign=one", "--campaign-action=new", option.c_str(),
			"--dedicated-state-dir", StateRoot}).error ==
			DedicatedServerOptionError::InvalidCampaignSeed,
			"campaign seeds accept only an exact decimal uint64");
	}
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new", "--campaign-seed=1",
		"--campaign-seed=2", "--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate campaign seeds are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir=relative/state"}).error ==
		DedicatedServerOptionError::InvalidStateDirectory,
		"the persistent state root must be absolute");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir", StateRoot,
		"--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate state roots are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir"}).error ==
		DedicatedServerOptionError::MissingValue,
		"a state-root option requires its path");
	Check(Parse({"JA2", "--dedicated-state-dir", StateRoot}).error ==
		DedicatedServerOptionError::DedicatedOptionWithoutDedicated,
		"a state root cannot enable dedicated mode implicitly");
	std::string oversizedStateRoot = StateRoot;
	oversizedStateRoot.append(4097, 'x');
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir", oversizedStateRoot.c_str()}).error ==
		DedicatedServerOptionError::InvalidStateDirectory,
		"state roots have a bounded encoded length");
	std::string controlStateRoot = StateRoot;
	controlStateRoot.push_back('\n');
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--dedicated-state-dir", controlStateRoot.c_str()}).error ==
		DedicatedServerOptionError::InvalidStateDirectory,
		"state roots reject control characters");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=nope"}).error ==
		DedicatedServerOptionError::InvalidMode,
		"unknown modes fail closed");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=../escape", "--campaign-action=new"}).error ==
		DedicatedServerOptionError::InvalidCampaignId,
		"campaign ids cannot traverse paths");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=caf\xC3\xA9", "--campaign-action=new"}).error ==
		DedicatedServerOptionError::InvalidCampaignId,
		"campaign ids are deterministic portable ASCII path components");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--checkpoint-seconds=29"}).error ==
		DedicatedServerOptionError::InvalidCheckpointInterval,
		"checkpoint interval has a lower bound");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--checkpoint-seconds=86401"}).error ==
		DedicatedServerOptionError::InvalidCheckpointInterval,
		"checkpoint interval has an upper bound");
	{
		const auto parsed = Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
			"--campaign=one", "--campaign-action=new", "--campaign-seed=7",
			"--dedicated-state-dir", StateRoot});
		Check(parsed && parsed.options.autosaveSeconds == 600,
			"the server saves by itself every ten minutes by default");
	}
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--checkpoint-autosave-seconds=59"}).error ==
		DedicatedServerOptionError::InvalidAutosaveInterval,
		"autosave interval has a lower bound");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--checkpoint-autosave-seconds=86401"}).error ==
		DedicatedServerOptionError::InvalidAutosaveInterval,
		"autosave interval has an upper bound");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=new",
		"--checkpoint-autosave-seconds=60",
		"--checkpoint-autosave-seconds=61"}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"autosave interval is given once");
	Check(Parse({"JA2", "--dedicated",
		"--checkpoint-autosave-seconds=600"}).error ==
		DedicatedServerOptionError::PvpCampaignOption,
		"the autosave interval is a co-op campaign option");
	for (const char* invalidPort : {"0", "65536", "-1", "+1", "60x"})
	{
		std::string option = "--dedicated-coop-port=";
		option += invalidPort;
		Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
			"--campaign=one", "--campaign-action=resume",
			"--dedicated-state-dir", StateRoot, option.c_str()}).error ==
			DedicatedServerOptionError::InvalidCoopPort,
			"co-op listener ports accept only the exact uint16 domain");
	}
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=resume",
		"--dedicated-state-dir", StateRoot,
		"--dedicated-coop-bind=bad host"}).error ==
		DedicatedServerOptionError::InvalidCoopBindAddress,
		"co-op listener binding rejects whitespace and controls");
	std::string oversizedBindAddress(256, 'a');
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=resume",
		"--dedicated-state-dir", StateRoot,
		"--dedicated-coop-bind", oversizedBindAddress.c_str()}).error ==
		DedicatedServerOptionError::InvalidCoopBindAddress,
		"co-op listener binding fits the transport endpoint exactly");
	{
		const auto parsed = Parse({"JA2", "--dedicated",
			"--dedicated-mode=coop", "--campaign=one",
			"--campaign-action=resume", "--dedicated-state-dir", StateRoot,
			"--dedicated-coop-bind=0.0.0.0"});
		Check(parsed && parsed.options.coopBindAddress == "0.0.0.0",
			"co-op listener requires but preserves an explicit all-interface IPv4 bind");
	}
	{
		const auto parsed = Parse({"JA2", "--dedicated",
			"--dedicated-mode=coop", "--campaign=one",
			"--campaign-action=resume", "--dedicated-state-dir", StateRoot,
			"--dedicated-coop-bind=::", "--dedicated-coop-port=65535"});
		Check(parsed && parsed.options.coopBindAddress == "::" &&
			parsed.options.coopPort == 65535,
			"co-op listener accepts IPv6 wildcard and maximum port");
	}
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=resume",
		"--dedicated-state-dir", StateRoot,
		"--dedicated-coop-port=60005", "--dedicated-coop-port=60006"}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate co-op listener ports are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign-action=resume",
		"--dedicated-state-dir", StateRoot,
		"--dedicated-coop-bind=127.0.0.1",
		"--dedicated-coop-bind=::1"}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate co-op listener bind addresses are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mode=coop",
		"--campaign=one", "--campaign=two", "--campaign-action=new"}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate dedicated options are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated"}).error ==
		DedicatedServerOptionError::DuplicateOption,
		"duplicate --dedicated flags are rejected");
	Check(Parse({"JA2", "--dedicated", "--dedicated-mdoe=coop"}).error ==
		DedicatedServerOptionError::UnknownDedicatedOption,
		"misspelled dedicated options cannot fall back to PvP");
	Check(Parse({"JA2", "--dedicated", "--campaign-acton=new"}).error ==
		DedicatedServerOptionError::UnknownDedicatedOption,
		"misspelled campaign options fail closed");
	Check(IsSupportedDedicatedPvpGameType(0) &&
		IsSupportedDedicatedPvpGameType(1) &&
		!IsSupportedDedicatedPvpGameType(2) &&
		!IsSupportedDedicatedPvpGameType(-1) &&
		!IsSupportedDedicatedPvpGameType(3) &&
		!IsSupportedDedicatedPvpGameType(-256) &&
		!IsSupportedDedicatedPvpGameType(255) &&
		!IsSupportedDedicatedPvpGameType(256) &&
		!IsSupportedDedicatedPvpGameType(257),
		"dedicated PvP accepts only deathmatch and team deathmatch");
	Check(NormalizeLegacyMultiplayerGameTypeForUi(0) == 0 &&
		NormalizeLegacyMultiplayerGameTypeForUi(1) == 1 &&
		NormalizeLegacyMultiplayerGameTypeForUi(2) == 2 &&
		NormalizeLegacyMultiplayerGameTypeForUi(-256) == 0 &&
		NormalizeLegacyMultiplayerGameTypeForUi(255) == 0 &&
		NormalizeLegacyMultiplayerGameTypeForUi(256) == 0 &&
		NormalizeLegacyMultiplayerGameTypeForUi(257) == 0,
		"raw game types are range-checked before the legacy UI narrows them");

	DedicatedPvpHostSettings lowerBounds;
	lowerBounds.serverPort = 1;
	lowerBounds.maximumPlayers = 2;
	lowerBounds.maximumMercenaries = 1;
	lowerBounds.gameType = 0;
	lowerBounds.difficultyLevel = 0;
	lowerBounds.weaponDamage = 0;
	lowerBounds.timedTurns = 0;
	lowerBounds.startingCash = 0;
	lowerBounds.startingTime = 0;
	lowerBounds.inventoryAttachments = 0;
	lowerBounds.sameMercAllowed = 0;
	lowerBounds.civiliansEnabled = 0;
	lowerBounds.skillTraits = 0;
	lowerBounds.randomMercenaries = 0;
	lowerBounds.randomStartingEdge = 0;
	lowerBounds.maximumEnemiesEnabled = 0;
	lowerBounds.synchronizeGameDirectory = 0;
	lowerBounds.reportHiredMercenaryName = 0;
	lowerBounds.disableBobbyRay = 0;
	Check(IsSupportedDedicatedPvpHostSettings(lowerBounds),
		"all lower dedicated PvP setting bounds are valid");

	DedicatedPvpHostSettings upperBounds;
	upperBounds.serverPort = 65535;
	upperBounds.maximumPlayers = 4;
	upperBounds.maximumMercenaries = 6;
	upperBounds.gameType = 1;
	upperBounds.difficultyLevel = 3;
	upperBounds.weaponDamage = 2;
	upperBounds.timedTurns = 3;
	upperBounds.startingCash = 3;
	upperBounds.startingTime = 2;
	upperBounds.inventoryAttachments = 2;
	upperBounds.sameMercAllowed = 1;
	upperBounds.civiliansEnabled = 1;
	upperBounds.skillTraits = 1;
	upperBounds.randomMercenaries = 1;
	upperBounds.randomStartingEdge = 1;
	upperBounds.maximumEnemiesEnabled = 1;
	upperBounds.synchronizeGameDirectory = 1;
	upperBounds.reportHiredMercenaryName = 1;
	upperBounds.disableBobbyRay = 1;
	Check(IsSupportedDedicatedPvpHostSettings(upperBounds),
		"all upper dedicated PvP setting bounds are valid");

	const auto RejectSetting = [](auto mutate) {
		DedicatedPvpHostSettings settings;
		mutate(settings);
		return !IsSupportedDedicatedPvpHostSettings(settings);
	};
	Check(RejectSetting([](auto& s) { s.serverPort = 0; }) &&
		RejectSetting([](auto& s) { s.serverPort = 65536; }) &&
		RejectSetting([](auto& s) { s.maximumPlayers = 1; }) &&
		RejectSetting([](auto& s) { s.maximumPlayers = 5; }) &&
		RejectSetting([](auto& s) { s.maximumPlayers = -256; }) &&
		RejectSetting([](auto& s) { s.maximumPlayers = 255; }) &&
		RejectSetting([](auto& s) { s.maximumPlayers = 256; }) &&
		RejectSetting([](auto& s) { s.maximumMercenaries = 0; }) &&
		RejectSetting([](auto& s) { s.maximumMercenaries = 7; }) &&
		RejectSetting([](auto& s) { s.gameType = 2; }) &&
		RejectSetting([](auto& s) { s.difficultyLevel = 4; }) &&
		RejectSetting([](auto& s) { s.weaponDamage = 3; }) &&
		RejectSetting([](auto& s) { s.timedTurns = 4; }) &&
		RejectSetting([](auto& s) { s.startingCash = 4; }) &&
		RejectSetting([](auto& s) { s.startingTime = 3; }) &&
		RejectSetting([](auto& s) { s.inventoryAttachments = 3; }) &&
		RejectSetting([](auto& s) { s.sameMercAllowed = 2; }) &&
		RejectSetting([](auto& s) { s.civiliansEnabled = 2; }) &&
		RejectSetting([](auto& s) { s.skillTraits = 2; }) &&
		RejectSetting([](auto& s) { s.randomMercenaries = 2; }) &&
		RejectSetting([](auto& s) { s.randomStartingEdge = 2; }) &&
		RejectSetting([](auto& s) { s.maximumEnemiesEnabled = 2; }) &&
		RejectSetting([](auto& s) { s.synchronizeGameDirectory = 2; }) &&
		RejectSetting([](auto& s) { s.reportHiredMercenaryName = 2; }) &&
		RejectSetting([](auto& s) { s.disableBobbyRay = 2; }),
		"every raw dedicated PvP setting rejects values outside its domain");

	DedicatedServerOptions installed;
	installed.enabled = true;
	installed.mode = DedicatedServerMode::Coop;
	installed.campaignId = "installed";
	installed.campaignSeed = UINT64_C(0x1020304050607080);
	installed.stateDirectory = StateRoot;
	installed.coopBindAddress = "::1";
	installed.coopPort = 61234;
	InstallDedicatedServerOptions(installed);
	Check(GetDedicatedServerOptions().enabled &&
		GetDedicatedServerOptions().mode == DedicatedServerMode::Coop &&
		GetDedicatedServerOptions().campaignId == "installed" &&
		GetDedicatedServerOptions().campaignSeed ==
			UINT64_C(0x1020304050607080) &&
		GetDedicatedServerOptions().stateDirectory == StateRoot &&
		GetDedicatedServerOptions().coopBindAddress == "::1" &&
		GetDedicatedServerOptions().coopPort == 61234,
		"validated options are installed for later lifecycle seams");

	std::puts("dedicated server option tests passed");
	return 0;
}
