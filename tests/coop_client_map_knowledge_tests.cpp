#include <Ja2/FullEngineCoopClientMapKnowledge.h>
#include <Ja2/FullEngineCoopClientMapLanding.h>
#include <Ja2/FullEngineCoopClientMapSectorLines.h>
#include <Multiplayer/CoopMapColours.h>
#include <Multiplayer/CoopUnderground.h>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
using Map = FullEngineCoopClientMapKnowledge;
using Colour = Map::Colour;
using Enemies = CoopCampaignEnemyKnowledge;

void Shades()
{
	CoopCampaignKnowledgeSector unseen, seen;
	seen.visited = true;
	CHECK(Map::shade(unseen, Colour::Normal) == Map::Unvisited && Map::shade(seen, Colour::Normal) == Map::None,
		"the plain map darkens what nobody has visited");
	seen.highlight = CoopCampaignSectorHighlight::Red; unseen.highlight = CoopCampaignSectorHighlight::Yellow;
	CHECK(Map::shade(seen, Colour::Normal) == Map::Red && Map::shade(unseen, Colour::Normal) == Map::Yellow,
		"an enemy target and a transport take the shading's place");
	CHECK(Map::shade(seen, Colour::Airspace) == Map::None, "nobody's airspace has no colour, and no highlight either");
	seen.airOurs = unseen.airOurs = true;
	CHECK(Map::shade(seen, Colour::Airspace) == Map::OursVisited && Map::shade(unseen, Colour::Airspace) == Map::Ours, "ours is green");
	seen.airTheirs = unseen.airTheirs = true;
	CHECK(Map::shade(seen, Colour::Airspace) == Map::ContestedVisited && Map::shade(unseen, Colour::Airspace) == Map::Contested,
		"contested is yellow");
	seen.airOurs = unseen.airOurs = false;
	CHECK(Map::shade(seen, Colour::Airspace) == Map::TheirsVisited && Map::shade(unseen, Colour::Airspace) == Map::Theirs, "theirs is red");
	seen.samCoverage = 9;
	CHECK(Map::shade(seen, Colour::AirspaceSams) == Map::Sams + 9 && Map::shade(unseen, Colour::AirspaceSams) == Map::Sams,
		"the second press shows the sites that cover a sector");
}

std::string Row(const CoopCampaignKnowledgeSector& sector, std::size_t used, bool tens)
{
	Map::Boxes boxes{};
	const std::size_t count = Map::enemies(sector, used, tens, boxes);
	std::string text;
	for (std::size_t i = 0; i < count; ++i)
		text += (text.empty() ? "" : " ") + std::to_string(boxes[i].place) + ":" + std::to_string(boxes[i].frame);
	return text;
}

void EnemyBoxes()
{
	CoopCampaignKnowledgeSector sector;
	CHECK(Row(sector, 0, true).empty(), "nothing is known, nothing is drawn");
	sector.enemies = Enemies::Somebody;
	CHECK(Row(sector, 0, true).empty(), "somebody is stock's question mark, not a box");
	sector.enemies = Enemies::Counted; sector.enemyCount = 3;
	CHECK(Row(sector, 0, true) == "0:6 1:6 2:6" && Row(sector, 4, true) == "4:6 5:6 6:6", "a red box for each, behind the team's");
	sector.enemyCount = 21;
	CHECK(Row(sector, 0, true) == "0:15 1:15 2:6", "a large box for ten");
	{
		Map::Boxes boxes{};
		CHECK(Map::enemies(sector, 0, false, boxes) == 21, "the small map has no large boxes");
		sector.enemyCount = 400;
		CHECK(Map::enemies(sector, 0, false, boxes) == Map::Places && Map::enemies(sector, 28, false, boxes) == 2 &&
			Map::enemies(sector, 30, true, boxes) == 0, "never more than the sector has room for");
	}
	sector.enemyCount = 4; sector.enemyVehicles = 2;
	const std::string tank = Row(sector, 0, true);
	CHECK(tank.rfind("0:11 4:6", 0) == 0, "a tank is four boxes wide, and the others stand beside it");
	CHECK(tank.find(" 6:") == std::string::npos && tank.find(" 7:") == std::string::npos, "and nobody stands on its second row");
}

void Arrows()
{
	Map::Arrows arrows{};
	CHECK(Map::arrows(0, false, arrows) == 0, "nobody moves");
	CHECK(Map::arrows(CoopCampaignHeadingEast | CoopCampaignHeadingWest, false, arrows) == 2 && arrows[0] == 1 && arrows[1] == 3,
		"an enemy group's arrows, in stock's order");
	CHECK(Map::arrows(CoopCampaignHeadingNorth, true, arrows) == 1 && arrows[0] == 4, "the militia's stand behind them");
}

