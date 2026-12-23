#include "CoopConversation.h"
#include <cstdio>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

CoopConversation Open()
{
	CoopConversation value;
	value.sessionEpoch = 7; value.revision = 3; value.conversation = 2;
	value.npcProfile = 101; value.mercProfile = 239;
	value.npc = {40, 9}; value.merc = {1, 2};
	value.initiator[0] = 5; value.speaking = true;
	const char16_t text[] = u"Why are you here?";
	for (std::size_t i = 0; text[i]; ++i) value.quote[value.quoteLength++] = text[i];
	return value;
}

void Codec()
{
	const auto open = Open();
	CoopConversationBytes bytes{};
	CHECK(EncodeCoopConversation(open, bytes) && bytes[0] == 'J' && bytes[3] == 'V' && bytes[7] == 1 &&
		bytes[24] == 2 && bytes[28] == 101 && bytes[29] == 239 && bytes[30] == 17 && bytes[44] == 5 &&
		bytes[64] == 'W' && bytes[65] == 0, "fixed little-endian conversation layout");
	CoopConversation decoded;
	CHECK(DecodeCoopConversation(bytes.data(), bytes.size(), decoded) && SameCoopConversationContent(decoded, open) &&
		decoded.revision == 3 && decoded.sessionEpoch == 7, "conversation roundtrips exactly");
	for (std::size_t size : {std::size_t(0), CoopConversationWireSize - 1, CoopConversationWireSize + 1})
		CHECK(!DecodeCoopConversation(bytes.data(), size, decoded), "only the exact width decodes");
	for (std::size_t at : {std::size_t(3), std::size_t(6), std::size_t(60), std::size_t(61), std::size_t(64 + 2 * 17)})
	{
		auto bad = bytes; bad[at] ^= 0x5a;
		CHECK(!DecodeCoopConversation(bad.data(), bad.size(), decoded), "magic, kind, scene flag, reserved and quote tail are checked");
	}
	CoopConversation none; none.sessionEpoch = 7; none.revision = 1;
	CHECK(EncodeCoopConversation(none, bytes) && DecodeCoopConversation(bytes.data(), bytes.size(), decoded) &&
		!decoded.conversation, "no conversation encodes as an empty record");
	auto stray = none; stray.npcProfile = 101;
	CHECK(!EncodeCoopConversation(stray, bytes), "an empty record cannot carry participants");
	auto self = open; self.merc = self.npc;
	CHECK(!EncodeCoopConversation(self, bytes), "an NPC cannot talk to itself");
	auto scene = open; scene.npcSource = true;
	CHECK(EncodeCoopConversation(scene, bytes) && bytes[60] == 1 && DecodeCoopConversation(bytes.data(), bytes.size(), decoded) &&
		decoded.npcSource && !SameCoopConversationContent(decoded, open), "an NPC-to-NPC scene carries its flag at byte 60");
	bytes[60] = 2;
	CHECK(!DecodeCoopConversation(bytes.data(), bytes.size(), decoded), "the scene flag is a strict boolean");
	auto strayScene = none; strayScene.npcSource = true;
	CHECK(!EncodeCoopConversation(strayScene, bytes), "an empty record cannot be a scene");
	auto hole = open; hole.quote[3] = 0;
	CHECK(!EncodeCoopConversation(hole, bytes), "no embedded terminator inside the quote length");
}

// What somebody asks the squad: stock has closed the panel, so the same record
// carries the box's words and the asking person, and nothing of a panel.
void Question()
{
	CoopConversation asked;
	asked.sessionEpoch = 7; asked.revision = 4; asked.question = 9; asked.npcProfile = 60; asked.npc = {40, 9};
	const char16_t text[] = u"Escort John?";
	for (std::size_t i = 0; text[i]; ++i) asked.quote[asked.quoteLength++] = text[i];
	CoopConversationBytes bytes{};
	CoopConversation decoded;
	CHECK(EncodeCoopConversation(asked, bytes) && bytes[24] == 9 && bytes[61] == 1 &&
		DecodeCoopConversation(bytes.data(), bytes.size(), decoded) && SameCoopConversationContent(decoded, asked) &&
		decoded.question == 9 && !decoded.conversation, "a question roundtrips and opens no panel");
	auto bad = bytes; bad[61] = 0;
	CHECK(!DecodeCoopConversation(bad.data(), bad.size(), decoded), "a question's record is no panel");
	bad = bytes; bad[24] = 0;
	CHECK(!DecodeCoopConversation(bad.data(), bad.size(), decoded), "a question has an identity");
	bad = bytes; bad[61] = 2;
	CHECK(!DecodeCoopConversation(bad.data(), bad.size(), decoded), "the question flag is a strict boolean");
	const auto refused = [&](auto change) { auto value = asked; change(value); return !ValidCoopConversation(value); };
	CHECK(refused([](auto& v) { v.conversation = 2; }) && refused([](auto& v) { v.npcProfile = 0; }) &&
		refused([](auto& v) { v.npc = {}; }) && refused([](auto& v) { v.merc = {1, 2}; }) &&
		refused([](auto& v) { v.speaking = true; }) && refused([](auto& v) { v.quote = {}; v.quoteLength = 0; }) &&
		refused([](auto& v) { v.initiator[0] = 1; }),
		"it names who asks and what, and no panel, merc or initiator");
	CoopConversationLedger ledger;
	CHECK(ledger.beginSession(7) && ledger.observe(asked) && ledger.value().revision == 2 && ledger.observe(asked) &&
		ledger.value().revision == 2, "a question is one change");
	auto next = asked; next.question = 10;
	CHECK(ledger.observe(next) && ledger.value().revision == 3 && ledger.observe({}) && ledger.value().revision == 4,
		"the same words asked again are a new question, and its answer closes it");
	CoopConversationWatch watch;
	const CoopConversationWatch::Clock::time_point start{std::chrono::hours(1)};
	watch.observe(asked, start);
	CHECK(!watch.unanswered(asked, start + std::chrono::hours(1)), "it is no panel to close after a minute");
}

