#include "CoopSaveArchive.h"

#include <Multiplayer/CoopOptions.h>
#include <Multiplayer/CoopPlayers.h>
#include <Multiplayer/CoopSaves.h>
#include <Multiplayer/CoopSha256.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

using Ready = std::array<PeerIdentity, 4>;
PeerIdentity Peer(std::uint8_t number)
{
	PeerIdentity peer{};
	peer[0] = number;
	return peer;
}

// Every shorter page and every single changed byte is read without harm.
template <class Read>
void Hostile(const std::vector<std::uint8_t>& good, Read&& read)
{
	for (std::size_t size = 0; size < good.size(); ++size)
		CHECK(!read(std::vector<std::uint8_t>(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size))), "a cut page is refused");
	for (std::size_t at = 0; at < good.size(); ++at)
	{
		std::vector<std::uint8_t> bad = good;
		bad[at] = static_cast<std::uint8_t>(bad[at] ^ 0xFFu);
		(void)read(bad);
	}
	std::vector<std::uint8_t> longer = good;
	longer.push_back(0);
	CHECK(!read(longer), "a page with more behind it is refused");
}

CoopSavedGame Game(std::uint8_t slot, std::uint64_t stamp, const wchar_t* name)
{
	CoopSavedGame game;
	game.slot = slot;
	game.stamp = stamp;
	game.name = name;
	game.day = 3;
	game.hour = 14;
	game.minute = 5;
	game.sectorX = 9;
	game.sectorY = 1;
	game.sectorZ = 0;
	game.mercs = 4;
	game.balance = -1200;
	game.savedAt = 29000000;
	return game;
}

void TestSavedGames()
{
	const std::vector<CoopSavedGame> games{Game(0, 7, L""), Game(3, 2, L"The server's own"), Game(200, 9, L"Before Drassen")};
	CoopBookWriter page;
	WriteCoopSavedGames(games, page);
	std::vector<CoopSavedGame> back;
	CHECK(ReadCoopSavedGames(page.bytes(), back) && back.size() == 3, "the list comes back");
	CHECK(back.size() == 3 && back[2].name == L"Before Drassen" && back[2].slot == 200 && back[2].balance == -1200 &&
		back[2].stamp == 9 && back[2].hour == 14 && back[2].sectorY == 1 && back[2].mercs == 4 &&
		back[2].savedAt == 29000000 && back[2].fits, "with everything in it");
	Hostile(page.bytes(), [](const std::vector<std::uint8_t>& bytes) {
		std::vector<CoopSavedGame> read;
		return ReadCoopSavedGames(bytes, read);
	});
	CoopBookWriter twice;
	WriteCoopSavedGames({Game(3, 1, L"a"), Game(3, 2, L"b")}, twice);
	CHECK(!ReadCoopSavedGames(twice.bytes(), back) && back.size() == 3, "two games in one place are refused");

	std::vector<CoopSavedGame> all;
	for (unsigned slot = 0; slot <= CoopLastSaveSlot; ++slot)
		all.push_back(Game(static_cast<std::uint8_t>(slot), slot + 1, L"0123456789012345678901234567890123456789012345678901"));
	CoopBookWriter full;
	WriteCoopSavedGames(all, full);
	CHECK(full.size() <= MaximumCoopBookPageBytes, "every place full still fits on one page");
	CHECK(ReadCoopSavedGames(full.bytes(), back) && back.size() == all.size() &&
		back[0].name.size() == MaximumCoopSaveNameUnits, "with the names cut to stock's length");

	CHECK(CoopSlotForPlayers(CoopQuickSaveSlot) && CoopSlotForPlayers(CoopFirstOwnSaveSlot) && CoopSlotForPlayers(CoopLastSaveSlot) &&
		!CoopSlotForPlayers(CoopFirstAutoSaveSlot) && !CoopSlotForPlayers(7) && !CoopSlotForPlayers(247), "the server's own places are not the players'");
}

