#ifndef JA2_FULL_ENGINE_COOP_CLIENT_SCREEN_H
#define JA2_FULL_ENGINE_COOP_CLIENT_SCREEN_H

#include "FullEngineCoopClientPresentationControlFeedback.h"
#include "FullEngineCoopClientPresentationCommandFeedback.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/StrategicGroup.h>

#include "types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <Engine/Adapters/JA2/StrategicGroup.h>

struct FullEngineCoopClientCampaignControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, decision = 0;
	StrategicGroupId selected{};
	bool enabled = false;
	// Stock's YES/NO box asks about the time controls (S5d), awaiting an answer.
	bool timeLeadArmed = false;
};

// Copied local choices bound to the current authoritative strategic state.
// No live native group, map selection, clock or simulation state is exposed.
bool CaptureFullEngineCoopClientCampaignControls(FullEngineCoopClientCampaignControls& output) noexcept;

struct FullEngineCoopClientCampaignHireControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, economyRevision = 0, quoteRevision = 0;
	std::uint16_t profile = UINT16_MAX;
	std::uint8_t days = 7;
	bool buyGear = false;
	bool open = false, armed = false, enabled = false, canHire = false;
};
bool CaptureFullEngineCoopClientCampaignHireControls(FullEngineCoopClientCampaignHireControls& output) noexcept;
// The Laptop button opens stock's laptop. The installed probes that hire through the old text
// panel ask for it; it goes with them.
void UseFullEngineCoopClientHiringPanel(bool text) noexcept;

struct FullEngineCoopClientPresentationInventoryControls;

struct FullEngineCoopClientMedicalControls
{
	std::uint64_t sessionEpoch = 0, worldGeneration = 0, publicRevision = 0;
	std::uint64_t baselineId = 0, inventoryRevision = 0, outstandingCommandId = 0;
	TacticalEntityId medic{}, patient{};
	bool selecting = false, actionsEnabled = false;
};
// Copied current medical choices for observation, never input or native state.
// This does not synchronize/reset the controller: the input owner retains the
// responsibility for consuming a revoked medical frame before any handoff.
bool CaptureFullEngineCoopClientMedicalControls(FullEngineCoopClientMedicalControls& output) noexcept;

// Small allocation-free UI ledger for irreversible voluntary retirement.
// A first Alt+X down cannot confirm itself: X must be released before a
// later Alt+X down can commit. Repeats and multiple queued downs therefore remain
// harmless. The screen cancels this ledger on any mode/connection-state change.
class FullEngineCoopClientRetirementConfirmation final
{
public:
	static constexpr std::uint64_t FrameBudget = 180;

	bool pressLeave(std::uint64_t frame) noexcept
	{
		advance(frame);
		if (state_ == State::Armed)
		{
			cancel();
			return true;
		}
		if (state_ == State::Idle)
		{
			state_ = State::AwaitRelease;
			deadline_ = frame > UINT64_MAX - FrameBudget
				? UINT64_MAX : frame + FrameBudget;
		}
		return false;
	}

	void releaseLeave(std::uint64_t frame) noexcept
	{
		advance(frame);
		if (state_ == State::AwaitRelease) state_ = State::Armed;
	}

	void advance(std::uint64_t frame) noexcept
	{
		if (state_ != State::Idle && frame > deadline_) cancel();
	}

	void cancel() noexcept
	{
		state_ = State::Idle;
		deadline_ = 0;
	}

	bool pending() const noexcept { return state_ != State::Idle; }
	bool armed() const noexcept { return state_ == State::Armed; }

private:
	enum class State : std::uint8_t { Idle, AwaitRelease, Armed };
	State state_ = State::Idle;
	std::uint64_t deadline_ = 0;
};

// Consume the isolated co-op control vocabulary without invoking JA2's legacy
// tactical input handler. This is shared by the worldless INIT fallback and
// the renderer-only GAME_SCREEN path; every accepted action remains a server
// intent and never executes against the client's cold campaign.
void HandleFullEngineCoopClientInput() noexcept;

// A page, a box or a map stands before the battle, which stock shows as a screen of its own:
// no rain falls there.
bool FullEngineCoopClientBattleCovered() noexcept;
// The talk panel and the boxes of whoever speaks, beside which it goes on raining: how many
// of `places`.
inline constexpr std::size_t FullEngineCoopClientDryPlaces = 5;
std::size_t FullEngineCoopClientDryBoxes(SGPRect (&places)[FullEngineCoopClientDryPlaces]) noexcept;

