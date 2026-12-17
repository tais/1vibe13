#ifndef MULTIPLAYER_COOP_CAMPAIGN_TEAM_H
#define MULTIPLAYER_COOP_CAMPAIGN_TEAM_H

#include "CoopSessionProtocol.h"
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// The player team as stock's strategic-map team list shows it (S2): every
// active OUR_TEAM soldier in soldier-slot order (stock's ReBuildCharactersList
// order before sorting), with what the list's columns, colours and sort
// methods read. Values are stock's own results on the server; the client
// only formats them in stock's tables. Full replacement, bounded.
inline constexpr const char* CoopCampaignTeamMessageName = "coop.campaign.team";
// Native player slots: up to 254 mercenaries and six vehicle actors.
inline constexpr std::size_t MaximumCoopCampaignTeamMembers = 260;
inline constexpr std::size_t CoopCampaignTeamHeaderSize = 80;
inline constexpr std::size_t CoopCampaignTeamMemberWireSize = 74;
// Stock's squads (NUMBER_OF_SQUADS) and the most soldiers one holds
// (NUMBER_OF_SOLDIERS_PER_SQUAD), for the squad box (S2d).
inline constexpr std::size_t CoopCampaignSquads = 40;
inline constexpr std::uint8_t CoopCampaignMostSquadSize = 10;
// Stock's last merc condition (the pre-battle panel's COND_DEAD).
inline constexpr std::uint8_t CoopCampaignMostCondition = 8;
inline constexpr std::size_t MaximumCoopCampaignTeamWireSize =
	CoopCampaignTeamHeaderSize + MaximumCoopCampaignTeamMembers * CoopCampaignTeamMemberWireSize;

struct CoopCampaignTeamMember
{
	TacticalEntityId actor{};
	std::uint16_t profile = 0;
	std::int8_t assignment = 0;            // stock bAssignment
	std::uint8_t x = 0, y = 0, z = 0;      // stock sSectorX/Y, bSectorZ (0 x/y: no sector)
	// The Destination column's sector (GetMapscreenMercDestinationString), 0 for blank.
	std::uint8_t destinationX = 0, destinationY = 0;
	std::uint8_t life = 0, lifeMax = 0;    // stock bLife, bLifeMax
	// The vehicle a VEHICLE assignment rides (stock iVehicleId + 1, 0 none) and its
	// type (pVehicleList's ubVehicleType), for the Assignment column and its sort.
	std::uint8_t vehicle = 0, vehicleType = 0;
	bool asleep = false;                   // stock fMercAsleep
	bool sleepChangeable = false;          // CanChangeSleepStatusForSoldier
	bool betweenSectors = false;           // stock fBetweenSectors
	bool facility = false;                 // a facility assignment: stock adds an asterisk
	bool timedContract = false;            // GetMapscreenMercDepartureString shows a time
	bool contractSortTimed = false;        // GetContractExpiryTime returns the end time
	bool assignmentDone = false;           // stock fDoneAssignmentAndNothingToDoFlag
	bool powLocationKnown = false;         // SOLDIER_MERC_POW_LOCATIONKNOWN
	bool destinationFromPath = false;      // the destination ends the merc's path (the sort's key)
	bool vehicleActor = false;             // SOLDIER_VEHICLE
	bool tacticalVehicle = false;          // a tactical vehicle (stock shows a dead one as "Wrecked")
	// The contract menu (S2b): an AIM merc (stock MERC_TYPE__AIM_MERC, whose
	// contract alone can be extended), a vehicle carrying passengers (stock's
	// CanExtendContractForCharSlot refuses it), and the prices CreateContractBox
	// lists for 1 day, 1 week and 2 weeks: the profile's salaries for an AIM
	// merc, 0 for everyone else.
	bool aimMerc = false;
	bool vehiclePassengers = false;
	std::array<std::uint32_t, 3> salary{};
	// The assignment menu (S2c): an escorted civilian (stock MERC_TYPE__EPC,
	// who gets stock's EPC box), the CoopCampaignAssignMenu checks, and a bit
	// per stat the merc could practise (CanCharacterTrainStat for TRAIN_SELF,
	// HEALTH..MEDICAL). Evaluated for a living merc who is no vehicle and no
	// POW; zero for everyone else.
	bool epc = false;
	std::uint16_t assignMenu = 0;
	std::uint16_t trainable = 0;
	// The squad box (S2d): stock's CanCharacterSquad for each squad the box
	// lists, as CoopCampaignSquadJoin values, for the same mercs as the
	// assignment menu's checks; NotListed past the listed squads and for
	// everyone else.
	std::array<std::uint8_t, CoopCampaignSquads> squadJoin{};
	// The militia box (S2e), for a merc who passes BasicCanCharacterTrainMilitia
	// (zero for everyone else): why stock's error report refuses training
	// (CoopCampaignMilitiaRefusal), the number its message prints (the trainer
	// slots for Trainers, the town for Full: 0 is no town, stock then names the
	// sector), and the fee stock's question asks for the merc's sector (0 paid).
	std::uint8_t militiaRefusal = 0, militiaValue = 0;
	std::uint32_t militiaFee = 0;
	std::int32_t contractEnd = 0;          // stock iEndofContractTime, in world minutes
	std::uint16_t contractDays = 0;        // stock iTotalContractLength
	// The Assignment column's training bar (DrawAssignment): progress of max.
	std::uint16_t progress = 0, progressMax = 0;
	// The pre-battle panel (S4a): stock's bBreath (its BP column), the
	// condition its COND column names (NativeSoldierConditionIndex, an index
	// of stock's pConditionStrings) and, while a battle waits for the
	// players, whether the merc is in it (PlayerMercInvolvedInThisCombat).
	std::uint8_t breath = 0, condition = 0;
	bool involved = false;
};

