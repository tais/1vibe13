#include "CoopBookServer.h"
#include "CoopCampaignSections.h"

#include <cstdio>
#include <memory>
#include <set>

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
using Bytes = std::vector<std::uint8_t>;

// Numbers that look like records: mostly zero, some values, no two blocks alike.
Bytes Records(std::size_t size, std::uint32_t seed)
{
	Bytes bytes(size, 0);
	for (std::size_t i = 0; i < size; ++i)
	{
		seed = seed * 1103515245u + 12345u;
		if ((seed >> 16) % 7 == 0) bytes[i] = static_cast<std::uint8_t>(seed >> 20);
		else if ((seed >> 16) % 7 == 1) i += (seed >> 20) % 300;
	}
	return bytes;
}

void Blocks()
{
	Bytes noise(CoopCampaignBlockBytes);
	std::uint32_t seed = 5;
	for (std::uint8_t& byte : noise) { seed = seed * 1103515245u + 12345u; byte = static_cast<std::uint8_t>((seed >> 16) | 1); }
	const std::vector<Bytes> samples{Bytes(1, 0), Bytes(1, 9), Bytes(CoopCampaignBlockBytes, 0), noise,
		Records(CoopCampaignBlockBytes, 1), Records(777, 2), Bytes{0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0}};
	for (const Bytes& sample : samples)
	{
		Bytes packed, back;
		PackCoopCampaignBlock(sample.data(), sample.size(), packed);
		CHECK(packed.size() <= sample.size() + 1 && packed.size() <= MaximumCoopBookPageBytes, "a packed block fits a page");
		CHECK(UnpackCoopCampaignBlock(packed, back) && back == sample, "a block comes back as it was");
		// Cut short it is refused or shorter, never more than it was.
		for (std::size_t cut = 0; cut < packed.size(); cut += 1 + packed.size() / 50)
		{
			Bytes broken(packed.begin(), packed.begin() + static_cast<std::ptrdiff_t>(cut));
			CHECK(!UnpackCoopCampaignBlock(broken, back) || back != sample, "half a block is not a block");
		}
	}
	Bytes packed;
	PackCoopCampaignBlock(samples[2].data(), samples[2].size(), packed);
	CHECK(packed.size() < 10, "zeros cost nothing");
	Bytes back;
	CHECK(!UnpackCoopCampaignBlock(Bytes{1, 0, 0, 0, 0}, back), "an empty step is refused");
	CHECK(!UnpackCoopCampaignBlock(Bytes{1, 0, 0, 255, 255}, back), "more than a block is refused");
	CHECK(!UnpackCoopCampaignBlock(Bytes{1, 9, 0, 1, 2}, back), "bytes that are not there are refused");
	CHECK(!UnpackCoopCampaignBlock(Bytes{7, 1}, back), "an unknown way of packing is refused");
}

void Index()
{
	CoopCampaignIndex index, back;
	index.sections[4] = {true, static_cast<std::uint32_t>(CoopCampaignBlockBytes + 1), {11, 12}};
	index.sections[7] = {true, 0, {}};
	CoopBookWriter page;
	WriteCoopCampaignIndex(index, page);
	CHECK(ReadCoopCampaignIndex(page.bytes(), back) && back.sections[4].blocks == index.sections[4].blocks &&
		back.sections[4].bytes == index.sections[4].bytes && back.sections[7].known && !back.sections[8].known,
		"the index comes back as it was");
	for (std::size_t cut = 0; cut < page.size(); ++cut)
		CHECK(!ReadCoopCampaignIndex(Bytes(page.bytes().begin(), page.bytes().begin() + static_cast<std::ptrdiff_t>(cut)), back),
			"a short index is refused");
	Bytes longer = page.bytes();
	longer.push_back(0);
	CHECK(!ReadCoopCampaignIndex(longer, back), "a long index is refused");
	index.sections[4].blocks.push_back(13);
	CoopBookWriter wrong;
	WriteCoopCampaignIndex(index, wrong);
	CHECK(!ReadCoopCampaignIndex(wrong.bytes(), back), "blocks and size must agree");
}

// One player on a line that never fails: the server's book, the client's store of pages
// and the sections it puts together from them.
struct Line
{
	CoopCampaignSectionSource source;
	CoopCampaignSectionSeat seat;
	CoopBookPublisher book;
	std::unique_ptr<CoopBookStore> pages = std::make_unique<CoopBookStore>();
	CoopCampaignSectionStore client;
	std::uint64_t connection = 1, now = 1000;
	std::set<unsigned> sent;
	bool tells = true, told = false;

