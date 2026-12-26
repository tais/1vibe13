#ifndef MULTIPLAYER_COOP_MAP_BOXES_H
#define MULTIPLAYER_COOP_MAP_BOXES_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter MapBoxes of the shared book (CoopBook.h): what stock tells or asks in a
// box on the strategic map, and what else its boxes and the pre-battle panel need.
// Nothing on the server waits for any of it.
namespace CoopSession
{
enum class CoopMapBoxesPage : std::uint8_t
{
	// Boxes that only tell something, the last few of them.
	Notices = 0,
	// Stock's update box ("Mercs Completed Assignment:"), while nobody has answered it.
	Update = 1,
	// Where a leaving merc's gear goes, asked of this player.
	Gear = 2,
	// What the map's own clicks and boxes need to know.
	Map = 3,
	// Where the squads in a sector came from, for the panel's retreat arrows.
	Battle = 4
};
constexpr std::uint8_t CoopMapBoxesPageNumber(CoopMapBoxesPage page) noexcept { return static_cast<std::uint8_t>(page); }

// The orders. Each names the box it answers: the first answer counts, whoever gives it.
inline constexpr std::uint16_t CoopMapBoxesAnswerUpdate = CoopBookOrderKind(CoopBookChapter::MapBoxes, 1);
inline constexpr std::uint16_t CoopMapBoxesAskToDismiss = CoopBookOrderKind(CoopBookChapter::MapBoxes, 2);
inline constexpr std::uint16_t CoopMapBoxesAnswerGear = CoopBookOrderKind(CoopBookChapter::MapBoxes, 3);

constexpr bool ValidCoopMapSector(std::uint8_t x, std::uint8_t y) noexcept { return x >= 1 && x <= 16 && y >= 1 && y <= 16; }

enum class CoopMapNoticeKind : std::uint8_t
{
	// An OK box with stock's words.
	Box = 1,
	// No box: somebody talks about a sector, which flashes red (a head miner's warning).
	Locator = 2,
	// No box of its own: stock's words for the sector the campaign's notice says is lost.
	SectorLost = 3
};

struct CoopMapNotice
{
	std::uint32_t number = 0;
	CoopMapNoticeKind kind = CoopMapNoticeKind::Box;
	// The sector it is about; 0 when none.
	std::uint8_t x = 0, y = 0;
	std::wstring text;
};
inline constexpr std::size_t MaximumCoopMapNotices = 8;
inline constexpr std::size_t MaximumCoopMapNoticeText = 400;

inline void WriteCoopMapNotices(CoopBookWriter& page, const std::vector<CoopMapNotice>& notices)
{
	const std::size_t first = notices.size() > MaximumCoopMapNotices ? notices.size() - MaximumCoopMapNotices : 0;
	page.u16(static_cast<std::uint16_t>(notices.size() - first));
	for (std::size_t i = first; i < notices.size(); ++i)
	{
		page.u32(notices[i].number);
		page.u8(static_cast<std::uint8_t>(notices[i].kind));
		page.u8(notices[i].x);
		page.u8(notices[i].y);
		page.text(notices[i].text.c_str(), MaximumCoopMapNoticeText);
	}
}
// The numbers go up, so a client can say which it has shown.
inline bool ReadCoopMapNotices(const std::vector<std::uint8_t>& bytes, std::vector<CoopMapNotice>& output)
{
	CoopBookReader read(bytes);
	std::vector<CoopMapNotice> notices;
	const std::size_t count = read.count(9);
	if (count > MaximumCoopMapNotices) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopMapNotice notice;
		notice.number = read.u32();
		const std::uint8_t kind = read.u8();
		notice.x = read.u8();
		notice.y = read.u8();
		notice.text = read.text(MaximumCoopMapNoticeText);
		notice.kind = static_cast<CoopMapNoticeKind>(kind);
		const bool sector = ValidCoopMapSector(notice.x, notice.y);
		if (!read.ok() || !notice.number || (!notices.empty() && notice.number <= notices.back().number) ||
			kind < static_cast<std::uint8_t>(CoopMapNoticeKind::Box) || kind > static_cast<std::uint8_t>(CoopMapNoticeKind::SectorLost) ||
			(!sector && (notice.x || notice.y || notice.kind != CoopMapNoticeKind::Box)) ||
			(notice.text.empty() && notice.kind != CoopMapNoticeKind::Locator)) return false;
		notices.push_back(std::move(notice));
	}
	if (!read.done()) return false;
	output = std::move(notices);
	return true;
}