struct CoopCampaignTeam
{
	std::uint64_t sessionEpoch = 0, revision = 0;
	// Unavailable is an explicit replacement: never retain a stale team during
	// a native transition or a fault in the capture.
	bool available = false;
	std::uint16_t memberCount = 0;
	// The squad box (S2d): stock's squad size (gGameOptions.ubSquadSize), the
	// squads its box lists (GetLastSquadListedInSquadMenu + 1) and each
	// squad's headcount (NumberOfPeopleInSquad). Zero while unavailable.
	std::uint8_t squadSize = 0, squadLines = 0;
	std::array<std::uint8_t, CoopCampaignSquads> squadCount{};
	std::array<CoopCampaignTeamMember, MaximumCoopCampaignTeamMembers> members{};
};
using CoopCampaignTeamBytes = std::array<std::uint8_t, MaximumCoopCampaignTeamWireSize>;

// The assignment menu (S2c): stock's own checks behind its lines
// (HandleShadingOfLinesForAssignmentMenus and the repair menu's Items line),
// as bits of CoopCampaignTeamMember::assignMenu.
namespace CoopCampaignAssignMenu
{
inline constexpr std::uint16_t OnDuty = 1 << 0;       // CanCharacterOnDuty
inline constexpr std::uint16_t Doctor = 1 << 1;       // CanCharacterDoctor
inline constexpr std::uint16_t DoctorNoKit = 1 << 2;  // CanCharacterDoctorButDoesntHaveMedKit
inline constexpr std::uint16_t Patient = 1 << 3;      // CanCharacterPatient
inline constexpr std::uint16_t Repair = 1 << 4;       // CanCharacterRepair
inline constexpr std::uint16_t RepairNoKit = 1 << 5;  // CanCharacterRepairButDoesntHaveARepairkit
inline constexpr std::uint16_t RepairItems = 1 << 6;  // DoesCharacterHaveAnyItemsToRepair, every pass
inline constexpr std::uint16_t Practise = 1 << 7;     // CanCharacterPractise
inline constexpr std::uint16_t TrainMilitia = 1 << 8;       // CanCharacterTrainMilitia (S2e)
inline constexpr std::uint16_t TrainMilitiaBasic = 1 << 9;  // BasicCanCharacterTrainMilitia (S2e)
inline constexpr std::uint16_t All = (1 << 10) - 1;
}
// The militia box (S2e): stock's MilitiaTrainingRefusal codes, the checks
// CanCharacterTrainMilitiaWithErrorReport makes in its order.
namespace CoopCampaignMilitiaRefusal
{
inline constexpr std::uint8_t Allowed = 0;
inline constexpr std::uint8_t Enemies = 1;       // New113HAMMessage[5]
inline constexpr std::uint8_t NoVolunteers = 2;  // szSMilitiaResourceText[4]
inline constexpr std::uint8_t NoGuns = 3;        // szSMilitiaResourceText[5]
inline constexpr std::uint8_t Leadership = 4;    // New113HAMMessage[6]
inline constexpr std::uint8_t Loyalty = 5;       // zMarksMapScreenText[20]
inline constexpr std::uint8_t Full = 6;          // zMarksMapScreenText[21]
inline constexpr std::uint8_t Trainers = 7;      // gzLateLocalizedString[47]
}
// The squad box (S2d): stock's CanCharacterSquad results (CHARACTER_*_SQUAD,
// -6..1) plus 7, so that 0 can stand for a squad the box does not list.
namespace CoopCampaignSquadJoin
{
inline constexpr std::uint8_t NotListed = 0;
inline constexpr std::uint8_t AlreadyIn = 1;    // CHARACTER_CANT_JOIN_SQUAD_ALREADY_IN_IT
inline constexpr std::uint8_t SquadMoving = 2;  // CHARACTER_CANT_JOIN_SQUAD_SQUAD_MOVING
inline constexpr std::uint8_t Moving = 3;       // CHARACTER_CANT_JOIN_SQUAD_MOVING
inline constexpr std::uint8_t Vehicle = 4;      // CHARACTER_CANT_JOIN_SQUAD_VEHICLE
inline constexpr std::uint8_t TooFar = 5;       // CHARACTER_CANT_JOIN_SQUAD_TOO_FAR
inline constexpr std::uint8_t Full = 6;         // CHARACTER_CANT_JOIN_SQUAD_FULL
inline constexpr std::uint8_t Cannot = 7;       // CHARACTER_CANT_JOIN_SQUAD
inline constexpr std::uint8_t Can = 8;          // CHARACTER_CAN_JOIN_SQUAD
}
// Stock's trainable stats, HEALTH..MEDICAL (NUM_TRAINABLE_STATS).
inline constexpr std::uint8_t CoopCampaignTrainableStats = 9;
inline constexpr std::uint16_t CoopCampaignAllTrainableStats = (1 << CoopCampaignTrainableStats) - 1;

