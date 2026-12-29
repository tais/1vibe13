// The merc sheet, the complete items and the campaign's options as book pages: there and
// back, bounded, and never half a merc from broken bytes.
#include "CoopCampaignRules.h"
#include "CoopTurnProgress.h"
#include "CoopMercSheet.h"

#include <algorithm>
#include <cstdio>
#include <memory>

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

CoopItem Thing(std::uint16_t number, std::size_t count = 1)
{
	CoopItem item;
	item.item = number;
	item.units.resize(count);
	for (CoopItemUnit& unit : item.units) unit.status = 90;
	return item;
}

CoopItem Rifle()
{
	CoopItem rifle = Thing(30);
	CoopItemUnit& unit = rifle.units[0];
	unit.kind = CoopItemKind::Gun;
	unit.ammoType = 2; unit.gunState = 1; unit.rounds = 17; unit.ammoItem = 81; unit.ammoStatus = 100;
	unit.temperature = 12.5f; unit.repairThreshold = 88; unit.objectFlags = 0x1020304050607080ull;
	unit.used = 1; unit.imprint = 9; unit.direction = 3; unit.wires = 5; unit.defuse = -1; unit.trap = 4;
	unit.attachments.resize(3);
	unit.attachments[2] = Thing(207);
	return rifle;
}

CoopItem Backpack()
{
	CoopItem pack = Thing(1300);
	pack.mission = 7;
	pack.flags = 3;
	CoopItemUnit& unit = pack.units[0];
	unit.kind = CoopItemKind::Pack;
	unit.active = true; unit.zipped = true; unit.packClass = 4; unit.pocketCount = 12;
	unit.pockets.push_back({2, Rifle()});
	unit.pockets.push_back({11, Thing(201, 5)});
	return pack;
}

bool Reads(const CoopItem& item)
{
	CoopBookWriter page;
	WriteCoopItem(page, item);
	CoopItem back;
	CoopBookReader read(page.bytes());
	return ReadCoopItem(read, back) && read.done() && SameCoopItem(item, back) && back.count() == item.count();
}

void Items()
{
	CHECK(Reads(Thing(1)) && Reads(Thing(201, 255)), "a plain thing and a full stack");
	CHECK(Reads(Rifle()) && Reads(Backpack()), "a rifle with a scope in its third place, and a pack with things in it");
	for (const CoopItemKind kind : {CoopItemKind::Ammo, CoopItemKind::Money, CoopItemKind::Key, CoopItemKind::Bomb, CoopItemKind::Owner})
	{
		CoopItem item = Thing(400);
		CoopItemUnit& unit = item.units[0];
		unit.kind = kind;
		unit.amount = kind == CoopItemKind::Money ? 45000 : 0;
		unit.key = kind == CoopItemKind::Key ? 33 : 0;
		if (kind == CoopItemKind::Bomb) { unit.detonator = 2; unit.delay = 4; unit.bombItem = 60; unit.action = 9; unit.tolerance = 1; }
		if (kind == CoopItemKind::Owner) { unit.ownerProfile = 70; unit.ownerGroup = 6; }
		CHECK(Reads(item), "every kind keeps its own fields");
	}

	CoopBookWriter page;
	WriteCoopItem(page, Backpack());
	bool taken = false;
	for (std::size_t length = 0; length < page.size(); ++length)
	{
		const std::vector<std::uint8_t> part(page.bytes().begin(), page.bytes().begin() + static_cast<std::ptrdiff_t>(length));
		CoopBookReader read(part);
		CoopItem item;
		taken = taken || (ReadCoopItem(read, item) && read.done() && length != 0);
	}
	CHECK(!taken, "no part of an item is an item");
	unsigned odd = 0;
	for (std::size_t at = 0; at < page.size(); ++at)
		for (const std::uint8_t value : {std::uint8_t{0}, std::uint8_t{127}, std::uint8_t{255}})
		{
			std::vector<std::uint8_t> bytes = page.bytes();
			bytes[at] = value;
			CoopBookReader read(bytes);
			CoopItem item;
			// Whatever comes out is bounded and can be written again.
			if (ReadCoopItem(read, item)) { CoopBookWriter again; WriteCoopItem(again, item); ++odd; }
		}
	CHECK(odd > 0, "changed bytes never break the reader");

	// A thing in a thing in a thing: more than a merc can pack, or bytes that try to.
	CoopItem deep = Thing(9);
	for (unsigned i = 0; i < 40; ++i)
	{
		CoopItem outer = Thing(9);
		outer.units[0].attachments.push_back(deep);
		deep = std::move(outer);
	}
	CoopBookWriter bounded;
	WriteCoopItem(bounded, deep);
	CoopItem back;
	CoopBookReader read(bounded.bytes());
	CHECK(ReadCoopItem(read, back) && read.done(), "what lies too deep is left out");
	unsigned depth = 0;
	for (const CoopItem* item = &back; item->exists() && !item->units[0].attachments.empty(); item = &item->units[0].attachments[0]) ++depth;
	CHECK(depth < MaximumCoopItemDepth, "and never comes back");
}