	void frame()
	{
		now += 16;
		seat.publish(source, connection, now, book);
		TransportPeer transport;
		transport.value = connection;
		book.flush(transport, 9, [&](const std::uint8_t* bytes, std::size_t size) {
			CHECK(pages->receive(bytes, size, 9), "a page arrives");
			if (size > CoopBookPageHeaderSize) sent.insert(bytes[7]);
			return true;
		});
		(void)client.receive([&](std::uint8_t number) -> const Bytes* {
			const CoopBookPage* const page = pages->page(CoopBookChapter::Campaign, number);
			return page ? &page->bytes : nullptr;
		});
		// The client can only speak once the server's first pages came.
		if (tells && !told)
		{
			CoopBookWriter order;
			client.writeHave(order);
			CHECK(order.size() <= MaximumCoopBookOrderBytes, "the order fits");
			CHECK(seat.have(order.bytes()), "the order is read");
			told = true;
		}
	}
	void frames(int count) { while (count-- > 0) frame(); }
	bool same(CoopCampaignSection section) const
	{
		Bytes bytes;
		return client.section(section, bytes) && bytes == source.bytes(section);
	}
	void reconnect()
	{
		pages = std::make_unique<CoopBookStore>();
		++connection;
		told = false;
		sent.clear();
	}
};

void Stream()
{
	const auto held = std::make_unique<Line>();
	Line& line = *held;
	Bytes profiles = Records(CoopCampaignBlockBytes * 9 + 123, 77), mail = Records(500, 3);
	CHECK(line.source.put(CoopCampaignSection::Profiles, profiles) && line.source.put(CoopCampaignSection::Mail, mail) &&
		line.source.put(CoopCampaignSection::Finances, {}), "sections are taken");
	CHECK(!line.source.put(CoopCampaignSection::Options, Bytes(CoopCampaignBlockBytes + 1, 1)), "a section keeps to its pages");
	line.frames(40);
	CHECK(line.client.complete() && line.same(CoopCampaignSection::Profiles) && line.same(CoopCampaignSection::Mail) &&
		line.same(CoopCampaignSection::Finances), "a new client gets everything");
	CHECK(line.client.revision(CoopCampaignSection::Laptop) == 0, "what the server does not know is not there");

	// One number changes: one block and the index.
	const std::uint64_t before = line.client.revision(CoopCampaignSection::Mail);
	line.sent.clear();
	profiles[CoopCampaignBlockBytes * 4 + 9] ^= 0x55;
	CHECK(line.source.put(CoopCampaignSection::Profiles, profiles), "a change is taken");
	line.frames(3);
	CHECK(line.sent == std::set<unsigned>{28, CoopCampaignIndexPage}, "only the changed block is sent");
	CHECK(line.same(CoopCampaignSection::Profiles) && line.client.revision(CoopCampaignSection::Mail) == before,
		"only that section counts as changed");

	// Shorter and longer again.
	Bytes shorter(profiles.begin(), profiles.begin() + CoopCampaignBlockBytes * 2);
	CHECK(line.source.put(CoopCampaignSection::Profiles, shorter), "a section may shrink");
	line.frames(3);
	CHECK(line.same(CoopCampaignSection::Profiles), "a shorter section arrives");
	CHECK(line.source.put(CoopCampaignSection::Profiles, profiles), "a section may grow");
	line.frames(20);
	CHECK(line.same(CoopCampaignSection::Profiles), "a longer section arrives");

	// An order's answer comes before the pages it changed: the last page says when they are here.
	profiles[CoopCampaignBlockBytes + 3] ^= 0x0F;
	CHECK(line.source.put(CoopCampaignSection::Profiles, profiles), "an order changes a merc");
	line.seat.applied(7);
	CHECK(!line.client.has(7), "which is not here yet");
	line.frames(3);
	CHECK(line.client.has(7) && !line.client.has(8) && line.same(CoopCampaignSection::Profiles), "now it is");
	line.seat.applied(8);
	line.frames(3);
	CHECK(line.client.has(8), "also when the order changed nothing");
	line.client.disconnected();
	CHECK(!line.client.has(1) && line.client.complete(), "another server counts anew");

	// The connection breaks; meanwhile one mail comes.
	line.reconnect();
	mail.push_back(42);
	CHECK(line.source.put(CoopCampaignSection::Mail, mail), "mail comes");
	line.frames(3);
	CHECK(line.sent == std::set<unsigned>{104, CoopCampaignIndexPage}, "after a reconnect only what differs is sent");
	CHECK(line.client.has(8), "and what the last order changed is still known");
	CHECK(line.client.complete() && line.same(CoopCampaignSection::Mail) && line.same(CoopCampaignSection::Profiles),
		"after a reconnect everything is right");
	// What was held is sent once it changes.
	profiles[5] ^= 1;
	CHECK(line.source.put(CoopCampaignSection::Profiles, profiles), "a held block changes");
	line.frames(3);
	CHECK(line.same(CoopCampaignSection::Profiles), "a held block that changed is sent");

	// A client that never says anything gets everything after a while.
	line.reconnect();
	line.tells = false;
	line.client.clear();
	line.frames(10);
	CHECK(!line.client.complete() && line.sent.empty(), "the server waits for the client's word");
	line.now += CoopCampaignSectionSeat::PatienceMilliseconds;
	line.frames(40);
	CHECK(line.client.complete() && line.same(CoopCampaignSection::Profiles), "the server does not wait for ever");
}