struct Texts
{
	std::vector<std::wstring> words;
	std::vector<const wchar_t*> towns, land, town, mine, sector;
	FullEngineCoopClientMapSectorTexts texts;
	static std::wstring money(std::int32_t value) { return L"$" + std::to_wstring(value); }
	static std::vector<const wchar_t*> fill(std::vector<std::wstring>& words, wchar_t kind, std::size_t count)
	{
		std::vector<const wchar_t*> table;
		for (std::size_t i = 0; i < count; ++i)
		{
			words.push_back(kind + std::to_wstring(i));
			table.push_back(words.back().c_str());
		}
		return table;
	}
	Texts()
	{
		// The tables point into it: it may not move.
		words.reserve(256);
		towns = fill(words, L'T', 50); land = fill(words, L'l', 45); town = fill(words, L't', 23);
		mine = fill(words, L'm', 15); sector = fill(words, L's', 9);
		town[13] = L"%d/%d"; town[14] = L"%d officers";
		texts.towns = towns.data(); texts.townCount = towns.size(); texts.land = land.data(); texts.town = town.data();
		texts.mine = mine.data(); texts.sector = sector.data(); texts.noFacilities = L"none"; texts.noTraining = L"never";
		texts.inventory = L"Inventory"; texts.exit = L"Exit"; texts.money = &money;
	}
};

std::wstring Value(const FullEngineCoopClientMapSectorLines::Lines& lines, const std::wstring& label)
{
	for (const auto& line : lines) if (line.label == label) return line.value;
	return L"-";
}