void TestQuestion()
{
	CoopLoadQuestion none;
	none.maySave = true;
	none.choices.difficulty = 3;
	none.choices.bobbyRayQuality = 4;
	none.choices.bobbyRayQuantity = 5;
	none.choices.style = 1;
	none.choices.allGuns = true;
	CoopBookWriter quiet;
	WriteCoopLoadQuestion(none, quiet);
	CoopLoadQuestion back;
	CHECK(ReadCoopLoadQuestion(quiet.bytes(), back) && back.maySave && !back.loading && !back.question, "nobody asks anything");
	CHECK(back.choices.difficulty == 3 && back.choices.bobbyRayQuality == 4 && back.choices.bobbyRayQuantity == 5 &&
		back.choices.style == 1 && back.choices.allGuns, "what the campaign was begun with comes along");
	none.loading = true;
	CoopBookWriter decided;
	WriteCoopLoadQuestion(none, decided);
	CHECK(ReadCoopLoadQuestion(decided.bytes(), back) && back.loading && !back.question, "it is decided: the server comes back");

	CoopLoadQuestion asked;
	asked.question = 4;
	asked.answer = true;
	asked.from = L"Anna";
	asked.game = Game(8, 12, L"Omerta");
	CoopBookWriter page;
	WriteCoopLoadQuestion(asked, page);
	CHECK(ReadCoopLoadQuestion(page.bytes(), back) && !back.maySave && back.question == 4 && back.answer && back.from == L"Anna" &&
		back.game.name == L"Omerta" && back.game.stamp == 12, "the question comes back");
	Hostile(page.bytes(), [](const std::vector<std::uint8_t>& bytes) {
		CoopLoadQuestion read;
		return ReadCoopLoadQuestion(bytes, read);
	});
}

void TestOptions()
{
	CoopSharedOptions options;
	options.set(CoopSharedOption::Zombies, true);
	options.set(CoopSharedOption::AlternativePaths, true);
	options.set(CoopSharedOption::Crows, true);
	options.set(CoopSharedOption::Crows, false);
	CoopBookWriter page;
	WriteCoopSharedOptions(options, page);
	CoopSharedOptions back;
	CHECK(ReadCoopSharedOptions(page.bytes(), back) && back.on(CoopSharedOption::Zombies) && back.on(CoopSharedOption::AlternativePaths) &&
		!back.on(CoopSharedOption::Crows) && back.bits == options.bits, "the shared options come back");
	Hostile(page.bytes(), [](const std::vector<std::uint8_t>& bytes) {
		CoopSharedOptions read;
		return ReadCoopSharedOptions(bytes, read);
	});
	CoopBookWriter unknown;
	unknown.u8(CoopSharedOptionCount);
	unknown.u32(1u << CoopSharedOptionCount);
	CHECK(!ReadCoopSharedOptions(unknown.bytes(), back) && back.bits == options.bits, "an option nobody knows is refused");

	CoopBookWriter order;
	order.u8(static_cast<std::uint8_t>(CoopSharedOption::QuietTraining));
	order.flag(true);
	CoopSharedOption wanted{};
	bool on = false;
	CHECK(ReadCoopSharedOptionOrder(order.bytes(), wanted, on) && wanted == CoopSharedOption::QuietTraining && on, "the order comes back");
	Hostile(order.bytes(), [](const std::vector<std::uint8_t>& bytes) {
		CoopSharedOption option{};
		bool value = false;
		return ReadCoopSharedOptionOrder(bytes, option, value);
	});
	CoopBookWriter beyond;
	beyond.u8(CoopSharedOptionCount);
	beyond.flag(true);
	CHECK(!ReadCoopSharedOptionOrder(beyond.bytes(), wanted, on), "an order for no option is refused");
}

