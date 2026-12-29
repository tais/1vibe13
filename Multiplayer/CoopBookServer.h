#ifndef MULTIPLAYER_COOP_BOOK_SERVER_H
#define MULTIPLAYER_COOP_BOOK_SERVER_H

#include "CoopBook.h"
#include "CoopAdmission.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

// The server's side of the shared book (CoopBook.h): every player's pages, order
// numbers and answers. The tables of chapters and orders come from
// Ja2/DedicatedCoopBook.cpp, so this file knows no game.
namespace CoopSession
{
struct CoopBookOwner
{
	TacticalEntityId merc{};
	PeerIdentity player{};
};

// Who a page is written for or an order comes from, and what the campaign does now.
// Neither on the map nor in a sector is possible too: a sector loads, a landing is on
// its way. An order that needs one of them asks for it.
struct CoopBookView
{
	PeerIdentity player{};
	// Goes up with every new connection of this player; 0 while an order runs.
	std::uint64_t connection = 0;
	bool timeLeader = false;
	// The map: no sector is loaded.
	bool strategic = false;
	// A sector is loaded; `securedSector` is not zero once it is won.
	bool tactical = false;
	std::uint32_t securedSector = 0;
	std::uint64_t worldGeneration = 0;
	// The mercs this player controls in the loaded sector.
	std::vector<TacticalEntityId> mercs;
	// Whose mercs they are in the campaign, as far as that player is here. Whoever is not
	// in it obeys everybody.
	std::vector<CoopBookOwner> owners;
	// Only for an order: this player's pages, its own chapter written afresh.
	const CoopBookPublisher* book = nullptr;
	// The time leader's own pause stands (stock's Pause key).
	bool playerPaused = false;

	// Stock's map screen takes orders with and without a loaded sector.
	bool map() const noexcept { return strategic || tactical; }
	bool controls(const TacticalEntityId& merc) const noexcept
	{
		return std::find(mercs.begin(), mercs.end(), merc) != mercs.end();
	}
	const PeerIdentity* ownerOf(const TacticalEntityId& merc) const noexcept
	{
		const auto found = std::find_if(owners.begin(), owners.end(),
			[&](const CoopBookOwner& candidate) { return candidate.merc == merc; });
		return found == owners.end() ? nullptr : &found->player;
	}
	bool ownedByOther(const TacticalEntityId& merc) const noexcept
	{
		const PeerIdentity* const owner = ownerOf(merc);
		return owner && *owner != player;
	}
	// Whether the page still says what the player saw when they gave the order.
	bool sawLatest(const CoopBookOrder& order, CoopBookChapter chapter, std::uint8_t number = 0) const
	{
		return book && order.seen && book->revision(chapter, number) == order.seen;
	}
};

// Writes a chapter's pages as this player may see them now. A page left out keeps what
// it had: truncate() takes away what is no longer there.
struct CoopBookChapterRow
{
	CoopBookChapter chapter;
	// Not more often than this for one player; 0 = every frame.
	std::uint32_t everyMilliseconds;
	void (*write)(const CoopBookView& view, CoopBookPublisher& book);
};

// Carries out one order, checked again with the game's own rules, and answers it.
struct CoopBookOrderRow
{
	std::uint16_t kind;
	CoopBookAnswer (*run)(const CoopBookView& view, const CoopBookOrder& order);
};

inline CoopBookAnswer MakeCoopBookAnswer(CoopBookOutcome outcome, const wchar_t* text = nullptr, std::uint32_t detail = 0)
{
	CoopBookAnswer answer;
	answer.outcome = outcome;
	answer.detail = detail;
	if (text) answer.text = text;
	return answer;
}

class CoopBookServer
{
public:
	// The pages this player is owed, once a frame. `send(bytes, size)` says whether it
	// went out; what did not follows later.
	template <class Send>
	void publish(const CoopBookView& view, const TransportPeer& transport, std::uint64_t sessionEpoch,
		std::uint64_t nowMilliseconds, const std::vector<CoopBookChapterRow>& chapters, Send&& send)
	{
		Reader* const reader = readerFor(view.player);
		if (!reader) return;
		reader->written.resize(chapters.size(), 0);
		broken_.resize(chapters.size(), 0);
		if (reader->line != transport) { reader->line = transport; ++reader->connection; }
		CoopBookView now = view;
		now.connection = reader->connection;
		for (std::size_t i = 0; i < chapters.size(); ++i)
		{
			auto& last = reader->written[i];
			if (last && chapters[i].everyMilliseconds && nowMilliseconds - last < chapters[i].everyMilliseconds) continue;
			last = nowMilliseconds ? nowMilliseconds : 1;
			if (chapters[i].write) write(chapters[i], broken_[i], now, reader->book);
		}
		CoopBookWriter orders;
		reader->orders.write(orders);
		(void)reader->book.write(CoopBookChapter::Orders, 0, orders.bytes());
		reader->book.flush(transport, sessionEpoch, send);
	}

