#include "DedicatedCoopSpeech.h"

#include "DedicatedCoopConversation.h"
#include "DedicatedCoopShop.h"
#include "TacticalEntityHost.h"

#include "Dialogue Control.h"
#include "faces.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Interface Panels.h"
#include "Overhead.h"
#include "SkillCheck.h"
#include "Soldier macros.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "SpokenLineObserver.h"
#include "ScreenMessageObserver.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <exception>

extern INT16 gsExternPanelXPosition;
extern INT16 gsExternPanelYPosition;

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookChapter;
using CoopSession::CoopBookOrder;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopBookPublisher;
using CoopSession::CoopBookView;
using CoopSession::CoopBookWriter;
using CoopSession::CoopFaceSpots;
using CoopSession::CoopLineKind;
using CoopSession::CoopSpokenFace;
using CoopSession::CoopSpokenLine;
using CoopSession::MakeCoopBookAnswer;

namespace
{
using Clock = std::chrono::steady_clock;

struct Listener
{
	CoopSession::PeerIdentity player{};
	Clock::time_point seen{};
};
// Whoever got no page for so long has gone.
constexpr auto ListenerGone = std::chrono::seconds(2);

struct SpeechState
{
	CoopSession::CoopSpeechLedger ledger;
	std::vector<Listener> listeners;
	bool faultTold = false;
};

SpeechState& State() noexcept
{
	static SpeechState state;
	return state;
}

std::uint8_t Percent(int value) noexcept
{
	return static_cast<std::uint8_t>(value < 0 ? 0 : value > 100 ? 100 : value);
}

std::uint16_t Short(std::uint32_t value) noexcept
{
	return static_cast<std::uint16_t>((std::min)(value, std::uint32_t{0xFFFF}));
}

// InternalInitFace's letters for the big picture: Elliot loses his looks as the queen's
// temper runs out, and a camouflaged Tex has a painted face.
std::uint8_t BigPictureVariant(UINT8 profile) noexcept
{
	const bool painted = profile == TEX && (gGameOptions.fNewTraitSystem ?
		ProfileHasSkillTrait(TEX, RANGER_NT) : ProfileHasSkillTrait(TEX, CAMOUFLAGED_OT)) > 0;
	if (profile == ELLIOT)
	{
		const INT8 times = gMercProfiles[ELLIOT].bNPCData;
		if (times > 3 && times < 7) return 'a';
		if (times > 6 && times < 10) return 'b';
		if (times > 9 && times < 13) return 'c';
		if (times > 12 && times < 16) return 'd';
		if (times == 17) return 'e';
	}
	return painted ? 'c' : 0;
}

CoopSpokenFace FaceOf(UINT8 profile, const TacticalActor* soldier) noexcept
{
	CoopSpokenFace face;
	if (profile == NO_PROFILE || profile >= NUM_PROFILES) return face;
	const MERCPROFILESTRUCT& person = gMercProfiles[profile];
	face.family = person.Type == PROFILETYPE_IMP ? 2 : 1;
	face.index = profile >= 151 && profile <= 154 ? 151 : person.ubFaceIndex;
	face.variant = BigPictureVariant(profile);
	if (soldier && gGameExternalOptions.fShowCamouflageFaces)
	{
		const auto& camouflage = soldier->camouflage();
		if (camouflage.snowApplied() > 0) face.camouflage = 4;
		else if (camouflage.desertApplied() > 0) face.camouflage = 3;
		else if (camouflage.urbanApplied() > 0) face.camouflage = 2;
		else if (camouflage.jungleApplied() > 0) face.camouflage = 1;
	}
	face.blinkEvery = Short(person.uiBlinkFrequency);
	face.expressionEvery = Short(person.uiExpressionFrequency);
	// GetFaceRelativeCoordinates.
	face.bigSpots = {person.usEyesX, person.usEyesY, person.usMouthX, person.usMouthY};
	face.smallSpots = face.bigSpots;
	for (const RPC_SMALL_FACE_VALUES& values : gRPCSmallFaceValues)
		if (values.FaceIndex == profile && values.uiIndex != 65535)
			face.smallSpots = {static_cast<std::uint16_t>(values.bEyesX), static_cast<std::uint16_t>(values.bEyesY),
				static_cast<std::uint16_t>(values.bMouthX), static_cast<std::uint16_t>(values.bMouthY)};
	return face;
}

}

CoopSpokenFace DedicatedCoopFaceOf(std::uint8_t profile) noexcept
{
	return FaceOf(profile, nullptr);
}

