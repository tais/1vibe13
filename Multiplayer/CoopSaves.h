#ifndef MULTIPLAYER_COOP_SAVES_H
#define MULTIPLAYER_COOP_SAVES_H

#include "CoopBook.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The campaign's saved games as the players see them (chapter Saves of the shared book).
// They lie with the server, in the places of stock's save screen: 0 the quick save, 1 to
// 5 what the server saves by itself, from 8 on the players' own. Page 0 is the list,
// page 1 whether somebody wants to go back to one of them.
namespace CoopSession
{
inline constexpr std::uint8_t CoopQuickSaveSlot = 0;
inline constexpr std::uint8_t CoopFirstAutoSaveSlot = 1;
inline constexpr std::uint8_t CoopLastAutoSaveSlot = 5;
inline constexpr std::uint8_t CoopFirstOwnSaveSlot = 8;
// The last place stock's save screen can show.
inline constexpr std::uint8_t CoopLastSaveSlot = 246;
// Stock's field for the name.
inline constexpr std::size_t MaximumCoopSaveNameUnits = 46;

// u8 slot, text name.
inline constexpr std::uint16_t CoopSaveOrder = CoopBookOrderKind(CoopBookChapter::Saves, 0);
// u8 slot, u64 stamp: go back to this game. The other players are asked first.
inline constexpr std::uint16_t CoopLoadOrder = CoopBookOrderKind(CoopBookChapter::Saves, 1);
// u64 question, flag yes.
inline constexpr std::uint16_t CoopLoadAnswerOrder = CoopBookOrderKind(CoopBookChapter::Saves, 2);

constexpr bool CoopSlotForPlayers(std::uint8_t slot) noexcept
{
	return slot == CoopQuickSaveSlot || (slot >= CoopFirstOwnSaveSlot && slot <= CoopLastSaveSlot);
}

struct CoopSavedGame
{
	std::uint8_t slot = 0;
	// Another one with every save, also in the same place: a player loads what they saw.
	std::uint64_t stamp = 0;
	std::wstring name;
	std::uint32_t day = 0;
	std::uint8_t hour = 0, minute = 0;
	std::int16_t sectorX = -1, sectorY = -1;
	std::int8_t sectorZ = -1;
	std::uint16_t mercs = 0;
	std::int32_t balance = 0;
	// In minutes since the beginning of 1970, UTC. 0: nobody knows.
	std::uint32_t savedAt = 0;
	// Whether this server can still open it: another version of the game wrote it if not.
	bool fits = true;
};

inline constexpr std::size_t CoopSavedGameSmallestRow = 33;

inline void WriteCoopSavedGame(const CoopSavedGame& game, CoopBookWriter& output)
{
	output.u8(game.slot);
	output.u64(game.stamp);
	output.text(game.name.c_str(), MaximumCoopSaveNameUnits);
	output.u32(game.day);
	output.u8(game.hour);
	output.u8(game.minute);
	output.i16(game.sectorX);
	output.i16(game.sectorY);
	output.i8(game.sectorZ);
	output.u16(game.mercs);
	output.i32(game.balance);
	output.u32(game.savedAt);
	output.flag(game.fits);
}

inline bool ReadCoopSavedGame(CoopBookReader& input, CoopSavedGame& output)
{
	CoopSavedGame game;
	game.slot = input.u8();
	game.stamp = input.u64();
	game.name = input.text(MaximumCoopSaveNameUnits);
	game.day = input.u32();
	game.hour = input.u8();
	game.minute = input.u8();
	game.sectorX = input.i16();
	game.sectorY = input.i16();
	game.sectorZ = input.i8();
	game.mercs = input.u16();
	game.balance = input.i32();
	game.savedAt = input.u32();
	game.fits = input.flag();
	if (!input.ok() || game.slot > CoopLastSaveSlot || !game.stamp || game.hour > 23 || game.minute > 59) return false;
	output = std::move(game);
	return true;
}

inline void WriteCoopSavedGames(const std::vector<CoopSavedGame>& games, CoopBookWriter& output)
{
	const std::size_t count = (std::min)(games.size(), std::size_t(CoopLastSaveSlot) + 1);
	output.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i) WriteCoopSavedGame(games[i], output);
}

inline bool ReadCoopSavedGames(const std::vector<std::uint8_t>& bytes, std::vector<CoopSavedGame>& output)
{
	CoopBookReader input(bytes);
	const std::size_t count = input.count(CoopSavedGameSmallestRow);
	if (count > std::size_t(CoopLastSaveSlot) + 1) return false;
	std::vector<CoopSavedGame> games(count);
	int last = -1;
	for (CoopSavedGame& game : games)
	{
		// One game to a place, in order.
		if (!ReadCoopSavedGame(input, game) || game.slot <= last) return false;
		last = game.slot;
	}
	if (!input.done()) return false;
	output = std::move(games);
	return true;
}

// What the campaign was begun with, as stock's list shows it while Ctrl is held.
struct CoopSaveCampaignChoices
{
	std::uint8_t difficulty = 0; // stock's levels, from 1; 0: nobody knows
	std::uint8_t bobbyRayQuality = 0, bobbyRayQuantity = 0;
	std::uint8_t style = 0;
	bool allGuns = false;
};