void TestVote()
{
	using End = CoopLoadVote::End;
	using State = CoopLoadVote::State;
	const Ready both{Peer(1), Peer(2)};
	const Ready alone{Peer(1)};
	End end = End::None;

	CoopLoadVote vote;
	CHECK(vote.propose(Peer(1), 8, 5, alone, 1, 100) && vote.state() == State::Agreed, "a player on their own decides alone");
	vote.clear();

	CHECK(vote.propose(Peer(1), 8, 5, both, 2, 100) && vote.state() == State::Asking, "the other player is asked");
	CHECK(!vote.propose(Peer(2), 9, 6, both, 2, 100), "one question at a time");
	CHECK(vote.mustAnswer(Peer(2)) && !vote.mustAnswer(Peer(1)) && !vote.mustAnswer(Peer(3)), "only the other one answers");
	const std::uint64_t first = vote.question();
	CHECK(!vote.answer(Peer(1), first, true, end) && !vote.answer(Peer(2), first + 1, true, end) &&
		vote.state() == State::Asking, "nobody agrees with themselves or to another question");
	CHECK(vote.answer(Peer(2), first, true, end) && end == End::None && vote.state() == State::Agreed && vote.slot() == 8 &&
		vote.stamp() == 5, "both agree");
	vote.clear();

	CHECK(vote.propose(Peer(2), 1, 7, both, 2, 100) && vote.question() != first, "another question has another number");
	CHECK(vote.answer(Peer(1), vote.question(), false, end) && end == End::Refused && vote.state() == State::Idle && !vote.question(), "a no ends it");
	CHECK(vote.propose(Peer(1), 1, 7, both, 2, 100) && vote.observe(both, 2, 101) == End::None &&
		vote.observe(alone, 1, 102) == End::None && vote.observe(alone, 1, 101 + CoopLoadVote::LeaveGrace) == End::None &&
		vote.state() == State::Asking && vote.mustAnswer(Peer(2)), "a connection that blinks ends no question");
	CHECK(vote.observe(both, 2, 101 + CoopLoadVote::LeaveGrace) == End::None &&
		vote.observe(alone, 1, 102 + CoopLoadVote::LeaveGrace) == End::None &&
		vote.observe(alone, 1, 101 + 2 * CoopLoadVote::LeaveGrace) == End::None, "and the next one has as long");
	CHECK(vote.observe(alone, 1, 102 + 2 * CoopLoadVote::LeaveGrace) == End::Left && vote.state() == State::Idle, "nobody agrees for one who left");
	CHECK(vote.propose(Peer(1), 1, 7, both, 2, 100) && vote.observe(both, 2, 100 + CoopLoadVote::AnswerTime) == End::NoAnswer &&
		vote.state() == State::Idle, "an unanswered question ends by itself");
}

void TestPlayers()
{
	CHECK(CleanCoopLine(L"  Anna\t\n  B \x7f", 20) == L"Anna B", "a name is one clean line");
	CHECK(CleanCoopLine(L"abcdef", 3) == L"abc" && CleanCoopLine(L" \r\n", 5).empty(), "cut to its length");

	CoopPlayerNames names;
	const Ready both{Peer(1), Peer(2)};
	CHECK(names.observe(both, 2, 1000).empty(), "nobody is announced before their name is known");
	CHECK(names.setName(Peer(1), L"Anna") == L"Anna" && names.setName(Peer(2), L"Anna") == L"Anna (2)" &&
		names.setName(Peer(2), L"  ").empty(), "two players never share a name");
	CHECK(names.goesBy(Peer(2), L"Anna") && !names.goesBy(Peer(2), L"Bob") && !names.goesBy(Peer(3), L"Anna"), "what they asked for is known");
	const auto came = names.observe(both, 2, 1001);
	CHECK(came.size() == 2 && came[0].joined && came[0].name == L"Anna" && came[1].name == L"Anna (2)", "both are announced");
	CHECK(names.observe(both, 2, 1002).empty(), "once");
	const Ready one{Peer(1)};
	CHECK(names.observe(one, 1, 2000).empty() && names.observe(both, 2, 3000).empty(), "a short break is nobody's news");
	CHECK(names.observe(one, 1, 4000).empty(), "a longer one");
	const auto left = names.observe(one, 1, 4000 + CoopPlayerNames::LeaveGrace);
	CHECK(left.size() == 1 && !left[0].joined && left[0].name == L"Anna (2)", "is");
	const auto rows = names.rows(Peer(1), Peer(2));
	CHECK(rows.size() == 1 && rows[0].self && !rows[0].timeLeader && rows[0].named, "who is gone is not on the list");
	const Ready three{Peer(1), Peer(3)};
	(void)names.observe(three, 2, 20000);
	const auto unnamed = names.observe(three, 2, 20000 + CoopPlayerNames::NameGrace);
	CHECK(unnamed.size() == 1 && unnamed[0].joined && unnamed[0].name == L"Player 3", "somebody without a name gets one");

	std::vector<CoopPlayerRow> page = names.rows(Peer(3), Peer(1)), back;
	CoopBookWriter bytes;
	WriteCoopPlayers(page, bytes);
	CHECK(ReadCoopPlayers(bytes.bytes(), back) && back.size() == 2 && back[0].timeLeader && back[1].self && !back[1].named, "the page comes back");
	Hostile(bytes.bytes(), [](const std::vector<std::uint8_t>& read) {
		std::vector<CoopPlayerRow> rowsRead;
		return ReadCoopPlayers(read, rowsRead);
	});
	for (unsigned stranger = 0; stranger < 1000; ++stranger)
	{
		PeerIdentity peer{};
		peer[1] = static_cast<std::uint8_t>(stranger & 0xFFu);
		peer[2] = static_cast<std::uint8_t>(1u + (stranger >> 8));
		(void)names.nameOf(peer);
	}
	CHECK(names.nameOf(Peer(1)) == L"Anna", "strangers do not push a player out");
}