namespace
{
// RenderFaceOverlay's bars and, when it is not the loaded one, their sector.
void DescribeSoldier(const TacticalActor& soldier, CoopSpokenLine& line)
{
	line.here = true;
	line.name = soldier.identity().name();
	line.speaker = GetJa2TacticalEntityId(soldier);
	const auto& vitals = soldier.vitals();
	line.life = Percent(vitals.health());
	line.lifeMax = Percent(vitals.maximumHealth());
	line.bleeding = Percent(vitals.bleeding());
	line.breath = Percent(vitals.breath());
	line.breathMax = Percent(vitals.maximumBreath());
	line.morale = Percent(soldier.morale().morale());
	line.grid = soldier.position().gridNo();
	line.level = soldier.position().level();
	const auto& at = soldier.deployment();
	if (at.sectorX() != gWorldSectorX || at.sectorY() != gWorldSectorY || at.sectorZ() != gbWorldSectorZ ||
		at.isBetweenSectors())
	{
		CHAR16 sector[50] = {};
		GetSectorIDString(at.sectorX(), at.sectorY(), at.sectorZ(), sector, FALSE);
		line.place = sector;
	}
}

// Nothing said may stop the game: a line that cannot be told is told in the log, once.
template <class Work>
void Guarded(Work&& work) noexcept
{
	try { work(); }
	catch (const std::exception& error)
	{
		if (!State().faultTold) std::fprintf(stderr, "[dedicated] a spoken line could not be passed on: %s\n", error.what());
		State().faultTold = true;
	}
	catch (...) { State().faultTold = true; }
}

void Say(CoopSpokenLine&& line)
{
	line.milliseconds = (std::min)((std::max)(line.milliseconds, std::uint32_t{1}), CoopSession::MaximumCoopSpokenMilliseconds);
	(void)State().ledger.say(std::move(line));
}

void LineStarted(const SpokenLine& said)
{
	Guarded([&] {
		CoopSpokenLine line;
		switch (said.ubHandler)
		{
			case DIALOGUE_TACTICAL_UI: line.kind = CoopLineKind::Merc; break;
			case DIALOGUE_NPC_UI: line.kind = CoopLineKind::Panel; break;
			case DIALOGUE_EXTERNAL_NPC_UI: line.kind = CoopLineKind::Outside; break;
			case DIALOGUE_SHOPKEEPER_UI: line.kind = CoopLineKind::Shop; break;
			// The laptop's video calls have pages of their own.
			default: return;
		}
		line.profile = said.ubProfile;
		line.quote = gTacticalStatus.ubLastQuoteSaid;
		line.milliseconds = said.uiDuration;
		if (said.ubProfile != NO_PROFILE && said.ubProfile < NUM_PROFILES) line.name = gMercProfiles[said.ubProfile].zNickname;
		// Stock's box asks for anybody with this profile, also the dead and the others' people.
		const TacticalActor* const soldier = said.pSoldier || said.ubProfile == NO_PROFILE ? said.pSoldier :
			FindSoldierByProfileID(said.ubProfile, FALSE);
		if (soldier) DescribeSoldier(*soldier, line);
		line.face = FaceOf(said.ubProfile, soldier);
		line.text = std::wstring(L"\"") + said.pText + L"\"";
		for (const CHAR8* const voice : said.pVoices)
			if (voice && CoopSession::ValidCoopVoicePath(voice)) line.voices.emplace_back(voice);
		line.mapX = gsExternPanelXPosition;
		line.mapY = gsExternPanelYPosition;
		Say(std::move(line));
	});
}

void LineEnded(BOOLEAN cut)
{
	Guarded([&] { State().ledger.over(cut != FALSE); });
}

void BoxShown(TacticalActor* speaker, const CHAR16* text, UINT32 duration, UINT8 raise)
{
	Guarded([&] {
		CoopSpokenLine line;
		line.kind = CoopLineKind::Box;
		line.profile = speaker->identity().profile();
		line.speaker = GetJa2TacticalEntityId(*speaker);
		line.milliseconds = duration;
		line.text = text;
		line.grid = speaker->position().gridNo();
		line.level = speaker->position().level();
		line.raise = raise;
		Say(std::move(line));
	});
}

void BoxEnded(BOOLEAN cut)
{
	Guarded([&] { State().ledger.boxOver(cut != FALSE); });
}

constexpr SpokenLineObserver Observer{&LineStarted, &LineEnded, &BoxShown, &BoxEnded};

std::vector<CoopSession::PeerIdentity> CurrentListeners(Clock::time_point now)
{
	auto& listeners = State().listeners;
	listeners.erase(std::remove_if(listeners.begin(), listeners.end(),
		[&](const Listener& listener) { return now - listener.seen > ListenerGone; }), listeners.end());
	std::vector<CoopSession::PeerIdentity> players;
	for (const Listener& listener : listeners) players.push_back(listener.player);
	return players;
}

std::vector<TacticalEntityId> MutedMercs()
{
	std::vector<TacticalEntityId> muted;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const merc = GetJa2SoldierRepository().resolve(id.i);
		if (!merc || !merc->roster().active() || !(merc->status().flags() & SOLDIER_MUTE)) continue;
		const TacticalEntityId identity = GetJa2TacticalEntityId(*merc);
		if (identity.valid()) muted.push_back(identity);
	}
	std::sort(muted.begin(), muted.end());
	return muted;
}
}

CoopSpokenFace DedicatedCoopFaceOf(std::uint8_t profile, const TacticalActor* soldier) noexcept
{
	return FaceOf(profile, soldier);
}

void BindDedicatedCoopSpeech() noexcept
{
	SetSpokenLineObserver(&Observer);
}

