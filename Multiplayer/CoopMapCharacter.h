#ifndef MULTIPLAYER_COOP_MAP_CHARACTER_H
#define MULTIPLAYER_COOP_MAP_CHARACTER_H

#include "CoopAssignments.h"
#include "CoopBook.h"
#include "CoopCampaignTeam.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter MapCharacter of the shared book (CoopBook.h): what stock's character panel on
// the strategic map shows of a merc and neither the team list (CoopCampaignTeam.h) nor the
// merc's sheet (CoopMercSheet.h) says, and one order for several mercs at once.
//
// Page 0 has a row for everybody on the team, written for one player: `mine` says that the
// merc obeys this player.
//
// The order (stock's selected mercs, SetAssignmentForList and its neighbours): what a player
// chose for one merc, and the others selected with that one. The server carries it out for
// the first merc exactly as if it were the only one; when that worked, it does the same for
// each of the others by the same rules. Whoever cannot is left as they are.
namespace CoopSession
{
inline constexpr std::uint8_t CoopMapCharacterPage = 0;

enum class CoopMapRepair : std::uint8_t { Items = 0, Robot, SamSite, Vehicle, Last = Vehicle };

struct CoopMapCharacter
{
	TacticalEntityId merc{};
	bool mine = false;
	std::uint8_t body = 0;                // stock's body type: only it tells a robot
	// What somebody who is a vehicle is: its place in stock's list + 1 (0: a person), and
	// its kind.
	std::uint8_t vehicle = 0, vehicleType = 0;
	// The second line under the assignment: a facility of this kind (-1 none), what is
	// trained, what is repaired, and the world minute somebody on the road arrives (0: not
	// on the road).
	std::int16_t facility = -1;
	std::uint8_t trainingStat = 0;
	CoopMapRepair repair = CoopMapRepair::Items;
	std::uint8_t repairVehicle = 0;       // stock's kind of the vehicle under repair
	std::uint32_t arrival = 0;
	// The money: what the profile asks for a day, a week and two weeks, how the contract was
	// extended last (stock's CONTRACT_EXTEND_...), and the deposit in stock's own sum.
	std::array<std::int32_t, 3> salary{};
	std::uint8_t lastContract = 0;
	std::int32_t depositSum = 0;
	bool insured = false, deposit = false;     // stock's two small icons
	// For somebody of M.E.R.C.: the day they started, and the days since they were paid.
	std::int32_t startDay = 0, unpaidDays = 0;
};
inline constexpr std::size_t CoopMapCharacterRowBytes = 6 + 1 + 3 + 2 + 1 + 1 + 1 + 4 + 12 + 1 + 4 + 1 + 4 + 4;

inline void WriteCoopMapCharacters(CoopBookWriter& page, const std::vector<CoopMapCharacter>& mercs)
{
	const std::size_t count = (std::min)(mercs.size(), MaximumCoopCampaignTeamMembers);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		const CoopMapCharacter& merc = mercs[i];
		page.u16(merc.merc.slot);
		page.u32(merc.merc.incarnation);
		page.flag(merc.mine);
		page.u8(merc.body);
		page.u8(merc.vehicle);
		page.u8(merc.vehicleType);
		page.i16(merc.facility);
		page.u8(merc.trainingStat);
		page.u8(static_cast<std::uint8_t>(merc.repair));
		page.u8(merc.repairVehicle);
		page.u32(merc.arrival);
		for (const std::int32_t sum : merc.salary) page.i32(sum);
		page.u8(merc.lastContract);
		page.i32(merc.depositSum);
		page.u8(static_cast<std::uint8_t>((merc.insured ? 1 : 0) | (merc.deposit ? 2 : 0)));
		page.i32(merc.startDay);
		page.i32(merc.unpaidDays);
	}
}

inline bool ReadCoopMapCharacters(const std::vector<std::uint8_t>& bytes, std::vector<CoopMapCharacter>& output)
{
	CoopBookReader read(bytes);
	std::vector<CoopMapCharacter> mercs;
	const std::size_t count = read.count(CoopMapCharacterRowBytes);
	if (count > MaximumCoopCampaignTeamMembers) return false;
	mercs.reserve(count);
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopMapCharacter merc;
		merc.merc.slot = read.u16();
		merc.merc.incarnation = read.u32();
		merc.mine = read.flag();
		merc.body = read.u8();
		merc.vehicle = read.u8();
		merc.vehicleType = read.u8();
		merc.facility = read.i16();
		merc.trainingStat = read.u8();
		const std::uint8_t repair = read.u8();
		merc.repairVehicle = read.u8();
		merc.arrival = read.u32();
		for (std::int32_t& sum : merc.salary) sum = read.i32();
		merc.lastContract = read.u8();
		merc.depositSum = read.i32();
		const std::uint8_t icons = read.u8();
		merc.startDay = read.i32();
		merc.unpaidDays = read.i32();
		if (!read.ok() || !merc.merc.valid() || merc.facility < -1 || icons > 3 ||
			(!merc.vehicle && merc.vehicleType) ||
			merc.trainingStat >= CoopCampaignTrainableStats || repair > static_cast<std::uint8_t>(CoopMapRepair::Last)) return false;
		merc.repair = static_cast<CoopMapRepair>(repair);
		merc.insured = (icons & 1) != 0;
		merc.deposit = (icons & 2) != 0;
		mercs.push_back(merc);
	}
	if (!read.done()) return false;
	output = std::move(mercs);
	return true;
}