	// One order as it came in; `mayRun` false answers it with "not now". False when it is
	// not one of this session: a client of ours never sends that.
	bool receive(const CoopBookView& from, const std::uint8_t* bytes, std::size_t size, std::uint64_t sessionEpoch,
		const std::vector<CoopBookChapterRow>& chapters, const std::vector<CoopBookOrderRow>& orders, bool mayRun = true)
	{
		CoopBookOrder order;
		if (!DecodeCoopBookOrder(bytes, size, order) || order.sessionEpoch != sessionEpoch) return false;
		Reader* const reader = readerFor(from.player);
		if (!reader || !reader->orders.take(order)) return true;
		const auto row = std::find_if(orders.begin(), orders.end(),
			[&](const CoopBookOrderRow& candidate) { return candidate.kind == order.kind && candidate.run; });
		CoopBookView view = from;
		if (mayRun && row != orders.end())
		{
			// What the player saw is compared with how things stand now, not with the last
			// time the pages were written.
			broken_.resize(chapters.size(), 0);
			for (std::size_t i = 0; i < chapters.size(); ++i)
				if (chapters[i].chapter == CoopBookOrderChapter(order.kind) && chapters[i].write)
					write(chapters[i], broken_[i], view, reader->book);
			view.book = &reader->book;
		}
		CoopBookAnswer answer = row == orders.end() ? MakeCoopBookAnswer(CoopBookOutcome::Invalid) :
			mayRun ? row->run(view, order) : MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		if (answer.outcome == CoopBookOutcome::None || answer.outcome == CoopBookOutcome::Lost)
			answer.outcome = CoopBookOutcome::Invalid;
		reader->orders.answer(order, std::move(answer));
		// The answer must not reach the player before the pages it changed.
		std::fill(reader->written.begin(), reader->written.end(), std::uint64_t{0});
		return true;
	}

	// The listener starts again: every connection from here on is a new one.
	void linesGone() noexcept
	{
		for (Reader& reader : readers_) { reader.book.lineGone(); reader.line = {}; }
	}
	// This player left for good; the place is free for another.
	void forget(const PeerIdentity& player)
	{
		for (Reader& reader : readers_)
			if (reader.player == player) reader = {};
	}
	void clear() { readers_ = {}; broken_.clear(); }

private:
	struct Reader
	{
		PeerIdentity player{};
		CoopBookPublisher book;
		CoopBookOrderSeat orders;
		// Which connection this is, and how many there were with it: its own number may
		// come back.
		TransportPeer line{};
		std::uint64_t connection = 0;
		// When each chapter was written last.
		std::vector<std::uint64_t> written;
	};
	// A chapter that cannot be written keeps its old pages: looking on must not stop the
	// campaign. Said once per chapter.
	static void write(const CoopBookChapterRow& row, std::uint8_t& broken, const CoopBookView& view, CoopBookPublisher& book)
	{
		try { row.write(view, book); }
		catch (...)
		{
			if (!broken) std::fprintf(stderr, "[dedicated] chapter %u of the shared book could not be written\n",
				static_cast<unsigned>(row.chapter));
			broken = 1;
		}
	}
	// No more players than seats at a time; forget() frees the place of one who left.
	Reader* readerFor(const PeerIdentity& player)
	{
		const PeerIdentity nobody{};
		if (player == nobody) return nullptr;
		for (Reader& reader : readers_)
			if (reader.player == player) return &reader;
		for (Reader& reader : readers_)
			if (reader.player == nobody) { reader.player = player; return &reader; }
		return nullptr;
	}
	std::array<Reader, MaximumAuthorityPeers> readers_{};
	std::vector<std::uint8_t> broken_;
};
}

#endif
