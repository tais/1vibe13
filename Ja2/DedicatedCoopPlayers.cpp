#include "DedicatedCoopPlayers.h"

#include "Font Control.h"
#include "message.h"

#include <Multiplayer/CoopPlayers.h>

namespace
{
struct State
{
	CoopSession::CoopPlayerNames names;
	CoopSession::CoopChat chat;
	CoopSession::PeerIdentity timeLeader{};
	std::uint64_t now = 0;
};

State& Players()
{
	static State state;
	return state;
}
}

void ObserveDedicatedCoopPlayers(const std::vector<CoopSession::PeerIdentity>& ready,
	const CoopSession::PeerIdentity& timeLeader, std::uint64_t nowMilliseconds)
{
	State& state = Players();
	state.timeLeader = timeLeader;
	state.now = nowMilliseconds;
	for (const auto& note : state.names.observe(ready, ready.size(), nowMilliseconds))
	{
		const std::wstring line = note.name + (note.joined ? L" has joined the game." : L" has left the game.");
		PrivateScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, line.c_str());
	}
}

std::wstring DedicatedCoopPlayerName(const CoopSession::PeerIdentity& player)
{
	return Players().names.nameOf(player);
}

void WriteDedicatedCoopPlayers(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopBookWriter page;
	CoopSession::WriteCoopPlayers(Players().names.rows(view.player, Players().timeLeader), page);
	book.write(CoopSession::CoopBookChapter::Players, 0, page.bytes());
}

void WriteDedicatedCoopChat(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopBookWriter page;
	CoopSession::WriteCoopChat(Players().chat.lines(), page);
	book.write(CoopSession::CoopBookChapter::Chat, 0, page.bytes());
}

CoopSession::CoopBookAnswer RunDedicatedCoopPlayerName(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order)
{
	using CoopSession::CoopBookOutcome;
	CoopSession::CoopBookReader input(order.bytes);
	const std::wstring wanted = input.text(CoopSession::MaximumCoopPlayerNameUnits);
	if (!input.done()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	return CoopSession::MakeCoopBookAnswer(Players().names.setName(view.player, wanted).empty()
		? CoopBookOutcome::Invalid : CoopBookOutcome::Applied);
}

CoopSession::CoopBookAnswer RunDedicatedCoopChatSay(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order)
{
	using CoopSession::CoopBookOutcome;
	using Result = CoopSession::CoopChat::Result;
	CoopSession::CoopBookReader input(order.bytes);
	const std::wstring typed = input.text(CoopSession::MaximumCoopChatUnits);
	if (!input.done()) return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	State& state = Players();
	const std::wstring from = state.names.nameOf(view.player);
	switch (state.chat.say(view.player, from, typed, state.now))
	{
		case Result::Empty: return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		case Result::TooFast: return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::NotNow,
			L"You write too fast: that line was not sent.");
		case Result::Said: break;
	}
	// Stock's line of the old multiplayer: the name, then what they say.
	const std::wstring line = from + L": " + state.chat.lines().back().text;
	PrivateScreenMsg(FONT_MCOLOR_WHITE, MSG_INTERFACE, line.c_str());
	return CoopSession::MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