void InformationBox()
{
	using Box = FullEngineCoopClientMapSectorLines;
	const Texts words;
	auto record = std::make_unique<CoopCampaignKnowledge>();
	auto militia = std::make_unique<CoopCampaignMap>();
	FullEngineCoopClientMapSectorPlace place;
	place.title = L"Wilderness"; place.name = L"A10";
	CHECK(Box::build(*record, nullptr, 9, false, place, words.texts).empty(), "nothing is known yet: no box");
	record->available = true; record->landingX = record->landingY = 1;
	auto lines = Box::build(*record, nullptr, 9, false, place, words.texts);
	CHECK(lines.size() == 5 && lines[0].label == L"Wilderness" && Value(lines, L"s1:") == L"A10" && Value(lines, L"s0:") == L"s3" &&
		Value(lines, L"s2:") == L"0", "open country nobody watches: its name, unknown enemies, no items");
	auto& here = record->sectors[9];
	here.enemies = Enemies::Somebody; here.items = 12;
	lines = Box::build(*record, nullptr, 9, false, place, words.texts);
	CHECK(Value(lines, L"s0:") == L"?" && Value(lines, L"s2:") == L"12", "somebody is there, nobody knows how many");
	here.enemies = Enemies::Counted; here.enemyCount = 7;
	CHECK(Value(Box::build(*record, nullptr, 9, false, place, words.texts), L"s0:") == L"7", "a counted enemy");

	// A town nobody has found says no more than its sector.
	place.town = 2; place.facilities = {L"Hospital", L"Bar"}; place.townMine = L"D13"; place.trainsMilitia = true;
	place.prisonCapacity = 100;
	lines = Box::build(*record, nullptr, 9, false, place, words.texts);
	CHECK(Value(lines, L"t0:") == L"-" && Value(lines, L"t8:") == L"-" && Value(lines, L"t5:") == L"-", "an unfound town keeps its secrets");
	record->towns[2] = {true, false, true, false, 35, 75, 4};
	here.controlShown = true; here.militiaTraining = 40;
	lines = Box::build(*record, nullptr, 9, false, place, words.texts);
	CHECK(Value(lines, L"t0:") == L"4" && Value(lines, L"t8:") == L"Hospital" && Value(lines, L"t2:") == L"75%" &&
		Value(lines, L"t5:") == L"35%" && Value(lines, L"t4:") == L"D13" && Value(lines, L"s4:") == L"s5" &&
		Value(lines, L"t11:") == L"s3" && Value(lines, L"t10:") == L"40%",
		"a town: size, facilities, control, loyalty, mine, who holds it, militia, training");
	militia->sessionEpoch = militia->revision = 1; militia->available = true; militia->militia[9] = {5, 3, 1};
	here.enemyControlled = true; place.trainsMilitia = false; place.facilities.clear();
	record->prisonCount = 1; record->prisons[0].sector = 9; record->prisons[0].prisoners = {2, 0, 3};
	lines = Box::build(*record, militia.get(), 9, false, place, words.texts);
	CHECK(Value(lines, L"t11:") == L"9 (5/3/1)" && Value(lines, L"s4:") == L"s6" && Value(lines, L"t10:") == L"never" &&
		Value(lines, L"t8:") == L"none" && Value(lines, L"t12:") == L"5/100" && lines[lines.size() - 7].value == L"2 officers",
		"the militia by rank, the enemy's hold, no training, no facilities, the prisoners");

	// With Mines on the same sector is its mine.
	record->mineCount = 1; record->mines[0].sector = 9; record->mines[0].town = 2;
	auto& mine = record->mines[0];
	mine.runningOut = mine.ours = mine.productive = true; mine.income = 2500; mine.potential = 10000;
	place.mineName = L"Drassen mine"; place.mineral = L"Silver";
	CHECK(Value(Box::build(*record, nullptr, 9, false, place, words.texts), L"m3:") == L"-", "the mine's box needs the Mines filter");
	lines = Box::build(*record, nullptr, 9, true, place, words.texts);
	CHECK(lines[0].label == L"Drassen mine" && Value(lines, L"m9:") == L"m7" && Value(lines, L"m3:") == L"$2500" &&
		Value(lines, L"m4:") == L"$10000" && Value(lines, L"m10:") == L"25%" && Value(lines, L"m12:") == L"75%" &&
		Value(lines, L"m13:") == L"35%" && Value(lines, L"m11:") == L"Silver",
		"a mine: how it is, income, what it could give, rate, control, loyalty, ore");
	mine = {}; mine.sector = 9; mine.town = 2; mine.empty = true;
	lines = Box::build(*record, nullptr, 9, true, place, words.texts);
	CHECK(Value(lines, L"m9:") == L"m5" && Value(lines, L"m3:") == L"-" && Value(lines, L"m11:") == L"-", "an empty mine says only that");
	record->samCount = 1; record->sams[0] = {9, 80, 0};
	lines = Box::build(*record, nullptr, 9, false, place, words.texts);
	CHECK(Value(lines, L"s7") == L"80 / 0", "a SAM site's condition");
	CHECK(Box::build(*record, nullptr, 256, false, place, words.texts).empty(), "no box off the map");

	lines = Box::below(2, 3, L"H3", words.texts);
	CHECK(lines.size() == 2 && lines[0].label == L"s1:" && lines[0].value == L"H3-2" && Value(lines, L"s2:") == L"3",
		"below the ground: the sector with its level, and the items");
	CHECK(Box::below(1, 0, L"H3", {}).empty(), "and nothing without stock's words");
	Box::addIntel(lines, {L"Find Joey", L"An enemy officer"}, words.texts);
	CHECK(lines.size() == 4 && lines[2].label == L"s8:" && lines[2].value == L"Find Joey" && lines[3].label.empty() &&
		lines[3].value == L"An enemy officer", "what the team was told stands under all of it, with one title");
	lines.clear();
	Box::addIntel(lines, {L"Find Joey"}, words.texts);
	CHECK(lines.empty(), "but makes no box of its own");
}

