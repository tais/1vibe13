#include "DedicatedCoopConversation.h"
#include "DedicatedCoopShop.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorEmploymentTypes.h"
#include "interface Dialogue.h"
#include "Dialogue Control.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Simulation Commands.h"
#include "TacticalWorldAdapter.h"
#include "Isometric Utils.h"
#include "LOS.h"
#include "Militia Control.h"
#include "Overhead.h"
#include "NPC.h"
#include "PATHAI.H"
#include "ai.h"
#include "Civ Quotes.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Points.h"
#include "TacticalActorConditions.h"

namespace
{
// Somebody without a name says one line and no panel opens (StartCivQuote), or trades
// (DedicatedCoopShop). Whoever can be captured is asked what the merc wants of them, in a
// box on the player's own screen (CoopWorldUse.h).
bool SaysALine(TacticalActor& merc, TacticalActor& person) noexcept
{
	if (!IsValidTalkableNPC(person.identity().id(), FALSE, FALSE, TRUE)) return false;
	// A merchant who will not trade says so themselves (TacticalActorInteractions.cpp).
	if (person.interaction().isNonNpcTrader()) return true;
	if (GetCivType(&person) == CIV_TYPE_NA) return false;
	if ((gSkillTraitValues.fCOTurncoats || gGameExternalOptions.fEnemyCanSurrender ||
		gGameExternalOptions.fPlayerCanAsktoSurrender) && TacticalActorConditions::canBeCaptured(person)) return true;
	return person.aiBehavior().neutral() || person.roster().side() == merc.roster().side();
}

struct PendingRequest
{
	CoopSession::PeerIdentity peer{};
	TacticalEntityId merc{}, npc{};
} pendingRequest;
DedicatedCoopConversationState currentConversation;
}

bool DedicatedCoopTalkPanelOpen() noexcept
{
	return gfInTalkPanel != FALSE;
}

std::uint32_t DedicatedCoopTalkPanelParties() noexcept
{
	return static_cast<std::uint32_t>(gTalkPanel.ubCharNum) << 8 | gubSrcSoldierProfile;
}

bool CloseDedicatedCoopUnansweredPanel() noexcept
{
	if (!gfInTalkPanel || DialogueActive() || !DialogueQueueIsEmpty() || DedicatedCoopConversationStarting()) return false;
	return HandleTalkingMenuEscape(TRUE, FALSE) != FALSE && !gfInTalkPanel;
}

bool CaptureDedicatedCoopConversation(std::uint32_t conversation,
	const CoopSession::PeerIdentity& initiator, CoopSession::CoopConversation& output) noexcept
{
	if (!gfInTalkPanel || !conversation) return false;
	TacticalActor* const npc = FindSoldierByProfileID(gTalkPanel.ubCharNum, FALSE);
	// The other party is normally a player merc; scripted scenes pair two NPCs.
	TacticalActor* merc = gubSrcSoldierProfile != NO_PROFILE ? FindSoldierByProfileID(gubSrcSoldierProfile, TRUE) : nullptr;
	const bool npcSource = !merc && gubSrcSoldierProfile != NO_PROFILE;
	if (npcSource) merc = FindSoldierByProfileID(gubSrcSoldierProfile, FALSE);
	if (!npc || !merc || npc == merc) return false;
	CoopSession::CoopConversation value;
	value.conversation = conversation;
	value.npcProfile = gTalkPanel.ubCharNum;
	value.mercProfile = gubSrcSoldierProfile;
	value.npcSource = npcSource;
	value.npc = GetJa2TacticalEntityId(*npc);
	value.merc = GetJa2TacticalEntityId(*merc);
	value.initiator = initiator;
	value.speaking = DialogueActive() != FALSE || DialogueQueueIsEmpty() == FALSE;
	// The native subtitle is wide text; replicate UTF-16 code units, replacing
	// anything outside the basic plane, and stop at the bounded length.
	for (std::size_t i = 0; i < sizeof(gTalkPanel.zQuoteStr) / sizeof(gTalkPanel.zQuoteStr[0]) &&
		value.quoteLength < value.quote.size(); ++i)
	{
		const auto unit = static_cast<std::uint32_t>(gTalkPanel.zQuoteStr[i]);
		if (!unit) break;
		value.quote[value.quoteLength++] = unit > 0xFFFF || (unit >= 0xD800 && unit <= 0xDFFF) ? std::uint16_t('?')
			: static_cast<std::uint16_t>(unit);
	}
	if (!value.npc.incarnation || !value.merc.incarnation) return false;
	output = value;
	return true;
}

