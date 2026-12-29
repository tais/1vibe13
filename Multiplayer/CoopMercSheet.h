#ifndef MULTIPLAYER_COOP_MERC_SHEET_H
#define MULTIPLAYER_COOP_MERC_SHEET_H

#include "CoopBook.h"
#include "CoopItemRecord.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The mercs of the team as stock's panels show them, in two chapters of the shared book:
//
// MercSheets, one page per merc: what they can do and how they are (CoopMercSheet).
// MercItems, up to four pages per merc: everything they carry (CoopMercItems). The first
//   two pages hold what is worn and in the hands, the other two the pockets, so a shot
//   sends one small page again and not the whole pack.
//
// Every sheet is complete (`full`), for stock's map, which opens over a loaded sector too,
// shows the whole team in its character panel. The items are complete for a player's own
// mercs; of a team mate's merc come what is on the head and in the hands.
//
// The number of a page is the merc's place in the team; the merc's identity is on it.
// On the client nobody reads these pages directly: Ja2/CoopClientMercRecords.h keeps them
// and puts them into the soldiers stock's own code draws.
namespace CoopSession
{
// A page number has 8 bits, and four of them make one merc's items.
inline constexpr std::size_t MaximumCoopSheetMercs = 64;
inline constexpr unsigned CoopItemPagesPerMerc = 4;
inline constexpr std::size_t CoopMercStats = 11;
inline constexpr std::size_t CoopMercTraits = 30;
inline constexpr std::size_t CoopMercDamagedStats = 10;
inline constexpr std::size_t CoopMercDrugs = 20;
inline constexpr std::size_t CoopMercDiseases = 20;
inline constexpr std::size_t CoopMercKeys = 64;
inline constexpr std::size_t CoopMercNameUnits = 16;
inline constexpr std::size_t CoopMercFullNameUnits = 32;
inline constexpr std::uint16_t CoopMercNobody = 0xFFFF;
// More slots than stock's new inventory has.
inline constexpr std::size_t MaximumCoopMercSlots = 64;

struct CoopMercSheet
{
	// The order of `stats`, `changed` and `gains`: SoldierStatProgressComponent::Stat.
	enum Stat : std::uint8_t
	{
		Level, Health, Strength, Dexterity, Agility, Wisdom, Leadership, Marksmanship, Explosives, Medical, Mechanical
	};
	// What the panel's buttons may do, by stock's own checks on the server's map.
	enum Can : std::uint8_t
	{
		Climb = 1,       // a roof, a wall or a fence is in front of the merc
		LowerStance = 2  // there is room to go down one stance
	};

	TacticalEntityId merc{};
	bool full = false;
	std::uint8_t profile = 0;
	std::wstring name, fullName;
	// A character somebody made in this campaign (stock's IMP) is in no file of the
	// client: its face's picture, and where the eyes and the mouth are on it.
	bool made = false;
	std::uint8_t face = 0;
	std::array<std::uint16_t, 4> facePlaces{};    // eyes x, y, mouth x, y
	std::uint32_t status = 0;                 // stock's SOLDIER_... flags the face and the panel read
	std::int8_t life = 0, lifeMax = 0, breath = 0, breathMax = 0, bleeding = 0, morale = 0;
	std::int8_t assignment = 0, previousAssignment = 0;
	// Stock's number of the vehicle: the one the merc sits in, or a vehicle's own. For a
	// rider the seat, and the kind of vehicle, which has the names of its seats.
	std::int32_t vehicle = -1;
	std::int8_t seat = -1;
	std::uint8_t vehicleType = 0;
	bool asleep = false;
	std::uint8_t aidProviders = 0;            // being bandaged
	std::uint16_t aidPartner = CoopMercNobody;    // the soldier this merc bandages
	std::uint8_t hit = 0;                     // stock's hit phase: the face flashes
	bool moving = false, blinded = false, spotting = false;
	std::uint32_t features = 0, moreFeatures = 0;     // stock's SOLDIER_... feature flags with a sign on the face
	std::int8_t enemiesSeen = 0;
	std::int8_t stealth = 0, weaponMode = 0, scopeMode = 0;
	std::uint8_t mercenaryType = 0;
	std::int32_t food = 0, drink = 0;