CoopMercSheet Merc(bool full)
{
	CoopMercSheet sheet;
	sheet.merc = {3, 91};
	sheet.full = full;
	sheet.profile = 17;
	sheet.name = L"Ivan";
	sheet.fullName = L"Ivan Dolvich";
	sheet.made = true; sheet.face = 200; sheet.facePlaces = {8, 9, 10, 11};
	sheet.status = 0x18; sheet.life = 63; sheet.lifeMax = 88; sheet.breath = 40; sheet.breathMax = 95; sheet.bleeding = 11;
	sheet.morale = 55; sheet.assignment = 4; sheet.previousAssignment = 2; sheet.vehicle = 6; sheet.seat = 2; sheet.vehicleType = 5; sheet.asleep = true;
	sheet.aidProviders = 1; sheet.aidPartner = 8; sheet.hit = 2; sheet.moving = true; sheet.blinded = true; sheet.spotting = true;
	sheet.features = 0x80; sheet.moreFeatures = 0x100; sheet.enemiesSeen = 3; sheet.stealth = 1; sheet.weaponMode = 2;
	sheet.scopeMode = -1; sheet.mercenaryType = 1; sheet.food = -200; sheet.drink = 3000;
	if (!full) return sheet;
	sheet.can = CoopMercSheet::Climb | CoopMercSheet::LowerStance;
	sheet.healable = 700;
	for (std::size_t i = 0; i < CoopMercStats; ++i)
	{
		sheet.stats[i] = static_cast<std::int8_t>(50 + i);
		sheet.changed[i] = static_cast<std::uint32_t>(100000 + i);
		sheet.gains[i] = static_cast<std::int16_t>(-3 + static_cast<int>(i));
	}
	sheet.increased = 0x40; sheet.traits[29] = 5; sheet.damaged[4] = 9; sheet.extra = {1, -2, 3, -4}; sheet.extraLevel = 1;
	sheet.starvedHealth = 2; sheet.starvedStrength = 3; sheet.diseases[19] = 700; sheet.diseaseFlags[19] = 3; sheet.disabilities = 8;
	sheet.drugs[0] = 400; sheet.drugStrength[0] = -12; sheet.alcohol = 1.75f; sheet.frozen = 3;
	sheet.paint = {1, 2, 3, 4}; sheet.camouflage = {5, 6, 7, 8}; sheet.armour = 44; sheet.weight = 131;
	sheet.kills = 12; sheet.assists = 5; sheet.contractEnd = 1440 * 9; sheet.contractDays = 7; sheet.insuranceStart = 2;
	sheet.insuranceDays = 5; sheet.deposit = 1200; sheet.trainingStat = 6; sheet.zipped = true; sheet.packLeft = true;
	sheet.keyAccess = 1; sheet.keys = {{4, 1}, {9, 2}}; sheet.background = 31; sheet.sex = 1; sheet.disability = 5;
	sheet.attitude = 6; sheet.character = 7; sheet.lastTarget = 12345; sheet.wayOn = 54321;
	return sheet;
}

