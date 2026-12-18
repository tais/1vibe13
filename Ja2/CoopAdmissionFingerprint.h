#ifndef JA2_COOP_ADMISSION_FINGERPRINT_H
#define JA2_COOP_ADMISSION_FINGERPRINT_H

#include <Engine/Core/RuntimeFingerprint.h>
#include <Multiplayer/CoopSessionProtocol.h>

#include <cstddef>
#include <cstdint>

// The fingerprint a co-op server and its clients compare at admission: the
// runtime's compatibility fingerprint with the release label folded in (the
// game's version string, which the release workflow stamps into
// GameVersion.cpp). Players with different releases therefore refuse each
// other, even when the runtime itself did not change. Builds without a stamp
// share the placeholder label and still meet. Campaign saves keep the plain
// runtime fingerprint, so a campaign resumes after an upgrade.
inline CoopSession::RuntimeCompatibilityFingerprint CoopAdmissionFingerprint(
	const RuntimeCompatibilityFingerprint& runtime, const char* releaseLabel,
	std::size_t labelCapacity) noexcept
{
	std::uint64_t label = 0xcbf29ce484222325ull; // FNV-1a, 64 bits
	for (std::size_t i = 0; releaseLabel != nullptr && i < labelCapacity &&
		releaseLabel[i] != '\0'; ++i)
	{
		label ^= static_cast<unsigned char>(releaseLabel[i]);
		label *= 0x100000001b3ull;
	}
	return CoopSession::RuntimeCompatibilityFingerprint{
		runtime.schema, runtime.high ^ label,
		runtime.low ^ ((label << 29) | (label >> 35))};
}

#endif
