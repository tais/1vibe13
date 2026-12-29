#include "CoopCampaignHire.h"
#include <algorithm>
#include <cstdio>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
PeerIdentity Identity(unsigned n) { PeerIdentity value{}; value[0] = static_cast<std::uint8_t>(n); return value; }
CoopCampaignEconomy Economy()
{
	CoopCampaignEconomy value;
	value.sessionEpoch = 1; value.revision = 2; value.available = true; value.balance = 10000;
	value.mercenaryLimit = 32; value.mercenaryCount = value.rosterCount = 1;
	value.roster[0].actor = {0, 1}; value.roster[0].profile = 21; value.roster[0].x = 9; value.roster[0].y = 1;
	value.roster[0].group = {1, 1}; value.roster[0].contractEndMinutes = 3000;
	return value;
}
CoopCampaignAimQuotes Quotes()
{
	CoopCampaignAimQuotes value;
	value.sessionEpoch = 1; value.revision = 3; value.economyRevision = 2; value.available = true;
	value.arrivalMinutes = 1800; value.landingX = 9; value.landingY = 1; value.quoteCount = 2;
	auto& q = value.quotes[0]; q.profile = 0; q.status = CoopCampaignAimQuoteStatus::Available;
	q.gearAvailable = true; q.salary = {100, 600, 1100}; q.medicalDeposit = 300; q.gearCost = 50;
	q.total = {400, 450, 900, 950, 1400, 1450};
	value.quotes[1].profile = 254; value.quotes[1].status = CoopCampaignAimQuoteStatus::Unsupported;
	return value;
}
void EconomyCodec()
{
	auto source = Economy(); source.balance = INT32_MIN;
	CoopCampaignEconomyBytes bytes; std::size_t size = 0; CoopCampaignEconomy decoded;
	CHECK(EncodeCoopCampaignEconomy(source, bytes, size) && size == 72 && bytes[24] == 0 && bytes[27] == 128 &&
		bytes[40] == 0 && bytes[42] == 21 && bytes[44] == 1 && bytes[48] == 128 && bytes[64] == 1 &&
		DecodeCoopCampaignEconomy(bytes.data(), size, decoded) && SameCoopCampaignEconomy(source, decoded),
		"signed balance and actor slot zero have explicit portable representation");
	for (std::size_t length = 0; length <= size + 1; ++length)
		if (length != size) CHECK(!DecodeCoopCampaignEconomy(bytes.data(), length, decoded) && SameCoopCampaignEconomy(source, decoded),
			"truncated/extended economy snapshot is transactional");
	for (unsigned at : {0u,1u,2u,3u,4u,5u,6u,7u,34u,35u,36u,37u,38u,39u,53u,54u,55u,65u,66u,67u})
	{
		auto bad = bytes; bad[at] ^= 0xff;
		CHECK(!DecodeCoopCampaignEconomy(bad.data(), size, decoded) && SameCoopCampaignEconomy(source, decoded), "economy header/reserved corruption cannot replace roster");
	}
	for (unsigned fault = 0; fault < 11; ++fault)
	{
		auto bad = source;
		if (fault == 0) bad.rosterCount = 261;
		if (fault == 1) bad.roster[0].actor.incarnation = 0;
		if (fault == 2) bad.roster[0].profile = 256;
		if (fault == 3) bad.roster[0].x = 0;
		if (fault == 4) bad.roster[0].group.incarnation = 0;
		if (fault == 5) bad.roster[0].pendingHire = true;
		if (fault == 6) { bad.roster[0].betweenSectors = true; bad.roster[0].inSector = true; }
		if (fault == 7) bad.mercenaryCount = 2;
		if (fault == 8) { bad.available = false; bad.rosterCount = 0; }
		if (fault == 9) bad.mercenaryCount = 0;
		if (fault == 10) bad.roster[0].contractEndMinutes = UINT32_MAX;
		const auto saved = bytes; auto savedSize = size;
		CHECK(!EncodeCoopCampaignEconomy(bad, bytes, size) && bytes == saved && size == savedSize, "invalid native roster cannot replace encoded state");
	}
	source = Economy(); source.rosterCount = 260; source.mercenaryCount = source.mercenaryLimit = 254;
	for (std::size_t i = 0; i < source.rosterCount; ++i)
	{
		auto& actor = source.roster[i]; actor = source.roster[0]; actor.actor = {static_cast<std::uint16_t>(i), 2};
		actor.profile = i < 254 ? static_cast<std::uint16_t>(i) : 255; actor.vehicle = i >= 254;
	}
	source.roster[0].pendingHire = true; source.roster[0].arrivalMinutes = 2000; source.roster[0].group = {};
	CHECK(EncodeCoopCampaignEconomy(source, bytes, size) && size == MaximumCoopCampaignEconomyWireSize &&
		DecodeCoopCampaignEconomy(bytes.data(), size, decoded) && SameCoopCampaignEconomy(source, decoded),
		"maximum roster includes groupless IN_TRANSIT hires and six vehicles with reserved-byte profiles");
	CHECK(size < 65536, "complete economy remains below the authenticated transport limit");
	for (unsigned count : {261u,65535u})
	{
		auto bad = bytes; CampaignEconomyWire::Put(bad.data() + 28, count, 2);
		CHECK(!DecodeCoopCampaignEconomy(bad.data(), size, decoded) && SameCoopCampaignEconomy(source, decoded),
			"oversized wire roster count rejects before reading actors and preserves prior snapshot");
	}
	auto invalidCapacity = source; invalidCapacity.roster[253].vehicle = true; --invalidCapacity.mercenaryCount;
	CHECK(!ValidCoopCampaignEconomy(invalidCapacity), "a seventh vehicle cannot fit by reducing the mercenary count");
	invalidCapacity = source; invalidCapacity.roster[254].vehicle = false; ++invalidCapacity.mercenaryCount;
	CHECK(!ValidCoopCampaignEconomy(invalidCapacity), "a 255th mercenary cannot fit by reducing the vehicle count");
	source.roster[1].actor.slot = 0;
	CHECK(!ValidCoopCampaignEconomy(source), "duplicate actor slots are rejected even with differing incarnations");
	CHECK(!DecodeCoopCampaignEconomy(nullptr, size, decoded), "null economy input");
}
void QuotesCodec()
{
	auto source = Quotes(); CoopCampaignAimQuotesBytes bytes; CoopCampaignAimQuotes decoded; std::size_t size = 0;
	CHECK(EncodeCoopCampaignAimQuotes(source, bytes, size) && size == 152 && bytes[32] == 8 && bytes[33] == 7 &&
		bytes[56] == 100 && bytes[72] == 50 && bytes[76] == 144 && bytes[77] == 1 &&
		DecodeCoopCampaignAimQuotes(bytes.data(), size, decoded) && SameCoopCampaignAimQuotes(source, decoded), "quote components and totals use fixed little-endian signed words");
	for (std::size_t length = 0; length <= size + 1; ++length)
		if (length != size) CHECK(!DecodeCoopCampaignAimQuotes(bytes.data(), length, decoded) && SameCoopCampaignAimQuotes(source, decoded), "quote lengths are exact and transactional");
	for (unsigned at : {0u,1u,2u,3u,4u,5u,6u,7u,40u,41u,42u,43u,44u,45u,46u,47u,53u,54u,55u,105u,106u,107u})
	{
		auto bad = bytes; bad[at] ^= 0xff;
		CHECK(!DecodeCoopCampaignAimQuotes(bad.data(), size, decoded) && SameCoopCampaignAimQuotes(source, decoded), "malformed quote headers and padding cannot replace offers");
	}
	for (unsigned fault = 0; fault < 12; ++fault)
	{
		auto bad = source; auto& q = bad.quotes[0];
		if (fault == 0) q.total[5]++;
		if (fault == 1) q.salary[0] = -1;
		if (fault == 2) q.salary[2] = INT32_MAX;
		if (fault == 3) q.medicalDeposit = -1;
		if (fault == 4) q.gearCost = INT32_MAX;
		if (fault == 5) q.gearAvailable = false;
		if (fault == 6) q.willingnessReason = 4;
		if (fault == 7) q.profile = 255;
		if (fault == 8) bad.quotes[1].profile = q.profile;
		if (fault == 9) bad.quoteCount = 256;
		if (fault == 10) bad.economyRevision = 0;
		if (fault == 11) bad.available = false;
		auto saved = bytes; auto savedSize = size;
		CHECK(!EncodeCoopCampaignAimQuotes(bad, bytes, size) && bytes == saved && size == savedSize, "overflow, noncanonical or incoherent quote must not publish");
	}
	auto q = source.quotes[0]; q.gearCost = 0; q.total = {400,400,900,900,1400,1400};
	CHECK(ValidCoopCampaignAimQuote(q), "explicitly available free gear is a valid distinct choice");
	q.gearAvailable = false; q.total = {400,0,900,0,1400,0};
	CHECK(ValidCoopCampaignAimQuote(q), "unavailable gear has canonical zero unused totals");
	for (unsigned reason = 0; reason <= 7; ++reason)
	{
		q = {}; q.profile = 42; q.status = CoopCampaignAimQuoteStatus::Unwilling; q.willingnessReason = reason;
		CHECK(ValidCoopCampaignAimQuote(q) == (reason == 1 || reason >= 4), "unwilling row must carry actual refusal reason and no money payload");
	}
	q.gearAvailable = true; CHECK(!ValidCoopCampaignAimQuote(q), "unavailable row cannot retain a gear choice");
	source = Quotes(); source.quoteCount = 255;
	for (std::size_t i = 0; i < source.quoteCount; ++i) { source.quotes[i] = {}; source.quotes[i].profile = static_cast<std::uint16_t>(i); }
	CHECK(EncodeCoopCampaignAimQuotes(source, bytes, size) && size == MaximumCoopCampaignAimQuotesWireSize &&
		DecodeCoopCampaignAimQuotes(bytes.data(), size, decoded) && decoded.quoteCount == 255, "all native AIM profile IDs fit bounded deterministic rows");
	CHECK(size < 65536, "complete AIM quote set remains below the authenticated transport limit");
	for (unsigned count : {256u,65535u})
	{
		auto bad = bytes; CampaignEconomyWire::Put(bad.data() + 38, count, 2);
		CHECK(!DecodeCoopCampaignAimQuotes(bad.data(), size, decoded) && SameCoopCampaignAimQuotes(source, decoded),
			"oversized wire quote count rejects before reading offers and preserves prior snapshot");
	}
	CHECK(!DecodeCoopCampaignAimQuotes(nullptr, size, decoded), "null quote input");
}
void SnapshotRevisions()
{
	CoopCampaignEconomyLedger economy; CoopCampaignAimQuotesLedger quotes;
	CHECK(!economy.observe(Economy()) && !quotes.observe(Quotes()) && !economy.beginSession(0), "unstarted snapshot ledgers reject observations");
	CHECK(economy.beginSession(5) && quotes.beginSession(5) && !economy.beginSession(6), "ledger session is explicit and cannot be overwritten");
	CHECK(economy.observe(Economy()) && economy.value().revision == 1, "first economy observed at revision one");
	auto e = economy.value(); e.sessionEpoch = 999; e.revision = 999;
	CHECK(economy.observe(e) && economy.value().revision == 1 && economy.value().sessionEpoch == 5, "copied stamps cannot change session/content revision");
	auto q = Quotes(); q.economyRevision = 1;
	CHECK(quotes.observe(q) && quotes.value().revision == 1, "quotes bind to completed economy observation");
	e.roster[0].contractEndMinutes++;
	CHECK(economy.observe(e) && economy.value().revision == 2 && economy.value().balance == 10000, "roster-only mutation advances economic barrier without spending");
	q.economyRevision = 2;
	CHECK(quotes.observe(q) && quotes.value().revision == 2, "identical offers rebind and advance after roster mutation");
	q.quotes[0].willingnessReason = 2;
	CHECK(quotes.observe(q) && quotes.value().revision == 3, "buddy willingness change invalidates previous quote even when totals unchanged");
	q.quotes[0].gearCost = 0; q.quotes[0].total = {400,400,900,900,1400,1400};
	CHECK(quotes.observe(q) && quotes.value().revision == 4, "native gear quote update advances quote barrier");
	q.economyRevision = 1; const auto before = quotes.value();
	CHECK(!quotes.observe(q) && SameCoopCampaignAimQuotes(before, quotes.value()), "economic binding cannot regress");
	q = quotes.value(); q.available = false; q.quoteCount = 0; q.arrivalMinutes = 0; q.landingX = q.landingY = 0;
	CHECK(quotes.observe(q) && !quotes.value().available && quotes.value().quoteCount == 0 && quotes.value().revision == 5,
		"unavailable full replacement clears prior offers");
	CHECK(quotes.value().quotes[0].salary[0] == 0 && quotes.value().quotes[0].status == CoopCampaignAimQuoteStatus::Unavailable,
		"unused old quote array contents are cleared on unavailable replacement");
	e = economy.value(); e.available = false; e.balance = 0; e.mercenaryCount = e.mercenaryLimit = e.rosterCount = 0;
	CHECK(economy.observe(e) && !economy.value().available && economy.value().rosterCount == 0 && economy.value().balance == 0,
		"unavailable full replacement clears balance and roster");
	CHECK(!economy.value().roster[0].actor.valid() && !economy.value().roster[0].profile,
		"unused old roster array contents are cleared on unavailable replacement");
	economy.clear(); quotes.clear(); CHECK(economy.beginSession(6) && quotes.beginSession(6), "explicit new session resets ledgers");
}
void SnapshotRevisionExhaustion()
{
	CoopCampaignEconomyLedger economy; CoopCampaignAimQuotesLedger quotes;
	CHECK(economy.beginSession(1) && economy.observe(Economy()) && quotes.beginSession(1) && quotes.observe(Quotes()),
		"revision exhaustion fixture starts with valid observations");
	// Reach the otherwise impractical last revision without adding a shipping
	// revision-injection API. These objects are non-const test fixtures.
	const_cast<CoopCampaignEconomy&>(economy.value()).revision = UINT64_MAX;
	const_cast<CoopCampaignAimQuotes&>(quotes.value()).revision = UINT64_MAX;
	const auto oldEconomy = economy.value(); const auto oldQuotes = quotes.value();
	CHECK(economy.observe(oldEconomy) && quotes.observe(oldQuotes), "unchanged observations remain valid at the final revision");
	auto changedEconomy = oldEconomy; --changedEconomy.balance;
	CHECK(!economy.observe(changedEconomy) && SameCoopCampaignEconomy(oldEconomy,economy.value()),
		"economic revision cannot wrap or replace the last published balance");
	auto changedQuotes = oldQuotes; ++changedQuotes.arrivalMinutes;
	CHECK(!quotes.observe(changedQuotes) && SameCoopCampaignAimQuotes(oldQuotes,quotes.value()),
		"quote content cannot wrap or replace the last published offers");
	changedQuotes = oldQuotes; ++changedQuotes.economyRevision;
	CHECK(!quotes.observe(changedQuotes) && SameCoopCampaignAimQuotes(oldQuotes,quotes.value()),
		"quote economy rebinding cannot bypass exhausted quote revision");
}
// The terms of a laptop order and the offer they pick.
void HireTerms()
{
	CoopCampaignHireRequest terms;
	terms.sessionEpoch = 1; terms.economyRevision = 2; terms.quoteRevision = 3; terms.profile = 0;
	const auto quotes = Quotes();
	const CoopCampaignAimQuote* const offer = FindCoopCampaignAimQuote(quotes, 0);
	CHECK(offer == &quotes.quotes[0] && FindCoopCampaignAimQuote(quotes, 254) == &quotes.quotes[1] &&
		!FindCoopCampaignAimQuote(quotes, 5), "a merc's offer is found by the profile, and only when there is one");
	if (!offer) return;
	std::int32_t last = 0;
	for (const std::uint8_t days : {std::uint8_t{1}, std::uint8_t{7}, std::uint8_t{14}})
		for (const bool gear : {false, true})
		{
			terms.days = days; terms.buyGear = gear;
			const std::size_t choice = CoopCampaignHireChoiceIndex(days, gear);
			CHECK(ValidCoopCampaignHireRequest(terms) && choice < offer->total.size() && offer->total[choice] > last,
				"each of stock's six contracts has its own price");
			if (choice < offer->total.size()) last = offer->total[choice];
		}
	CHECK(CoopCampaignHireChoiceIndex(2, false) == 6, "an unknown contract never silently selects a price");
	terms.days = 2; CHECK(!ValidCoopCampaignHireRequest(terms), "nor is it a valid order");
	terms.days = 7; terms.profile = 255; CHECK(!ValidCoopCampaignHireRequest(terms), "nobody's profile cannot be hired");
	terms.profile = 254; CHECK(ValidCoopCampaignHireRequest(terms), "the last profile can");
	for (unsigned missing = 0; missing < 3; ++missing)
	{
		auto unbound = terms;
		(missing == 0 ? unbound.sessionEpoch : missing == 1 ? unbound.economyRevision : unbound.quoteRevision) = 0;
		CHECK(!ValidCoopCampaignHireRequest(unbound), "an order without the balance and the offers it was read against is no order");
	}
}
}
int main()
{
	EconomyCodec(); QuotesCodec(); SnapshotRevisions(); SnapshotRevisionExhaustion(); HireTerms();
	return failures ? 1 : 0;
}