void TestChat()
{
	CoopChat chat;
	CHECK(chat.say(Peer(1), L"Anna", L"  ", 10) == CoopChat::Result::Empty && chat.lines().empty(), "nothing said");
	CHECK(chat.say(Peer(1), L"Anna", L"Go\nnorth", 10) == CoopChat::Result::Said && chat.lines().back().text == L"Go north", "one line");
	for (unsigned i = 1; i < CoopChat::MostLinesPerWindow; ++i) (void)chat.say(Peer(1), L"Anna", L"x", 11);
	CHECK(chat.say(Peer(1), L"Anna", L"x", 12) == CoopChat::Result::TooFast, "nobody floods the others");
	CHECK(chat.say(Peer(2), L"Bob", L"y", 12) == CoopChat::Result::Said, "who can still write");
	CHECK(chat.say(Peer(1), L"Anna", L"x", 12 + CoopChat::Window) == CoopChat::Result::Said, "and soon so can they");
	for (unsigned i = 0; i < 100; ++i) (void)chat.say(Peer(1), L"Anna", std::wstring(300, L'x'), 100000 + i * CoopChat::Window);
	CHECK(chat.lines().size() == MaximumCoopChatLines && chat.lines().back().text.size() == MaximumCoopChatUnits, "the last lines are kept");
	CoopBookWriter bytes;
	WriteCoopChat(chat.lines(), bytes);
	std::vector<CoopChatLine> back;
	CHECK(bytes.size() <= MaximumCoopBookPageBytes && ReadCoopChat(bytes.bytes(), back) && back.size() == MaximumCoopChatLines &&
		back.back().number == chat.lines().back().number && back.back().from == L"Anna", "the page comes back");

	CoopChat both;
	(void)both.say(Peer(1), L"Anna", L"one", 1);
	(void)both.say(Peer(2), L"Bob", L"two", 2);
	CoopBookWriter two;
	WriteCoopChat(both.lines(), two);
	Hostile(two.bytes(), [](const std::vector<std::uint8_t>& read) {
		std::vector<CoopChatLine> lines;
		return ReadCoopChat(read, lines);
	});
	CoopBookWriter backwards;
	WriteCoopChat({{2, L"a", L"b"}, {1, L"a", L"b"}}, backwards);
	CHECK(!ReadCoopChat(backwards.bytes(), back), "the numbers only go up");
}

CoopKeptGame Kept(std::uint8_t slot, const wchar_t* name, const std::vector<std::uint8_t>& save)
{
	CoopKeptGame game;
	game.shown = Game(slot, 1, name);
	game.identity.campaignId = "our-campaign";
	game.identity.runtimeFingerprint = {1, 2, 3};
	game.identity.contentManifestSha256.fill(9);
	game.identity.campaignSeed = 42;
	game.worldMinutes = 4000;
	game.size = save.size();
	CoopSha256 digest;
	digest.update(save.data(), save.size());
	game.sha256 = digest.finish();
	return game;
}

CoopSaveArchive::Read From(const std::vector<std::uint8_t>& save)
{
	return [&save](std::uint64_t offset, std::uint8_t* bytes, std::size_t size) {
		if (offset > save.size() || size > save.size() - offset) return false;
		std::copy(save.begin() + static_cast<std::ptrdiff_t>(offset), save.begin() + static_cast<std::ptrdiff_t>(offset + size), bytes);
		return true;
	};
}

