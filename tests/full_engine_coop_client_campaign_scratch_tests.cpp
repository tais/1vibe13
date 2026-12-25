#include <Ja2/FullEngineCoopClientCampaignScratch.h>

#include <Ja2/CoopAdmissionFingerprint.h>

#include <Ja2/DedicatedCampaignFilesystem.h>
#include <Ja2/DedicatedCampaignSaveBridge.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace CoopSession;

namespace
{
int Failures = 0;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		std::printf("FAIL: %s\n", message); \
		++Failures; \
	} \
} while (false)

std::filesystem::path ActiveProfile;
std::vector<std::uint8_t> ExpectedCheckpoint;
std::vector<DedicatedCampaignSlot> ValidatedSlots;
std::vector<DedicatedCampaignSlot> PreparedSlots;
bool ValidationSucceeds = true;
bool PreparationSucceeds = true;
unsigned AuthorityLoadCalls = 0;
unsigned SaveCalls = 0;

class TemporaryStateRoot
{
public:
	TemporaryStateRoot()
	{
		static std::atomic<std::uint64_t> sequence{1};
		try
		{
			path_ = std::filesystem::temp_directory_path() /
				("ja2-coop-client-scratch-" + std::to_string(
					static_cast<std::uint64_t>(
						std::chrono::steady_clock::now().time_since_epoch().count())) +
				 "-" + std::to_string(sequence.fetch_add(1)));
			std::filesystem::create_directory(path_);
			std::filesystem::permissions(path_,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
		}
		catch (...)
		{
			path_.clear();
		}
	}

	~TemporaryStateRoot()
	{
		if (path_.empty()) return;
		std::error_code ignored;
		std::filesystem::remove_all(path_, ignored);
	}

	const std::filesystem::path& path() const noexcept { return path_; }

private:
	std::filesystem::path path_;
};

bool WriteBytes(const std::filesystem::path& path,
	const std::vector<std::uint8_t>& bytes)
{
	try
	{
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		if (!output) return false;
		if (!bytes.empty())
			output.write(reinterpret_cast<const char*>(bytes.data()),
				static_cast<std::streamsize>(bytes.size()));
		output.close();
		return static_cast<bool>(output);
	}
	catch (...)
	{
		return false;
	}
}

std::vector<std::uint8_t> ReadBytes(const std::filesystem::path& path)
{
	try
	{
		std::ifstream input(path, std::ios::binary);
		if (!input) return {};
		return std::vector<std::uint8_t>(
			std::istreambuf_iterator<char>(input),
			std::istreambuf_iterator<char>());
	}
	catch (...)
	{
		return {};
	}
}

std::uint64_t FileSize(const std::filesystem::path& path)
{
	std::error_code error;
	const std::uintmax_t size = std::filesystem::file_size(path, error);
	return error ? UINT64_MAX : static_cast<std::uint64_t>(size);
}

std::filesystem::path CampaignDirectory(
	const std::filesystem::path& stateRoot)
{
	try
	{
		const std::filesystem::path campaigns = stateRoot / "campaigns";
		for (const std::filesystem::directory_entry& entry :
			std::filesystem::directory_iterator(campaigns))
		{
			if (entry.is_directory()) return entry.path();
		}
	}
	catch (...)
	{
	}
	return {};
}

CoopCampaignBootstrapDescriptor Bootstrap(std::uint8_t marker = 0x20)
{
	CoopCampaignBootstrapDescriptor descriptor;
	descriptor.sessionEpoch = UINT64_C(0x1122334455667788);
	descriptor.campaignSeed = UINT64_C(0x8877665544332211);
	for (std::size_t index = 0;
		index < descriptor.campaignIdentitySha256.size(); ++index)
	{
		descriptor.campaignIdentitySha256[index] =
			static_cast<std::uint8_t>(marker + index);
		descriptor.contentManifestSha256[index] =
			static_cast<std::uint8_t>(0x80u + index);
	}
	descriptor.runtimeFingerprint = {
		0x01020304u, UINT64_C(0x1020304050607080),
		UINT64_C(0x90a0b0c0d0e0f001)};
	return descriptor;
}

AdmissionAck Credential(const CoopCampaignBootstrapDescriptor& bootstrap,
	std::uint8_t marker)
{
	AdmissionAck credential;
	credential.protocolVersion = bootstrap.protocolVersion;
	credential.sessionEpoch = bootstrap.sessionEpoch;
	for (std::size_t index = 0; index < credential.peerIdentity.size(); ++index)
		credential.peerIdentity[index] =
			static_cast<std::uint8_t>(marker + index);
	for (std::size_t index = 0; index < credential.reconnectToken.size(); ++index)
		credential.reconnectToken[index] =
			static_cast<std::uint8_t>(marker + 0x40u + index);
	return credential;
}

CoopCampaignCheckpointSha256 Digest(const char* hex)
{
	CoopCampaignCheckpointSha256 digest{};
	const auto nibble = [](char value) -> std::uint8_t {
		if (value >= '0' && value <= '9')
			return static_cast<std::uint8_t>(value - '0');
		return static_cast<std::uint8_t>(value - 'a' + 10);
	};
	for (std::size_t index = 0; index < digest.size(); ++index)
		digest[index] = static_cast<std::uint8_t>(
			(nibble(hex[index * 2]) << 4) | nibble(hex[index * 2 + 1]));
	return digest;
}

const CoopCampaignCheckpointSha256 AbcDigest = Digest(
	"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
const CoopCampaignCheckpointSha256 HelloDigest = Digest(
	"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");

CoopCampaignSyncMetadata Metadata(
	const CoopCampaignBootstrapDescriptor& bootstrap,
	std::uint64_t generation, std::uint64_t totalSize,
	const CoopCampaignCheckpointSha256& digest)
{
	CoopCampaignSyncMetadata metadata;
	metadata.transfer.protocolVersion = bootstrap.protocolVersion;
	metadata.transfer.sessionEpoch = bootstrap.sessionEpoch;
	metadata.transfer.transferId = generation + 100;
	metadata.transfer.campaignSeed = bootstrap.campaignSeed;
	metadata.transfer.campaignIdentitySha256 =
		bootstrap.campaignIdentitySha256;
	metadata.transfer.checkpointGeneration = generation;
	metadata.transfer.totalSize = totalSize;
	metadata.transfer.checkpointSha256 = digest;
	metadata.worldMinutes = generation * 60;
	return metadata;
}

void ResetBridge()
{
	ActiveProfile.clear();
	ExpectedCheckpoint.clear();
	ValidatedSlots.clear();
	PreparedSlots.clear();
	ValidationSucceeds = true;
	PreparationSucceeds = true;
	AuthorityLoadCalls = 0;
	SaveCalls = 0;
}

bool ExactProfileAllowlist(const std::filesystem::path& profile)
{
	try
	{
		std::vector<std::string> names;
		for (const std::filesystem::directory_entry& entry :
			std::filesystem::directory_iterator(profile))
		{
			names.push_back(entry.path().filename().string());
			std::error_code error;
			if (!entry.is_regular_file(error) || error ||
				std::filesystem::hard_link_count(entry.path(), error) != 1 || error)
				return false;
		}
		std::sort(names.begin(), names.end());
		std::vector<std::string> expected{
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A),
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B)};
		std::sort(expected.begin(), expected.end());
		return names == expected;
	}
	catch (...)
	{
		return false;
	}
}

std::vector<std::filesystem::path> QuarantinedProfiles(
	const std::filesystem::path& campaign)
{
	std::vector<std::filesystem::path> profiles;
	try
	{
		for (const std::filesystem::directory_entry& entry :
			std::filesystem::directory_iterator(campaign))
		{
			const std::string name = entry.path().filename().string();
			std::error_code error;
			if (name.rfind("profile.orphan.", 0) == 0 &&
				entry.is_directory(error) && !error &&
				!entry.is_symlink(error) && !error)
				profiles.push_back(entry.path());
		}
		std::sort(profiles.begin(), profiles.end());
	}
	catch (...)
	{
		profiles.clear();
	}
	return profiles;
}

