#include "CoopCampaignKnowledge.h"
#include "CoopMapDetails.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
using Record = CoopCampaignKnowledge;
using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t Drassen = 60, Mine = 61, Sam = 80, TownsAt = 256 * 10, SinglesAt = TownsAt + 50 * 4;

// Off the stack: a record is some seven kilobytes.
std::unique_ptr<Record> Fixture()
{
	auto value = std::make_unique<Record>();
	value->available = true;
	auto& counted = value->sectors[Drassen];
	counted.visited = counted.airTheirs = counted.controlShown = counted.enemyControlled = true;
	counted.enemies = CoopCampaignEnemyKnowledge::Counted; counted.enemyCount = 0x0123; counted.enemyVehicles = 2;
	counted.enemyHeading = CoopCampaignHeadingWest; counted.militiaHeading = CoopCampaignHeadingNorth;
	counted.samCoverage = 5; counted.landform = 9; counted.militiaTraining = 100; counted.items = 0xFFFF;
	counted.highlight = CoopCampaignSectorHighlight::Red;
	auto& watched = value->sectors[0];
	watched.airOurs = watched.onceOurs = watched.enemyHelicopter = true;
	watched.enemies = CoopCampaignEnemyKnowledge::Nobody;
	value->sectors[255].enemies = CoopCampaignEnemyKnowledge::Somebody;
	value->sectors[255].enemyHeading = CoopCampaignHeadingAll;
	value->towns[2] = {true, true, true, true, 12, 50, 4};
	value->towns[49].known = true;
	value->landingX = 9; value->landingY = 1;
	value->helicopter = true; value->helicopterX = 13; value->helicopterY = 2; value->helicopterNextX = 13;
	value->helicopterNextY = 3; value->helicopterStep = 16; value->helicopterPassengers = 6;
	value->mineCount = 2; value->samCount = 1; value->refuelCount = 1; value->prisonCount = 1;
	value->mines[0] = {static_cast<std::uint8_t>(Mine), 1, 2, false, false, true, true, true, 4500, 9000, 12, 40};
	value->mines[1].sector = 200; value->mines[1].town = 7; value->mines[1].empty = true;
	value->sams[0] = {static_cast<std::uint8_t>(Sam), -1, 100};
	value->refuels[0] = {12, true};
	value->prisons[0].sector = 33;
	value->prisons[0].prisoners = {1, 0, 0x0203, 0, 0, 0, 0, 9};
	return value;
}

Bytes PageOf(const Record& value)
{
	CoopBookWriter page;
	CHECK(WriteCoopCampaignKnowledge(value, page), "a sound record is a page");
	return page.bytes();
}

void Page()
{
	const auto original = Fixture();
	const Bytes bytes = PageOf(*original);
	CHECK(bytes.size() == MinimumCoopCampaignKnowledgeWireSize + 2 * 16 + 3 + 2 + 17,
		"each list adds only the entries it has");
	const std::uint8_t* const drassen = bytes.data() + Drassen * 10;
	CHECK(drassen[0] == (1 | 4 | 8 | 16) && drassen[1] == (3 | 8 << 2 | 3 << 6) && drassen[2] == (1 | 5 << 4) && drassen[3] == 9 &&
		drassen[4] == 0x23 && drassen[5] == 0x01 && drassen[6] == 2 && drassen[7] == 100 && drassen[8] == 0xFF && drassen[9] == 0xFF,
		"a sector: its flags, enemies, headings and sites, land, counts, training and items");
	CHECK(bytes[TownsAt + 8] == 15 && bytes[TownsAt + 9] == 12 && bytes[TownsAt + 10] == 50 && bytes[TownsAt + 11] == 4,
		"a town: its flags, loyalty, control and size");
	CHECK(bytes[SinglesAt] == 9 && bytes[SinglesAt + 1] == 1 && bytes[SinglesAt + 2] == 2 &&
		bytes[SinglesAt + 3] == CoopCampaignMapSector(13, 2) && bytes[SinglesAt + 4] == CoopCampaignMapSector(13, 3) &&
		bytes[SinglesAt + 5] == 16 && bytes[SinglesAt + 6] == 6 && bytes[SinglesAt + 7] == 2 && bytes[SinglesAt + 10] == 1,
		"the landing zone, the helicopter and the lists' lengths");
	auto decoded = std::make_unique<Record>();
	CHECK(ReadCoopCampaignKnowledge(bytes, *decoded) && SameCoopCampaignKnowledge(*original, *decoded),
		"there and back, every field");
	const auto untouched = Fixture();
	untouched->landingX = 3;
	for (const std::size_t length : {std::size_t{0}, std::size_t{1}, TownsAt, SinglesAt + 10, bytes.size() - 1})
	{
		*decoded = *untouched;
		CHECK(!ReadCoopCampaignKnowledge(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length)), *decoded) &&
			SameCoopCampaignKnowledge(*decoded, *untouched), "a page cut short changes nothing");
	}
	Bytes longer = bytes;
	longer.push_back(0);
	*decoded = *untouched;
	CHECK(!ReadCoopCampaignKnowledge(longer, *decoded) && SameCoopCampaignKnowledge(*decoded, *untouched),
		"nor does one with something behind it");
	// Every single wrong bit is refused, or another record with one form only.
	Bytes changed = bytes;
	for (std::size_t at = 0; at < bytes.size(); ++at)
	{
		// The sectors are alike: the three that say something are enough.
		if (at < TownsAt && at / 10 != 0 && at / 10 != Drassen && at / 10 != 255) continue;
		for (unsigned bit = 0; bit < 8; ++bit)
		{
			changed[at] = static_cast<std::uint8_t>(bytes[at] ^ (1u << bit));
			*decoded = *untouched;
			if (ReadCoopCampaignKnowledge(changed, *decoded)) CHECK(PageOf(*decoded) == changed, "a page has one form");
			else CHECK(SameCoopCampaignKnowledge(*decoded, *untouched), "a refused page changes nothing");
		}
		changed[at] = bytes[at];
	}
	// Lengths beyond the lists never reach past them.
	for (const std::size_t at : {SinglesAt + 7, SinglesAt + 8, SinglesAt + 9, SinglesAt + 10})
	{
		Bytes hostile(MaximumCoopCampaignKnowledgeWireSize, 0);
		std::copy(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(SinglesAt + 7), hostile.begin());
		hostile[at] = 255;
		CHECK(!ReadCoopCampaignKnowledge(hostile, *decoded), "a list longer than the table is refused");
	}
}

