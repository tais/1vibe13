#include "DedicatedCoopSaves.h"

#include "DedicatedCoopPlayers.h"
#include "Font Control.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "LaptopSave.h"
#include "Merc Hiring.h"
#include "SaveLoadGame.h"
#include "message.h"

#include <Multiplayer/CoopPlayers.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <utility>

namespace
{
using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopLoadVote;

// The players read what happens before their connection goes.
constexpr std::uint64_t LoadNoticeTime = 2500;
constexpr wchar_t IronManRefusal[] = L"The game cannot be saved now (iron man).";

struct Wish
{
	std::uint8_t slot = 0;
	std::wstring name;
	std::uint64_t asked = 0;
};

struct State
{
	bool open = false;
	CoopSaveArchive archive;
	DedicatedCampaignIdentity identity;
	// What the players asked to save and is not saved yet, one for each place.
	std::vector<Wish> wishes;
	// They were told that it has to wait.
	bool told = false;
	CoopLoadVote vote;
	std::vector<CoopSession::PeerIdentity> ready;
	std::uint64_t now = 0;
	std::uint64_t agreed = 0;
};

State& Saves()
{
	static State state;
	return state;
}

void Tell(const std::wstring& line, UINT16 color = FONT_MCOLOR_LTYELLOW)
{
	// With the players' names and those they gave their saves.
	PrivateScreenMsg(color, MSG_INTERFACE, line.c_str());
}

std::wstring Called(const CoopSession::CoopSavedGame& game)
{
	return L"\"" + game.name + L"\"";
}

bool Keep(DedicatedCampaignCheckpointReader& checkpoint, std::uint8_t slot, const std::wstring& name)
{
	State& state = Saves();
	if (!state.open || !checkpoint.isOpen()) return false;
	CoopKeptGame game;
	game.shown.slot = slot;
	game.shown.name = name;
	// The save was made in this very frame: it is now that it shows.
	game.shown.day = GetWorldDay();
	game.shown.hour = static_cast<std::uint8_t>(GetWorldHour());
	game.shown.minute = static_cast<std::uint8_t>(GetWorldMinutes());
	GetBestPossibleSectorXYZValues(&game.shown.sectorX, &game.shown.sectorY, &game.shown.sectorZ);
	game.shown.mercs = NumberOfMercsOnPlayerTeam();
	game.shown.balance = LaptopSaveInfo.iCurrentBalance;
	const auto sinceEpoch = std::chrono::system_clock::now().time_since_epoch();
	const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(sinceEpoch).count();
	game.shown.savedAt = minutes > 0 ? static_cast<std::uint32_t>(minutes) : 0;
	game.identity = state.identity;
	game.worldMinutes = checkpoint.worldMinutes();
	game.size = checkpoint.size();
	game.sha256 = checkpoint.checkpointSha256();
	const bool kept = state.archive.keep(std::move(game), [&](std::uint64_t offset, std::uint8_t* bytes, std::size_t size) {
		return checkpoint.readExact(offset, bytes, size); });
	std::printf(kept ? "[dedicated] saved game kept in place %u\n" : "[dedicated] saved game not kept in place %u\n",
		static_cast<unsigned>(slot));
	std::fflush(stdout);
	return kept;
}

// Everybody agreed, or whoever plays plays alone.
void Agree(State& state)
{
	const CoopKeptGame* const game = state.archive.find(state.vote.slot());
	if (!game) return;
	state.agreed = state.now;
	Tell(L"The game " + Called(game->shown) + L" is being loaded. You will be back in it by yourselves in a moment.");
}
}

bool OpenDedicatedCoopSaves(const std::filesystem::path& campaignDirectory, const DedicatedCampaignIdentity& identity)
{
	State& state = Saves();
	state = {};
	state.identity = identity;
	state.open = state.archive.open(campaignDirectory / "saves");
	if (!state.open) std::fprintf(stderr, "[dedicated] the folder for the players' saved games cannot be used\n");
	return state.open;
}