bool OwnerOnlyPath(const std::filesystem::path& path)
{
#ifdef _WIN32
	(void)path;
	return true;
#else
	std::error_code error;
	const std::filesystem::perms permissions =
		std::filesystem::status(path, error).permissions();
	if (error) return false;
	const std::filesystem::perms forbidden =
		std::filesystem::perms::group_read |
		std::filesystem::perms::group_write |
		std::filesystem::perms::group_exec |
		std::filesystem::perms::others_read |
		std::filesystem::perms::others_write |
		std::filesystem::perms::others_exec;
	return (permissions & forbidden) == std::filesystem::perms::none;
#endif
}

bool OwnerReadWriteOnlyFile(const std::filesystem::path& path)
{
#ifdef _WIN32
	(void)path;
	return true;
#else
	std::error_code error;
	const std::filesystem::perms permissions =
		std::filesystem::status(path, error).permissions();
	return !error && permissions ==
		(std::filesystem::perms::owner_read |
		 std::filesystem::perms::owner_write);
#endif
}

void TestPrepareLeaseRestartAndIdentity()
{
	ResetBridge();
	TemporaryStateRoot root;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap();
	FullEngineCoopClientCampaignScratch scratch;
	CHECK(scratch.prepare(std::filesystem::path("relative"), bootstrap) ==
		FullEngineCoopClientCampaignScratchPrepareResult::InvalidConfiguration,
		"prepare rejects a relative state root before creating writable state");
	CoopCampaignBootstrapDescriptor invalid = bootstrap;
	invalid.campaignIdentitySha256 = {};
	CHECK(scratch.prepare(root.path(), invalid) ==
		FullEngineCoopClientCampaignScratchPrepareResult::InvalidConfiguration,
		"prepare rejects an incomplete bootstrap identity");

#ifndef _WIN32
	TemporaryStateRoot permissive;
	std::filesystem::permissions(permissive.path(),
		std::filesystem::perms::owner_all |
			std::filesystem::perms::group_read,
		std::filesystem::perm_options::replace);
	FullEngineCoopClientCampaignScratch permissionProbe;
	CHECK(permissionProbe.prepare(permissive.path(), bootstrap) !=
		FullEngineCoopClientCampaignScratchPrepareResult::Success,
		"prepare refuses a state root that is not private mode 0700");
#endif

	const FullEngineCoopClientCampaignScratchPrepareResult prepared =
		scratch.prepare(root.path(), bootstrap);
	CHECK(prepared == FullEngineCoopClientCampaignScratchPrepareResult::Success,
		"prepare acquires the backend lease and creates private scratch state");
	const std::filesystem::path profile = scratch.profileDirectory();
	CHECK(scratch.prepared() && profile.is_absolute() &&
		ExactProfileAllowlist(profile) && OwnerOnlyPath(profile) &&
		OwnerOnlyPath(profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)) &&
		OwnerOnlyPath(profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B)) &&
		FileSize(profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)) == 0 &&
		FileSize(profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B)) == 0,
		"prepared profile exposes only the two empty fixed VFS scratch files");
	const std::filesystem::path campaign = CampaignDirectory(root.path());
	const std::filesystem::path identity =
		campaign / "client-campaign-identity.sha256";
	CHECK(identity.parent_path() != profile && FileSize(identity) == 32 &&
		ReadBytes(identity) == std::vector<std::uint8_t>(
			bootstrap.campaignIdentitySha256.begin(),
			bootstrap.campaignIdentitySha256.end()),
		"the complete campaign identity is durable outside the VFS profile");

	FullEngineCoopClientCampaignScratch leaseProbe;
	CHECK(leaseProbe.prepare(root.path(), bootstrap) ==
		FullEngineCoopClientCampaignScratchPrepareResult::LeaseHeld,
		"a second scratch cannot enter while the first owns the process lease");
	CHECK(scratch.prepare(root.path(), bootstrap) ==
		FullEngineCoopClientCampaignScratchPrepareResult::AlreadyPrepared,
		"prepare never replaces its own live lease or mounted profile");
	scratch.close();
	CHECK(!scratch.prepared() && scratch.profileDirectory().empty() &&
		leaseProbe.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		ExactProfileAllowlist(leaseProbe.profileDirectory()),
		"only explicit post-VFS close releases the lease for a strict restart");
	leaseProbe.close();

	CoopCampaignBootstrapDescriptor collision = bootstrap;
	collision.campaignIdentitySha256.back() ^= 0x5au;
	FullEngineCoopClientCampaignScratch collisionProbe;
	CHECK(collisionProbe.prepare(root.path(), collision) ==
		FullEngineCoopClientCampaignScratchPrepareResult::IdentityMismatch,
		"a derived-path collision cannot inherit another full campaign identity");
}

void TestLookingIntoTheFolderCostsNothing()
{
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x31);
	const auto restartedWith = [&](const char* name)
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch first;
		const bool prepared = first.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success;
		first.close();
		const std::filesystem::path extra = CampaignDirectory(root.path()) / name;
		const bool written = WriteBytes(extra, {1, 2, 3});
		FullEngineCoopClientCampaignScratch restarted;
		return prepared && written && restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			std::filesystem::exists(extra);
	};
	CHECK(restartedWith(".DS_Store") && restartedWith("Thumbs.db") &&
			restartedWith("desktop.ini") && restartedWith("._identity") &&
			restartedWith(".directory"),
		"files the system puts into the campaign's folder are left alone");
	CHECK(!restartedWith("unexpected.dat") && !restartedWith(".DS_Store2") &&
			!restartedWith(".directory2"),
		"any other file there is still refused");
}

void TestRestartAllowlistRejectsWritableAliases()
{
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x30);
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch first;
		CHECK(first.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"extra-entry fixture prepares");
		const std::filesystem::path profile = first.profileDirectory();
		first.close();
		CHECK(WriteBytes(profile / "unexpected.dat", {1, 2, 3}),
			"extra writable profile entry is created");
		FullEngineCoopClientCampaignScratch restarted;
		const auto result = restarted.prepare(root.path(), bootstrap);
		const std::vector<std::filesystem::path> quarantined =
			QuarantinedProfiles(CampaignDirectory(root.path()));
		CHECK(result ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			ExactProfileAllowlist(restarted.profileDirectory()) &&
			quarantined.size() == 1 &&
			ReadBytes(quarantined.front() / "unexpected.dat") ==
				std::vector<std::uint8_t>({1, 2, 3}),
			"restart quarantines an untrusted disposable profile intact before "
			"publishing a fresh strict allowlist");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch first;
		CHECK(first.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"hard-link fixture prepares");
		const std::filesystem::path profile = first.profileDirectory();
		first.close();
		const std::filesystem::path firstScratch = profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A);
		const std::filesystem::path secondScratch = profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B);
		std::error_code error;
		std::filesystem::remove(firstScratch, error);
		error.clear();
		std::filesystem::create_hard_link(secondScratch, firstScratch, error);
		CHECK(!error, "profile hard-link fixture is created");
		FullEngineCoopClientCampaignScratch restarted;
		const auto result = restarted.prepare(root.path(), bootstrap);
		const std::vector<std::filesystem::path> quarantined =
			QuarantinedProfiles(CampaignDirectory(root.path()));
		error.clear();
		CHECK(result ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			ExactProfileAllowlist(restarted.profileDirectory()) &&
			quarantined.size() == 1 &&
			std::filesystem::hard_link_count(quarantined.front() /
				DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A), error) ==
				2 && !error,
			"restart quarantines aliased scratch identities without traversing or "
			"truncating either alias");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch first;
		CHECK(first.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"symlink fixture prepares");
		const std::filesystem::path profile = first.profileDirectory();
		first.close();
		const std::filesystem::path firstScratch = profile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A);
		std::error_code error;
		std::filesystem::remove(firstScratch, error);
		error.clear();
		std::filesystem::create_symlink(
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B),
			firstScratch, error);
		if (!error)
		{
			FullEngineCoopClientCampaignScratch restarted;
			const auto result = restarted.prepare(root.path(), bootstrap);
			const std::vector<std::filesystem::path> quarantined =
				QuarantinedProfiles(CampaignDirectory(root.path()));
			CHECK(result ==
					FullEngineCoopClientCampaignScratchPrepareResult::Success &&
				ExactProfileAllowlist(restarted.profileDirectory()) &&
				quarantined.size() == 1 &&
				std::filesystem::is_symlink(
					quarantined.front() /
					DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)),
				"restart makes a hostile profile symlink inert by quarantining the "
				"complete tree before recreating scratch files");
		}
	}
}