void Ledger()
{
	CoopConversationLedger ledger;
	CHECK(!ledger.observe({}), "no observation before a session");
	CHECK(ledger.beginSession(7) && !ledger.beginSession(8), "one session at a time");
	CHECK(ledger.observe({}) && ledger.value().revision == 1 && !ledger.value().conversation,
		"an empty observation keeps the first revision");
	auto open = Open(); open.sessionEpoch = 0; open.revision = 0;
	CHECK(ledger.observe(open) && ledger.value().revision == 2 && ledger.value().sessionEpoch == 7,
		"opening a conversation advances the revision and binds the session");
	CHECK(ledger.observe(open) && ledger.value().revision == 2, "unchanged content keeps the revision");
	open.speaking = false;
	CHECK(ledger.observe(open) && ledger.value().revision == 3, "speech ending is a change");
	CHECK(ledger.observe({}) && ledger.value().revision == 4 && !ledger.value().conversation, "closing is a change");
	auto invalid = Open(); invalid.npcProfile = 0;
	CHECK(!ledger.observe(invalid) && ledger.value().revision == 4, "invalid captures never replace the observation");
}

void WhoMayUseIt()
{
	using Use = CoopConversationUse;
	PeerIdentity opener{}, other{};
	opener[0] = 5; other[0] = 6;
	const PeerIdentity nobody{};
	CHECK(CoopConversationUseFor(opener, false, opener, true, false) == Use::Answer &&
		CoopConversationUseFor(opener, false, other, false, false) == Use::None &&
		CoopConversationUseFor(opener, false, other, true, false) == Use::None,
		"only the player who opened the panel answers it");
	CHECK(CoopConversationUseFor(opener, false, opener, false, false) == Use::Leave,
		"who opened it may still leave it when its merc is down or handed over");
	CHECK(CoopConversationUseFor(nobody, false, other, true, false) == Use::Answer &&
		CoopConversationUseFor(nobody, false, other, false, false) == Use::None,
		"with the initiator offline, or a panel the game opened, the merc's player answers");
	CHECK(CoopConversationUseFor(opener, false, other, false, true) == Use::Leave &&
		CoopConversationUseFor(opener, false, other, true, true) == Use::Leave &&
		CoopConversationUseFor(nobody, false, other, false, true) == Use::Leave &&
		CoopConversationUseFor(opener, false, opener, true, true) == Use::Answer,
		"a panel left unanswered may be closed, not answered, by the other player");
	CHECK(CoopConversationUseFor(nobody, true, other, false, false) == Use::Leave &&
		CoopConversationUseFor(opener, true, opener, true, true) == Use::Leave,
		"an NPC-to-NPC scene is only ever left");
}

void Watch()
{
	const CoopConversationWatch::Clock::time_point start{std::chrono::hours(1)};
	const auto after = [&](int seconds) { return start + std::chrono::seconds(seconds); };
	auto panel = Open();
	panel.speaking = false;
	CoopConversationWatch watch;
	CHECK(!watch.unanswered(panel, after(600)), "a panel not yet observed is not unanswered");
	watch.observe(panel, start);
	watch.observe(panel, after(59));
	CHECK(!watch.unanswered(panel, after(59)) && watch.unanswered(panel, after(60)),
		"sixty seconds without a change leave it unanswered");
	auto line = panel;
	line.speaking = true; line.revision = 4;
	watch.observe(line, after(70));
	CHECK(!watch.unanswered(line, after(600)), "a line still spoken is waited for");
	line.speaking = false; line.revision = 5;
	watch.observe(line, after(600));
	CHECK(!watch.unanswered(line, after(659)) && watch.unanswered(line, after(660)) && !watch.unanswered(panel, after(660)),
		"every answer and line starts the time again");
	auto session = line;
	session.sessionEpoch = 8;
	watch.observe(session, after(700));
	CHECK(!watch.unanswered(session, after(759)) && watch.unanswered(session, after(760)), "so does a new session");
	CoopConversation none;
	none.sessionEpoch = 8; none.revision = 6;
	watch.observe(none, after(800));
	CHECK(!watch.unanswered(none, after(900)), "no panel is never unanswered");
}
}

int main()
{
	Codec(); Question(); Ledger(); WhoMayUseIt(); Watch();
	if (!failures) std::puts("co-op conversation tests passed");
	return failures ? 1 : 0;
}