void TestArchive()
{
	std::error_code error;
	const std::filesystem::path root = std::filesystem::temp_directory_path() / ("coop-saves-tests-" + std::to_string(
		static_cast<unsigned long long>(std::filesystem::file_time_type::clock::now().time_since_epoch().count())));
	std::filesystem::create_directories(root, error);
	const std::filesystem::path folder = root / "saves";
	std::vector<std::uint8_t> save(200000);
	for (std::size_t i = 0; i < save.size(); ++i) save[i] = static_cast<std::uint8_t>(i * 31u);

	CoopSaveArchive archive;
	CHECK(!archive.open("relative") && !archive.keep(Kept(8, L"x", save), From(save)), "no folder, no save");
	CHECK(archive.open(folder) && archive.games().empty(), "an empty folder is made");
	CHECK(archive.keep(Kept(8, L"First", save), From(save)) && archive.find(8) && archive.find(8)->shown.stamp == 1, "a game is kept");
	CHECK(std::filesystem::file_size(archive.file(8), error) == save.size(), "with all its bytes");
	const std::vector<std::uint8_t> other(5000, 7);
	CHECK(archive.keep(Kept(0, L"", other), From(other)) && archive.games().size() == 2 && archive.games()[0].shown.slot == 0, "in the order of the places");
	CHECK(archive.keep(Kept(8, L"Second", other), From(other)) && archive.games().size() == 2 && archive.find(8)->shown.stamp == 3 &&
		archive.find(8)->shown.name == L"Second", "a place can be written again");
	CoopKeptGame wrong = Kept(9, L"Broken", save);
	wrong.sha256[0] ^= 1u;
	CHECK(!archive.keep(wrong, From(save)) && !archive.find(9), "bytes that are not the save's are not kept");
	CHECK(!archive.keep(Kept(8, L"Short", save), From(other)) && archive.find(8) && archive.find(8)->shown.name == L"Second",
		"a save that cannot be read leaves the old one alone");

	CHECK(archive.nextAutoSlot() == 1, "the server's own saves start at the first place");
	for (std::uint8_t slot = 1; slot <= CoopLastAutoSaveSlot; ++slot) (void)archive.keep(Kept(slot, L"Auto", other), From(other));
	CHECK(archive.nextAutoSlot() == 1 && archive.nextAutoSlot(1) == 2, "then the oldest goes, unless it is needed");
	(void)archive.keep(Kept(1, L"Auto", other), From(other));
	CHECK(archive.nextAutoSlot() == 2, "round and round");

	const std::uint64_t last = archive.find(1)->shown.stamp;
	CoopSaveArchive again;
	CHECK(again.open(folder) && again.games().size() == archive.games().size() && again.find(8) &&
		again.find(8)->shown.name == L"Second" && SameCoopCampaign(again.find(8)->identity, Kept(8, L"", other).identity), "all is there after a restart");
	CHECK(again.keep(Kept(10, L"New", other), From(other)) && again.find(10)->shown.stamp == last + 1, "and no stamp is used twice");
	{
		std::ofstream cut(again.file(8), std::ios::binary | std::ios::trunc);
		cut << "x";
	}
	CHECK(again.open(folder) && !again.find(8) && again.find(10), "a save that was cut off is no game");

	CoopKeptGame shown = Kept(10, L"New", other);
	Hostile(EncodeCoopKeptGame(shown), [](const std::vector<std::uint8_t>& bytes) {
		CoopKeptGame read;
		return DecodeCoopKeptGame(bytes, read);
	});
	CoopKeptGame version = shown;
	version.identity.runtimeFingerprint.low = 4;
	CHECK(!SameCoopCampaign(shown.identity, version.identity), "another version of the game is another campaign");
	version.identity = shown.identity;
	version.identity.contentManifestSha256.fill(8);
	CHECK(SameCoopCampaign(shown.identity, version.identity), "changed game files are not");
	std::filesystem::remove_all(root, error);
}
}

int main()
{
	TestSavedGames();
	TestQuestion();
	TestOptions();
	TestVote();
	TestPlayers();
	TestChat();
	TestArchive();
	if (!failures) std::puts("coop_saves_tests passed");
	return failures ? 1 : 0;
}
