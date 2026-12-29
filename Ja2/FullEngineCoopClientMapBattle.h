#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_BATTLE_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_BATTLE_H

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTeam.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// Stock's pre-battle panel on the co-op client's strategic map (S4a): what
// it shows for a prepared battle and what its three buttons send
// (PreBattle Interface.cpp InitPreBattleInterface, RenderPreBattleInterface,
// RenderPBHeader). Pure: the server prepares the battle with stock's own
// rules and sends the counts and each merc's place in it.
namespace FullEngineCoopClientMapBattle
{
enum class Button : std::uint8_t { AutoResolve, GoToSector, Retreat };
inline constexpr std::size_t Buttons = 3;

// Stock's encounter codes (PreBattle Interface.h), checked by the panel.
namespace Code
{
inline constexpr std::uint8_t Invasion = 1, Encounter = 2, Ambush = 3, EnteringEnemySector = 4, CreatureAttack = 5,
	BloodcatAmbush = 6, EnteringBloodcatLair = 7, AmbushDeployment = 11, InvasionAirdrop = 12, ConcealInsertion = 13,
	BloodcatAttack = 14, ZombieAttack = 15, BanditAttack = 16, TransportIntercept = 17;
}

// The header RenderPBHeader prints for an encounter, and whether it blinks.
enum class Header : std::uint8_t
{
	None, Invasion, Encounter, Ambush, EnteringEnemySector, CreatureAttack, BloodcatAmbush, EnteringBloodcatLair,
	InvasionAirdrop, BloodcatRaid, ZombieRaid, BanditRaid
};
inline Header HeaderOf(std::uint8_t code) noexcept
{
	switch (code)
	{
		case Code::Invasion: return Header::Invasion;
		case Code::Encounter: case Code::TransportIntercept: case Code::ConcealInsertion: return Header::Encounter;
		case Code::Ambush: case Code::AmbushDeployment: return Header::Ambush;
		case Code::EnteringEnemySector: return Header::EnteringEnemySector;
		case Code::CreatureAttack: return Header::CreatureAttack;
		case Code::BloodcatAmbush: return Header::BloodcatAmbush;
		case Code::EnteringBloodcatLair: return Header::EnteringBloodcatLair;
		case Code::InvasionAirdrop: return Header::InvasionAirdrop;
		case Code::BloodcatAttack: return Header::BloodcatRaid;
		case Code::ZombieAttack: return Header::ZombieRaid;
		case Code::BanditAttack: return Header::BanditRaid;
		default: return Header::None;
	}
}
inline bool Blinks(Header header) noexcept
{
	return header == Header::Ambush || header == Header::CreatureAttack || header == Header::BloodcatAmbush ||
		header == Header::BloodcatRaid || header == Header::ZombieRaid || header == Header::BanditRaid;
}
// RenderPBHeader's blinking colour: white for two thirds of each second.
inline bool BlinkWhite(std::uint64_t milliseconds) noexcept { return milliseconds % 1000 < 667; }

// The label over the enemies' count (RenderPreBattleInterface).
enum class Foes : std::uint8_t { Enemies, Creatures, Bloodcats, Zombies, Bandits };
inline Foes FoesOf(std::uint8_t code) noexcept
{
	if (code == Code::CreatureAttack) return Foes::Creatures;
	if (code == Code::BloodcatAmbush || code == Code::EnteringBloodcatLair || code == Code::BloodcatAttack)
		return Foes::Bloodcats;
	if (code == Code::ZombieAttack) return Foes::Zombies;
	if (code == Code::BanditAttack) return Foes::Bandits;
	return Foes::Enemies;
}

// The panel stands while the front decision is a prepared battle on the map.
inline bool Shown(const CoopSession::CoopCampaignStatus* status) noexcept
{
	using namespace CoopSession;
	return status != nullptr && ValidCoopCampaignStatus(*status) && status->phase == CoopCampaignPhase::Strategic &&
		!status->meanwhile.id && status->arrival.decision && status->arrival.kind == CoopCampaignArrivalKind::Battle &&
		status->arrival.stage == CoopCampaignArrivalStage::Prepared;
}

// The buttons that work: stock's own choices for the battle
// (PrepareNativePreBattleActions), for a player who may act, with no request
// in flight and this battle the only decision waiting.
inline std::array<bool, Buttons> Enabled(const CoopSession::CoopCampaignStatus* status, bool usable, bool pending) noexcept
{
	if (!Shown(status) || !usable || pending || status->arrival.pendingCount != 1) return {};
	return {status->arrival.nativeAutoResolve, status->arrival.nativeEnterSector, status->arrival.nativeRetreat};
}

// What a working button sends: Go to Sector enters the battle (with stock's
// deployment when the battle has one), Retreat retreats. Autoresolve is no
// campaign action but an order over the shared book (CoopClientAutoResolve.h).
inline std::optional<CoopSession::CoopCampaignActionRequest> Press(Button button,
	const CoopSession::CoopCampaignStatus* status, bool usable, bool pending) noexcept
{
	const auto index = static_cast<std::size_t>(button);
	if (button == Button::AutoResolve || index >= Buttons || !Enabled(status, usable, pending)[index]) return {};
	using Action = CoopSession::CoopCampaignAction;
	CoopSession::CoopCampaignActionRequest request;
	request.decision = status->arrival.decision;
	request.action = button == Button::Retreat ? Action::RetreatArrival
		: status->arrival.nativePlacement ? Action::EnterArrivalSpread : Action::EnterArrivalForced;
	return request;
}

// Stock's question whether the militia in the neighbouring sectors join the
// battle (S4b): MilitiaHelpFromAdjacentSectors' YES/NO box, asked on the map
// before the battle is prepared. YES calls them in and NO fights without
// them, at once, as stock's MSCallBack takes the box's answer.
inline bool Asking(const CoopSession::CoopCampaignStatus* status) noexcept
{
	using namespace CoopSession;
	return status != nullptr && ValidCoopCampaignStatus(*status) && status->phase == CoopCampaignPhase::Strategic &&
		!status->meanwhile.id && status->arrival.decision && status->arrival.kind == CoopCampaignArrivalKind::Battle &&
		status->arrival.stage == CoopCampaignArrivalStage::ReinforcementsRequired;
}
inline std::optional<CoopSession::CoopCampaignActionRequest> Answer(bool yes,
	const CoopSession::CoopCampaignStatus* status, bool usable, bool pending) noexcept
{
	if (!Asking(status) || !usable || pending) return {};
	using Action = CoopSession::CoopCampaignAction;
	CoopSession::CoopCampaignActionRequest request;
	request.decision = status->arrival.decision;
	request.action = yes ? Action::AcceptReinforcements : Action::DeclineReinforcements;
	return request;
}

// Stock's question whether squads attack together (wall 2):
// PossibleToCoordinateSimultaneousGroupArrivals' YES/NO box, asked when a
// squad reaches hostiles while others are on their way there. YES waits for
// them and NO attacks at once, as PlanSimultaneousGroupArrivalCallback does.
inline bool Coordinating(const CoopSession::CoopCampaignStatus* status) noexcept
{
	using namespace CoopSession;
	return status != nullptr && ValidCoopCampaignStatus(*status) && status->phase == CoopCampaignPhase::Strategic &&
		!status->meanwhile.id && status->arrival.decision && status->arrival.kind == CoopCampaignArrivalKind::CoordinateAttack &&
		status->arrival.stage == CoopCampaignArrivalStage::Pending;
}
inline std::optional<CoopSession::CoopCampaignActionRequest> Coordinate(bool yes,
	const CoopSession::CoopCampaignStatus* status, bool usable, bool pending) noexcept
{
	if (!Coordinating(status) || !usable || pending) return {};
	using Action = CoopSession::CoopCampaignAction;
	CoopSession::CoopCampaignActionRequest request;
	request.decision = status->arrival.decision;
	request.action = yes ? Action::AcceptCoordination : Action::DeclineCoordination;
	return request;
}

// Stock's notice when a squad comes upon someone it has not spoken to in the
// wilderness (S4c): HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote's
// box, OK where the route ends and Continue or Stop on the way. OK and
// Continue go on as stock's callback does; Stop ends the route there.
inline bool Noticing(const CoopSession::CoopCampaignStatus* status) noexcept
{
	using namespace CoopSession;
	return status != nullptr && ValidCoopCampaignStatus(*status) && status->phase == CoopCampaignPhase::Strategic &&
		!status->meanwhile.id && status->arrival.decision && status->arrival.kind == CoopCampaignArrivalKind::WildernessNpc &&
		status->arrival.stage == CoopCampaignArrivalStage::Pending;
}
inline std::optional<CoopSession::CoopCampaignActionRequest> Notice(bool go,
	const CoopSession::CoopCampaignStatus* status, bool usable, bool pending) noexcept
{
	if (!Noticing(status) || !usable || pending || (!go && status->arrival.finalDestination)) return {};
	using Action = CoopSession::CoopCampaignAction;
	CoopSession::CoopCampaignActionRequest request;
	request.decision = status->arrival.decision;
	request.action = go ? Action::AcknowledgeArrival : Action::StopArrival;
	return request;
}

// The two lists: the living mercs (no vehicles), in slot order, those in the
// battle in the top list (stock asks PlayerMercInvolvedInThisCombat). Only a
// team that agrees with the battle's counts is listed, so a team from before
// the battle never splits the mercs wrongly.
struct Lists
{
	std::array<std::uint16_t, CoopSession::MaximumCoopCampaignTeamMembers> involved{}, uninvolved{};
	std::size_t involvedCount = 0, uninvolvedCount = 0;
	bool known = false;
};
inline Lists ListsOf(const CoopSession::CoopCampaignStatus* status, const CoopSession::CoopCampaignTeam* team) noexcept
{
	Lists lists;
	if (!Shown(status) || team == nullptr || !team->available || team->sessionEpoch != status->sessionEpoch) return lists;
	for (std::size_t index = 0; index < team->memberCount && index < team->members.size(); ++index)
	{
		const auto& member = team->members[index];
		if (!member.life || member.vehicleActor) continue;
		if (member.involved) lists.involved[lists.involvedCount++] = static_cast<std::uint16_t>(index);
		else lists.uninvolved[lists.uninvolvedCount++] = static_cast<std::uint16_t>(index);
	}
	lists.known = lists.involvedCount == status->arrival.involvedMercs && lists.uninvolvedCount == status->arrival.uninvolvedMercs;
	if (!lists.known) lists.involvedCount = lists.uninvolvedCount = 0;
	return lists;
}

// GetSoldierConditionInfo's HP figure.
inline unsigned HealthPercent(const CoopSession::CoopCampaignTeamMember& member) noexcept
{
	return member.lifeMax ? member.life * 100u / member.lifeMax : 0u;
}

// RenderPreBattleInterface's list layout, in panel rows of RowHeight below
// TopY: the involved rows first, the uninvolved block (its header and at
// least one row) at the bottom of the room, or straight after the involved
// rows when they need the room.
inline constexpr std::int32_t RowHeight = 10, TopY = 113, TopTextBuffer = 1, BottomHeight = 8;
inline constexpr std::int32_t UninvolvedRelevantHeight = 28, UninvolvedOffsetHeight = 7, Width = 261;
inline std::int32_t UninvolvedStart(std::size_t involved, std::size_t uninvolved, std::int32_t allowed) noexcept
{
	const auto participants = static_cast<std::int32_t>(involved) * RowHeight;
	const auto rest = UninvolvedRelevantHeight + static_cast<std::int32_t>(uninvolved ? uninvolved : 1) * RowHeight;
	return participants + rest >= allowed ? participants : allowed - rest;
}
// The height the two lists need (InitPreBattleInterface's ubDesiredListHeight): more than
// the room there is, and Page Up and Page Down scroll them.
inline std::int32_t WantedListHeight(std::size_t involved, std::size_t uninvolved) noexcept
{
	return static_cast<std::int32_t>(involved) * RowHeight + UninvolvedRelevantHeight +
		static_cast<std::int32_t>(uninvolved ? uninvolved : 1) * RowHeight;
}

// The words stock's Autoresolve button has for the mouse: why it can never work for this
// encounter, that it cannot yet, or what it does (InitPreBattleInterface).
enum class AutoResolveHelp : std::uint8_t { Disabled, NotInAmbush, Works };
inline AutoResolveHelp AutoResolveHelpOf(std::uint8_t code) noexcept
{
	switch (code)
	{
		case Code::EnteringEnemySector: case Code::EnteringBloodcatLair: case Code::ConcealInsertion:
			return AutoResolveHelp::Disabled;
		case Code::Ambush: case Code::BloodcatAmbush: case Code::AmbushDeployment: return AutoResolveHelp::NotInAmbush;
		default: return AutoResolveHelp::Works;
	}
}
}
#endif