// One merc in the update box: what stock's small face with its bars needs.
struct CoopMapUpdateMerc
{
	std::uint16_t face = 0;
	bool imp = false;
	std::uint8_t life = 0, lifeMax = 0, bleeding = 0, breathMax = 0, morale = 0;
	std::wstring name;
};
// Stock's SIZE_OF_UPDATE_BOX.
inline constexpr std::size_t MaximumCoopMapUpdateMercs = 20;
inline constexpr std::size_t MaximumCoopMapUpdateName = 20;
// Stock's reasons (Map Screen Interface.h): 0 to 5.
inline constexpr std::uint8_t MostCoopMapUpdateReason = 5;

struct CoopMapUpdateBox
{
	std::uint32_t number = 0;
	std::uint8_t reason = 0;
	std::vector<CoopMapUpdateMerc> mercs;
};

inline void WriteCoopMapUpdateBox(CoopBookWriter& page, const CoopMapUpdateBox& box)
{
	const std::size_t count = (std::min)(box.mercs.size(), MaximumCoopMapUpdateMercs);
	page.u32(box.number);
	page.u8(box.reason);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		const CoopMapUpdateMerc& merc = box.mercs[i];
		page.u16(merc.face);
		page.flag(merc.imp);
		page.u8(merc.life);
		page.u8(merc.lifeMax);
		page.u8(merc.bleeding);
		page.u8(merc.breathMax);
		page.u8(merc.morale);
		page.text(merc.name.c_str(), MaximumCoopMapUpdateName);
	}
}
inline bool ReadCoopMapUpdateBox(const std::vector<std::uint8_t>& bytes, CoopMapUpdateBox& output)
{
	CoopBookReader read(bytes);
	CoopMapUpdateBox box;
	box.number = read.u32();
	box.reason = read.u8();
	const std::size_t count = read.count(10);
	if (!read.ok() || !box.number || box.reason > MostCoopMapUpdateReason || !count || count > MaximumCoopMapUpdateMercs)
		return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopMapUpdateMerc merc;
		merc.face = read.u16();
		merc.imp = read.flag();
		merc.life = read.u8();
		merc.lifeMax = read.u8();
		merc.bleeding = read.u8();
		merc.breathMax = read.u8();
		merc.morale = read.u8();
		merc.name = read.text(MaximumCoopMapUpdateName);
		// The bars are drawn from these: none taller than its place.
		if (!read.ok() || merc.lifeMax > 100 || merc.life > merc.lifeMax || merc.bleeding > merc.lifeMax ||
			merc.breathMax > 100 || merc.morale > 100) return false;
		box.mercs.push_back(std::move(merc));
	}
	if (!read.done()) return false;
	output = std::move(box);
	return true;
}

// Stock's question about a leaving merc's gear, in its own words: OK alone when there is
// nothing to choose, else a button for the sector they are in and one for the drop-off.
// An AIM merc who might stay after all has stock's Rehire button beside them.
struct CoopMapGearQuestion
{
	std::uint32_t question = 0;
	TacticalEntityId merc{};
	std::wstring text, here, dropOff;
	bool rehire = false;
	bool choice() const noexcept { return !dropOff.empty(); }
};
inline constexpr std::size_t MaximumCoopMapGearButton = 20;

// The answer names the place on the pressed button (nothing on OK and Rehire): the merc may
// have walked on, or the army may hold the airfield, since the button was drawn.
enum class CoopMapGearChoice : std::uint8_t { Here = 0, DropOff = 1, Rehire = 2 };
struct CoopMapGearAnswer
{
	std::uint32_t question = 0;
	CoopMapGearChoice choice = CoopMapGearChoice::Here;
	std::wstring place;
};