void TestRestartResetsVfsOwnedDisposableProfile()
{
	TemporaryStateRoot root;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x34);
	const AdmissionAck credential = Credential(bootstrap, 0x2b);
	FullEngineCoopClientCampaignScratch first;
	CHECK(first.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		first.persistReconnectCredential(credential),
		"VFS-owned restart fixture prepares with durable outer credentials");
	const std::filesystem::path firstProfile = first.profileDirectory();
	std::error_code error;
	std::filesystem::create_directories(
		firstProfile / "Temp" / "sector", error);
	error.clear();
	std::filesystem::create_directories(
		firstProfile / "ShadeTables", error);
	CHECK(!error &&
		WriteBytes(firstProfile / "Temp" / "sector" / "world.tmp", {1, 4}) &&
		WriteBytes(firstProfile / "ShadeTables" / "RGBDist.dat", {2, 5}) &&
		WriteBytes(firstProfile / "ja2_mp.ini", {3, 6}) &&
		WriteBytes(firstProfile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A), {7, 8}),
		"ordinary VFS cache, Temp, settings, and loaded scratch outputs exist");
	first.close();

	FullEngineCoopClientCampaignScratch restarted;
	AdmissionAck loaded;
	const auto restartResult = restarted.prepare(root.path(), bootstrap);
	const std::filesystem::path campaign = CampaignDirectory(root.path());
	std::vector<std::filesystem::path> quarantined =
		QuarantinedProfiles(campaign);
	CHECK(restartResult ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		restarted.loadReconnectCredential(loaded) ==
			FullEngineCoopReconnectCredentialLoadResult::Loaded &&
		loaded.peerIdentity == credential.peerIdentity &&
		loaded.reconnectToken == credential.reconnectToken &&
		restarted.profileDirectory() == firstProfile &&
		ExactProfileAllowlist(restarted.profileDirectory()) &&
		FileSize(restarted.profileDirectory() /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)) == 0 &&
		quarantined.size() == 1 &&
		ReadBytes(quarantined.front() / "Temp" / "sector" / "world.tmp") ==
			std::vector<std::uint8_t>({1, 4}) &&
		ReadBytes(quarantined.front() / "ShadeTables" / "RGBDist.dat") ==
			std::vector<std::uint8_t>({2, 5}) &&
		ReadBytes(quarantined.front() / "ja2_mp.ini") ==
			std::vector<std::uint8_t>({3, 6}),
		"restart preserves outer reconnect evidence while atomically quarantining "
		"all legitimate VFS-created profile outputs");

	error.clear();
	std::filesystem::create_directory(
		restarted.profileDirectory() / "Temp", error);
	CHECK(!error && WriteBytes(
		restarted.profileDirectory() / "Temp" / "second.tmp", {9}),
		"a second ordinary process lifetime creates disposable VFS output");
	restarted.close();
	FullEngineCoopClientCampaignScratch secondRestart;
	CHECK(secondRestart.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		ExactProfileAllowlist(secondRestart.profileDirectory()) &&
		QuarantinedProfiles(campaign).size() == 2,
		"a prior private quarantine remains inert and does not block another "
		"process restart");
}

void TestDurableReconnectCredentialLifecycle()
{
	TemporaryStateRoot root;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x36);
	const AdmissionAck firstCredential = Credential(bootstrap, 0x21);
	const AdmissionAck replacement = Credential(bootstrap, 0x31);
	std::filesystem::path campaign;
	std::filesystem::path credentialPath;
	std::vector<std::uint8_t> firstRecord;
	{
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"credential fixture prepares its private campaign lease");
		AdmissionAck untouched = Credential(bootstrap, 0x61);
		const AdmissionAck sentinel = untouched;
		CHECK(scratch.loadReconnectCredential(untouched) ==
				FullEngineCoopReconnectCredentialLoadResult::Missing &&
			untouched.peerIdentity == sentinel.peerIdentity &&
			untouched.reconnectToken == sentinel.reconnectToken,
			"missing credential leaves caller output untouched");
		CHECK(scratch.persistReconnectCredential(firstCredential),
			"first credential is durably published before admission ACK");
		campaign = CampaignDirectory(root.path());
		credentialPath = campaign / "client-reconnect-credential.bin";
		firstRecord = ReadBytes(credentialPath);
		CoopCampaignBootstrapDescriptor decodedBootstrap;
		AdmissionAck decodedCredential;
		CHECK(credentialPath.parent_path() != scratch.profileDirectory() &&
			FileSize(credentialPath) ==
				CoopCampaignBootstrapWireSize + AdmissionAckWireSize + 32 &&
			OwnerReadWriteOnlyFile(credentialPath) &&
			!std::filesystem::exists(
				campaign / "client-reconnect-credential.staging") &&
			ExactProfileAllowlist(scratch.profileDirectory()) &&
			DecodeCoopCampaignBootstrap(firstRecord.data(),
				CoopCampaignBootstrapWireSize, decodedBootstrap) ==
					CoopCampaignBootstrapDecodeResult::Success &&
			SameCoopCampaignBootstrapDescriptor(decodedBootstrap, bootstrap) &&
			DecodeAdmissionAck(
				firstRecord.data() + CoopCampaignBootstrapWireSize,
				AdmissionAckWireSize, decodedCredential) == DecodeResult::Ok &&
			decodedCredential.peerIdentity == firstCredential.peerIdentity &&
			decodedCredential.reconnectToken == firstCredential.reconnectToken,
			"fixed record contains canonical exact bootstrap and AdmissionAck outside VFS");
#ifndef _WIN32
		std::filesystem::permissions(campaign,
			std::filesystem::perms::owner_read |
				std::filesystem::perms::owner_exec,
			std::filesystem::perm_options::replace);
		CHECK(scratch.persistReconnectCredential(firstCredential) &&
			ReadBytes(credentialPath) == firstRecord,
			"exact validated reconnect is idempotent without requiring a rewrite");
		std::filesystem::permissions(campaign,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
#endif
		AdmissionAck loaded;
		CHECK(scratch.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Loaded &&
			loaded.peerIdentity == firstCredential.peerIdentity &&
			loaded.reconnectToken == firstCredential.reconnectToken,
			"same-process load returns the exact published bearer");
		scratch.close();
	}
	{
		FullEngineCoopClientCampaignScratch restarted;
		CHECK(restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"credential campaign reopens after process-lifetime teardown");
		AdmissionAck loaded;
		CHECK(restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Loaded &&
			loaded.peerIdentity == firstCredential.peerIdentity &&
			loaded.reconnectToken == firstCredential.reconnectToken,
			"restart restores the exact identity and reconnect token");
		CHECK(restarted.persistReconnectCredential(replacement) &&
			ReadBytes(credentialPath) != firstRecord,
			"replacement credential atomically supersedes the previous record");
		loaded = {};
		CHECK(restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Loaded &&
			loaded.peerIdentity == replacement.peerIdentity &&
			loaded.reconnectToken == replacement.reconnectToken,
			"replacement publication is immediately exact-readable");
		restarted.close();
	}

	CoopCampaignBootstrapDescriptor nextEpoch = bootstrap;
	++nextEpoch.sessionEpoch;
	{
		FullEngineCoopClientCampaignScratch rolled;
		CHECK(rolled.prepare(root.path(), nextEpoch) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"same campaign can prepare under the server's next process epoch");
		AdmissionAck untouched = Credential(nextEpoch, 0x71);
		const AdmissionAck sentinel = untouched;
		CHECK(rolled.loadReconnectCredential(untouched) ==
				FullEngineCoopReconnectCredentialLoadResult::StaleSession &&
			std::filesystem::exists(credentialPath) &&
			untouched.peerIdentity == sentinel.peerIdentity,
			"epoch rollover is reported without early preflight-only credential loss");
		CHECK(rolled.eraseStaleReconnectCredential() &&
			!std::filesystem::exists(credentialPath) &&
			rolled.loadReconnectCredential(untouched) ==
				FullEngineCoopReconnectCredentialLoadResult::Missing,
			"late verified runtime may durably erase the unreachable old epoch");
	}
}