// Re-establish the ordinary game pointer after either passive screen renders.
// This touches only cursor presentation, never legacy tactical hover/aim hooks.
// Failure is reported and must stop the client rather than leave blind input.
bool RefreshFullEngineCoopClientCursor() noexcept;
// The cursor the last refresh chose (FullEngineCoopClientCursorPolicy.h),
// for read-only diagnostics.
enum class FullEngineCoopClientCursor : std::uint8_t;
FullEngineCoopClientCursor GetFullEngineCoopClientCursorChoice() noexcept;
// What the last refresh drew on the cursor, stock's AP number and chance bar
// (slice 8; FullEngineCoopClientCursorDecoration.h), for read-only
// diagnostics.
struct FullEngineCoopClientCursorDecorationRecord;
void GetFullEngineCoopClientCursorDecoration(FullEngineCoopClientCursorDecorationRecord& record) noexcept;
class FullEngineCoopClientMapPlot;
// The strategic map's route plot (S1), for the test driver; null while the
// map is not shown.
const FullEngineCoopClientMapPlot* GetFullEngineCoopClientMapPlot() noexcept;
class FullEngineCoopClientMapEta;
// Stock's ETA box model (map E1), for the test driver; null while the map is not shown.
const FullEngineCoopClientMapEta* GetFullEngineCoopClientMapEta() noexcept;
class FullEngineCoopClientMapFilters;
// The map's filters (S6a), for the test driver; null while the map is not shown.
const FullEngineCoopClientMapFilters* GetFullEngineCoopClientMapFilters() noexcept;
class FullEngineCoopClientMapMessages;
// The map panel's message list (S3d), for the test driver; null while the
// panel is not shown.
const FullEngineCoopClientMapMessages* GetFullEngineCoopClientMapMessages() noexcept;
class FullEngineCoopClientMapTeam;
// Stock's team list beside the map (S2a), for the test driver; null while
// the list is not shown.
const FullEngineCoopClientMapTeam* GetFullEngineCoopClientMapTeam() noexcept;
class FullEngineCoopClientMapContract;
// Stock's contract menu from the list's contract column (S2b), for the test
// driver; null while the list is not shown.
const FullEngineCoopClientMapContract* GetFullEngineCoopClientMapContract() noexcept;
class FullEngineCoopClientMapAssign;
// Stock's assignment menu from the list's assignment column (S2c), for the
// test driver; null while the list is not shown.
const FullEngineCoopClientMapAssign* GetFullEngineCoopClientMapAssign() noexcept;
// The name a team member's row shows and sorts by: the profile's nickname,
// or for a vehicle its type's name cut to a soldier's name, as stock names
// the vehicle's soldier.
class FullEngineCoopClientRuntime;
namespace CoopSession { struct CoopCampaignTeamMember; }
bool FullEngineCoopClientMapTeamName(const FullEngineCoopClientRuntime& runtime,
	const CoopSession::CoopCampaignTeamMember& member, std::array<wchar_t, 32>& output) noexcept;

// Read-only campaign status overlay in the existing native tactical renderer.
void RenderFullEngineCoopClientCampaignStatus() noexcept;
// Everything that asks for an answer (stock's message boxes, the money box),
// last in the frame: over the merc's panel, which is painted every frame.
void RenderFullEngineCoopClientBoxes() noexcept;

// What stock's panels show now (CoopClientStockPanels.h). False: no world to show.
struct CoopClientStockPanelsView;
bool CaptureCoopClientStockPanelsView(CoopClientStockPanelsView& output) noexcept;

// Authority identity currently selected by the isolated co-op controller.
// Presentation adapters may use it for camera/panel focus only.
TacticalEntityId GetFullEngineCoopClientSelectedActor() noexcept;
// Which button of the co-op client's own panels and boxes is held down now, 0 for none:
// for stock's button sounds.
std::uint32_t GetFullEngineCoopClientHeldControl() noexcept;
// The NPC a talk click would address right now for the selected merc (11.4).
TacticalEntityId GetFullEngineCoopClientTalkTarget() noexcept;