inline bool ValidCoopCampaignTeamSector(std::uint8_t x, std::uint8_t y) noexcept
{
	return x >= 1 && x <= 16 && y >= 1 && y <= 16;
}

inline bool ValidCoopCampaignTeam(const CoopCampaignTeam& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.memberCount > MaximumCoopCampaignTeamMembers ||
		(!value.available && value.memberCount)) return false;
	// The squad box: both or neither of its size and lines (a team captured
	// without them lists no squads), never while unavailable.
	if ((!value.squadSize) != (!value.squadLines) || value.squadSize > CoopCampaignMostSquadSize ||
		value.squadLines > CoopCampaignSquads || (!value.available && value.squadSize)) return false;
	for (const std::uint8_t count : value.squadCount)
		if (count > CoopCampaignMostSquadSize || (count && !value.available)) return false;
	for (std::size_t i = 0; i < value.memberCount; ++i)
	{
		const auto& member = value.members[i];
		// Soldier-slot order, one record per slot.
		if (!member.actor.valid() || (i && value.members[i - 1].actor.slot >= member.actor.slot)) return false;
		// A sector, or none (0, 0); spies' levels run 10 above stock's (SPY_LOCATION).
		if (member.x > 16 || member.y > 16 || (!member.x) != (!member.y) || member.z > 13) return false;
		if ((member.destinationX || member.destinationY) &&
			!ValidCoopCampaignTeamSector(member.destinationX, member.destinationY)) return false;
		if (member.destinationFromPath && !member.destinationX) return false;
		if (!member.vehicle && member.vehicleType) return false;
		if (member.contractDays > 10000) return false;
		if (member.vehiclePassengers && !member.vehicleActor) return false;
		for (const std::uint32_t price : member.salary)
			if (price > 0x7FFFFFFFu || (price && !member.aimMerc)) return false;
		if (member.assignMenu > CoopCampaignAssignMenu::All || member.trainable > CoopCampaignAllTrainableStats) return false;
		if ((member.assignMenu || member.trainable) && (member.vehicleActor || !member.life)) return false;
		for (std::size_t squad = 0; squad < CoopCampaignSquads; ++squad)
		{
			const std::uint8_t join = member.squadJoin[squad];
			if (join > CoopCampaignSquadJoin::Can ||
				(join && (squad >= value.squadLines || member.vehicleActor || !member.life))) return false;
		}
		// The militia box: stock's full check includes its basic one; a
		// reason, its number and a fee only for a merc who passes the basic
		// check, the number only for the two messages that print one.
		namespace Refusal = CoopCampaignMilitiaRefusal;
		const bool basic = (member.assignMenu & CoopCampaignAssignMenu::TrainMilitiaBasic) != 0;
		if ((member.assignMenu & CoopCampaignAssignMenu::TrainMilitia) && !basic) return false;
		if (member.militiaRefusal > Refusal::Trainers || member.militiaFee > 0x7FFFFFFFu) return false;
		if (!basic && (member.militiaRefusal || member.militiaValue || member.militiaFee)) return false;
		if (member.militiaValue && member.militiaRefusal != Refusal::Full && member.militiaRefusal != Refusal::Trainers)
			return false;
		// Stock's breath runs 0-100; its conditions run excellent (0) to dead
		// (8). A merc in the battle stands in a sector, not between two.
		if (member.breath > 100 || member.condition > CoopCampaignMostCondition ||
			(member.involved && (!member.x || member.betweenSectors || member.vehicleActor))) return false;
	}
	return true;
}