void Limits()
{
	auto full = std::make_unique<Record>();
	full->available = true; full->landingX = full->landingY = 16;
	full->mineCount = CoopCampaignKnowledgeMines; full->samCount = CoopCampaignKnowledgeSamSites;
	full->refuelCount = CoopCampaignKnowledgeRefuelSites; full->prisonCount = CoopCampaignKnowledgePrisons;
	const Bytes bytes = PageOf(*full);
	auto decoded = std::make_unique<Record>();
	CHECK(bytes.size() == MaximumCoopCampaignKnowledgeWireSize && bytes.size() <= MaximumCoopBookPageBytes &&
		ReadCoopCampaignKnowledge(bytes, *decoded) && SameCoopCampaignKnowledge(*full, *decoded), "full lists fit on a page");
}

// What stock's map would not show a single player may not leave the server.
void Hidden()
{
	for (unsigned fault = 0; fault < 22; ++fault)
	{
		auto bad = Fixture();
		auto& unknown = bad->sectors[7];
		switch (fault)
		{
			case 0: unknown.enemyCount = 3; break;                       // a count nobody knows
			case 1: unknown.enemyHeading = CoopCampaignHeadingEast; break;
			case 2: unknown.enemyVehicles = 1; break;
			case 3: unknown.enemies = CoopCampaignEnemyKnowledge::Nobody; unknown.enemyCount = 1; break;
			case 4: unknown.enemies = CoopCampaignEnemyKnowledge::Nobody; unknown.enemyHeading = 1; break;
			case 5: unknown.enemies = CoopCampaignEnemyKnowledge::Somebody; unknown.enemyCount = 1; break;
			case 6: unknown.enemies = CoopCampaignEnemyKnowledge::Counted; break;   // counted, and nobody there
			case 7: unknown.enemyControlled = true; break;               // who holds it is not shown
			case 8: unknown.militiaTraining = 5; break;
			case 9: bad->sectors[Drassen].militiaTraining = 101; break;
			case 10: bad->sectors[Drassen].enemyVehicles = 200; bad->sectors[Drassen].enemyCount = 100; break;
			case 11: bad->towns[3].loyalty = 5; break;
			case 12: bad->towns[3].loyaltyTooLow = true; break;
			case 13: bad->towns[2].loyalty = 101; break;
			case 14: bad->landingX = 0; break;
			case 15: bad->landingY = 17; break;
			case 16: bad->helicopterStep = 17; break;
			case 17: bad->helicopter = false; break;                     // no helicopter, but a place for it
			case 18: bad->mines[0].workers = 41; break;
			case 19: bad->mines[2].income = 1; break;                    // an entry beyond the list
			case 20: bad->samCount = 51; break;
			case 21: bad->available = false; break;
		}
		CoopBookWriter page;
		CHECK(!ValidCoopCampaignKnowledge(*bad) && !WriteCoopCampaignKnowledge(*bad, page) && page.size() == 0,
			"a record with more than the map shows is no page");
	}
}