void Sheets()
{
	for (const bool full : {false, true})
	{
		const CoopMercSheet sheet = Merc(full);
		const std::vector<std::uint8_t> bytes = WriteCoopMercSheet(sheet);
		CoopMercSheet back;
		CHECK(ReadCoopMercSheet(bytes, back) && WriteCoopMercSheet(back) == bytes, "a sheet comes back as it went");
		CHECK(back.merc == sheet.merc && back.full == full && back.name == L"Ivan" && back.fullName == L"Ivan Dolvich" &&
			back.face == 200 && back.morale == 55 && back.scopeMode == -1 && back.aidPartner == 8 &&
			back.vehicle == 6 && back.seat == 2 && back.vehicleType == 5, "with who it is and how they are");
		if (full) CHECK(back.stats[CoopMercSheet::Mechanical] == 60 && back.traits[29] == 5 && back.diseases[19] == 700 &&
			back.alcohol == 1.75f && back.keys.size() == 2 && back.keys[1].first == 9 && back.lastTarget == 12345 && back.wayOn == 54321,
			"and what they can");
		else CHECK(back.wayOn == -1 && back.keys.empty() && !back.contractEnd && !back.stats[CoopMercSheet::Level], "a team mate's merc has no more");
		CHECK(bytes.size() < 600, "and it is a small page");
		CoopMercSheet kept = Merc(true);
		kept.profile = 99;
		for (std::size_t length = 0; length < bytes.size(); ++length)
		{
			const std::vector<std::uint8_t> part(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length));
			if (ReadCoopMercSheet(part, kept)) CHECK(false, "a part of a sheet is no sheet");
		}
		std::vector<std::uint8_t> more = bytes;
		more.push_back(0);
		CHECK(!ReadCoopMercSheet(more, kept) && kept.profile == 99, "nor is more, and the old one stays");
	}
	CoopMercSheet bad = Merc(false), output;
	bad.life = -1;
	CHECK(!ReadCoopMercSheet(WriteCoopMercSheet(bad), output), "no merc has less than no life");
	bad = Merc(false);
	bad.merc = {};
	CHECK(!ReadCoopMercSheet(WriteCoopMercSheet(bad), output), "nor is nobody a merc");
	bad = Merc(false);
	bad.stealth = 2;
	CHECK(!ReadCoopMercSheet(WriteCoopMercSheet(bad), output), "stealth is on or off");
	bad = Merc(true);
	bad.life = 100;
	CHECK(ReadCoopMercSheet(WriteCoopMercSheet(bad), output), "a boosted merc has more life than the most, for a while");
}

constexpr std::uint8_t Split = 12;

bool Join(const std::array<std::vector<std::uint8_t>, CoopItemPagesPerMerc>& pages, CoopMercItems& items)
{
	bool good = true;
	for (auto page = pages.rbegin(); page != pages.rend(); ++page) good = good && (page->empty() || ReadCoopMercItems(*page, items));
	return good;
}

void MercItems()
{
	CoopMercItems items;
	items.merc = {3, 91};
	items.full = true;
	auto pages = WriteCoopMercItems(items, Split);
	CHECK(!pages[0].empty() && pages[1].empty() && pages[2].empty() && pages[3].empty(), "a naked merc is one page");
	CoopMercItems back;
	CHECK(Join(pages, back) && back.merc == items.merc && back.full && back.slots.empty(), "that says so");

	items.slots.push_back({5, Rifle()});
	items.slots.push_back({14, Backpack()});
	pages = WriteCoopMercItems(items, Split);
	CHECK(!pages[0].empty() && !pages[2].empty() && pages[1].empty() && pages[3].empty(), "hands and pockets are apart");
	back = {};
	CHECK(Join(pages, back) && back.slots.size() == 2, "and together again, in any order");
	const auto again = pages;
	items.slots[0].item.units[0].rounds = 16;
	pages = WriteCoopMercItems(items, Split);
	CHECK(pages[0] != again[0] && pages[2] == again[2], "a shot changes only the hands' page");

	// Stock lets what is new in a pocket glow.
	const auto news = [&](std::vector<CoopItemPocket> slots) {
		CoopMercItems now = items;
		now.slots = std::move(slots);
		return NewCoopMercSlots(items, now);
	};
	const CoopItemPocket gun = items.slots[0], pack = items.slots[1];
	CHECK(news({gun, pack}).empty() && news({back.slots[0], back.slots[1]}).empty() && news({pack}).empty(),
		"nothing new, a shot, something gone");
	CHECK(news({{7, gun.item}, pack}).empty(), "from one hand to the other it is the same gun");
	CHECK(news({gun, {7, gun.item}, pack}) == std::vector<std::uint8_t>{7}, "a second one is new");
	CHECK(news({gun, pack, {8, Thing(1300, 2)}}) == std::vector<std::uint8_t>{8}, "and so is another thing");
	CoopMercItems more = items, most = items;
	more.slots = {{8, Thing(1300, 2)}};
	most.slots = {{8, Thing(1300, 3)}, {9, Thing(1300)}};
	CHECK(NewCoopMercSlots(more, most) == (std::vector<std::uint8_t>{8, 9}) && NewCoopMercSlots(most, more).empty(), "one more on the stack glows with it");
	more.full = false;
	CHECK(NewCoopMercSlots(more, most).empty() && NewCoopMercSlots({}, most).empty(), "a teammate's merc and one just met have nothing new");

	CoopMercItems twice = back;
	CHECK(!ReadCoopMercItems(pages[0], twice) && twice.slots.size() == 2, "a slot is told once");
	CoopMercItems other;
	other.merc = {4, 91};
	CHECK(!ReadCoopMercItems(pages[0], other) && other.slots.empty(), "nobody gets another merc's things");
	for (std::size_t length = 0; length < pages[2].size(); ++length)
	{
		const std::vector<std::uint8_t> part(pages[2].begin(), pages[2].begin() + static_cast<std::ptrdiff_t>(length));
		CoopMercItems nothing;
		if (ReadCoopMercItems(part, nothing) || !nothing.slots.empty()) CHECK(false, "half a page is no page");
	}

	// More than two pages hold: every slot is still there, the last ones without contents.
	items.slots.clear();
	CoopItem heavy = Thing(1300);
	CoopItemUnit& unit = heavy.units[0];
	unit.kind = CoopItemKind::Pack; unit.active = true; unit.pocketCount = 32;
	CoopItem stack = Thing(30, 60);
	for (CoopItemUnit& one : stack.units) { one = Rifle().units[0]; one.attachments.assign(4, Thing(207)); }
	unit.pockets.push_back({0, stack});
	unit.pockets.push_back({1, stack});
	for (std::uint8_t place = Split; place < 30; ++place) items.slots.push_back({place, heavy});
	pages = WriteCoopMercItems(items, Split);
	bool fits = true;
	for (const auto& page : pages) fits = fits && page.size() <= MaximumCoopBookPageBytes;
	back = {};
	const bool joined = Join(pages, back);
	const auto cut = std::count_if(back.slots.begin(), back.slots.end(), [](const CoopItemPocket& slot) { return slot.item.cut; });
	CHECK(fits && joined && back.slots.size() == items.slots.size(), "nothing carried is ever missing");
	CHECK(cut > 0 && cut < static_cast<std::ptrdiff_t>(back.slots.size()), "though a part is told without its contents");
}

