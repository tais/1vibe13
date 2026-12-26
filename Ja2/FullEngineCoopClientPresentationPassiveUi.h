#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_PASSIVE_UI_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_PASSIVE_UI_H

#include "FullEngineCoopClientPresentationCommandFeedback.h"
#include "FullEngineCoopClientPresentationControlFeedback.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientDamagePolicy.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// Renderer-only projection of one authority-published actor.  The passive UI
// owns these values; it never retains a pointer into the replica snapshot.
enum class FullEngineCoopClientPassiveMarkerKind : std::uint8_t
{
	Friendly,
	Assigned,
	Hostile
};

struct FullEngineCoopClientPassiveMarker
{
	TacticalEntityId actor;
	std::int32_t grid = -1;
	std::int8_t level = 0;
	std::uint8_t team = 0;
	bool hostile = false;
	FullEngineCoopClientPassiveMarkerKind kind =
		FullEngineCoopClientPassiveMarkerKind::Friendly;
	bool selected = false;
	bool targeted = false;

	bool operator==(const FullEngineCoopClientPassiveMarker& other) const noexcept
	{
		return actor == other.actor && grid == other.grid &&
			level == other.level && team == other.team &&
			hostile == other.hostile && kind == other.kind &&
			selected == other.selected && targeted == other.targeted;
	}
};

// Presentation-owned copy of one authority-published door identity.  The
// structure id and state remain paired with the base grid so a local marker
// can never silently follow a swapped open/closed partner structure.
struct FullEngineCoopClientPassiveDoorMarker
{
	std::int32_t baseGrid = -1;
	std::uint16_t structureId = 0;
	bool open = false;
	bool selected = false;

	bool operator==(
		const FullEngineCoopClientPassiveDoorMarker& other) const noexcept
	{
		return baseGrid == other.baseGrid &&
			structureId == other.structureId && open == other.open &&
			selected == other.selected;
	}
};

// The smallest panel stock has below the world (the team panel of 640x480, up to its last
// face): a layout with less is one from before the game's own start.
inline constexpr std::int32_t FullEngineCoopClientPassiveUiMinimumPanelWidth = 503;
inline constexpr std::int32_t FullEngineCoopClientPassiveUiMinimumPanelHeight = 116;

// A damage number placed on screen (10.6b): where its text starts and how
// much life the actor lost while it shows (below zero: won back).
struct FullEngineCoopClientPassiveDamageNumber
{
	TacticalEntityId actor;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int32_t damage = 0;
	bool hidden = false;
};

struct FullEngineCoopClientPassiveDamageNumbers
{
	std::size_t count = 0;
	std::array<FullEngineCoopClientPassiveDamageNumber, FullEngineCoopClientDamageNumbers> numbers{};
};

struct FullEngineCoopClientPassiveUiModel
{
	std::uint64_t worldGeneration = 0;
	TacticalWorldDimensions dimensions;
	TacticalMapAssetKey mapAssetKey;
	TacticalEntityId selectedActor;
	std::vector<FullEngineCoopClientPassiveMarker> markers;
	std::vector<FullEngineCoopClientPassiveDoorMarker> doors;
	FullEngineCoopClientPresentationCommandFeedbackTextPlan commandFeedback;
	FullEngineCoopClientPresentationControlFeedbackPlan controlFeedback;
	// The drawn actor under the mouse and its label (10.5b); none when the
	// actor id is invalid.
	FullEngineCoopClientHoverLabel hover;
	// The damage numbers floating over hurt actors (10.6b).
	FullEngineCoopClientPassiveDamageNumbers damage;
};

enum class FullEngineCoopClientPassiveUiModelResult : std::uint8_t
{
	Success,
	InvalidSnapshot,
	InvalidAssignments,
	TooManyMarkers,
	AllocationFailure
};

// Strongly transactional and bounded by the co-op wire ceilings. Only active,
// in-sector actors with a renderer pose become pins; every assignment must
// resolve to one exact same-team actor.
FullEngineCoopClientPassiveUiModelResult
BuildFullEngineCoopClientPassiveUiModel(
	const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	TacticalEntityId selectedActor,
	FullEngineCoopClientPassiveUiModel& output) noexcept;

struct FullEngineCoopClientPassiveUiRect
{
	std::int32_t left = 0;
	std::int32_t top = 0;
	std::int32_t right = 0;  // exclusive
	std::int32_t bottom = 0; // exclusive

	bool valid() const noexcept
	{
		return left >= 0 && top >= 0 && right > left && bottom > top;
	}
};

struct FullEngineCoopClientPassiveUiLayout
{
	std::int32_t screenWidth = 0;
	std::int32_t screenHeight = 0;
	FullEngineCoopClientPassiveUiRect panel;
	FullEngineCoopClientPassiveUiRect radar;

	bool valid() const noexcept;
};