// Stock's weather, disease and Intel maps.
void OtherMaps()
{
	const auto bytes = [](const CoopMapColours& value) {
		CoopBookWriter page;
		WriteCoopMapColours(page, value);
		return page.bytes();
	};
	CoopMapColours value, read;
	CHECK(ReadCoopMapColours(bytes(value), read) && !read.weatherMap && !read.diseaseMap && read.intel.empty(), "a campaign without any");
	value.weatherMap = value.diseaseMap = true;
	value.weather[13] = 10; value.weather[255] = 35;
	value.disease = {{3, 6, 12, 123456}, {200, 1, 0, 9}};
	value.intel = {{8, 0, {12, 11}, L"Find Joey\nFind chopper pilot\n", L""}, {40, 19, {}, L"Bloodcats\n", L"04:00"}};
	CHECK(ReadCoopMapColours(bytes(value), read) && read.weather == value.weather && read.disease.size() == 2 &&
		read.disease[0].points == 123456 && read.disease[0].corpses == 12 && read.disease[1].sector == 200 && read.intel.size() == 2 &&
		read.intel[0].symbols == value.intel[0].symbols && read.intel[0].text == value.intel[0].text &&
		read.intel[1].shortText == L"04:00" && read.intel[1].colour == 19, "the page is the record");
	CHECK(FindCoopMapIntel(read, 40) == &read.intel[1] && !FindCoopMapIntel(read, 41), "by its sector");
	const auto refused = [&](const CoopMapColours& wrong) { CoopMapColours other; return !ReadCoopMapColours(bytes(wrong), other); };
	auto wrong = value;
	wrong.weather[0] = CoopMapColourEnd;
	CHECK(refused(wrong), "no colour stock does not have");
	wrong = value; wrong.intel[0].symbols[0] = CoopMapIntelSymbols + 1;
	CHECK(refused(wrong), "nor a mark");
	wrong = value; wrong.intel[1].sector = 8;
	CHECK(refused(wrong), "each sector once");
	auto cut = bytes(value);
	cut.pop_back();
	CHECK(!ReadCoopMapColours(cut, read), "a page cut short is no page");
	// Much to tell: the page keeps its size, and what is left out is whole rows.
	value.intel.clear();
	for (unsigned sector = 0; sector < 256; ++sector)
		value.intel.push_back({static_cast<std::uint8_t>(sector), 1, {1}, std::wstring(MaximumCoopMapIntelText + 50, L'x'), L"y"});
	CHECK(bytes(value).size() <= MaximumCoopMapColoursBytes + 2 && ReadCoopMapColours(bytes(value), read) && read.intel.size() > 20 &&
		read.intel.size() < 256 && read.intel.back().text.size() == MaximumCoopMapIntelText, "never longer than a page may be");
}

// The levels below the ground: only where the team has been, once each, in one order.
void BelowTheGround()
{
	const auto bytes = [](std::vector<CoopUndergroundSector> sectors) {
		CoopBookWriter page;
		WriteCoopUnderground(page, std::move(sectors));
		return page.bytes();
	};
	std::vector<CoopUndergroundSector> read(1);
	CHECK(ReadCoopUnderground(bytes({}), read) && read.empty(), "nobody has been anywhere yet");
	const auto page = bytes({{3, 7, 0, true}, {1, 200, 41, false}, {1, 9, 65535, false}, {1, 200, 2, false}});
	CHECK(ReadCoopUnderground(page, read) && read.size() == 3 && read[0].sector == 9 && read[0].items == 65535 &&
		read[1].sector == 200 && read[1].items == 41 && read[2].level == 3 && read[2].lair, "the page is the record, each place once");
	CHECK(FindCoopUnderground(read, 1, 200) == &read[1] && !FindCoopUnderground(read, 2, 200) && !FindCoopUnderground(read, 1, 8),
		"a place is known on its own level only");
	const auto kept = read;
	const auto refused = [&](std::vector<std::uint8_t> wrong) {
		return !ReadCoopUnderground(wrong, read) && read.size() == kept.size();
	};
	auto wrong = page;
	wrong.pop_back();
	CHECK(refused(wrong), "a page cut short is no page");
	wrong = page; wrong.push_back(0);
	CHECK(refused(wrong), "nor one with something behind it");
	wrong = page; wrong[2] = 0;
	CHECK(refused(wrong), "the surface is not on it");
	wrong[2] = 4;
	CHECK(refused(wrong), "nor a level stock does not have");
	wrong = page; wrong[3] = 201;
	CHECK(refused(wrong), "nor places out of order");
}