// More than the map's team list shows at once, and few enough for one order.
inline constexpr std::size_t MaximumCoopMapGroup = 64;
inline constexpr std::uint16_t CoopMapGroupOrderKind = CoopBookOrderKind(CoopBookChapter::MapCharacter, 0);

enum class CoopMapGroupWork : std::uint8_t
{
	Assignment = 1,   // the campaign's plain assignments: kind and parameter (DedicatedCoopAssignment.h)
	Work,             // a line of the assignment menu (CoopAssignOrder, whose merc is the first)
	Contract,         // 1 a day, 2 a week, 3 two weeks: for everybody of AIM among them
	Last = Contract
};

// The parameter of militia training whose yes was to one question about the fees of every
// unpaid sector the selected stand in; 1 is a yes to the first merc's alone.
inline constexpr std::uint8_t CoopMapFeesOfAll = 2;

struct CoopMapGroupOrder
{
	CoopMapGroupWork what = CoopMapGroupWork::Assignment;
	TacticalEntityId first{};
	std::vector<TacticalEntityId> others;
	std::uint8_t kind = 0, parameter = 0;    // Assignment; Contract has its length in `kind`
	CoopAssignOrder work;                    // Work
};

inline void WriteCoopMapGroupOrder(CoopBookWriter& output, const CoopMapGroupOrder& order)
{
	output.u8(static_cast<std::uint8_t>(order.what));
	output.u16(order.first.slot);
	output.u32(order.first.incarnation);
	const std::size_t count = (std::min)(order.others.size(), MaximumCoopMapGroup);
	output.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		output.u16(order.others[i].slot);
		output.u32(order.others[i].incarnation);
	}
	if (order.what != CoopMapGroupWork::Work)
	{
		output.u8(order.kind);
		output.u8(order.parameter);
		return;
	}
	CoopBookWriter work;
	WriteCoopAssignOrder(work, order.work);
	output.raw(work.bytes().data(), work.size());
}

inline bool ReadCoopMapGroupOrder(const std::vector<std::uint8_t>& bytes, CoopMapGroupOrder& output)
{
	CoopBookReader read(bytes);
	CoopMapGroupOrder order;
	const std::uint8_t what = read.u8();
	order.first.slot = read.u16();
	order.first.incarnation = read.u32();
	const std::size_t count = read.count(6);
	if (!read.ok() || !what || what > static_cast<std::uint8_t>(CoopMapGroupWork::Last) || !order.first.valid() ||
		count > MaximumCoopMapGroup) return false;
	order.what = static_cast<CoopMapGroupWork>(what);
	for (std::size_t i = 0; i < count; ++i)
	{
		TacticalEntityId merc;
		merc.slot = read.u16();
		merc.incarnation = read.u32();
		// Nobody twice: the second time a sleeper would be woken up again.
		if (!read.ok() || !merc.valid() || merc == order.first ||
			std::find(order.others.begin(), order.others.end(), merc) != order.others.end()) return false;
		order.others.push_back(merc);
	}
	if (order.what != CoopMapGroupWork::Work)
	{
		order.kind = read.u8();
		order.parameter = read.u8();
		if (!read.done() || !order.kind || (order.what == CoopMapGroupWork::Contract && (order.kind > 3 || order.parameter)))
			return false;
		output = std::move(order);
		return true;
	}
	// The rest is the assignment order itself.
	constexpr std::size_t Before = 9, Each = 6;
	const std::size_t from = Before + count * Each;
	if (from >= bytes.size() || !ReadCoopAssignOrder({bytes.begin() + static_cast<std::ptrdiff_t>(from), bytes.end()}, order.work) ||
		order.work.merc != order.first) return false;
	output = std::move(order);
	return true;
}

// The answer is the first merc's own. A mark in front of its text says that some of the
// others could not do it: stock tells that in a box of its own.
inline constexpr wchar_t CoopMapGroupMark = L'\x01';
inline std::wstring JoinCoopMapGroupAnswer(const std::wstring& text, bool someCannot)
{
	return someCannot ? CoopMapGroupMark + text : text;
}
inline bool SplitCoopMapGroupAnswer(std::wstring& text)
{
	if (text.empty() || text.front() != CoopMapGroupMark) return false;
	text.erase(text.begin());
	return true;
}
}

#endif