void Rules()
{
	CoopCampaignRules rules;
	rules.gunNut = 1; rules.newInventory = 1; rules.newAttachments = 1; rules.squadSize = 10; rules.newTraits = 1;
	rules.weightDivisor = 0.5f; rules.strengthToLift = 1.25f; rules.gunRange = -40; rules.practice[10] = 25;
	const auto bytes = WriteCoopCampaignRules(rules);
	CoopCampaignRules back;
	CHECK(ReadCoopCampaignRules(bytes, back) && WriteCoopCampaignRules(back) == bytes && back.squadSize == 10 &&
		back.weightDivisor == 0.5f && back.gunRange == -40 && back.practice[10] == 25, "the options come back as they went");
	CHECK(!ReadCoopCampaignRules({}, back) && !ReadCoopCampaignRules({1, 2, 3}, back) && back.squadSize == 10, "broken ones change nothing");
	for (const auto spoil : {+[](CoopCampaignRules& bad) { bad.squadSize = 0; }, +[](CoopCampaignRules& bad) { bad.squadSize = 11; },
			+[](CoopCampaignRules& bad) { bad.weightDivisor = 0.0f; }, +[](CoopCampaignRules& bad) { bad.newInventory = 2; }})
	{
		CoopCampaignRules bad = rules;
		spoil(bad);
		CHECK(!ValidCoopCampaignRules(bad) && !ReadCoopCampaignRules(WriteCoopCampaignRules(bad), back), "no client plays by these");
	}
}

void TurnBar()
{
	CoopTurnProgress back{9, 9};
	CHECK(ReadCoopTurnProgress(WriteCoopTurnProgress({12, 5}), back) && back == CoopTurnProgress{12, 5}, "how far the others are");
	CHECK(!ReadCoopTurnProgress(WriteCoopTurnProgress({0, 0}), back) && !ReadCoopTurnProgress(WriteCoopTurnProgress({3, 4}), back) &&
		!ReadCoopTurnProgress({}, back) && !ReadCoopTurnProgress({1, 0, 1, 0, 0}, back) && back == CoopTurnProgress{12, 5},
		"nobody, or more than all of them, is no bar");
}
}

int main()
{
	TurnBar();
	Items();
	Sheets();
	MercItems();
	Rules();
	std::printf("co-op merc records: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