void Landing()
{
	CHECK(CoopBookOrderChapter(CoopCampaignLandingOrder) == CoopBookChapter::Country, "the order is of the country's chapter");
	CoopBookWriter order;
	CHECK(WriteCoopCampaignLandingMove({9, 1, 13, 16}, order) && order.bytes() == Bytes({9, 1, 13, 16}), "the zone seen, and the new one");
	CoopCampaignLandingMove move{1, 2, 3, 4};
	CHECK(ReadCoopCampaignLandingMove(order.bytes(), move) && move.seenX == 9 && move.seenY == 1 && move.x == 13 && move.y == 16,
		"there and back");
	for (const Bytes& bad : {Bytes{}, Bytes{9, 1, 13}, Bytes{9, 1, 13, 4, 0}, Bytes{0, 1, 13, 4}, Bytes{9, 17, 13, 4},
		Bytes{9, 1, 17, 4}, Bytes{9, 1, 13, 0}})
	{
		CoopCampaignLandingMove kept{1, 2, 3, 4};
		CHECK(!ReadCoopCampaignLandingMove(bad, kept) && kept.seenX == 1 && kept.y == 4, "a sector off the map is no order");
	}
	CoopBookWriter none;
	CHECK(!WriteCoopCampaignLandingMove({}, none) && none.size() == 0, "nor is an empty one");
}

bool SameDetails(const CoopMapDetails& left, const CoopMapDetails& right)
{
	CoopBookWriter one, other;
	return WriteCoopMapDetails(left, one) && WriteCoopMapDetails(right, other) && one.bytes() == other.bytes();
}

// Page 1: the day's money, the sectors below the ground and the maps in use.
void Details()
{
	CoopMapDetails details;
	details.dailyIncome = 12500; details.dailyExpenses = -3;
	details.otherMap[0] = details.otherMap[255] = true;
	details.below = {{1, 9, false, false, 14}, {1, 28, true, true, 0xFFFF}, {3, 9, false, true, 0}};
	CoopBookWriter page;
	CHECK(WriteCoopMapDetails(details, page) && page.size() == 8 + 32 + 2 + 3 * 5, "a page as long as it has lower sectors");
	const Bytes bytes = page.bytes();
	CoopMapDetails read;
	CHECK(ReadCoopMapDetails(bytes, read) && read.dailyIncome == 12500 && read.dailyExpenses == -3 && read.otherMap == details.otherMap &&
		read.below.size() == 3 && SameDetails(read, details), "there and back, every field");
	CHECK(read.at(1, 28) && read.at(1, 28)->otherMap && read.at(1, 28)->creatures && read.at(1, 28)->items == 0xFFFF && read.at(3, 9) &&
		!read.at(2, 9) && !read.at(1, 10), "a sector is found by its level and place, and none nobody has been in");
	for (std::size_t length = 0; length < bytes.size(); ++length)
	{
		CoopMapDetails kept;
		kept.dailyIncome = 7;
		CHECK(!ReadCoopMapDetails(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length)), kept) &&
			kept.dailyIncome == 7 && kept.below.empty(), "a page cut short changes nothing");
	}
	Bytes hostile = bytes;
	hostile.push_back(0);
	CHECK(!ReadCoopMapDetails(hostile, read), "nor does one with something behind it");
	// Every single wrong bit is refused, or another page with one form only.
	hostile = bytes;
	for (std::size_t at = 0; at < bytes.size(); ++at)
		for (unsigned bit = 0; bit < 8; ++bit)
		{
			hostile[at] = static_cast<std::uint8_t>(bytes[at] ^ (1u << bit));
			CoopMapDetails other;
			CoopBookWriter again;
			if (ReadCoopMapDetails(hostile, other)) CHECK(WriteCoopMapDetails(other, again) && again.bytes() == hostile, "a page has one form");
			hostile[at] = bytes[at];
		}
	for (const std::vector<CoopUndergroundSector>& bad : {std::vector<CoopUndergroundSector>{{0, 9}}, {{4, 9}}, {{1, 9}, {1, 9}},
		{{2, 9}, {1, 9}}, {{1, 9}, {1, 8}}})
	{
		details.below = bad;
		CoopBookWriter none;
		CHECK(!WriteCoopMapDetails(details, none) && none.size() == 0, "no such level, a sector told twice, or out of order");
	}
}
}
int main()
{
	Page(); Limits(); Hidden(); Landing(); Details();
	return failures ? 1 : 0;
}