inline bool SameCoopCampaignTeamMember(const CoopCampaignTeamMember& a, const CoopCampaignTeamMember& b) noexcept
{
	return a.actor == b.actor && a.profile == b.profile && a.assignment == b.assignment && a.x == b.x && a.y == b.y &&
		a.z == b.z && a.destinationX == b.destinationX && a.destinationY == b.destinationY && a.life == b.life &&
		a.lifeMax == b.lifeMax && a.vehicle == b.vehicle && a.vehicleType == b.vehicleType && a.asleep == b.asleep &&
		a.sleepChangeable == b.sleepChangeable && a.betweenSectors == b.betweenSectors && a.facility == b.facility &&
		a.timedContract == b.timedContract && a.contractSortTimed == b.contractSortTimed &&
		a.assignmentDone == b.assignmentDone && a.powLocationKnown == b.powLocationKnown &&
		a.destinationFromPath == b.destinationFromPath && a.vehicleActor == b.vehicleActor &&
		a.tacticalVehicle == b.tacticalVehicle && a.aimMerc == b.aimMerc && a.vehiclePassengers == b.vehiclePassengers &&
		a.salary == b.salary && a.epc == b.epc && a.assignMenu == b.assignMenu && a.trainable == b.trainable &&
		a.squadJoin == b.squadJoin && a.militiaRefusal == b.militiaRefusal && a.militiaValue == b.militiaValue &&
		a.militiaFee == b.militiaFee &&
		a.contractEnd == b.contractEnd && a.contractDays == b.contractDays && a.progress == b.progress &&
		a.progressMax == b.progressMax && a.breath == b.breath && a.condition == b.condition && a.involved == b.involved;
}

inline bool SameCoopCampaignTeamContent(const CoopCampaignTeam& a, const CoopCampaignTeam& b) noexcept
{
	if (a.available != b.available || a.memberCount != b.memberCount || a.memberCount > MaximumCoopCampaignTeamMembers ||
		a.squadSize != b.squadSize || a.squadLines != b.squadLines || a.squadCount != b.squadCount)
		return false;
	for (std::size_t i = 0; i < a.memberCount; ++i)
		if (!SameCoopCampaignTeamMember(a.members[i], b.members[i])) return false;
	return true;
}

inline bool SameCoopCampaignTeam(const CoopCampaignTeam& a, const CoopCampaignTeam& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.revision == b.revision && SameCoopCampaignTeamContent(a, b);
}