// The whole way: the server's book writes an order's own chapter again before it runs the
// order, and the client's word must count all the same.
struct Sender
{
	CoopCampaignSectionSource source;
	CoopCampaignSectionSeat seat;
	std::uint64_t now = 1000;
};
Sender* sender = nullptr;
void WriteCampaign(const CoopBookView& view, CoopBookPublisher& book)
{
	sender->seat.publish(sender->source, view.connection, sender->now, book);
}
CoopBookAnswer TakeHave(const CoopBookView&, const CoopBookOrder& order)
{
	return MakeCoopBookAnswer(sender->seat.have(order.bytes) ? CoopBookOutcome::Applied : CoopBookOutcome::Invalid);
}

void ThroughTheBook()
{
	const auto held = std::make_unique<Sender>();
	sender = held.get();
	const auto server = std::make_unique<CoopBookServer>();
	auto client = std::make_unique<CoopBookStore>();
	CoopCampaignSectionStore store;
	const std::vector<CoopBookChapterRow> chapters{{CoopBookChapter::Campaign, 0, &WriteCampaign}};
	const std::vector<CoopBookOrderRow> orders{{CoopCampaignHaveOrder, &TakeHave}};
	CoopBookView view;
	view.player[0] = 1;
	TransportPeer transport;
	transport.value = 1;
	std::set<unsigned> sent;
	const auto frame = [&] {
		sender->now += 16;
		server->publish(view, transport, 9, sender->now, chapters, [&](const std::uint8_t* bytes, std::size_t size) {
			CHECK(client->receive(bytes, size, 9), "a page arrives");
			if (bytes[6] == static_cast<std::uint8_t>(CoopBookChapter::Campaign) && size > CoopBookPageHeaderSize) sent.insert(bytes[7]);
			return true;
		});
		(void)store.receive([&](std::uint8_t number) -> const Bytes* {
			const CoopBookPage* const page = client->page(CoopBookChapter::Campaign, number);
			return page ? &page->bytes : nullptr;
		});
	};
	const auto tell = [&] {
		CoopBookWriter have;
		store.writeHave(have);
		CoopBookOrder order;
		order.sessionEpoch = 9;
		order.kind = CoopCampaignHaveOrder;
		order.bytes = have.bytes();
		Bytes wire;
		CHECK(client->prepare(order) && EncodeCoopBookOrder(order, wire), "the client may speak");
		client->sent(order);
		CHECK(server->receive(view, wire.data(), wire.size(), 9, chapters, orders), "it is heard");
	};
	const Bytes profiles = Records(CoopCampaignBlockBytes * 5, 21);
	Bytes mail = Records(700, 22);
	CHECK(sender->source.put(CoopCampaignSection::Profiles, profiles) && sender->source.put(CoopCampaignSection::Mail, mail),
		"sections are taken");
	frame();
	CHECK(sent.empty(), "nothing before the client's word");
	tell();
	for (int i = 0; i < 20; ++i) frame();
	Bytes bytes;
	CHECK(store.complete() && store.section(CoopCampaignSection::Profiles, bytes) && bytes == profiles,
		"after it everything comes at once, not after the server's patience");

	// The connection breaks and comes back; one mail came meanwhile.
	client->disconnected();
	transport.value = 2;
	mail.push_back(7);
	CHECK(sender->source.put(CoopCampaignSection::Mail, mail), "mail comes");
	sent.clear();
	frame();
	tell();
	for (int i = 0; i < 20; ++i) frame();
	CHECK(sent == std::set<unsigned>{104, CoopCampaignIndexPage}, "only what the client does not have is sent");
	CHECK(store.complete() && store.section(CoopCampaignSection::Mail, bytes) && bytes == mail, "and it is all here");
	sender = nullptr;
}

