#ifndef COOP_CLIENT_MAP_GROUP_H
#define COOP_CLIENT_MAP_GROUP_H

#include <Engine/Adapters/JA2/StrategicGroup.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstdint>

namespace CoopSession
{
struct CoopAssignOrder;
struct CoopBookAnswer;
struct CoopCampaignGroups;
struct CoopCampaignTeam;
}
class FullEngineCoopClientMapTeam;

// Several mercs selected on the map's team list: what the player chooses for one of them
// goes to the server as one order for all of them (Multiplayer/CoopMapCharacter.h), and the
// server decides about each. Whoever sends an order for one merc asks here first.
enum class CoopClientMapGroupSent : std::uint8_t
{
	Alone,     // nobody else is selected with this merc: send the usual order
	Sent,
	NotNow     // it must wait (another order is on its way): leave the menu for another try
};

// Every frame: the list with the selected mercs while the map shows it, else null.
void FollowCoopClientMapGroup(const FullEngineCoopClientMapTeam* list) noexcept;

// The campaign's plain assignments (DedicatedCoopAssignment.h). Leaving somebody escorted
// behind and a dead merc's removal are never an order for several.
CoopClientMapGroupSent SendCoopClientMapGroupAssignment(TacticalEntityId merc, std::uint8_t kind, std::uint8_t parameter) noexcept;
// A line of the assignment menu that the server wrote. Paying a debt and the surgery
// before the work are for one.
CoopClientMapGroupSent SendCoopClientMapGroupWork(const CoopSession::CoopAssignOrder& order) noexcept;
// 1 a day, 2 a week, 3 two weeks, for those of A.I.M. among them who can have the menu.
CoopClientMapGroupSent SendCoopClientMapGroupContract(TacticalEntityId merc, std::uint8_t length,
	const CoopSession::CoopCampaignTeam& team) noexcept;

// The ways of all the others selected with this merc end too, wherever they are; `gone` is
// the squad whose own order went out. The orders go one by one while the map shows the list.
void EndCoopClientMapWays(TacticalEntityId merc, StrategicGroupId gone, const CoopSession::CoopCampaignGroups& groups) noexcept;
void SendCoopClientMapWays(const CoopSession::CoopCampaignGroups* groups) noexcept;

// The row in CoopClientBook.cpp.
bool TakeCoopClientMapGroupAnswer(const CoopSession::CoopBookAnswer& answer);

// The two reasons against a longer contract that a player can do something about
// (DedicatedCoopContractCode), or null.
constexpr const wchar_t* CoopClientContractRefusal(std::uint32_t code) noexcept
{
	constexpr std::uint32_t TooLittleMoney = 5, WillNotStay = 6;
	return code == WillNotStay ? L"The merc will not renew: a colleague, the losses, low morale or another job. Dismiss them to go on."
		: code == TooLittleMoney ? L"There is not enough money for that contract." : nullptr;
}

#endif