// Variable length, bounded full replacement. No names, native pointers,
// padding or gameplay authority cross this channel: the client names a
// profile from its passive checkpoint view.
inline bool EncodeCoopCampaignTeam(const CoopCampaignTeam& value, CoopCampaignTeamBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopCampaignTeam(value)) return false;
	CoopCampaignTeamBytes bytes{};
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) bytes[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	bytes[0] = 'J'; bytes[1] = '2'; bytes[2] = 'T'; bytes[3] = 'M';
	put(4, CurrentProtocolVersion, 2); bytes[6] = 1; bytes[7] = value.available ? 1 : 0;
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.memberCount, 2);
	bytes[26] = value.squadSize; bytes[27] = value.squadLines;
	for (std::size_t squad = 0; squad < CoopCampaignSquads; ++squad) bytes[32 + squad] = value.squadCount[squad];
	std::size_t at = CoopCampaignTeamHeaderSize;
	for (std::size_t i = 0; i < value.memberCount; ++i, at += CoopCampaignTeamMemberWireSize)
	{
		const auto& m = value.members[i];
		put(at, m.actor.slot, 2); put(at + 2, m.actor.incarnation, 4); put(at + 6, m.profile, 2);
		bytes[at + 8] = static_cast<std::uint8_t>(static_cast<int>(m.assignment) + 128);
		bytes[at + 9] = static_cast<std::uint8_t>((m.asleep ? 1 : 0) | (m.sleepChangeable ? 2 : 0) |
			(m.betweenSectors ? 4 : 0) | (m.facility ? 8 : 0) | (m.timedContract ? 16 : 0) |
			(m.assignmentDone ? 32 : 0) | (m.powLocationKnown ? 64 : 0) | (m.destinationFromPath ? 128 : 0));
		bytes[at + 10] = m.x; bytes[at + 11] = m.y; bytes[at + 12] = m.z;
		bytes[at + 13] = m.destinationX; bytes[at + 14] = m.destinationY;
		bytes[at + 15] = m.life; bytes[at + 16] = m.lifeMax;
		bytes[at + 17] = m.vehicle; bytes[at + 18] = m.vehicleType;
		bytes[at + 19] = static_cast<std::uint8_t>((m.vehicleActor ? 1 : 0) | (m.contractSortTimed ? 2 : 0) |
			(m.tacticalVehicle ? 4 : 0) | (m.aimMerc ? 8 : 0) | (m.vehiclePassengers ? 16 : 0) | (m.epc ? 32 : 0) |
			(m.involved ? 64 : 0));
		put(at + 20, static_cast<std::uint32_t>(m.contractEnd), 4); put(at + 24, m.contractDays, 2);
		put(at + 26, m.progress, 2); put(at + 28, m.progressMax, 2); put(at + 30, m.assignMenu, 2);
		put(at + 32, m.salary[0], 4); put(at + 36, m.salary[1], 4); put(at + 40, m.salary[2], 4);
		put(at + 44, m.trainable, 2);
		bytes[at + 46] = m.militiaRefusal; bytes[at + 47] = m.militiaValue;
		// Two squads a byte, the lower squad in the low nibble.
		for (std::size_t squad = 0; squad < CoopCampaignSquads; ++squad)
			bytes[at + 48 + squad / 2] = static_cast<std::uint8_t>(bytes[at + 48 + squad / 2] |
				(m.squadJoin[squad] << (squad % 2 ? 4 : 0)));
		put(at + 48 + CoopCampaignSquads / 2, m.militiaFee, 4);
		bytes[at + 72] = m.breath; bytes[at + 73] = m.condition;
	}
	output = bytes; size = at;
	return true;
}