bool CaptureFullEngineCoopClientPresentationInventoryControls(
	FullEngineCoopClientPresentationInventoryControls& output) noexcept;

// Stock's locked-door menu while it is open (11.2): the view it stays in,
// where the door was clicked and the rows' labels; closed otherwise.
struct FullEngineCoopClientDoorMenuView;
bool CaptureFullEngineCoopClientPresentationDoorMenu(FullEngineCoopClientDoorMenuView& output) noexcept;

// Captures only the synchronized controller's local presentation choices.
// The caller supplies the exact committed assignment/world identity and the
// pure feedback planner revalidates the resulting owned value against its
// snapshot before it can reach native rendering.
bool CaptureFullEngineCoopClientPresentationControlFeedback(
	std::uint64_t worldGeneration,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	FullEngineCoopClientPresentationControlFeedbackInput& output) noexcept;

// Returns the last request failure recorded by the isolated input owner. The
// failure is stamped with the committed world from which it was attempted and
// remains explicitly local; native presentation must never reinterpret it as
// an authoritative receipt. Failure leaves both outputs untouched.
bool CaptureFullEngineCoopClientPresentationLocalFailure(
	std::uint64_t& worldGeneration,
	FullEngineCoopClientPresentationLocalFailure& failure) noexcept;

// Render and handle the passive, worldless co-op fallback control surface.
// This remains an INIT_SCREEN child while exact geometry/proxy presentation is
// unavailable or being resynchronized.
void HandleFullEngineCoopClientScreen() noexcept;

// Stock's map screen over the loaded sector, for this player alone: opened by m and by
// the panel's Map button (false when stock would not go there now), and drawn instead of
// the tactical view while it is open.
bool OpenFullEngineCoopClientMapView() noexcept;
bool FullEngineCoopClientMapViewOpen() noexcept;
bool RenderFullEngineCoopClientMapView() noexcept;

struct FullEngineCoopClientSurrenderControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, offer = 0;
	bool enabled = false, pending = false;
};
bool CaptureFullEngineCoopClientSurrenderControls(FullEngineCoopClientSurrenderControls& output) noexcept;

// What somebody in the sector asks the squad (pay, an escort, treatment).
struct FullEngineCoopClientNpcQuestionControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, question = 0;
	bool enabled = false, pending = false;
};
bool CaptureFullEngineCoopClientNpcQuestionControls(FullEngineCoopClientNpcQuestionControls& output) noexcept;

// Stock's money box as the last frame drew it, with the middle of each button.
struct FullEngineCoopClientMoneyBoxControls
{
	bool shown = false;
	std::uint16_t source = 0xffff;  // the slot being split, 0xffff for the account
	std::uint32_t remaining = 0, removing = 0;
	std::int32_t left = 0, top = 0;
	std::array<std::array<std::int32_t, 2>, 4> buttons{};
};
FullEngineCoopClientMoneyBoxControls CaptureFullEngineCoopClientMoneyBoxControls() noexcept;

// Stock's pickup menu and stack popup as the last frame drew them.
struct FullEngineCoopClientItemListControls
{
	struct Line
	{
		std::uint16_t item = 0;     // 0: no such line
		std::uint8_t count = 0;
		bool chosen = false;
		std::array<std::int32_t, 2> at{};
	};
	std::uint32_t pile = 0;         // the things in the menu, 0 without it
	std::array<Line, 6> lines{};
	std::array<std::array<std::int32_t, 2>, 5> buttons{};  // OK, up, all, down, cancel
	std::uint16_t popupSlot = 0xffff;
	std::uint32_t cells = 0;        // of the popup, 0 without it
	std::array<std::array<std::int32_t, 2>, 8> cellAt{};
};
FullEngineCoopClientItemListControls CaptureFullEngineCoopClientItemListControls() noexcept;

struct FullEngineCoopClientBattleNoticeControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, notice = 0;
	unsigned kind = 0, x = 0, y = 0, z = 0, militiaLost = 0, enemiesKilled = 0;
	bool enabled = false, pending = false, sectorControlLost = false;
};
bool CaptureFullEngineCoopClientBattleNoticeControls(FullEngineCoopClientBattleNoticeControls& output) noexcept;

