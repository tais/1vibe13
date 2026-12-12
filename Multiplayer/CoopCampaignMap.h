#ifndef MULTIPLAYER_COOP_CAMPAIGN_MAP_H
#define MULTIPLAYER_COOP_CAMPAIGN_MAP_H

#include "CoopSessionProtocol.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// What stock's strategic map shows from the campaign beyond the squads (M1).
// M1b: the militia boxes stock's DrawTownMilitiaForcesOnMap draws per surface
// sector, and the two answers ToggleShowMilitiaMode asks when Militia turns on
// (DoesPlayerHaveAnyMilitia, IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN)).
// Values are stock's own results on the server; the client only draws them.
// Full replacement, fixed size: a later section grows both sides under the
// same-build rule (CoopSessionProtocol.h).
inline constexpr const char* CoopCampaignMapMessageName = "coop.campaign.map";
inline constexpr std::size_t CoopCampaignMapSectors = 256;     // stock's 16 x 16 surface sectors
inline constexpr std::size_t CoopCampaignMilitiaRanks = 3;     // GREEN_MILITIA, REGULAR_MILITIA, ELITE_MILITIA
inline constexpr std::size_t CoopCampaignMapHeaderSize = 32;
// The militia section: stock's two flags in a byte, three reserved bytes,
// then green, regular and elite per sector.
inline constexpr std::size_t CoopCampaignMapMilitiaWireSize = 4 + CoopCampaignMapSectors * CoopCampaignMilitiaRanks * 2;
inline constexpr std::size_t MaximumCoopCampaignMapWireSize = CoopCampaignMapHeaderSize + CoopCampaignMapMilitiaWireSize;
static_assert(MaximumCoopCampaignMapWireSize == 1572, "the M1b map record");

// Stock's SECTOR(x, y) for x and y in 1..16 (Campaign Types.h). Not stock's
// macro: with USE_AGGRESSIVE_ASSERTIONS it is no constant expression.
constexpr std::size_t CoopCampaignMapSector(std::uint8_t x, std::uint8_t y) noexcept
{
	return static_cast<std::size_t>(y - 1) * 16 + static_cast<std::size_t>(x - 1);
}

struct CoopCampaignMap
{
	std::uint64_t sessionEpoch = 0, revision = 0;
	// Unavailable is an explicit replacement: no section, nothing shown.
	bool available = false;
	bool anyMilitia = false;        // DoesPlayerHaveAnyMilitia()
	bool militiaTraining = false;   // IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN)
	// MilitiaInSectorOfRank by CoopCampaignMapSector, then rank.
	std::array<std::array<std::uint16_t, CoopCampaignMilitiaRanks>, CoopCampaignMapSectors> militia{};
};
using CoopCampaignMapBytes = std::array<std::uint8_t, MaximumCoopCampaignMapWireSize>;

// Any count is stock's own; nothing ties the flag to the counts, since stock's
// flag skips militia vehicle groups that its counts include.
inline bool ValidCoopCampaignMap(const CoopCampaignMap& value) noexcept
{
	if (!value.sessionEpoch || !value.revision) return false;
	if (value.available) return true;
	if (value.anyMilitia || value.militiaTraining) return false;
	for (const auto& sector : value.militia)
		for (const std::uint16_t count : sector)
			if (count) return false;
	return true;
}

// Everything but the epoch and the revision.
inline bool SameCoopCampaignMapContent(const CoopCampaignMap& a, const CoopCampaignMap& b) noexcept
{
	return a.available == b.available && a.anyMilitia == b.anyMilitia && a.militiaTraining == b.militiaTraining &&
		a.militia == b.militia;
}

inline bool SameCoopCampaignMap(const CoopCampaignMap& a, const CoopCampaignMap& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.revision == b.revision && SameCoopCampaignMapContent(a, b);
}

// 32 bytes unavailable, 1,572 available. No native pointers, padding or
// gameplay authority cross this channel.
inline bool EncodeCoopCampaignMap(const CoopCampaignMap& value, CoopCampaignMapBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopCampaignMap(value)) return false;
	CoopCampaignMapBytes bytes{};
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) bytes[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	bytes[0] = 'J'; bytes[1] = '2'; bytes[2] = 'M'; bytes[3] = 'P';
	put(4, CurrentProtocolVersion, 2); bytes[6] = 1; bytes[7] = value.available ? 1 : 0;
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8);
	std::size_t at = CoopCampaignMapHeaderSize;
	if (value.available)
	{
		bytes[at] = static_cast<std::uint8_t>((value.anyMilitia ? 1 : 0) | (value.militiaTraining ? 2 : 0));
		at += 4;
		for (const auto& sector : value.militia)
			for (const std::uint16_t count : sector)
			{
				put(at, count, 2);
				at += 2;
			}
	}
	output = bytes; size = at;
	return true;
}

// Transactional: the output changes only for a whole valid record.
inline bool DecodeCoopCampaignMap(const std::uint8_t* bytes, std::size_t size, CoopCampaignMap& output) noexcept
{
	if (!bytes || size < CoopCampaignMapHeaderSize || size > MaximumCoopCampaignMapWireSize ||
		bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'M' || bytes[3] != 'P' || bytes[6] != 1 || bytes[7] > 1)
		return false;
	for (std::size_t at = 24; at < CoopCampaignMapHeaderSize; ++at) if (bytes[at]) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	const bool available = bytes[7] != 0;
	if (size != (available ? MaximumCoopCampaignMapWireSize : CoopCampaignMapHeaderSize)) return false;
	CoopCampaignMap value;
	value.sessionEpoch = get(8, 8); value.revision = get(16, 8); value.available = available;
	if (available)
	{
		std::size_t at = CoopCampaignMapHeaderSize;
		if ((bytes[at] & ~3u) || bytes[at + 1] || bytes[at + 2] || bytes[at + 3]) return false;
		value.anyMilitia = (bytes[at] & 1) != 0; value.militiaTraining = (bytes[at] & 2) != 0;
		at += 4;
		for (auto& sector : value.militia)
			for (std::uint16_t& count : sector)
			{
				count = static_cast<std::uint16_t>(get(at, 2));
				at += 2;
			}
	}
	if (!ValidCoopCampaignMap(value)) return false;
	output = value;
	return true;
}

class CoopCampaignMapLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopCampaignMap& value() const noexcept { return value_; }
	// A captured map (any stamps) becomes the session's next revision when
	// its content changed.
	bool observe(CoopCampaignMap captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision ? value_.revision : 1;
		if (!ValidCoopCampaignMap(captured)) return false;
		if (value_.revision && !SameCoopCampaignMapContent(value_, captured))
		{
			if (captured.revision == UINT64_MAX) return false;
			++captured.revision;
		}
		value_ = captured; return true;
	}
private:
	CoopCampaignMap value_;
};
}
#endif