struct FullEngineCoopClientPassiveUiProjection
{
	FullEngineCoopClientPassiveUiRect radar;
	double scaleX = 0.0;
	double scaleY = 0.0;
	// Where map cell (0, 0) is on a radar of the whole map, before scaling.
	std::int32_t markerOriginX = 0;
	std::int32_t markerOriginY = 0;
	// Presentation-owned local camera state, in JA2 world-pixel coordinates.
	std::int32_t cameraCenterX = 0;
	std::int32_t cameraCenterY = 0;
	std::int32_t viewportWidth = 0;
	std::int32_t viewportHeight = 0;

	bool valid() const noexcept;
};

struct FullEngineCoopClientPassiveUiPoint
{
	std::int32_t x = 0;
	std::int32_t y = 0;
};

// The panels themselves are stock's own (CoopClientStockPanels.h); only what floats over
// the battle is drawn here: the label of who is under the mouse and the damage numbers.
struct FullEngineCoopClientPassiveUiServices
{
	using RenderOverlay = bool (*)(
		const FullEngineCoopClientPassiveUiModel& model,
		const FullEngineCoopClientPassiveUiLayout& layout,
		const FullEngineCoopClientPassiveUiProjection& projection,
		void* context) noexcept;

	RenderOverlay renderOverlay = nullptr;
	void* context = nullptr;
};

enum class FullEngineCoopClientPassiveUiResult : std::uint8_t
{
	Success,
	InvalidInput,
	ModelFailure
};

enum class FullEngineCoopClientPassiveUiRenderResult : std::uint8_t
{
	NotReady,
	Success,
	OverlayFailure
};

const char* FullEngineCoopClientPassiveUiResultName(
	FullEngineCoopClientPassiveUiResult result) noexcept;
const char* FullEngineCoopClientPassiveUiRenderResultName(
	FullEngineCoopClientPassiveUiRenderResult result) noexcept;

class FullEngineCoopClientPresentationPassiveUi final
{
public:
	FullEngineCoopClientPresentationPassiveUi() noexcept;
	explicit FullEngineCoopClientPresentationPassiveUi(
		FullEngineCoopClientPassiveUiServices services) noexcept;

	FullEngineCoopClientPresentationPassiveUi(
		const FullEngineCoopClientPresentationPassiveUi&) = delete;
	FullEngineCoopClientPresentationPassiveUi& operator=(
		const FullEngineCoopClientPresentationPassiveUi&) = delete;

	FullEngineCoopClientPassiveUiResult synchronize(
		const TacticalWorldSnapshot& snapshot,
		const TacticalEntityId* assignedActors,
		std::size_t assignedActorCount,
		TacticalEntityId selectedActor,
		const FullEngineCoopClientPassiveUiLayout& layout) noexcept;

	void updateSelected(TacticalEntityId selectedActor) noexcept;
	// Assignment membership can change independently of a tactical revision.
	// Reclassifies the owned pins synchronously so a duplicate revision cannot
	// retain authority or selection styling from the previous admission view.
	bool updateAssignments(const TacticalEntityId* assignedActors,
		std::size_t assignedActorCount,
		TacticalEntityId selectedActor) noexcept;
	// Receipts can advance without a tactical snapshot revision. Refresh this
	// pointer-free line at the render boundary so native GAME_SCREEN feedback
	// never waits for an unrelated replica change.
	bool updateCommandFeedback(
		const FullEngineCoopClientPresentationCommandFeedbackInput& input)
		noexcept;
	// Revalidates the synchronized controller mode against the exact snapshot
	// and updates both the native status line and attack-target radar marker.
	// Failure preserves all prior control feedback and marker state.
	bool updateControlFeedback(
		const TacticalWorldSnapshot& snapshot,
		const FullEngineCoopClientPresentationControlFeedbackInput& input)
		noexcept;
	// Which panel is below the world now, and where: stock's merc panel is higher than its
	// team panel. It changes without any tactical revision.
	bool updatePanel(const FullEngineCoopClientPassiveUiLayout& layout) noexcept;
	// The actor label under the mouse, refreshed at the render boundary (the
	// mouse and the camera move without any tactical revision).
	void updateHover(const FullEngineCoopClientHoverLabel& hover) noexcept;
	// The damage numbers to float, placed by the presentation at the render
	// boundary (they age and drift on the client's clock).
	void updateDamage(const FullEngineCoopClientPassiveDamageNumbers& damage) noexcept;

	FullEngineCoopClientPassiveUiRenderResult render(
		const FullEngineCoopClientPassiveUiProjection& projection) noexcept;

	void teardown() noexcept;
	bool ready() const noexcept { return ready_; }
	const FullEngineCoopClientPassiveUiModel& model() const noexcept
	{
		return model_;
	}
	const FullEngineCoopClientPassiveUiLayout& layout() const noexcept
	{
		return layout_;
	}
	FullEngineCoopClientPassiveUiRenderResult lastRenderResult() const noexcept
	{
		return renderResult_;
	}

private:
	FullEngineCoopClientPassiveUiServices services_;
	FullEngineCoopClientPassiveUiModel model_;
	FullEngineCoopClientPassiveUiLayout layout_;
	FullEngineCoopClientPassiveUiRenderResult renderResult_ =
		FullEngineCoopClientPassiveUiRenderResult::NotReady;
	bool ready_ = false;
};

#endif