void UnbindDedicatedCoopSpeech() noexcept
{
	SetSpokenLineObserver(nullptr);
	Guarded([] {
		State().ledger.over(true);
		State().ledger.boxOver(true);
		State().listeners.clear();
	});
}

void WriteDedicatedCoopSpeech(const CoopBookView& view, CoopBookPublisher& book)
{
	SpeechState& state = State();
	const auto now = Clock::now();
	const auto known = std::find_if(state.listeners.begin(), state.listeners.end(),
		[&](const Listener& listener) { return listener.player == view.player; });
	if (known == state.listeners.end()) state.listeners.push_back({view.player, now});
	else known->seen = now;

	CoopBookWriter head;
	CoopSession::WriteCoopSpeechHead(state.ledger.head(), head);
	(void)book.write(CoopBookChapter::Speech, CoopSession::CoopSpeechHeadPage, head.bytes());
	CoopBookWriter muted;
	CoopSession::WriteCoopMutedMercs(MutedMercs(), muted);
	(void)book.write(CoopBookChapter::Speech, CoopSession::CoopSpeechMutedPage, muted.bytes());
	std::uint8_t number = CoopSession::CoopSpeechFirstLinePage;
	for (const auto& page : state.ledger.pages()) (void)book.write(CoopBookChapter::Speech, number++, page);
}

CoopBookAnswer RunDedicatedCoopEndLine(const CoopBookView& view, const CoopBookOrder& order)
{
	std::uint32_t number = 0;
	if (!CoopSession::ReadCoopEndLine(order.bytes, number)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	const DedicatedCoopConversationState panel = CurrentDedicatedCoopConversation();
	const bool usesPanel = panel.conversation && CoopSession::CoopConversationUseFor(panel.initiator, panel.npcSource,
		view.player, view.controls(panel.merc), panel.unanswered) != CoopSession::CoopConversationUse::None;
	SpeechState& state = State();
	const bool usesIt = state.ledger.talkingKind() == CoopLineKind::Shop ? DedicatedCoopShopIsFor(view.player) : usesPanel;
	// Stock keeps a line for half a second at least, so this may leave it running.
	if (state.ledger.skip(number, view.player, usesIt, CurrentListeners(Clock::now())) && DialogueActive())
		DialogueAdvanceSpeech();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer RunDedicatedCoopMuteMerc(const CoopBookView& view, const CoopBookOrder& order)
{
	TacticalEntityId identity;
	bool mute = false;
	if (!CoopSession::ReadCoopMuteMerc(order.bytes, identity, mute)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.tactical) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* const merc = view.controls(identity) ? ResolveJa2TacticalEntity(identity) : nullptr;
	if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM)
		return MakeCoopBookAnswer(CoopBookOutcome::Refused);
	// The words go into the message history, where stock puts them.
	if (((merc->status().flags() & SOLDIER_MUTE) != 0) != mute) MuteMerc(merc, mute);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

namespace
{
// Dmitri has no quote for this: stock writes a line in a box on the screen of whoever
// clicked, and here that is the player who gave the order.
class ShortAnswer
{
public:
	ShortAnswer() noexcept { Words()[0] = L'\0'; SetScreenFeedbackObserver(&Take); }
	~ShortAnswer() { SetScreenFeedbackObserver(nullptr); }
	ShortAnswer(const ShortAnswer&) = delete;
	ShortAnswer& operator=(const ShortAnswer&) = delete;
	const wchar_t* text() const noexcept { return Words()[0] ? Words().data() : nullptr; }
private:
	static std::array<wchar_t, 256>& Words() noexcept
	{
		static std::array<wchar_t, 256> words{};
		return words;
	}
	static void Take(const CHAR16* text)
	{
		std::array<wchar_t, 256>& words = Words();
		std::size_t length = 0;
		for (; text && text[length] && length + 1 < words.size(); ++length) words[length] = text[length];
		words[length] = L'\0';
	}
};
}

CoopBookAnswer RunDedicatedCoopTalkToTeammate(const CoopBookView& view, const CoopBookOrder& order)
{
	TacticalEntityId who, whom;
	if (!CoopSession::ReadCoopTalkToTeammate(order.bytes, who, whom)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.tactical) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	TacticalActor* const merc = view.controls(who) ? ResolveJa2TacticalEntity(who) : nullptr;
	TacticalActor* const teammate = ResolveJa2TacticalEntity(whom);
	if (!merc || !teammate) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	if (!OK_CONTROLLABLE_MERC(merc) || AM_A_ROBOT(merc) || teammate->roster().team() != OUR_TEAM || !teammate->roster().inSector() ||
		AM_AN_EPC(teammate) || !IsValidTalkableNPC(teammate->identity().id(), FALSE, TRUE, FALSE))
		return MakeCoopBookAnswer(CoopBookOutcome::Refused);
	// Everybody hears it: the answers of a hundred clicks would hold up what others have to say.
	if (DialogueQueueLines() > 1) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	const ShortAnswer said;
	const std::wstring whyNot = TalkToTeammate(*merc, *teammate);
	if (!whyNot.empty()) return MakeCoopBookAnswer(CoopBookOutcome::Refused, whyNot.c_str());
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, said.text());
}