// Fixed protocol-1 record, independently produced from the documented durable
// layout, FNV-1a and SHA-256. These are synthetic test identities, never live bearers.
std::vector<std::uint8_t> GoldenReconnectRecord()
{
	const char* hex =
		"4a32434201000100010000008877665544332211112233445566778820212223"
		"2425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f04030201"
		"807060504030201001f0e0d0c0b0a090808182838485868788898a8b8c8d8e8f"
		"909192939495969798999a9b9c9d9e9f10c4c964000000000000000000000000"
		"4a3243410100030088776655443322112122232425262728292a2b2c2d2e2f30"
		"6162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f80"
		"caab65b78cb95ece636a56251c89dde35015548365d345905e5034e7dc626dbb";
	std::vector<std::uint8_t> result;
	const auto nibble = [](char value) {
		return value <= '9' ? value - '0' : value - 'a' + 10;
	};
	for (std::size_t index = 0; hex[index] != '\0'; index += 2)
		result.push_back(static_cast<std::uint8_t>(
			(nibble(hex[index]) << 4) | nibble(hex[index + 1])));
	return result;
}

bool SameCredential(const AdmissionAck& left, const AdmissionAck& right)
{
	return left.protocolVersion == right.protocolVersion &&
		left.sessionEpoch == right.sessionEpoch &&
		left.peerIdentity == right.peerIdentity &&
		left.reconnectToken == right.reconnectToken;
}

void TestReconnectCredentialMalformedRecords()
{
	struct Patch { std::size_t offset; std::size_t count; std::uint8_t value; };
	struct Fixture
	{
		const char* name;
		std::array<Patch, 2> patches;
		std::uint32_t repairedFnv;
		const char* sha256;
	};
	// Independent precomputed hashes keep each inner malformed record protected
	// by a valid outer SHA; an outer checksum failure cannot mask parser gaps.
	const Fixture fixtures[] = {
		{"mismatched embedded protocol", {{{132, 1, 2}, {0, 0, 0}}},
			UINT32_C(0x00000000), "71384556993fb3df7329c07dbb77a44768e38cb99583d54ef3e475be4d7a6576"},
		{"mismatched embedded epoch", {{{136, 1, 0}, {0, 0, 0}}},
			UINT32_C(0x00000000), "42d44c9b4216fc15c84f9758ac438153bb13082065e61de065b6d77ba3fe37b1"},
		{"original bootstrap checksum corruption", {{{112, 1, 0}, {0, 0, 0}}},
			UINT32_C(0x00000000), "64922c976a99eb4db2bcac40c77be7d2aac35d6f5212a17d0466a666c0a11555"},
		{"bootstrap reserved byte", {{{116, 1, 1}, {0, 0, 0}}},
			UINT32_C(0x00000000), "f24760bd1accba73c5180fc4647ef0a56b4b51906ea5f02a97f6e67af3e19400"},
		{"ACK reserved byte", {{{135, 1, 1}, {0, 0, 0}}},
			UINT32_C(0x00000000), "b4636a869be842c12d3a61aceac4de3eb63bb2143d1bb512b4d5be096808c185"},
		{"ACK wrong message kind", {{{134, 1, 2}, {0, 0, 0}}},
			UINT32_C(0x00000000), "c977560d05951936096f1fad01ebf5f1d6c50edcb28146e85bc6974df020654d"},
		{"zero bootstrap and ACK epochs", {{{12, 8, 0}, {136, 8, 0}}},
			UINT32_C(0x554f3dc0), "3dd10a7cca893919896c6bf11f9d541e8dabf6a82a49ab897e91f2379c0933ed"},
		{"zero campaign identity", {{{28, 32, 0}, {0, 0, 0}}},
			UINT32_C(0xc8e3f270), "cf2bc0ff068dcb1258f362365b093092b0cc2e762f3559aec7cf09ff285063ee"},
		{"zero runtime schema", {{{60, 4, 0}, {0, 0, 0}}},
			UINT32_C(0x43d85a08), "cb3cbd1fcd130781733456ef1a1c9039709af7ae2318cae051173c1d18669b3f"},
		{"zero content identity", {{{80, 32, 0}, {0, 0, 0}}},
			UINT32_C(0xf984db10), "b7c7e799cbd6c6bcba9885d5e305bc1b0b262d9629a6bcd77deb0ee32ad54b0e"},
		{"zero peer identity", {{{144, 16, 0}, {0, 0, 0}}},
			UINT32_C(0x00000000), "bc3a3a6cf4c3e24ae11725b21702265068556d9a8e03557c8b78885a539ad095"},
		{"zero reconnect token", {{{160, 32, 0}, {0, 0, 0}}},
			UINT32_C(0x00000000), "6491a03f672d396d5ac4e8aaa35529f160d1ef01cd9c7bbf18e66f7ffad9039c"},
		{"unknown protocol version is rejected", {{{8, 1, 2}, {132, 1, 2}}},
			UINT32_C(0x3c5293d7), "d47a4beb8536f81412ca8816f0309115171922ce9764bfccf8ef7c2814835af1"},
	};
	for (const auto& fixture : fixtures)
	{
		TemporaryStateRoot root;
		auto live = Bootstrap();
		++live.sessionEpoch;
		FullEngineCoopClientCampaignScratch scratch;
		const auto sentinel = Credential(live, 0x76);
		CHECK(scratch.prepare(root.path(), live) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(sentinel), "malformed fixture prepares");
		auto bytes = GoldenReconnectRecord();
		for (const auto& patch : fixture.patches)
			std::fill_n(bytes.begin() + patch.offset, patch.count, patch.value);
		if (fixture.repairedFnv != 0)
			for (unsigned index = 0; index < 4; ++index)
				bytes[112 + index] = static_cast<std::uint8_t>(fixture.repairedFnv >> (8 * index));
		const auto digest = Digest(fixture.sha256);
		std::copy(digest.begin(), digest.end(), bytes.begin() + 192);
		const auto path = CampaignDirectory(root.path()) / "client-reconnect-credential.bin";
		CHECK(WriteBytes(path, bytes), "malformed fixture retains safe storage permissions");
		AdmissionAck untouched = sentinel;
		CHECK(scratch.loadReconnectCredential(untouched) ==
				FullEngineCoopReconnectCredentialLoadResult::CorruptRecord &&
			SameCredential(untouched, sentinel) && ReadBytes(path) == bytes &&
			!scratch.eraseStaleReconnectCredential(), fixture.name);
	}
	TemporaryStateRoot root;
	auto live = Bootstrap();
	++live.sessionEpoch;
	FullEngineCoopClientCampaignScratch scratch;
	const auto sentinel = Credential(live, 0x77);
	CHECK(scratch.prepare(root.path(), live) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		scratch.persistReconnectCredential(sentinel), "outer checksum fixture prepares");
	auto bytes = GoldenReconnectRecord();
	bytes.back() ^= 1;
	const auto path = CampaignDirectory(root.path()) / "client-reconnect-credential.bin";
	CHECK(WriteBytes(path, bytes), "install damaged outer checksum");
	AdmissionAck untouched = sentinel;
	CHECK(scratch.loadReconnectCredential(untouched) ==
			FullEngineCoopReconnectCredentialLoadResult::CorruptRecord &&
		SameCredential(untouched, sentinel) && ReadBytes(path) == bytes,
		"parsing requires the outer SHA and never modifies output or damaged evidence");
}

