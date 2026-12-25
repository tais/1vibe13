#ifndef JA2_DEDICATED_COOP_MERC_OWNER_SAVE_STATE_H
#define JA2_DEDICATED_COOP_MERC_OWNER_SAVE_STATE_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Optional native-domain extension of a dedicated co-op save: which player each
// merc belongs to, so everybody gets their own mercs back on another evening
// (plan item 7.3). Every client receives the save, so it names a player only by
// the public identity their key stands for, never by the key.
constexpr std::uint32_t DedicatedCoopMercOwnerSaveSection = 0x524e574fu; // "OWNR"
constexpr std::uint32_t DedicatedCoopMercOwnerSaveVersion = 1;
constexpr std::size_t DedicatedCoopMercOwnerSaveMaximumPlayers = 512;
constexpr std::size_t DedicatedCoopMercOwnerSaveMaximumMercs = 256;

using DedicatedCoopSavedPlayer = std::array<std::uint8_t, 16>;

struct DedicatedCoopSavedMercOwner
{
	// A profile outlives the process; a slot and its incarnation do not.
	std::uint16_t profile = 0;
	std::uint16_t player = 0;
};

struct DedicatedCoopMercOwnerSaveState
{
	// Everybody who had a merc of their own in this campaign, also who has none now.
	std::vector<DedicatedCoopSavedPlayer> players;
	std::vector<DedicatedCoopSavedMercOwner> mercs;
};

// Players in identity order, mercs in profile order, each once.
inline bool ValidDedicatedCoopMercOwnerSaveState(const DedicatedCoopMercOwnerSaveState& state) noexcept
{
	if (state.players.empty() || state.players.size() > DedicatedCoopMercOwnerSaveMaximumPlayers ||
		state.mercs.size() > DedicatedCoopMercOwnerSaveMaximumMercs || state.players.front() == DedicatedCoopSavedPlayer{})
		return false;
	for (std::size_t i = 1; i < state.players.size(); ++i)
		if (!(state.players[i - 1] < state.players[i])) return false;
	for (std::size_t i = 0; i < state.mercs.size(); ++i)
		if (state.mercs[i].player >= state.players.size() ||
			(i && state.mercs[i - 1].profile >= state.mercs[i].profile)) return false;
	return true;
}

inline bool EncodeDedicatedCoopMercOwnerSaveState(const DedicatedCoopMercOwnerSaveState& state,
	std::vector<std::uint8_t>& bytes)
{
	if (!ValidDedicatedCoopMercOwnerSaveState(state)) return false;
	bytes.clear();
	bytes.reserve(12 + state.players.size() * std::tuple_size<DedicatedCoopSavedPlayer>::value + state.mercs.size() * 4);
	const auto word = [&bytes](std::uint32_t value) {
		for (unsigned byte = 0; byte < 4; ++byte) bytes.push_back(static_cast<std::uint8_t>(value >> (byte * 8)));
	};
	word(DedicatedCoopMercOwnerSaveVersion);
	word(static_cast<std::uint32_t>(state.players.size()));
	word(static_cast<std::uint32_t>(state.mercs.size()));
	for (const auto& player : state.players) bytes.insert(bytes.end(), player.begin(), player.end());
	for (const auto& merc : state.mercs) word(merc.profile | static_cast<std::uint32_t>(merc.player) << 16);
	return true;
}

inline bool DecodeDedicatedCoopMercOwnerSaveState(const std::vector<std::uint8_t>& bytes,
	DedicatedCoopMercOwnerSaveState& output)
{
	constexpr std::size_t header = 12, playerBytes = std::tuple_size<DedicatedCoopSavedPlayer>::value;
	if (bytes.size() < header) return false;
	const auto word = [&bytes](std::size_t at) {
		return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8 |
			static_cast<std::uint32_t>(bytes[at + 2]) << 16 | static_cast<std::uint32_t>(bytes[at + 3]) << 24;
	};
	const std::size_t players = word(4), mercs = word(8);
	if (word(0) != DedicatedCoopMercOwnerSaveVersion || players > DedicatedCoopMercOwnerSaveMaximumPlayers ||
		mercs > DedicatedCoopMercOwnerSaveMaximumMercs || bytes.size() != header + players * playerBytes + mercs * 4)
		return false;
	DedicatedCoopMercOwnerSaveState state;
	state.players.resize(players);
	for (std::size_t i = 0; i < players; ++i)
		std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(header + i * playerBytes), playerBytes, state.players[i].begin());
	state.mercs.reserve(mercs);
	for (std::size_t i = 0; i < mercs; ++i)
	{
		const std::uint32_t row = word(header + players * playerBytes + i * 4);
		state.mercs.push_back({static_cast<std::uint16_t>(row), static_cast<std::uint16_t>(row >> 16)});
	}
	if (!ValidDedicatedCoopMercOwnerSaveState(state)) return false;
	output = std::move(state);
	return true;
}

#endif