void LandingZone()
{
	using Landing = FullEngineCoopClientMapLanding;
	using Note = Landing::Note;
	using Sector = Landing::Sector;
	auto record = std::make_unique<CoopCampaignKnowledge>();
	record->available = true; record->sessionEpoch = 5; record->landingX = 9; record->landingY = 1;
	const Sector zone{9, 1}, drassen{13, 2}, enemies{13, 4};
	record->sectors[CoopCampaignMapSector(13, 4)].airTheirs = true;
	Landing landing;
	CHECK(landing.observe(record.get()).note == Note::None, "the first look says nothing");
	CHECK(!landing.click(record.get(), zone, false, true).taken && !landing.choosing(), "only the airspace map moves it");
	CHECK(!landing.click(record.get(), drassen, true, true).taken && !landing.choosing(), "a click elsewhere is a click on the map");
	CHECK(!landing.click(nullptr, zone, true, true).taken, "nothing is known: nothing to move");
	auto answer = landing.click(record.get(), zone, true, true);
	CHECK(answer.taken && !answer.send && answer.note == Note::Choose && landing.choosing(), "the first click takes it on the cursor");
	answer = landing.click(record.get(), enemies, true, true);
	CHECK(answer.taken && !answer.send && answer.note == Note::EnemyAirspace && landing.choosing(),
		"not where the enemy holds the sky, and the choice goes on");
	answer = landing.click(record.get(), drassen, true, false);
	CHECK(answer.taken && !answer.send && answer.note == Note::None && landing.choosing(), "nor where nobody can stand, without a word");
	answer = landing.click(record.get(), drassen, true, true);
	CHECK(answer.taken && answer.send && answer.from == zone && answer.to == drassen && answer.note == Note::None && !landing.choosing(),
		"the second click asks the server");
	CHECK(landing.observe(record.get()).note == Note::None, "nothing moved before the server says so");
	record->landingX = 13; record->landingY = 2;
	answer = landing.observe(record.get());
	CHECK(answer.note == Note::Moved && answer.from == zone && answer.to == drassen && landing.observe(record.get()).note == Note::None,
		"the record's new place is told once, to every player");
	CHECK(landing.click(record.get(), drassen, true, true).note == Note::Choose && landing.cancel() == Note::Unchanged &&
		!landing.choosing() && landing.cancel() == Note::None, "the right click puts it back");
	(void)landing.click(record.get(), drassen, true, true);
	answer = landing.click(record.get(), drassen, true, true);
	CHECK(answer.taken && !answer.send && answer.note == Note::Moved && !landing.choosing(), "put down where it was: nothing to ask");
	(void)landing.click(record.get(), drassen, true, true);
	CHECK(landing.choosing() && !landing.click(record.get(), drassen, false, true).taken && !landing.choosing(), "airspace off ends it");
	// Stock itself moves it when the enemy takes its airspace.
	(void)landing.click(record.get(), drassen, true, true);
	record->sectors[CoopCampaignMapSector(13, 2)].airTheirs = true;
	record->landingX = 9; record->landingY = 1;
	answer = landing.observe(record.get());
	CHECK(answer.note == Note::MovedAway && answer.from == drassen && answer.to == zone && !landing.choosing(), "and the players are told why");
	record->sessionEpoch = 6; record->landingX = 1; record->landingY = 2;
	CHECK(landing.observe(record.get()).note == Note::None, "another campaign's zone did not move");
	CHECK(Landing::movable(record.get(), {1, 2}) && !Landing::movable(record.get(), drassen) && !Landing::movable(nullptr, {1, 2}) &&
		!landing.choosing(), "where the bullseye lies, Skyrider may hang over it: the map asks first");
	record->justStarted = true;
	CHECK(!landing.click(record.get(), {1, 2}, true, true).taken, "before the first landing it stays");
	CHECK(!Landing::movable(record.get(), {1, 2}), "and nobody is asked about it");
	CoopBookAnswer refused;
	refused.kind = CoopCampaignLandingOrder; refused.outcome = CoopBookOutcome::Refused;
	refused.detail = static_cast<std::uint32_t>(CoopCampaignLandingRefusal::EnemyAirspace);
	CHECK(Landing::answered(refused) == Note::EnemyAirspace, "the server's refusal has stock's words");
	refused.detail = static_cast<std::uint32_t>(CoopCampaignLandingRefusal::ClosedSector);
	CHECK(Landing::answered(refused) == Note::None, "the rest is for the shared book to say");
	refused.outcome = CoopBookOutcome::Applied; refused.detail = 4;
	CHECK(Landing::answered(refused) == Note::None, "a move that was made speaks through the record");
}

void Sites()
{
	auto record = std::make_unique<CoopCampaignKnowledge>();
	record->available = true;
	CHECK(Map::forcesShown(*record, true, false) && Map::forcesShown(*record, false, true) && !Map::forcesShown(*record, false, false),
		"the forces show with Teams or Militia");
	record->justStarted = true;
	CHECK(!Map::forcesShown(*record, true, true), "and not before the first landing");
	record->samCount = 1; record->sams[0].sector = 4; record->sams[1].sector = 5;
	CHECK(Map::samAt(*record, 4) == &record->sams[0] && Map::samAt(*record, 5) == nullptr && Map::mineAt(*record, 0) == nullptr &&
		Map::prisonAt(*record, 0) == nullptr, "only what is on the list");
	CoopCampaignKnowledgeMine mine;
	CHECK(Map::rate(mine) == 0, "a mine without anything to give has no rate");
	mine.income = 4000000000u; mine.potential = 4000000000u;
	CHECK(Map::rate(mine) == 100, "nor does a rich one overflow");
}
}
int main()
{
	Shades(); EnemyBoxes(); Arrows(); InformationBox(); BelowTheGround(); OtherMaps(); LandingZone(); Sites();
	return failures ? 1 : 0;
}
