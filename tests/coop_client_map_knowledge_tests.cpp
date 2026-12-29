#include <Ja2/FullEngineCoopClientMapKnowledge.h>
#include <Ja2/FullEngineCoopClientMapLanding.h>
#include <Ja2/FullEngineCoopClientMapSectorLines.h>
#include <Multiplayer/CoopIntelMap.h>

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
	const std::size_t plain = lines.size();
	CoopIntelSector intel;
	CHECK(Box::build(*record, nullptr, 9, false, place, words.texts, &intel).size() == plain, "nothing learned, nothing said");
	intel.lines = L"A general\n\nTurncoats: 3\n";
	lines = Box::build(*record, nullptr, 9, false, place, words.texts, &intel);
	CHECK(lines.size() == plain + 2 && Value(lines, L"s8:") == L"A general" && lines.back().label.empty() &&
		lines.back().value == L"Turncoats: 3", "what the team learned stands last, a line each");
	CHECK(Box::build(*record, nullptr, 256, false, place, words.texts).empty(), "no box off the map");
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

// The pages of stock's intel map and weather map.
void IntelAndWeather()
{
	CoopIntelMap map;
	CoopBookWriter none;
	WriteCoopIntelMap(map, none);
	CoopIntelMap read;
	CHECK(!read.available && ReadCoopIntelMap(none.bytes(), read) && read.available && read.sectors.empty(),
		"a team that knows nothing has an empty map, not none");
	CoopIntelSector sector;
	sector.sector = 3; sector.colour = 5; sector.symbols = {5, 23}; sector.lines = L"One\nTwo\n"; sector.word = L"W";
	map.sectors.push_back(sector);
	sector = {}; sector.sector = 4;
	map.sectors.push_back(sector);
	sector.sector = 255; sector.symbols = {0};
	map.sectors.push_back(sector);
	CoopBookWriter page;
	WriteCoopIntelMap(map, page);
	CHECK(ReadCoopIntelMap(page.bytes(), read) && read.sectors.size() == 2 && read.at(3) && read.at(3)->colour == 5 &&
		read.at(3)->symbols == std::vector<std::uint8_t>({5, 23}) && read.at(3)->lines == L"One\nTwo\n" && read.at(3)->word == L"W" &&
		read.at(255) && read.at(255)->symbols.size() == 1 && !read.at(4), "there and back, without the empty sectors");
	// Any part of it, or one with something behind it, is no such page.
	for (std::size_t size = 0; size < page.size(); ++size)
		CHECK(!ReadCoopIntelMap({page.bytes().begin(), page.bytes().begin() + static_cast<std::ptrdiff_t>(size)}, read) &&
			!read.available && read.sectors.empty(), "half a page is no page");
	std::vector<std::uint8_t> bytes = page.bytes();
	bytes.push_back(0);
	CHECK(!ReadCoopIntelMap(bytes, read), "nor is a longer one");
	// Sector, colour and the number of symbols of the first row.
	for (const auto& [at, value] : {std::pair<std::size_t, std::uint8_t>{2, 255}, {3, CoopIntelColours}, {4, 25}})
	{
		bytes = page.bytes();
		bytes[at] = value;
		CHECK(!ReadCoopIntelMap(bytes, read), "nor one out of order, with a colour or symbols nobody has");
	}
	// More words than a page holds: they are cut, and the map still comes.
	map.sectors.clear();
	for (unsigned i = 0; i < CoopIntelSectors; ++i)
	{
		sector = {}; sector.sector = static_cast<std::uint8_t>(i); sector.colour = 7;
		sector.lines.assign(i < 40 ? 1023 : 0, L'x'); sector.word.assign(127, L'y');
		map.sectors.push_back(sector);
	}
	CoopBookWriter large;
	WriteCoopIntelMap(map, large);
	CHECK(large.size() <= MaximumCoopBookPageBytes && ReadCoopIntelMap(large.bytes(), read) && read.sectors.size() == 256 &&
		read.sectors[200].colour == 7, "colours come before words");

	CoopWeatherMap weather, back;
	weather.changes = true; weather.kinds[7] = 4; weather.kinds[8] = 200;
	CoopBookWriter sky;
	WriteCoopWeatherMap(weather, sky);
	CHECK(ReadCoopWeatherMap(sky.bytes(), back) && back.available && back.changes && back.kinds[7] == 4 && !back.kinds[8],
		"the weather of every sector");
	bytes = sky.bytes(); bytes[1] = CoopWeatherKinds;
	CHECK(!ReadCoopWeatherMap(bytes, back) && !back.available, "no weather stock has no colour for");
	bytes = sky.bytes(); bytes.pop_back();
	CHECK(!ReadCoopWeatherMap(bytes, back) && !ReadCoopWeatherMap({}, back), "and no half sky");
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
	Shades(); EnemyBoxes(); Arrows(); InformationBox(); LandingZone(); IntelAndWeather(); Sites();
	return failures ? 1 : 0;
}