bool DedicatedCoopSaveWaits(std::uint64_t nowMilliseconds)
{
	State& state = Saves();
	if (state.wishes.empty()) return false;
	// Allowed when they asked, but a fight may have begun or the hour have passed since.
	if (!CanGameBeSaved())
	{
		DropDedicatedCoopSaves(IronManRefusal);
		return false;
	}
	if (!state.told && nowMilliseconds - state.wishes.front().asked >= 1500)
	{
		state.told = true;
		Tell(L"The game is saved as soon as it can be: at a quiet moment, and in a battle at your own turn.");
	}
	return true;
}

void FinishDedicatedCoopSaves(DedicatedCampaignCheckpointReader* checkpoint)
{
	State& state = Saves();
	bool saved = checkpoint != nullptr;
	for (const Wish& wish : state.wishes) saved = checkpoint != nullptr && Keep(*checkpoint, wish.slot, wish.name) && saved;
	state.wishes.clear();
	state.told = false;
	if (saved) Tell(L"Game Saved.", FONT_MCOLOR_WHITE);
	else Tell(L"The server could not save the game (is its disk full?).", FONT_MCOLOR_LTRED);
}

void DropDedicatedCoopSaves(const wchar_t* why)
{
	Saves().wishes.clear();
	Saves().told = false;
	Tell(why, FONT_MCOLOR_LTRED);
}

void TellDedicatedCoopSavingHour()
{
	StopTimeCompression();
	Tell(L"Extreme iron man: the game can be saved now, until the clock goes on.", FONT_MCOLOR_WHITE);
}

bool KeepDedicatedCoopAutoSave(DedicatedCampaignCheckpointReader& checkpoint)
{
	State& state = Saves();
	const std::uint8_t spared = state.vote.state() == CoopLoadVote::State::Idle
		? CoopSession::CoopQuickSaveSlot : state.vote.slot();
	return Keep(checkpoint, state.archive.nextAutoSlot(spared), L"Auto Save");
}

void ObserveDedicatedCoopSaves(const std::vector<CoopSession::PeerIdentity>& ready, std::uint64_t nowMilliseconds)
{
	State& state = Saves();
	state.ready = ready;
	state.now = nowMilliseconds;
	switch (state.vote.observe(ready, ready.size(), nowMilliseconds))
	{
		case CoopLoadVote::End::NoAnswer: Tell(L"The question about the older game was not answered: you play on."); break;
		case CoopLoadVote::End::Left: Tell(L"The older game is not loaded: not everybody is here any more."); break;
		case CoopLoadVote::End::Refused:
		case CoopLoadVote::End::None: break;
	}
}

const CoopKeptGame* AgreedDedicatedCoopLoad(std::uint64_t nowMilliseconds)
{
	State& state = Saves();
	if (state.vote.state() != CoopLoadVote::State::Agreed || nowMilliseconds < state.agreed ||
		nowMilliseconds - state.agreed < LoadNoticeTime) return nullptr;
	const CoopKeptGame* const game = state.archive.find(state.vote.slot());
	if (!game || game->shown.stamp != state.vote.stamp())
	{
		CancelDedicatedCoopLoad(L"The older game is not there any more: you play on.");
		return nullptr;
	}
	return game;
}

std::filesystem::path DedicatedCoopSaveFile(const CoopKeptGame& game) { return Saves().archive.file(game.shown.slot); }

void CancelDedicatedCoopLoad(const wchar_t* why)
{
	Saves().vote.clear();
	Tell(why, FONT_MCOLOR_LTRED);
}