void TestDurableRetirementMarkerLifecycle()
{
	TemporaryStateRoot root;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x3b);
	const AdmissionAck credential = Credential(bootstrap, 0x29);
	const AdmissionAck replacement = Credential(bootstrap, 0x39);
	std::filesystem::path active;
	std::filesystem::path retired;
	std::vector<std::uint8_t> exactRecord;
	{
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"retirement fixture durably publishes the live bearer");
		const std::filesystem::path campaign = CampaignDirectory(root.path());
		active = campaign / "client-reconnect-credential.bin";
		retired = campaign / "client-reconnect-credential.retired";
		exactRecord = ReadBytes(active);

		AdmissionAck wrong = credential;
		++wrong.reconnectToken.front();
		CHECK(!scratch.retireReconnectCredential(wrong) &&
			std::filesystem::exists(active) &&
			!std::filesystem::exists(retired),
			"retirement cannot rename a different in-memory bearer");
		CHECK(scratch.retireReconnectCredential(credential) &&
			!std::filesystem::exists(active) &&
			std::filesystem::exists(retired) &&
			ReadBytes(retired) == exactRecord &&
			OwnerReadWriteOnlyFile(retired),
			"exact completion atomically renames the 0600 bearer to a fixed terminal marker");
		AdmissionAck loaded;
		CHECK(scratch.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Retired &&
			loaded.peerIdentity == credential.peerIdentity &&
			loaded.reconnectToken == credential.reconnectToken &&
			scratch.retireReconnectCredential(credential) &&
			!scratch.persistReconnectCredential(replacement) &&
			!scratch.eraseStaleReconnectCredential(),
			"validated terminal marker is idempotent and can never be overwritten or erased as stale");
		scratch.close();
	}
	{
		CoopCampaignBootstrapDescriptor nextEpoch = bootstrap;
		++nextEpoch.sessionEpoch;
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), nextEpoch) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Retired &&
			std::filesystem::exists(retired) &&
			!std::filesystem::exists(active),
			"durable retirement remains terminal across a server process epoch change");
	}
	{
		CoopCampaignBootstrapDescriptor foreignBinding = bootstrap;
		++foreignBinding.runtimeFingerprint.low;
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), foreignBinding) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::BindingMismatch &&
			std::filesystem::exists(retired),
			"terminal marker still exact-checks every non-epoch campaign binding");
	}
}

void TestUpgradedServerIsARestart()
{
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x48);
	const AdmissionAck credential = Credential(bootstrap, 0x28);
	const auto restartedAs = [&](const CoopCampaignBootstrapDescriptor& next)
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		const bool stored = scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential);
		scratch.close();
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		return stored && restarted.prepare(root.path(), next) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success
			? restarted.loadReconnectCredential(loaded)
			: FullEngineCoopReconnectCredentialLoadResult::InvalidState;
	};
	CoopCampaignBootstrapDescriptor upgraded = bootstrap;
	++upgraded.sessionEpoch;
	upgraded.runtimeFingerprint.high ^= 0x5a5a;
	CHECK(restartedAs(upgraded) ==
			FullEngineCoopReconnectCredentialLoadResult::StaleSession,
		"the same campaign on an upgraded server is a restart: the old seat is stale");
	CoopCampaignBootstrapDescriptor otherCampaign = upgraded;
	++otherCampaign.campaignSeed;
	CHECK(restartedAs(otherCampaign) ==
			FullEngineCoopReconnectCredentialLoadResult::BindingMismatch,
		"another campaign is still refused, whatever the release");
	CoopCampaignBootstrapDescriptor otherData = upgraded;
	++otherData.contentManifestSha256[0];
	CHECK(restartedAs(otherData) ==
			FullEngineCoopReconnectCredentialLoadResult::StaleSession,
		"a release that counts the game files another way is a restart too");
}

void TestReleaseLabelInAdmissionFingerprint()
{
	const ::RuntimeCompatibilityFingerprint runtime{
		::RuntimeCompatibilityFingerprint::CurrentSchema, 0x1234, 0x5678};
	const char alpha4[16] = "v0.10.0-alpha4";
	const char alpha5[16] = "v0.10.0-alpha5";
	const char placeholder[16] = "@Version@";
	const auto fingerprint = [&](const char* label)
	{
		return CoopAdmissionFingerprint(runtime, label, 16);
	};
	CHECK(fingerprint(alpha4) == fingerprint(alpha4) &&
			fingerprint(placeholder) == fingerprint(placeholder),
		"two players of one release meet");
	CHECK(fingerprint(alpha4) != fingerprint(alpha5) &&
			fingerprint(alpha4) != fingerprint(placeholder),
		"players of two releases refuse each other");
	CHECK(fingerprint(alpha4).schema == runtime.schema,
		"the schema stays the runtime's");
	::RuntimeCompatibilityFingerprint otherRuntime = runtime;
	++otherRuntime.low;
	CHECK(CoopAdmissionFingerprint(otherRuntime, alpha4, 16) != fingerprint(alpha4),
		"another runtime is still refused within one release");
	CHECK(CoopAdmissionFingerprint(runtime, "0123456789abcdefX", 16) ==
			CoopAdmissionFingerprint(runtime, "0123456789abcdefY", 16),
		"the label is read no further than its 16 bytes");
}

std::uint8_t KeysMade = 0;
bool MakeKey(std::uint8_t* bytes, std::size_t size) noexcept
{
	++KeysMade;
	for (std::size_t index = 0; index < size; ++index)
		bytes[index] = static_cast<std::uint8_t>(KeysMade * 0x20 + index);
	return true;
}
bool NoRandomNumbers(std::uint8_t*, std::size_t) noexcept { return false; }

// 7.3: the key says who a player is on every evening of one campaign.
void TestPlayerKeyOutlivesTheServerSession()
{
	using KeyResult = FullEngineCoopPlayerKeyResult;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x4a);
	const AdmissionAck credential = Credential(bootstrap, 0x24);
	TemporaryStateRoot root;
	KeysMade = 0;
	PlayerKey key{};
	std::filesystem::path file;
	{
		// A folder from before 7.3 has a credential and no key: it just gets one.
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.loadOrCreatePlayerKey(key, &MakeKey) == KeyResult::InvalidState && KeysMade == 0,
			"no key without the campaign's own folder");
		CHECK(scratch.prepare(root.path(), bootstrap) == FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential), "an older folder is prepared");
		file = CampaignDirectory(root.path()) / "client-player-key.bin";
		CHECK(scratch.loadOrCreatePlayerKey(key, &NoRandomNumbers) == KeyResult::RandomSourceFailure &&
			key == PlayerKey{} && !std::filesystem::exists(file), "without random numbers there is no key at all");
		CHECK(scratch.loadOrCreatePlayerKey(key, &MakeKey) == KeyResult::Ready && KeysMade == 1 && key != PlayerKey{},
			"the first join makes a key");
		PlayerKey again{};
		CHECK(scratch.loadOrCreatePlayerKey(again, &MakeKey) == KeyResult::Ready && again == key && KeysMade == 1,
			"and keeps it");
		CHECK(OwnerReadWriteOnlyFile(file) && file.parent_path() != scratch.profileDirectory() &&
			!std::filesystem::exists(CampaignDirectory(root.path()) / "client-player-key.staging"),
			"only this player can read it, and the game's file system cannot");
	}
	const std::vector<std::uint8_t> record = ReadBytes(file);
	CHECK(record.size() == 104 && record[0] == 'J' && record[1] == '2' && record[2] == 'P' && record[3] == 'K' &&
		record[4] == 1 && record[8] == 0x4a && std::equal(key.begin(), key.end(), record.begin() + 40),
		"the record is pinned: a later release must read it");
	{
		CoopCampaignBootstrapDescriptor anotherEvening = bootstrap;
		++anotherEvening.sessionEpoch;
		++anotherEvening.runtimeFingerprint.low;
		CHECK(WriteBytes(file.parent_path() / "client-player-key.staging", {1, 2, 3}), "a half-written key is left over");
#ifndef _WIN32
		std::filesystem::permissions(file.parent_path() / "client-player-key.staging",
			std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
			std::filesystem::perm_options::replace);
#endif
		FullEngineCoopClientCampaignScratch scratch;
		AdmissionAck stale;
		PlayerKey again{};
		CHECK(scratch.prepare(root.path(), anotherEvening) == FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.loadReconnectCredential(stale) == FullEngineCoopReconnectCredentialLoadResult::StaleSession &&
			scratch.eraseStaleReconnectCredential() &&
			scratch.loadOrCreatePlayerKey(again, &MakeKey) == KeyResult::Ready && again == key && KeysMade == 1,
			"a new server session ends the credential and not the player");
		CHECK(!std::filesystem::exists(file.parent_path() / "client-player-key.staging"), "the leftover is gone");
	}
	{
		// Another campaign on this computer: another key, which that server's
		// operator cannot use here.
		FullEngineCoopClientCampaignScratch scratch;
		PlayerKey other{};
		CHECK(scratch.prepare(root.path(), Bootstrap(0x4b)) == FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.loadOrCreatePlayerKey(other, &MakeKey) == KeyResult::Ready && other != key && KeysMade == 2,
			"every campaign has a key of its own");
	}
	const auto refused = [&](const std::vector<std::uint8_t>& bytes, const char* message) {
		CHECK(WriteBytes(file, bytes), "the key file is changed");
		FullEngineCoopClientCampaignScratch scratch;
		PlayerKey untouched = key;
		CHECK(scratch.prepare(root.path(), bootstrap) == FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.loadOrCreatePlayerKey(untouched, &MakeKey) == KeyResult::CorruptRecord && untouched == key &&
			KeysMade == 2 && ReadBytes(file) == bytes, message);
	};
	auto damaged = record;
	++damaged[50];
	refused(damaged, "a damaged key is refused, never silently replaced by a new player");
	refused({record.begin(), record.end() - 1}, "a cut key is refused");
	damaged = record;
	damaged[4] = 2;
	refused(damaged, "a key of another layout is refused");