// A client that claims a block it does not have finds out, and asks again.
void WrongClaim()
{
	const auto held = std::make_unique<Line>();
	Line& line = *held;
	const Bytes laptop = Records(CoopCampaignBlockBytes * 2, 8);
	CHECK(line.source.put(CoopCampaignSection::Laptop, laptop), "the laptop's records are taken");
	CoopBookWriter claim;
	for (std::size_t i = 0; i < 10; ++i)
		claim.u32(i == 8 ? CoopCampaignShortHash(line.source.index().sections[4].blocks[0]) : 0);
	line.seat.publish(line.source, line.connection, line.now, line.book);
	CHECK(line.seat.have(claim.bytes()), "the claim is read");
	line.told = true;
	line.frames(5);
	CHECK(line.client.incomplete() && !line.client.complete() && !line.client.revision(CoopCampaignSection::Laptop),
		"a missing block is noticed and nothing half is shown");
	line.told = false;
	line.frames(5);
	CHECK(line.client.complete() && line.same(CoopCampaignSection::Laptop), "asked again, the block comes");
	CHECK(!line.seat.have(Bytes(3, 0)) && !line.seat.have(Bytes(MaximumCoopCampaignBlocks * 4 + 4, 0)), "nonsense is refused");
}

// A page that does not belong to the index is not used.
void WrongPage()
{
	CoopCampaignSectionSource source;
	const Bytes mail = Records(900, 4);
	CHECK(source.put(CoopCampaignSection::Mail, mail), "mail is taken");
	CoopBookWriter index;
	WriteCoopCampaignIndex(source.index(), index);
	Bytes other;
	const Bytes wrong = Records(900, 5);
	PackCoopCampaignBlock(wrong.data(), wrong.size(), other);
	CoopCampaignSectionStore store;
	Bytes bytes;
	(void)store.receive([&](std::uint8_t number) { return number == CoopCampaignIndexPage ? &index.bytes() : &other; });
	CHECK(store.incomplete() && !store.section(CoopCampaignSection::Mail, bytes), "a wrong block is not taken");
	(void)store.receive([&](std::uint8_t number) { return number == CoopCampaignIndexPage ? &index.bytes() : source.packed(number); });
	CHECK(store.complete() && store.section(CoopCampaignSection::Mail, bytes) && bytes == mail, "the right one is");
}

// Through the server's book: the view tells the writer about a new connection.
std::uint64_t seenConnection = 0;
void WriteNothing(const CoopBookView& view, CoopBookPublisher&) { seenConnection = view.connection; }
void Connection()
{
	const auto server = std::make_unique<CoopBookServer>();
	const std::vector<CoopBookChapterRow> chapters{{CoopBookChapter::Campaign, 0, &WriteNothing}};
	CoopBookView view;
	view.player[0] = 1;
	TransportPeer transport;
	transport.value = 1234;
	const auto publish = [&] {
		server->publish(view, transport, 9, 100, chapters, [](const std::uint8_t*, std::size_t) { return true; });
		return seenConnection;
	};
	const std::uint64_t first = publish();
	CHECK(first && publish() == first, "a chapter knows the connection");
	transport.value = 77;
	const std::uint64_t second = publish();
	CHECK(second > first, "another one is another");
	// The listener started again and gave the next connection the number of the last.
	server->linesGone();
	CHECK(publish() > second, "also with the same number");
}
}

int main()
{
	Blocks();
	Index();
	Stream();
	ThroughTheBook();
	WrongClaim();
	WrongPage();
	Connection();
	if (!failures) std::puts("coop campaign sections: all right");
	return failures ? 1 : 0;
}