void WriteDedicatedCoopSaves(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	State& state = Saves();
	std::vector<CoopSession::CoopSavedGame> games;
	for (const CoopKeptGame& kept : state.archive.games())
	{
		games.push_back(kept.shown);
		games.back().fits = SameCoopCampaign(kept.identity, state.identity);
	}
	CoopSession::CoopBookWriter list;
	CoopSession::WriteCoopSavedGames(games, list);
	book.write(CoopSession::CoopBookChapter::Saves, 0, list.bytes());

	CoopSession::CoopLoadQuestion question;
	question.choices.difficulty = gGameOptions.ubDifficultyLevel;
	question.choices.bobbyRayQuality = gGameOptions.ubBobbyRayQuality;
	question.choices.bobbyRayQuantity = gGameOptions.ubBobbyRayQuantity;
	question.choices.style = gGameOptions.ubGameStyle;
	question.choices.allGuns = gGameOptions.fGunNut != FALSE;
	question.maySave = state.open && CanGameBeSaved() != FALSE;
	question.loading = state.vote.state() == CoopLoadVote::State::Agreed;
	if (const CoopKeptGame* const game = state.archive.find(state.vote.slot()); game && state.vote.question())
	{
		question.question = state.vote.question();
		question.answer = state.vote.mustAnswer(view.player);
		question.from = DedicatedCoopPlayerName(state.vote.proposer());
		question.game = game->shown;
	}
	CoopSession::CoopBookWriter asked;
	CoopSession::WriteCoopLoadQuestion(question, asked);
	book.write(CoopSession::CoopBookChapter::Saves, 1, asked.bytes());
}

CoopBookAnswer RunDedicatedCoopSave(const CoopSession::CoopBookView&, const CoopSession::CoopBookOrder& order)
{
	State& state = Saves();
	CoopSession::CoopBookReader input(order.bytes);
	const std::uint8_t slot = input.u8();
	std::wstring name = CoopSession::CleanCoopLine(input.text(CoopSession::MaximumCoopSaveNameUnits),
		CoopSession::MaximumCoopSaveNameUnits);
	if (!input.done()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!CoopSession::CoopSlotForPlayers(slot))
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Refused, L"The server keeps its own saves in that place. Choose another one.");
	if (!state.open) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Refused, L"The server has no room for saved games.");
	if (!CanGameBeSaved()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Refused, IronManRefusal);
	if (state.vote.state() != CoopLoadVote::State::Idle)
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow, L"First it must be decided whether an older game is loaded.");
	// Stock's own names for the quick save and for one without a name.
	if (slot == CoopSession::CoopQuickSaveSlot) name = L"QuickSave";
	else if (name.empty()) name = L"No description";
	// A later save in the same place takes over the one that still waits there.
	state.wishes.erase(std::remove_if(state.wishes.begin(), state.wishes.end(),
		[slot](const Wish& waiting) { return waiting.slot == slot; }), state.wishes.end());
	state.wishes.push_back({slot, std::move(name), state.now});
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer RunDedicatedCoopLoad(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	State& state = Saves();
	CoopSession::CoopBookReader input(order.bytes);
	const std::uint8_t slot = input.u8();
	const std::uint64_t stamp = input.u64();
	if (!input.done()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	const CoopKeptGame* const game = state.archive.find(slot);
	if (!game || game->shown.stamp != stamp)
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale, L"That saved game has changed: look at the list again.");
	if (!SameCoopCampaign(game->identity, state.identity))
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Refused, L"Another version of the game made that save.");
	if (!state.wishes.empty() && !state.told)
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow, L"The game is being saved: try again in a moment.");
	if (!state.vote.propose(view.player, slot, stamp, state.ready, state.ready.size(), state.now))
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow, L"Another saved game is being decided about.");
	if (state.vote.state() == CoopLoadVote::State::Agreed) Agree(state);
	else Tell(DedicatedCoopPlayerName(view.player) + L" wants to load the game " + Called(game->shown) + L".");
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer RunDedicatedCoopLoadAnswer(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	State& state = Saves();
	CoopSession::CoopBookReader input(order.bytes);
	const std::uint64_t question = input.u64();
	const bool yes = input.flag();
	if (!input.done()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopLoadVote::End end = CoopLoadVote::End::None;
	if (!state.vote.answer(view.player, question, yes, end))
		return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Stale, L"That question is over.");
	if (end == CoopLoadVote::End::Refused) Tell(DedicatedCoopPlayerName(view.player) + L" does not want to load the older game: you play on.");
	else if (state.vote.state() == CoopLoadVote::State::Agreed) Agree(state);
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
