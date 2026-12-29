#ifndef JA2_DEDICATED_COOP_QUESTION_SAVE_STATE_H
#define JA2_DEDICATED_COOP_QUESTION_SAVE_STATE_H

#include <Multiplayer/CoopBook.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Optional native-domain extension of a dedicated co-op save: stock's questions on the
// strategic map that no player has answered yet. Single player cannot save while such a
// box is open; a co-op server saves by itself, and may stop before anybody answers.
constexpr std::uint32_t DedicatedCoopQuestionSaveSection = 0x4e545351u; // "QSTN"
constexpr std::uint16_t DedicatedCoopQuestionSaveVersion = 1;
constexpr std::size_t DedicatedCoopQuestionSaveMaximumLeaving = 64;
constexpr std::size_t DedicatedCoopQuestionSaveMaximumAsked = 8;
constexpr std::size_t DedicatedCoopQuestionSaveMaximumKinds = 32;
constexpr std::size_t DedicatedCoopQuestionSaveMaximumText = 1024;

// Where the gear of a merc who goes home is to go: still asked, or settled while a battle
// kept them. A profile outlives the process; a slot and its incarnation do not.
struct DedicatedCoopSavedLeavingMerc
{
	std::uint16_t profile = 0;
	bool rehire = false;
	std::uint8_t settled = 0; // 0 = not yet, else a DedicatedCoopLeavingGear and 1
};

struct DedicatedCoopSavedPrisonerPlace
{
	std::int16_t place = 0; // a prison's sector, below 0 on the spot
	std::wstring name;
};
struct DedicatedCoopSavedPrisoners
{
	std::uint8_t x = 0, y = 0;
	std::int16_t kept = -1;
	std::vector<std::uint16_t> prisoners; // of every kind
	std::wstring text;
	std::vector<DedicatedCoopSavedPrisonerPlace> places;
};

struct DedicatedCoopSavedTraining
{
	std::uint8_t x = 0, y = 0;
	std::vector<std::uint16_t> trainers; // profiles
};

struct DedicatedCoopQuestionSaveState
{
	std::vector<DedicatedCoopSavedLeavingMerc> leaving;
	std::vector<DedicatedCoopSavedPrisoners> prisoners;
	std::vector<DedicatedCoopSavedTraining> trainings;
	bool empty() const noexcept { return leaving.empty() && prisoners.empty() && trainings.empty(); }
};

inline bool ValidDedicatedCoopQuestionSaveState(const DedicatedCoopQuestionSaveState& state) noexcept
{
	const auto onMap = [](unsigned x, unsigned y) { return x >= 1 && x <= 16 && y >= 1 && y <= 16; };
	if (state.empty() || state.leaving.size() > DedicatedCoopQuestionSaveMaximumLeaving ||
		state.prisoners.size() + state.trainings.size() > DedicatedCoopQuestionSaveMaximumAsked) return false;
	for (const auto& row : state.leaving) if (row.settled > 3) return false;
	for (const auto& row : state.prisoners)
	{
		if (!onMap(row.x, row.y) || row.kept < -1 || row.kept > 255 || row.prisoners.empty() ||
			row.prisoners.size() > DedicatedCoopQuestionSaveMaximumKinds || row.text.empty() ||
			row.places.size() < 2 || row.places.size() > DedicatedCoopQuestionSaveMaximumAsked) return false;
		for (const std::uint16_t count : row.prisoners) if (count > 0x7fffu) return false;
		for (const auto& place : row.places) if (place.place > 255 || place.name.empty()) return false;
	}
	for (const auto& row : state.trainings)
		if (!onMap(row.x, row.y) || row.trainers.empty() || row.trainers.size() > 256) return false;
	return true;
}

inline bool EncodeDedicatedCoopQuestionSaveState(const DedicatedCoopQuestionSaveState& state, std::vector<std::uint8_t>& bytes)
{
	if (!ValidDedicatedCoopQuestionSaveState(state)) return false;
	CoopSession::CoopBookWriter write;
	write.u16(DedicatedCoopQuestionSaveVersion);
	write.u16(static_cast<std::uint16_t>(state.leaving.size()));
	for (const auto& row : state.leaving) { write.u16(row.profile); write.flag(row.rehire); write.u8(row.settled); }
	write.u16(static_cast<std::uint16_t>(state.prisoners.size()));
	for (const auto& row : state.prisoners)
	{
		write.u8(row.x); write.u8(row.y); write.i16(row.kept);
		write.u16(static_cast<std::uint16_t>(row.prisoners.size()));
		for (const std::uint16_t count : row.prisoners) write.u16(count);
		write.text(row.text.c_str(), DedicatedCoopQuestionSaveMaximumText);
		write.u16(static_cast<std::uint16_t>(row.places.size()));
		for (const auto& place : row.places)
		{
			write.i16(place.place);
			write.text(place.name.c_str(), DedicatedCoopQuestionSaveMaximumText);
		}
	}
	write.u16(static_cast<std::uint16_t>(state.trainings.size()));
	for (const auto& row : state.trainings)
	{
		write.u8(row.x); write.u8(row.y);
		write.u16(static_cast<std::uint16_t>(row.trainers.size()));
		for (const std::uint16_t profile : row.trainers) write.u16(profile);
	}
	bytes = write.bytes();
	return true;
}

inline bool DecodeDedicatedCoopQuestionSaveState(const std::vector<std::uint8_t>& bytes, DedicatedCoopQuestionSaveState& output)
{
	CoopSession::CoopBookReader read(bytes);
	if (read.u16() != DedicatedCoopQuestionSaveVersion) return false;
	DedicatedCoopQuestionSaveState state;
	state.leaving.resize(read.count(4));
	for (auto& row : state.leaving) { row.profile = read.u16(); row.rehire = read.flag(); row.settled = read.u8(); }
	state.prisoners.resize(read.count(10));
	for (auto& row : state.prisoners)
	{
		row.x = read.u8(); row.y = read.u8(); row.kept = read.i16();
		row.prisoners.resize(read.count(2));
		for (auto& count : row.prisoners) count = read.u16();
		row.text = read.text(DedicatedCoopQuestionSaveMaximumText);
		row.places.resize(read.count(4));
		for (auto& place : row.places)
		{
			place.place = read.i16();
			place.name = read.text(DedicatedCoopQuestionSaveMaximumText);
		}
	}
	state.trainings.resize(read.count(4));
	for (auto& row : state.trainings)
	{
		row.x = read.u8(); row.y = read.u8();
		row.trainers.resize(read.count(2));
		for (auto& profile : row.trainers) profile = read.u16();
	}
	if (!read.done() || !ValidDedicatedCoopQuestionSaveState(state)) return false;
	output = std::move(state);
	return true;
}

#endif