#ifndef _WIN32
	CHECK(WriteBytes(file, record), "the key is put back");
	std::filesystem::permissions(file, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
		std::filesystem::perms::group_read, std::filesystem::perm_options::replace);
	FullEngineCoopClientCampaignScratch scratch;
	PlayerKey unread{};
	CHECK(scratch.prepare(root.path(), bootstrap) == FullEngineCoopClientCampaignScratchPrepareResult::Success &&
		scratch.loadOrCreatePlayerKey(unread, &MakeKey) == KeyResult::UnsafeStorage && unread == PlayerKey{} &&
		scratch.failStopped(), "a key others could have read is refused");
#endif
}

void TestReconnectCredentialAdversarialStorage()
{
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x46);
	const AdmissionAck credential = Credential(bootstrap, 0x24);
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"corrupt credential fixture publishes");
		const std::filesystem::path record = CampaignDirectory(root.path()) /
			"client-reconnect-credential.bin";
		std::vector<std::uint8_t> corrupted = ReadBytes(record);
		scratch.close();
		CHECK(corrupted.size() > CoopCampaignBootstrapWireSize + 32 &&
			(++corrupted[CoopCampaignBootstrapWireSize + 32],
			 WriteBytes(record, corrupted)),
			"credential bearer byte is corrupted without updating checksum");
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck untouched = Credential(bootstrap, 0x75);
		const AdmissionAck sentinel = untouched;
		CHECK(restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(untouched) ==
				FullEngineCoopReconnectCredentialLoadResult::CorruptRecord &&
			std::filesystem::exists(record) &&
			untouched.peerIdentity == sentinel.peerIdentity,
			"checksum corruption fails closed, retains evidence, and never returns a bearer");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"binding mismatch fixture publishes");
		const std::filesystem::path record = CampaignDirectory(root.path()) /
			"client-reconnect-credential.bin";
		scratch.close();
		CoopCampaignBootstrapDescriptor foreignRuntime = bootstrap;
		++foreignRuntime.runtimeFingerprint.low;
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), foreignRuntime) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::BindingMismatch &&
			std::filesystem::exists(record),
			"non-epoch descriptor mismatch is retained and never downgraded to fresh join");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"staging recovery fixture publishes");
		const std::filesystem::path staging = CampaignDirectory(root.path()) /
			"client-reconnect-credential.staging";
		scratch.close();
		CHECK(WriteBytes(staging, {1, 2, 3}),
			"crash-left credential staging file is materialized");
#ifndef _WIN32
		std::filesystem::permissions(staging,
			std::filesystem::perms::owner_read |
				std::filesystem::perms::owner_write,
			std::filesystem::perm_options::replace);
#endif
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			!std::filesystem::exists(staging) &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::Loaded &&
			loaded.peerIdentity == credential.peerIdentity,
			"validated stale staging is removed while the atomic target survives");
	}
#ifndef _WIN32
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"permission fixture publishes");
		const std::filesystem::path record = CampaignDirectory(root.path()) /
			"client-reconnect-credential.bin";
		scratch.close();
		std::filesystem::permissions(record,
			std::filesystem::perms::owner_read |
				std::filesystem::perms::owner_write |
				std::filesystem::perms::group_read,
			std::filesystem::perm_options::replace);
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::UnsafeStorage &&
			restarted.failStopped() && std::filesystem::exists(record),
			"non-0600 bearer storage is retained but permanently refused");
	}
#endif
}

void TestRetiredMarkerAdversarialStorage()
{
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x4b);
	const AdmissionAck credential = Credential(bootstrap, 0x2a);
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"ambiguous terminal-state fixture publishes an active bearer");
		const std::filesystem::path campaign = CampaignDirectory(root.path());
		const std::filesystem::path active =
			campaign / "client-reconnect-credential.bin";
		const std::filesystem::path retired =
			campaign / "client-reconnect-credential.retired";
		CHECK(WriteBytes(retired, ReadBytes(active)),
			"adversary creates a competing terminal record");
#ifndef _WIN32
		std::filesystem::permissions(retired,
			std::filesystem::perms::owner_read |
				std::filesystem::perms::owner_write,
			std::filesystem::perm_options::replace);
#endif
		AdmissionAck loaded;
		CHECK(scratch.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::UnsafeStorage &&
			scratch.failStopped() && std::filesystem::exists(active) &&
			std::filesystem::exists(retired),
			"active plus retired evidence is ambiguous and fails closed without replacement");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"corrupt retired-marker fixture publishes an active bearer");
		const std::filesystem::path campaign = CampaignDirectory(root.path());
		const std::filesystem::path active =
			campaign / "client-reconnect-credential.bin";
		const std::filesystem::path retired =
			campaign / "client-reconnect-credential.retired";
		scratch.close();
		std::error_code error;
		std::filesystem::rename(active, retired, error);
		std::vector<std::uint8_t> corrupted = ReadBytes(retired);
		CHECK(!error && !corrupted.empty() &&
			(++corrupted.back(), WriteBytes(retired, corrupted)),
			"post-rename marker bytes are corrupted without updating the digest");
		FullEngineCoopClientCampaignScratch restarted;
		AdmissionAck loaded;
		CHECK(restarted.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			restarted.loadReconnectCredential(loaded) ==
				FullEngineCoopReconnectCredentialLoadResult::CorruptRecord &&
			std::filesystem::exists(retired) &&
			!std::filesystem::exists(active),
			"corrupt terminal evidence never degrades to Missing or first admission");
	}
#ifndef _WIN32
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
				FullEngineCoopClientCampaignScratchPrepareResult::Success &&
			scratch.persistReconnectCredential(credential),
			"exclusive-rename fault fixture publishes an active bearer");
		const std::filesystem::path campaign = CampaignDirectory(root.path());
		const std::filesystem::path active =
			campaign / "client-reconnect-credential.bin";
		const std::filesystem::path retired =
			campaign / "client-reconnect-credential.retired";
		std::filesystem::permissions(campaign,
			std::filesystem::perms::owner_read |
				std::filesystem::perms::owner_exec,
			std::filesystem::perm_options::replace);
		CHECK(!scratch.retireReconnectCredential(credential) &&
			scratch.failStopped() && std::filesystem::exists(active) &&
			!std::filesystem::exists(retired),
			"exclusive rename failure retains the live bearer and fail-stops the process");
		std::filesystem::permissions(campaign,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
	}