// Observation of the shared return from a secured, still-loaded sector.
// Stock's tactical UI message as the last frame drew it (10.6c), for
// read-only diagnostics: its box (x, y, width, height) and text as ASCII
// ('?' beyond); shown false once it is gone. Map-edge refusals and, since
// slice 8 part 5, the refusals a player can act on open it.
struct FullEngineCoopClientUiMessageView
{
	bool shown = false;
	std::array<std::int32_t, 4> box{};
	std::array<char, 192> text{};
};
void CaptureFullEngineCoopClientUiMessage(FullEngineCoopClientUiMessageView& output) noexcept;

struct FullEngineCoopClientReturnToMapControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0;
	std::uint32_t securedSector = 0;
	// The battle the squad may walk out of over the map's edge now (its world
	// generation); 0 in a secured sector.
	std::uint64_t battle = 0;
	bool armed = false, enabled = false, pending = false;
	bool exitArmed = false;
	StrategicGroupId exitGroup{};
	// Stock's exit arrow at a map edge, armed for the sector across it (1.3).
	bool edgeArmed = false;
	std::uint8_t edgeX = 0, edgeY = 0;
	// Stock's Alt+A auto-bandage question is up (5.6).
	bool bandageArmed = false;
	// Stock's tactical UI message as the last frame drew it (10.6c): its box
	// (x, y, width, height) and text as ASCII; shown false once it is gone.
	bool uiMessageShown = false;
	std::array<std::int32_t, 4> uiMessageBox{};
	std::array<char, 192> uiMessage{};
	// Stock's "Exiting Sector" menu as the last frame drew it (11.26): its box,
	// OK and Cancel (x, y, width, height), the words of its buttons and
	// options (the selected merc, the squad, the load) as ASCII and the
	// options' states; the exit tile it opened for (-1: a map edge), and
	// whether a taken exit waits for the merc walking onto that tile.
	bool menuShown = false;
	std::array<std::int32_t, 4> menuBox{};
	std::array<std::array<std::int32_t, 4>, 2> menuButtons{};
	std::array<std::array<char, 24>, 2> menuLabels{};
	std::array<std::array<char, 24>, 3> menuOptions{};
	std::array<bool, 3> menuOn{}, menuEnabled{};
	std::int32_t exitTile = -1;
	bool exitWalking = false;
	// This player looks at the map over the loaded sector; its small battle panel stands.
	bool mapView = false, mapPanel = false;
};
bool CaptureFullEngineCoopClientReturnToMapControls(FullEngineCoopClientReturnToMapControls& output) noexcept;

// Stock's talk panel as the last frame drew it (11.27a). Every box is
// [left, top, right, bottom] with both corners inside, as stock's mouse
// regions are; words are ASCII. "shaded" is stock's busy look (the menu
// shade, the rows answering nothing); the face is the big face's file.
struct FullEngineCoopClientTalkPanelControls
{
	bool shown = false;
	std::uint32_t conversation = 0;
	std::array<std::int32_t, 4> panel{};
	std::array<char, 32> name{};
	std::array<char, 32> face{};
	bool shaded = true;
	std::array<std::array<std::int32_t, 4>, 6> rows{};
	std::array<std::array<char, 24>, 6> words{};
	std::array<bool, 6> rowEnabled{}, rowLit{};
	std::array<std::int32_t, 4> done{};
	std::array<char, 24> doneWord{};
	bool doneEnabled = false, doneLit = false, donePressed = false;
	bool subtitleShown = false;
	std::array<std::int32_t, 4> subtitle{};
};
bool CaptureFullEngineCoopClientTalkPanel(FullEngineCoopClientTalkPanelControls& output) noexcept;
struct FullEngineCoopClientHandOverControls
{
	std::uint64_t sessionEpoch = 0;
	TacticalEntityId selected{}, armed{};
	bool enabled = false, pending = false;
};
// Driver evidence: the selected merc this player controls and the armed hand-over.
bool CaptureFullEngineCoopClientHandOverControls(FullEngineCoopClientHandOverControls& output) noexcept;

struct FullEngineCoopClientMeanwhileControls
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, notice = 0;
	unsigned scene = 0;
	bool enabled = false, pending = false;
};
bool CaptureFullEngineCoopClientMeanwhileControls(FullEngineCoopClientMeanwhileControls& output) noexcept;

#endif