inline void WriteCoopMapMerc(CoopBookWriter& page, const TacticalEntityId& merc)
{
	page.u16(merc.slot);
	page.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopMapMerc(CoopBookReader& read) noexcept
{
	TacticalEntityId merc{};
	merc.slot = read.u16();
	merc.incarnation = read.u32();
	return merc;
}

inline void WriteCoopMapGearQuestion(CoopBookWriter& page, const CoopMapGearQuestion& gear)
{
	page.u32(gear.question);
	WriteCoopMapMerc(page, gear.merc);
	page.text(gear.text.c_str(), MaximumCoopMapNoticeText);
	page.text(gear.here.c_str(), MaximumCoopMapGearButton);
	page.text(gear.dropOff.c_str(), MaximumCoopMapGearButton);
	page.flag(gear.rehire);
}
inline bool ReadCoopMapGearQuestion(const std::vector<std::uint8_t>& bytes, CoopMapGearQuestion& output)
{
	CoopBookReader read(bytes);
	CoopMapGearQuestion gear;
	gear.question = read.u32();
	gear.merc = ReadCoopMapMerc(read);
	gear.text = read.text(MaximumCoopMapNoticeText);
	gear.here = read.text(MaximumCoopMapGearButton);
	gear.dropOff = read.text(MaximumCoopMapGearButton);
	gear.rehire = read.flag();
	if (!read.done() || !gear.question || !gear.merc.valid() || gear.text.empty() || gear.here.empty() != gear.dropOff.empty())
		return false;
	output = std::move(gear);
	return true;
}

inline void WriteCoopMapGearAnswer(CoopBookWriter& order, const CoopMapGearAnswer& answer)
{
	order.u32(answer.question);
	order.u8(static_cast<std::uint8_t>(answer.choice));
	order.text(answer.place.c_str(), MaximumCoopMapGearButton);
}
inline bool ReadCoopMapGearAnswer(const std::vector<std::uint8_t>& bytes, CoopMapGearAnswer& output)
{
	CoopBookReader read(bytes);
	CoopMapGearAnswer answer;
	answer.question = read.u32();
	const std::uint8_t choice = read.u8();
	answer.place = read.text(MaximumCoopMapGearButton);
	answer.choice = static_cast<CoopMapGearChoice>(choice);
	if (!read.done() || !answer.question || choice > static_cast<std::uint8_t>(CoopMapGearChoice::Rehire) ||
		(answer.choice == CoopMapGearChoice::DropOff && answer.place.empty()) ||
		(answer.choice == CoopMapGearChoice::Rehire && !answer.place.empty())) return false;
	output = std::move(answer);
	return true;
}

// Why stock would not let a click in the sleep column change anything.
enum class CoopMapSleepRefusal : std::uint8_t
{
	NotTired = 1,        // "%s isn't tired."
	OnTheMove = 2,       // "%s is on the move and can't sleep"
	TooTired = 3,        // "%s is too tired, try a little later."
	Driving = 4,         // "%s is driving."
	EnemiesInSector = 5  // the sector is not cleared
};
struct CoopMapSleeper
{
	TacticalEntityId merc{};
	CoopMapSleepRefusal why = CoopMapSleepRefusal::NotTired;
};
struct CoopMapState
{
	// Stock tells players who never hired anybody to go to AIM when they let time run.
	bool everHired = false;
	std::vector<CoopMapSleeper> sleepers;
	// The mercs whose contract is over and who wait for this player's word.
	std::vector<TacticalEntityId> ended;

	const CoopMapSleeper* sleeper(const TacticalEntityId& merc) const noexcept
	{
		for (const CoopMapSleeper& row : sleepers)
			if (row.merc == merc) return &row;
		return nullptr;
	}
};
inline constexpr std::size_t MaximumCoopMapStateMercs = 256;

inline void WriteCoopMapState(CoopBookWriter& page, const CoopMapState& state)
{
	page.flag(state.everHired);
	const std::size_t sleepers = (std::min)(state.sleepers.size(), MaximumCoopMapStateMercs);
	page.u16(static_cast<std::uint16_t>(sleepers));
	for (std::size_t i = 0; i < sleepers; ++i)
	{
		WriteCoopMapMerc(page, state.sleepers[i].merc);
		page.u8(static_cast<std::uint8_t>(state.sleepers[i].why));
	}
	const std::size_t ended = (std::min)(state.ended.size(), MaximumCoopMapStateMercs);
	page.u16(static_cast<std::uint16_t>(ended));
	for (std::size_t i = 0; i < ended; ++i) WriteCoopMapMerc(page, state.ended[i]);
}
inline bool ReadCoopMapState(const std::vector<std::uint8_t>& bytes, CoopMapState& output)
{
	CoopBookReader read(bytes);
	CoopMapState state;
	state.everHired = read.flag();
	const std::size_t sleepers = read.count(7);
	if (sleepers > MaximumCoopMapStateMercs) return false;
	for (std::size_t i = 0; i < sleepers; ++i)
	{
		CoopMapSleeper sleeper;
		sleeper.merc = ReadCoopMapMerc(read);
		const std::uint8_t why = read.u8();
		if (!read.ok() || !sleeper.merc.valid() || !why || why > static_cast<std::uint8_t>(CoopMapSleepRefusal::EnemiesInSector))
			return false;
		sleeper.why = static_cast<CoopMapSleepRefusal>(why);
		state.sleepers.push_back(sleeper);
	}
	const std::size_t ended = read.count(6);
	if (ended > MaximumCoopMapStateMercs) return false;
	for (std::size_t i = 0; i < ended; ++i)
	{
		const TacticalEntityId merc = ReadCoopMapMerc(read);
		if (!read.ok() || !merc.valid()) return false;
		state.ended.push_back(merc);
	}
	if (!read.done()) return false;
	output = std::move(state);
	return true;
}

// A squad standing in a sector and the sector it came from: where it would retreat to.
struct CoopMapRetreat
{
	std::uint8_t x = 0, y = 0, fromX = 0, fromY = 0;
	friend bool operator==(const CoopMapRetreat& left, const CoopMapRetreat& right) noexcept
	{
		return left.x == right.x && left.y == right.y && left.fromX == right.fromX && left.fromY == right.fromY;
	}
};
inline constexpr std::size_t MaximumCoopMapRetreats = 64;

// Only a neighbour can be retreated to; a squad that landed came from nowhere.
constexpr bool ValidCoopMapRetreat(const CoopMapRetreat& way) noexcept
{
	if (!ValidCoopMapSector(way.x, way.y) || !ValidCoopMapSector(way.fromX, way.fromY)) return false;
	const int dx = int(way.fromX) - int(way.x), dy = int(way.fromY) - int(way.y);
	return dx * dx + dy * dy == 1;
}
inline void WriteCoopMapRetreats(CoopBookWriter& page, const std::vector<CoopMapRetreat>& ways)
{
	const std::size_t count = (std::min)(ways.size(), MaximumCoopMapRetreats);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		page.u8(ways[i].x); page.u8(ways[i].y); page.u8(ways[i].fromX); page.u8(ways[i].fromY);
	}
}
inline bool ReadCoopMapRetreats(const std::vector<std::uint8_t>& bytes, std::vector<CoopMapRetreat>& output)
{
	CoopBookReader read(bytes);
	std::vector<CoopMapRetreat> ways;
	const std::size_t count = read.count(4);
	if (count > MaximumCoopMapRetreats) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopMapRetreat way;
		way.x = read.u8(); way.y = read.u8(); way.fromX = read.u8(); way.fromY = read.u8();
		if (!read.ok() || !ValidCoopMapRetreat(way)) return false;
		ways.push_back(way);
	}
	if (!read.done()) return false;
	output = std::move(ways);
	return true;
}
}

#endif