#endif
}

void TestSequentialCommitAlternationAndAbort()
{
	ResetBridge();
	TemporaryStateRoot root;
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x40);
	FullEngineCoopClientCampaignScratch scratch;
	CHECK(scratch.prepare(root.path(), bootstrap) ==
		FullEngineCoopClientCampaignScratchPrepareResult::Success,
		"sequential transfer scratch prepares");
	ActiveProfile = scratch.profileDirectory();
	const std::filesystem::path campaign = CampaignDirectory(root.path());
	const std::vector<std::uint8_t> abc{'a', 'b', 'c'};
	const CoopCampaignSyncMetadata first =
		Metadata(bootstrap, 1, abc.size(), AbcDigest);
	CHECK(scratch.begin(first) ==
			FullEngineCoopCampaignScratchBeginResult::Success &&
		!scratch.hasActiveCheckpoint(),
		"first transfer opens inactive backend slot A without publishing it");
	CHECK(scratch.writeExact(1, abc.data(), 1) ==
			FullEngineCoopCampaignScratchWriteResult::StorageFailure &&
		FileSize(campaign / "checkpoint-a.sav") == 0,
		"a gap is rejected without changing the held staging file");
	CHECK(scratch.writeExact(0, abc.data(), 1) ==
			FullEngineCoopCampaignScratchWriteResult::Success &&
		scratch.writeExact(0, abc.data() + 1, 1) ==
			FullEngineCoopCampaignScratchWriteResult::StorageFailure &&
		ReadBytes(campaign / "checkpoint-a.sav") ==
			std::vector<std::uint8_t>{'a'} &&
		scratch.writeExact(1, abc.data() + 1, 2) ==
			FullEngineCoopCampaignScratchWriteResult::Success,
		"overlap rejection preserves both cursor and previously accepted bytes");
	CoopCampaignSyncMetadata wrongMetadata = first;
	++wrongMetadata.worldMinutes;
	CHECK(scratch.commitAndLoad(wrongMetadata) ==
		FullEngineCoopCampaignScratchCommitResult::CompatibilityMismatch,
		"commit exact-matches the metadata that opened the held transfer");
	ExpectedCheckpoint = abc;
	CHECK(scratch.commitAndLoad(first) ==
			FullEngineCoopCampaignScratchCommitResult::Committed &&
		scratch.hasActiveCheckpoint() &&
		scratch.activeSlot() == DedicatedCampaignSlot::A &&
		scratch.activeGeneration() == 1 &&
		ValidatedSlots == std::vector<DedicatedCampaignSlot>{
			DedicatedCampaignSlot::A} &&
		PreparedSlots == ValidatedSlots && SaveCalls == 0 && AuthorityLoadCalls == 0 &&
		scratch.activeView() && scratch.activeView()->worldMinutes == first.worldMinutes &&
		scratch.activeView()->profiles.size() == 1 &&
		ReadBytes(ActiveProfile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)) == abc,
		"verified materialization publishes an owned passive view without authority loading");

	const std::vector<std::uint8_t> hello{'h', 'e', 'l', 'l', 'o'};
	const CoopCampaignSyncMetadata second =
		Metadata(bootstrap, 2, hello.size(), HelloDigest);
	ExpectedCheckpoint = hello;
	CHECK(scratch.begin(second) ==
			FullEngineCoopCampaignScratchBeginResult::Success &&
		scratch.writeExact(0, hello.data(), hello.size()) ==
			FullEngineCoopCampaignScratchWriteResult::Success &&
		scratch.commitAndLoad(second) ==
			FullEngineCoopCampaignScratchCommitResult::Committed &&
		scratch.activeSlot() == DedicatedCampaignSlot::B &&
		scratch.activeGeneration() == 2 &&
		ValidatedSlots.back() == DedicatedCampaignSlot::B &&
		PreparedSlots.back() == DedicatedCampaignSlot::B,
		"a later generation alternates to slot B and publishes only after passive preparation");
	CHECK(scratch.begin(first) ==
		FullEngineCoopCampaignScratchBeginResult::StorageFailure,
		"scratch independently refuses generation rollback after a committed projection");

	CoopCampaignSyncMetadata sameGeneration = second;
	++sameGeneration.transfer.transferId;
	CoopCampaignSyncMetadata otherMinutes = sameGeneration;
	++otherMinutes.worldMinutes;
	CHECK(scratch.holds(second) && scratch.holds(sameGeneration) &&
		!scratch.holds(first) && !scratch.holds(otherMinutes),
		"the scratch names the checkpoint committed last, whatever transfer brings it");
	ExpectedCheckpoint = hello;
	CHECK(scratch.begin(sameGeneration) ==
			FullEngineCoopCampaignScratchBeginResult::Success &&
		scratch.writeExact(0, hello.data(), hello.size()) ==
			FullEngineCoopCampaignScratchWriteResult::Success &&
		scratch.commitAndLoad(sameGeneration) ==
			FullEngineCoopCampaignScratchCommitResult::Committed &&
		scratch.activeGeneration() == 2 &&
		scratch.activeSlot() == DedicatedCampaignSlot::A &&
		PreparedSlots.size() == 3,
		"a reconnect may recommit the exact active checkpoint under a fresh transfer id");
	CoopCampaignSyncMetadata equivocating = sameGeneration;
	++equivocating.transfer.transferId;
	++equivocating.worldMinutes;
	CHECK(scratch.begin(equivocating) ==
			FullEngineCoopCampaignScratchBeginResult::StorageFailure &&
		scratch.activeGeneration() == 2 &&
		scratch.activeSlot() == DedicatedCampaignSlot::A,
		"same-generation metadata equivocation is rejected without replacing the active checkpoint");

	CoopCampaignSyncMetadata third = first;
	third.transfer.transferId = 104;
	third.transfer.checkpointGeneration = 3;
	third.worldMinutes = 180;
	CHECK(scratch.begin(third) ==
			FullEngineCoopCampaignScratchBeginResult::Success &&
		scratch.writeExact(0, abc.data(), abc.size()) ==
			FullEngineCoopCampaignScratchWriteResult::Success,
		"third generation reuses the now-inactive slot");
	const auto committedView = *scratch.activeView();
	ExpectedCheckpoint = abc;
	PreparationSucceeds = false;
	CHECK(scratch.commitAndLoad(third) ==
			FullEngineCoopCampaignScratchCommitResult::CompatibilityMismatch &&
		!scratch.failStopped() && scratch.activeView() && *scratch.activeView() == committedView &&
		scratch.activeSlot() == DedicatedCampaignSlot::A && scratch.activeGeneration() == 2 &&
		ReadBytes(ActiveProfile / DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A)) == hello &&
		AuthorityLoadCalls == 0,
		"missing replacement projection retains the committed file, generation and owned display view");
	PreparationSucceeds = true;
	scratch.abort();
	CHECK(FileSize(campaign / "checkpoint-b.sav") == 0 &&
		scratch.activeSlot() == DedicatedCampaignSlot::A &&
		scratch.activeGeneration() == 2,
		"abort truncates only uncommitted staging and preserves published state");
	scratch.close();
}