// Page 1. Without a question `question` is 0 and what follows it does not count.
struct CoopLoadQuestion
{
	CoopSaveCampaignChoices choices;
	// Stock's own rule (iron man) allows saving now.
	bool maySave = false;
	// It is decided: the server ends in a moment and is back with the older game. A client
	// that loses it now comes back by itself.
	bool loading = false;
	std::uint64_t question = 0;
	// The reader must answer; else they asked it themselves.
	bool answer = false;
	std::wstring from;
	CoopSavedGame game;
};

inline void WriteCoopLoadQuestion(const CoopLoadQuestion& question, CoopBookWriter& output)
{
	output.u8(question.choices.difficulty);
	output.u8(question.choices.bobbyRayQuality);
	output.u8(question.choices.bobbyRayQuantity);
	output.u8(question.choices.style);
	output.flag(question.choices.allGuns);
	output.flag(question.maySave);
	output.flag(question.loading);
	output.u64(question.question);
	if (!question.question) return;
	output.flag(question.answer);
	output.text(question.from.c_str(), 32);
	WriteCoopSavedGame(question.game, output);
}

inline bool ReadCoopLoadQuestion(const std::vector<std::uint8_t>& bytes, CoopLoadQuestion& output)
{
	CoopBookReader input(bytes);
	CoopLoadQuestion question;
	question.choices.difficulty = input.u8();
	question.choices.bobbyRayQuality = input.u8();
	question.choices.bobbyRayQuantity = input.u8();
	question.choices.style = input.u8();
	question.choices.allGuns = input.flag();
	question.maySave = input.flag();
	question.loading = input.flag();
	question.question = input.u64();
	if (question.question)
	{
		question.answer = input.flag();
		question.from = input.text(32);
		if (!ReadCoopSavedGame(input, question.game)) return false;
	}
	if (!input.done()) return false;
	output = std::move(question);
	return true;
}

// Server: loading an older game is a decision of everybody who plays at that moment.
class CoopLoadVote
{
public:
	static constexpr std::uint64_t AnswerTime = 120000;
	// A connection that breaks and comes back ends no question: at a save every one does.
	static constexpr std::uint64_t LeaveGrace = 12000;

	enum class State : std::uint8_t { Idle, Asking, Agreed };
	enum class End : std::uint8_t { None, Refused, NoAnswer, Left };

	State state() const noexcept { return state_; }
	std::uint64_t question() const noexcept { return state_ == State::Asking ? question_ : 0; }
	std::uint8_t slot() const noexcept { return slot_; }
	std::uint64_t stamp() const noexcept { return stamp_; }
	const PeerIdentity& proposer() const noexcept { return proposer_; }

	// False while another one is being decided.
	template <class Ready>
	bool propose(const PeerIdentity& player, std::uint8_t slot, std::uint64_t stamp, const Ready& ready,
		std::size_t count, std::uint64_t now)
	{
		if (state_ != State::Idle) return false;
		waiting_.clear();
		for (std::size_t i = 0; i < count; ++i)
			if (ready[i] != player) waiting_.push_back(ready[i]);
		proposer_ = player;
		slot_ = slot;
		stamp_ = stamp;
		asked_ = now;
		missing_ = false;
		++question_;
		state_ = waiting_.empty() ? State::Agreed : State::Asking;
		return true;
	}
	bool mustAnswer(const PeerIdentity& player) const
	{
		return state_ == State::Asking && std::find(waiting_.begin(), waiting_.end(), player) != waiting_.end();
	}
	// True when the answer counted. A no ends it; the last yes decides it.
	bool answer(const PeerIdentity& player, std::uint64_t question, bool yes, End& end)
	{
		end = End::None;
		if (question != question_ || !mustAnswer(player)) return false;
		if (!yes)
		{
			state_ = State::Idle;
			end = End::Refused;
			return true;
		}
		waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), player), waiting_.end());
		if (waiting_.empty()) state_ = State::Agreed;
		return true;
	}
	// Once a frame: nobody may agree for somebody who is not there.
	template <class Ready>
	End observe(const Ready& ready, std::size_t count, std::uint64_t now)
	{
		if (state_ != State::Asking) return End::None;
		const auto here = [&](const PeerIdentity& player) {
			return std::find(ready.begin(), ready.begin() + count, player) != ready.begin() + count;
		};
		if (now >= asked_ && now - asked_ >= AnswerTime)
		{
			state_ = State::Idle;
			return End::NoAnswer;
		}
		if (here(proposer_) && std::all_of(waiting_.begin(), waiting_.end(), here))
		{
			missing_ = false;
			return End::None;
		}
		if (!missing_) missingSince_ = now;
		missing_ = true;
		if (now < missingSince_ || now - missingSince_ < LeaveGrace) return End::None;
		state_ = State::Idle;
		return End::Left;
	}
	void clear() noexcept { state_ = State::Idle; }

private:
	State state_ = State::Idle;
	std::uint64_t question_ = 0;
	std::uint64_t stamp_ = 0, asked_ = 0, missingSince_ = 0;
	std::uint8_t slot_ = 0;
	bool missing_ = false;
	PeerIdentity proposer_{};
	std::vector<PeerIdentity> waiting_;
};
}

#endif