inline bool DecodeCoopCampaignTeam(const std::uint8_t* bytes, std::size_t size, CoopCampaignTeam& output) noexcept
{
	if (!bytes || size < CoopCampaignTeamHeaderSize || size > MaximumCoopCampaignTeamWireSize ||
		bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'T' || bytes[3] != 'M' || bytes[6] != 1 || bytes[7] > 1)
		return false;
	for (std::size_t at = 28; at < 32; ++at) if (bytes[at]) return false;
	for (std::size_t at = 32 + CoopCampaignSquads; at < CoopCampaignTeamHeaderSize; ++at) if (bytes[at]) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	CoopCampaignTeam value;
	value.sessionEpoch = get(8, 8); value.revision = get(16, 8); value.available = bytes[7] != 0;
	value.memberCount = static_cast<std::uint16_t>(get(24, 2));
	value.squadSize = bytes[26]; value.squadLines = bytes[27];
	for (std::size_t squad = 0; squad < CoopCampaignSquads; ++squad) value.squadCount[squad] = bytes[32 + squad];
	if (value.memberCount > MaximumCoopCampaignTeamMembers ||
		size != CoopCampaignTeamHeaderSize + value.memberCount * CoopCampaignTeamMemberWireSize) return false;
	std::size_t at = CoopCampaignTeamHeaderSize;
	for (std::size_t i = 0; i < value.memberCount; ++i, at += CoopCampaignTeamMemberWireSize)
	{
		if (bytes[at + 19] & ~127u) return false;
		auto& m = value.members[i];
		m.actor = {static_cast<std::uint16_t>(get(at, 2)), static_cast<std::uint32_t>(get(at + 2, 4))};
		m.profile = static_cast<std::uint16_t>(get(at + 6, 2));
		m.assignment = static_cast<std::int8_t>(static_cast<int>(bytes[at + 8]) - 128);
		const std::uint8_t flags = bytes[at + 9];
		m.asleep = (flags & 1) != 0; m.sleepChangeable = (flags & 2) != 0; m.betweenSectors = (flags & 4) != 0;
		m.facility = (flags & 8) != 0; m.timedContract = (flags & 16) != 0; m.assignmentDone = (flags & 32) != 0;
		m.powLocationKnown = (flags & 64) != 0; m.destinationFromPath = (flags & 128) != 0;
		m.x = bytes[at + 10]; m.y = bytes[at + 11]; m.z = bytes[at + 12];
		m.destinationX = bytes[at + 13]; m.destinationY = bytes[at + 14];
		m.life = bytes[at + 15]; m.lifeMax = bytes[at + 16];
		m.vehicle = bytes[at + 17]; m.vehicleType = bytes[at + 18];
		m.vehicleActor = (bytes[at + 19] & 1) != 0; m.contractSortTimed = (bytes[at + 19] & 2) != 0;
		m.tacticalVehicle = (bytes[at + 19] & 4) != 0; m.aimMerc = (bytes[at + 19] & 8) != 0;
		m.vehiclePassengers = (bytes[at + 19] & 16) != 0; m.epc = (bytes[at + 19] & 32) != 0;
		m.involved = (bytes[at + 19] & 64) != 0;
		m.contractEnd = static_cast<std::int32_t>(static_cast<std::uint32_t>(get(at + 20, 4)));
		m.contractDays = static_cast<std::uint16_t>(get(at + 24, 2));
		m.progress = static_cast<std::uint16_t>(get(at + 26, 2)); m.progressMax = static_cast<std::uint16_t>(get(at + 28, 2));
		for (std::size_t price = 0; price < m.salary.size(); ++price)
			m.salary[price] = static_cast<std::uint32_t>(get(at + 32 + 4 * price, 4));
		m.assignMenu = static_cast<std::uint16_t>(get(at + 30, 2)); m.trainable = static_cast<std::uint16_t>(get(at + 44, 2));
		for (std::size_t squad = 0; squad < CoopCampaignSquads; ++squad)
			m.squadJoin[squad] = static_cast<std::uint8_t>((bytes[at + 48 + squad / 2] >> (squad % 2 ? 4 : 0)) & 15);
		m.militiaRefusal = bytes[at + 46]; m.militiaValue = bytes[at + 47];
		m.militiaFee = static_cast<std::uint32_t>(get(at + 48 + CoopCampaignSquads / 2, 4));
		m.breath = bytes[at + 72]; m.condition = bytes[at + 73];
	}
	if (!ValidCoopCampaignTeam(value)) return false;
	output = value;
	return true;
}

inline const CoopCampaignTeamMember* FindCoopCampaignTeamMember(const CoopCampaignTeam& team, TacticalEntityId actor) noexcept
{
	for (std::size_t i = 0; i < team.memberCount && i < team.members.size(); ++i)
		if (team.members[i].actor == actor) return &team.members[i];
	return nullptr;
}

class CoopCampaignTeamLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopCampaignTeam& value() const noexcept { return value_; }
	// A captured team (any stamps) becomes the session's next revision when
	// its content changed.
	bool observe(CoopCampaignTeam captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision ? value_.revision : 1;
		if (!ValidCoopCampaignTeam(captured)) return false;
		if (value_.revision && !SameCoopCampaignTeamContent(value_, captured))
		{
			if (captured.revision == UINT64_MAX) return false;
			++captured.revision;
		}
		value_ = captured; return true;
	}
private:
	CoopCampaignTeam value_;
};
}
#endif