DedicatedCoopTalkCode PrepareDedicatedCoopTalk(TacticalEntityId actor, TacticalEntityId target,
	SimulationCommand& output) noexcept
{
	using Code = DedicatedCoopTalkCode;
	if (!IsJa2TacticalWorldLoaded()) return Code::WorldUnavailable;
	if (gfInTalkPanel || DedicatedCoopConversationStarting()) return Code::PanelBusy;
	if (DedicatedCoopShopKeeps(target)) return Code::PanelBusy;
	TacticalActor* const merc = ResolveJa2TacticalEntity(actor);
	if (!merc || !merc->roster().active() || !merc->roster().inSector() || merc->roster().team() != OUR_TEAM ||
		merc->vitals().health() < OKLIFE || merc->identity().profile() == NO_PROFILE) return Code::ActorUnavailable;
	TacticalActor* const npc = ResolveJa2TacticalEntity(target);
	// Of the players' own people only somebody they escort (IsValidTalkableNPC).
	if (!npc || npc == merc || !npc->roster().active() || !npc->roster().inSector() ||
		(npc->roster().team() == OUR_TEAM && npc->employment().mercenaryType() != MERC_TYPE__EPC) ||
		npc->vitals().health() < OKLIFE || npc->collapseState().tactical() ||
		(npc->identity().profile() == NO_PROFILE && !SaysALine(*merc, *npc))) return Code::TargetUnavailable;
	if (npc->position().level() != merc->position().level()) return Code::OutOfRange;
	const bool radio = RadioIsEquipped(merc) != FALSE;
	if (!(radio && npc->roster().team() == MILITIA_TEAM) &&
		!SoldierToSoldierLineOfSightTest(merc, npc, TRUE, CALC_FROM_ALL_DIRS)) return Code::NoSight;
	// A battle is fought in points; outside one, talking costs nothing.
	if (!EnoughPoints(merc, APBPConstants[AP_TALK], 0, FALSE)) return Code::TooFewPoints;
	// The militia hear a merc from farther away, and over a radio everybody does.
	const INT32 radius = npc->roster().team() == MILITIA_TEAM ? TACTICAL_RANGE : NPC_TALK_RADIUS;
	if (radio || PythSpacesAway(merc->position().gridNo(), npc->position().gridNo()) <= radius)
	{
		output = StartConversationCommand{actor, target, SimulationCommandSource::NetworkPeer};
		return Code::Prepared;
	}
	// Beyond the radius stock walks up first (HandleTalkInit; real time only):
	// to its talk spot in the merc's movement mode, with the talk pending
	// (MERC_TALK) until the merc arrives.
	if (IsJa2TacticalTurnBasedCombat()) return Code::OutOfRange;
	const UINT16 mode = merc->movement().mode();
	const INT32 spot = FindTalkApproachGrid(*merc, npc->position().gridNo(), mode, NPC_TALK_RADIUS - 1);
	if (TileIsOutOfBounds(spot)) return Code::NoPath;
	output = ApproachConversationCommand{actor, target, spot, mode, merc->movement().outOfActionPoints() != FALSE,
		SimulationCommandSource::NetworkPeer};
	return Code::Prepared;
}

void NoteDedicatedCoopConversationRequest(const CoopSession::PeerIdentity& peer,
	TacticalEntityId merc, TacticalEntityId npc) noexcept
{
	pendingRequest = {peer, merc, npc};
}

CoopSession::PeerIdentity TakeDedicatedCoopConversationRequest(TacticalEntityId merc, TacticalEntityId npc) noexcept
{
	const PendingRequest request = pendingRequest;
	pendingRequest = {};
	return request.merc == merc && request.npc == npc ? request.peer : CoopSession::PeerIdentity{};
}

TacticalEntityId DedicatedCoopTalkRequester(TacticalEntityId npc) noexcept
{
	return pendingRequest.npc == npc ? pendingRequest.merc : TacticalEntityId{};
}

void SetDedicatedCoopConversationState(const DedicatedCoopConversationState& state) noexcept
{
	currentConversation = state;
}

DedicatedCoopConversationState CurrentDedicatedCoopConversation() noexcept
{
	return currentConversation;
}