	// Only when full.
	std::uint8_t can = 0;
	std::int32_t healable = 0;
	std::array<std::int8_t, CoopMercStats> stats{};
	// The server's clock when the stat changed last, 0 never: a new value here means it
	// changed now. Never compare it with a clock of the client.
	std::array<std::uint32_t, CoopMercStats> changed{};
	std::uint16_t increased = 0;              // stock's bits: which of those changes were gains
	std::array<std::int16_t, CoopMercStats> gains{};    // progress towards the next point
	std::array<std::uint8_t, CoopMercTraits> traits{};
	std::array<std::uint8_t, CoopMercDamagedStats> damaged{};
	std::array<std::int16_t, 4> extra{};      // strength, dexterity, agility, wisdom
	std::int8_t extraLevel = 0;
	std::uint8_t starvedHealth = 0, starvedStrength = 0;
	std::array<std::int16_t, CoopMercDiseases> diseases{};
	std::array<std::uint8_t, CoopMercDiseases> diseaseFlags{};
	std::uint32_t disabilities = 0;
	std::array<std::uint16_t, CoopMercDrugs> drugs{};       // how long each still works
	std::array<std::int16_t, CoopMercDrugs> drugStrength{};
	float alcohol = 0.0f;
	std::uint32_t frozen = 0;
	// Applied and worn: jungle, urban, desert, snow.
	std::array<std::int8_t, 4> paint{}, camouflage{};
	std::uint8_t armour = 0;                  // stock's per cent
	std::uint16_t weight = 0;                 // stock's per cent
	std::uint16_t kills = 0, assists = 0;
	std::int32_t contractEnd = 0, contractDays = 0;
	std::int32_t insuranceStart = 0, insuranceDays = 0;
	std::uint16_t deposit = 0;
	std::uint8_t trainingStat = 0;
	bool zipped = false, packLeft = false;    // the backpack is open; it lies somewhere
	std::int8_t keyAccess = 0;
	std::vector<std::pair<std::uint8_t, std::uint8_t>> keys;    // key, how many
	std::uint16_t background = 0;
	std::uint8_t sex = 0;
	std::int8_t disability = 0, attitude = 0, character = 0;
	std::int32_t lastTarget = -1;             // the tile the merc aimed at last
	std::int32_t wayOn = -1;                  // in a fight, where the merc stopped on the way to
};

namespace CoopMercSheetDetail
{
template <class Values, class Put>
void Sparse(CoopBookWriter& page, const Values& values, Put&& put)
{
	std::uint8_t filled = 0;
	for (const auto& value : values) filled = static_cast<std::uint8_t>(filled + (value != 0));
	page.u8(filled);
	for (std::size_t i = 0; i < values.size(); ++i)
		if (values[i] != 0) { page.u8(static_cast<std::uint8_t>(i)); put(values[i]); }
}
template <class Values, class Get>
bool Sparse(CoopBookReader& page, Values& values, Get&& get)
{
	const std::size_t filled = page.u8();
	if (filled > values.size()) return false;
	std::size_t next = 0;
	for (std::size_t i = 0; i < filled; ++i)
	{
		const std::size_t place = page.u8();
		if (place < next || place >= values.size()) return false;
		values[place] = get();
		next = place + 1;
	}
	return page.ok();
}
}

inline std::vector<std::uint8_t> WriteCoopMercSheet(const CoopMercSheet& sheet)
{
	namespace Detail = CoopMercSheetDetail;
	CoopBookWriter page;
	page.u16(sheet.merc.slot);
	page.u32(sheet.merc.incarnation);
	page.flag(sheet.full);
	page.u8(sheet.profile);
	page.text(sheet.name.c_str(), CoopMercNameUnits);
	page.text(sheet.fullName.c_str(), CoopMercFullNameUnits);
	page.flag(sheet.made);
	page.u8(sheet.face);
	for (const std::uint16_t value : sheet.facePlaces) page.u16(value);
	page.u32(sheet.status);
	for (const std::int8_t value : {sheet.life, sheet.lifeMax, sheet.breath, sheet.breathMax, sheet.bleeding, sheet.morale,
			sheet.assignment, sheet.previousAssignment}) page.i8(value);
	page.i32(sheet.vehicle);
	page.i8(sheet.seat);
	page.u8(sheet.vehicleType);
	page.flag(sheet.asleep);
	page.u8(sheet.aidProviders);
	page.u16(sheet.aidPartner);
	page.u8(sheet.hit);
	page.flag(sheet.moving);
	page.flag(sheet.blinded);
	page.flag(sheet.spotting);
	page.u32(sheet.features);
	page.u32(sheet.moreFeatures);
	for (const std::int8_t value : {sheet.enemiesSeen, sheet.stealth, sheet.weaponMode, sheet.scopeMode}) page.i8(value);
	page.u8(sheet.mercenaryType);
	page.i32(sheet.food);
	page.i32(sheet.drink);
	if (!sheet.full) return page.bytes();
	page.u8(sheet.can);
	page.i32(sheet.healable);
	for (const std::int8_t value : sheet.stats) page.i8(value);
	for (const std::uint32_t value : sheet.changed) page.u32(value);
	page.u16(sheet.increased);
	for (const std::int16_t value : sheet.gains) page.i16(value);
	Detail::Sparse(page, sheet.traits, [&](std::uint8_t value) { page.u8(value); });
	Detail::Sparse(page, sheet.damaged, [&](std::uint8_t value) { page.u8(value); });
	for (const std::int16_t value : sheet.extra) page.i16(value);
	page.i8(sheet.extraLevel);
	page.u8(sheet.starvedHealth);
	page.u8(sheet.starvedStrength);
	Detail::Sparse(page, sheet.diseases, [&](std::int16_t value) { page.i16(value); });
	Detail::Sparse(page, sheet.diseaseFlags, [&](std::uint8_t value) { page.u8(value); });
	page.u32(sheet.disabilities);
	Detail::Sparse(page, sheet.drugs, [&](std::uint16_t value) { page.u16(value); });
	Detail::Sparse(page, sheet.drugStrength, [&](std::int16_t value) { page.i16(value); });
	page.u32(CoopItemDetail::FloatBits(sheet.alcohol));
	page.u32(sheet.frozen);
	for (const std::int8_t value : sheet.paint) page.i8(value);
	for (const std::int8_t value : sheet.camouflage) page.i8(value);
	page.u8(sheet.armour);
	page.u16(sheet.weight);
	page.u16(sheet.kills);
	page.u16(sheet.assists);
	page.i32(sheet.contractEnd);
	page.i32(sheet.contractDays);
	page.i32(sheet.insuranceStart);
	page.i32(sheet.insuranceDays);
	page.u16(sheet.deposit);
	page.u8(sheet.trainingStat);
	page.flag(sheet.zipped);
	page.flag(sheet.packLeft);
	page.i8(sheet.keyAccess);
	const std::size_t keys = (std::min)(sheet.keys.size(), CoopMercKeys);
	page.u16(static_cast<std::uint16_t>(keys));
	for (std::size_t i = 0; i < keys; ++i) { page.u8(sheet.keys[i].first); page.u8(sheet.keys[i].second); }
	page.u16(sheet.background);
	page.u8(sheet.sex);
	for (const std::int8_t value : {sheet.disability, sheet.attitude, sheet.character}) page.i8(value);
	page.i32(sheet.lastTarget);
	page.i32(sheet.wayOn);
	return page.bytes();
}

inline bool ReadCoopMercSheet(const std::vector<std::uint8_t>& bytes, CoopMercSheet& output)
{
	namespace Detail = CoopMercSheetDetail;
	CoopBookReader page(bytes);
	CoopMercSheet sheet;
	sheet.merc.slot = page.u16();
	sheet.merc.incarnation = page.u32();
	sheet.full = page.flag();
	sheet.profile = page.u8();
	sheet.name = page.text(CoopMercNameUnits);
	sheet.fullName = page.text(CoopMercFullNameUnits);
	sheet.made = page.flag();
	sheet.face = page.u8();
	for (std::uint16_t& value : sheet.facePlaces) value = page.u16();
	sheet.status = page.u32();
	for (std::int8_t* const value : {&sheet.life, &sheet.lifeMax, &sheet.breath, &sheet.breathMax, &sheet.bleeding, &sheet.morale,
			&sheet.assignment, &sheet.previousAssignment}) *value = page.i8();
	sheet.vehicle = page.i32();
	sheet.seat = page.i8();
	sheet.vehicleType = page.u8();
	sheet.asleep = page.flag();
	sheet.aidProviders = page.u8();
	sheet.aidPartner = page.u16();
	sheet.hit = page.u8();
	sheet.moving = page.flag();
	sheet.blinded = page.flag();
	sheet.spotting = page.flag();
	sheet.features = page.u32();
	sheet.moreFeatures = page.u32();
	for (std::int8_t* const value : {&sheet.enemiesSeen, &sheet.stealth, &sheet.weaponMode, &sheet.scopeMode}) *value = page.i8();
	sheet.mercenaryType = page.u8();
	sheet.food = page.i32();
	sheet.drink = page.i32();
	if (!page.ok() || !sheet.merc.valid() || sheet.life < 0 || sheet.lifeMax < 0 || sheet.breath < 0 || sheet.breathMax < 0 ||
		sheet.stealth < 0 || sheet.stealth > 1 || sheet.weaponMode < 0) return false;
	if (sheet.full)
	{
		sheet.can = page.u8();
		sheet.healable = page.i32();
		for (std::int8_t& value : sheet.stats) value = page.i8();
		for (std::uint32_t& value : sheet.changed) value = page.u32();
		sheet.increased = page.u16();
		for (std::int16_t& value : sheet.gains) value = page.i16();
		if (!Detail::Sparse(page, sheet.traits, [&] { return page.u8(); }) ||
			!Detail::Sparse(page, sheet.damaged, [&] { return page.u8(); })) return false;
		for (std::int16_t& value : sheet.extra) value = page.i16();
		sheet.extraLevel = page.i8();
		sheet.starvedHealth = page.u8();
		sheet.starvedStrength = page.u8();
		if (!Detail::Sparse(page, sheet.diseases, [&] { return page.i16(); }) ||
			!Detail::Sparse(page, sheet.diseaseFlags, [&] { return page.u8(); })) return false;
		sheet.disabilities = page.u32();
		if (!Detail::Sparse(page, sheet.drugs, [&] { return page.u16(); }) ||
			!Detail::Sparse(page, sheet.drugStrength, [&] { return page.i16(); })) return false;
		sheet.alcohol = CoopItemDetail::BitsFloat(page.u32());
		sheet.frozen = page.u32();
		for (std::int8_t& value : sheet.paint) value = page.i8();
		for (std::int8_t& value : sheet.camouflage) value = page.i8();
		sheet.armour = page.u8();
		sheet.weight = page.u16();
		sheet.kills = page.u16();
		sheet.assists = page.u16();
		sheet.contractEnd = page.i32();
		sheet.contractDays = page.i32();
		sheet.insuranceStart = page.i32();
		sheet.insuranceDays = page.i32();
		sheet.deposit = page.u16();
		sheet.trainingStat = page.u8();
		sheet.zipped = page.flag();
		sheet.packLeft = page.flag();
		sheet.keyAccess = page.i8();
		const std::size_t keys = page.count(2);
		if (keys > CoopMercKeys) return false;
		for (std::size_t i = 0; i < keys; ++i)
		{
			const std::uint8_t key = page.u8();
			sheet.keys.emplace_back(key, page.u8());
		}
		sheet.background = page.u16();
		sheet.sex = page.u8();
		for (std::int8_t* const value : {&sheet.disability, &sheet.attitude, &sheet.character}) *value = page.i8();
		sheet.lastTarget = page.i32();
		sheet.wayOn = page.i32();
	}
	if (!page.done()) return false;
	output = std::move(sheet);
	return true;
}

// Everything one merc carries, by stock's inventory slot. A slot that is not here is
// empty, except on a team mate's merc, where only the head and the hands are told (`full` is false).
struct CoopMercItems
{
	TacticalEntityId merc{};
	bool full = false;
	std::vector<CoopItemPocket> slots;
};

// The slots with something the merc did not have a moment ago, which stock lets glow
// (SetNewItem). What only went from one pocket to another is not new.
inline std::vector<std::uint8_t> NewCoopMercSlots(const CoopMercItems& before, const CoopMercItems& now)
{
	std::vector<std::uint8_t> slots;
	if (!before.full || !now.full || before.merc != now.merc) return slots;
	const auto carried = [](const CoopMercItems& items, std::uint16_t item) {
		std::size_t count = 0;
		for (const CoopItemPocket& slot : items.slots) if (slot.item.item == item) count += slot.item.count();
		return count;
	};
	for (const CoopItemPocket& slot : now.slots)
	{
		if (carried(now, slot.item.item) <= carried(before, slot.item.item)) continue;
		std::size_t had = 0;
		for (const CoopItemPocket& old : before.slots)
			if (old.place == slot.place && old.item.item == slot.item.item) had = old.item.count();
		if (slot.item.count() > had) slots.push_back(slot.place);
	}
	return slots;
}

// A merc's items as their pages: the slots below `split` on the first two, the rest on the
// last two. What does not fit is told without its contents (CoopItem::cut), never dropped.
inline std::array<std::vector<std::uint8_t>, CoopItemPagesPerMerc> WriteCoopMercItems(const CoopMercItems& items, std::uint8_t split)
{
	constexpr std::size_t Room = MaximumCoopBookPageBytes - 256u;
	std::array<std::vector<std::uint8_t>, CoopItemPagesPerMerc> pages;
	for (unsigned part = 0; part < CoopItemPagesPerMerc; part += 2)
	{
		std::array<CoopBookWriter, 2> writers;
		std::array<std::uint16_t, 2> counts{};
		for (const CoopItemPocket& slot : items.slots)
		{
			if (!slot.item.exists() || slot.place >= MaximumCoopMercSlots || (slot.place < split) != (part == 0)) continue;
			for (const bool cut : {false, true})
			{
				CoopBookWriter one;
				one.u8(slot.place);
				if (cut)
				{
					CoopItem bare = slot.item;
					bare.cut = true;
					WriteCoopItem(one, bare);
				}
				else WriteCoopItem(one, slot.item);
				const unsigned to = writers[0].size() + one.size() <= Room ? 0 : 1;
				if (writers[to].size() + one.size() > Room) continue;
				writers[to].raw(one.bytes().data(), one.size());
				++counts[to];
				break;
			}
		}
		for (unsigned i = 0; i < 2; ++i)
		{
			// The very first page says who it is, also with empty hands and pockets.
			if (!counts[i] && part + i) continue;
			CoopBookWriter page;
			page.u16(items.merc.slot);
			page.u32(items.merc.incarnation);
			page.flag(items.full);
			page.u16(counts[i]);
			page.raw(writers[i].bytes().data(), writers[i].size());
			pages[part + i] = page.bytes();
		}
	}
	return pages;
}

// Adds one page's slots; the pages of a merc may come in any order. False and nothing
// added when it is no such page, or another merc's.
inline bool ReadCoopMercItems(const std::vector<std::uint8_t>& bytes, CoopMercItems& items)
{
	CoopBookReader page(bytes);
	CoopMercItems read;
	read.merc.slot = page.u16();
	read.merc.incarnation = page.u32();
	read.full = page.flag();
	const std::size_t count = page.count(7);
	if (!page.ok() || !read.merc.valid() || count > MaximumCoopMercSlots || (items.merc.valid() && items.merc != read.merc)) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopItemPocket slot;
		slot.place = page.u8();
		if (slot.place >= MaximumCoopMercSlots || !ReadCoopItem(page, slot.item) || !slot.item.exists()) return false;
		for (const std::vector<CoopItemPocket>* const known : {&items.slots, &read.slots})
			for (const CoopItemPocket& other : *known)
				if (other.place == slot.place) return false;
		read.slots.push_back(std::move(slot));
	}
	if (!page.done()) return false;
	items.merc = read.merc;
	items.full = read.full;
	for (CoopItemPocket& slot : read.slots) items.slots.push_back(std::move(slot));
	return true;
}
}

#endif