void TestFailureClassificationAndFailStop()
{
	ResetBridge();
	const std::vector<std::uint8_t> abc{'a', 'b', 'c'};
	const CoopCampaignBootstrapDescriptor bootstrap = Bootstrap(0x50);
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"size/hash failure fixture prepares");
		ActiveProfile = scratch.profileDirectory();
		const CoopCampaignSyncMetadata metadata =
			Metadata(bootstrap, 1, abc.size(), AbcDigest);
		CHECK(scratch.begin(metadata) ==
				FullEngineCoopCampaignScratchBeginResult::Success &&
			scratch.writeExact(0, abc.data(), 1) ==
				FullEngineCoopCampaignScratchWriteResult::Success &&
			scratch.commitAndLoad(metadata) ==
				FullEngineCoopCampaignScratchCommitResult::HashMismatch,
			"commit rejects an incomplete exact-size stream before materialization");
		scratch.abort();
		CoopCampaignSyncMetadata badHash = metadata;
		badHash.transfer.transferId = 102;
		badHash.transfer.checkpointSha256 = HelloDigest;
		CHECK(scratch.begin(badHash) ==
				FullEngineCoopCampaignScratchBeginResult::Success &&
			scratch.writeExact(0, abc.data(), abc.size()) ==
				FullEngineCoopCampaignScratchWriteResult::Success &&
			scratch.commitAndLoad(badHash) ==
				FullEngineCoopCampaignScratchCommitResult::HashMismatch &&
			ValidatedSlots.empty() && PreparedSlots.empty(),
			"full-size bytes with the wrong SHA never reach JA2 validation or load");
		scratch.abort();
		CoopCampaignSyncMetadata oversized = metadata;
		oversized.transfer.transferId = 103;
		oversized.transfer.totalSize =
			DedicatedCampaignMaximumCheckpointBytes + 1;
		CHECK(scratch.begin(oversized) ==
			FullEngineCoopCampaignScratchBeginResult::CapacityReached,
			"begin enforces the 256 MiB bound before opening a staging file");
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"path replacement fixture prepares");
		const std::filesystem::path campaign = CampaignDirectory(root.path());
		const std::filesystem::path slot = campaign / "checkpoint-a.sav";
		const std::filesystem::path held = campaign / "held-away.sav";
		const CoopCampaignSyncMetadata metadata =
			Metadata(bootstrap, 1, abc.size(), AbcDigest);
		CHECK(scratch.begin(metadata) ==
			FullEngineCoopCampaignScratchBeginResult::Success,
			"path replacement transfer begins");
		std::error_code error;
		std::filesystem::rename(slot, held, error);
		CHECK(!error && WriteBytes(slot, {'x'}),
			"staging pathname is replaced while the original handle remains held");
		CHECK(scratch.writeExact(0, abc.data(), abc.size()) ==
				FullEngineCoopCampaignScratchWriteResult::StorageFailure &&
			ReadBytes(held).empty() && ReadBytes(slot) ==
				std::vector<std::uint8_t>{'x'},
			"identity rejection preserves both held bytes and hostile replacement");
		std::filesystem::remove(slot, error);
		error.clear();
		std::filesystem::rename(held, slot, error);
		CHECK(!error && scratch.writeExact(0, abc.data(), abc.size()) ==
			FullEngineCoopCampaignScratchWriteResult::Success,
			"restoring the exact held identity proves the rejected write kept its cursor");
		scratch.abort();
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"materialization failure fixture prepares");
		ActiveProfile = scratch.profileDirectory();
		const CoopCampaignSyncMetadata metadata =
			Metadata(bootstrap, 1, abc.size(), AbcDigest);
		CHECK(scratch.begin(metadata) ==
				FullEngineCoopCampaignScratchBeginResult::Success &&
			scratch.writeExact(0, abc.data(), abc.size()) ==
				FullEngineCoopCampaignScratchWriteResult::Success,
			"materialization failure receives authenticated bytes");
		const std::filesystem::path logical = ActiveProfile /
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::A);
		std::error_code error;
		std::filesystem::remove(logical, error);
		error.clear();
		std::filesystem::create_symlink(
			DedicatedCampaignLogicalScratch(DedicatedCampaignSlot::B),
			logical, error);
		if (!error)
		{
			CHECK(scratch.commitAndLoad(metadata) ==
					FullEngineCoopCampaignScratchCommitResult::StorageFailure &&
				ValidatedSlots.empty() && PreparedSlots.empty(),
				"unsafe VFS destination makes materialization fail before JA2");
		}
		scratch.abort();
	}
	{
		TemporaryStateRoot root;
		FullEngineCoopClientCampaignScratch scratch;
		CHECK(scratch.prepare(root.path(), bootstrap) ==
			FullEngineCoopClientCampaignScratchPrepareResult::Success,
			"validation/load failure fixture prepares");
		ActiveProfile = scratch.profileDirectory();
		const CoopCampaignSyncMetadata metadata =
			Metadata(bootstrap, 1, abc.size(), AbcDigest);
		ExpectedCheckpoint = abc;
		ValidationSucceeds = false;
		CHECK(scratch.begin(metadata) ==
				FullEngineCoopCampaignScratchBeginResult::Success &&
			scratch.writeExact(0, abc.data(), abc.size()) ==
				FullEngineCoopCampaignScratchWriteResult::Success &&
			scratch.commitAndLoad(metadata) ==
				FullEngineCoopCampaignScratchCommitResult::CompatibilityMismatch &&
			!scratch.failStopped() && PreparedSlots.empty() &&
			!scratch.hasActiveCheckpoint(),
			"strict validation failure is classified without loading or publication");
		scratch.abort();
		ValidationSucceeds = true;
		PreparationSucceeds = false;
		CoopCampaignSyncMetadata retry = metadata;
		retry.transfer.transferId = 102;
		CHECK(scratch.begin(retry) ==
				FullEngineCoopCampaignScratchBeginResult::Success &&
			scratch.writeExact(0, abc.data(), abc.size()) ==
				FullEngineCoopCampaignScratchWriteResult::Success &&
			scratch.commitAndLoad(retry) ==
				FullEngineCoopCampaignScratchCommitResult::CompatibilityMismatch &&
			!scratch.failStopped() && !scratch.hasActiveCheckpoint() && !scratch.activeView() &&
			AuthorityLoadCalls == 0,
			"projection preparation failure publishes nothing and never invokes native loading");
		scratch.abort();
	}
}
}

bool SaveDedicatedCampaignGame(DedicatedCampaignSlot) noexcept
{
	++SaveCalls;
	return false;
}

bool ValidateDedicatedCampaignGame(DedicatedCampaignSlot slot) noexcept
{
	ValidatedSlots.push_back(slot);
	return ValidationSucceeds && !ActiveProfile.empty() &&
		ReadBytes(ActiveProfile / DedicatedCampaignLogicalScratch(slot)) ==
			ExpectedCheckpoint;
}

bool LoadDedicatedCampaignGame(DedicatedCampaignSlot) noexcept
{
	++AuthorityLoadCalls;
	return false;
}

PassiveCampaignPreparationResult PreparePassiveDedicatedCampaignCheckpoint(
	DedicatedCampaignSlot slot, std::uint32_t minute, PassiveCampaignView& output) noexcept
{
	if (!ValidateDedicatedCampaignGame(slot)) return PassiveCampaignPreparationResult::InvalidCheckpoint;
	PreparedSlots.push_back(slot);
	if (!PreparationSucceeds) return PassiveCampaignPreparationResult::MissingView;
	PassiveCampaignView view;
	view.worldMinutes = minute;
	PassiveCampaignProfile profile;
	profile.id = 4; profile.nickname[0] = 'T';
	view.profiles.push_back(profile);
	output = std::move(view);
	return PassiveCampaignPreparationResult::Ready;
}

int main()
{
	TestPrepareLeaseRestartAndIdentity();
	TestLookingIntoTheFolderCostsNothing();
	TestRestartAllowlistRejectsWritableAliases();
	TestRestartResetsVfsOwnedDisposableProfile();
	TestDurableReconnectCredentialLifecycle();
	TestReconnectCredentialMalformedRecords();
	TestDurableRetirementMarkerLifecycle();
	TestUpgradedServerIsARestart();
	TestReleaseLabelInAdmissionFingerprint();
	TestReconnectCredentialAdversarialStorage();
	TestPlayerKeyOutlivesTheServerSession();
	TestRetiredMarkerAdversarialStorage();
	TestSequentialCommitAlternationAndAbort();
	TestFailureClassificationAndFailStop();
	if (Failures != 0)
	{
		std::printf("%d full-engine co-op client scratch test(s) failed\n",
			Failures);
		return 1;
	}
	std::puts("all full-engine co-op client scratch tests passed");
	return 0;
}
