#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_PASSIVE_UI_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_PASSIVE_UI_H

#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientDamagePolicy.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>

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
	// The drawn actor under the mouse and its label (10.5b); none when the
	// actor id is invalid.
	FullEngineCoopClientHoverLabel hover;
	// The damage numbers floating over hurt actors (10.6b).
	FullEngineCoopClientPassiveDamageNumbers damage;
};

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
	bool contains(std::int32_t x, std::int32_t y) const noexcept
	{
		return x >= left && x < right && y >= top && y < bottom;
	}
};

struct FullEngineCoopClientPassiveUiLayout
{
	std::int32_t screenWidth = 0;
	std::int32_t screenHeight = 0;
	FullEngineCoopClientPassiveUiRect panel;
	FullEngineCoopClientPassiveUiRect radar;

	bool valid() const noexcept
	{
		return screenWidth > 0 && screenHeight > 0 && panel.valid() &&
			radar.valid() && panel.right <= screenWidth &&
			panel.bottom <= screenHeight && radar.right <= screenWidth &&
			radar.bottom <= screenHeight &&
			panel.right - panel.left >=
				FullEngineCoopClientPassiveUiMinimumPanelWidth &&
			panel.bottom - panel.top >=
				FullEngineCoopClientPassiveUiMinimumPanelHeight;
	}
};

// The panels themselves are stock's own (CoopClientStockPanels.h); only what floats over
// the battle is drawn here: the label of who is under the mouse and the damage numbers.
struct FullEngineCoopClientPassiveUiServices
{
	using RenderOverlay = bool (*)(
		const FullEngineCoopClientPassiveUiModel& model,
		const FullEngineCoopClientPassiveUiLayout& layout,
		void* context) noexcept;

	RenderOverlay renderOverlay = nullptr;
	void* context = nullptr;
};

enum class FullEngineCoopClientPassiveUiResult : std::uint8_t
{
	Success,
	InvalidInput,
	InvalidSnapshot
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
		const FullEngineCoopClientPassiveUiLayout& layout) noexcept;

	// Which panel is below the world now, and where: stock's merc panel is higher than its
	// team panel. It changes without any tactical revision.
	bool updatePanel(const FullEngineCoopClientPassiveUiLayout& layout) noexcept;
	// The actor label under the mouse, refreshed at the render boundary (the
	// mouse and the camera move without any tactical revision).
	void updateHover(const FullEngineCoopClientHoverLabel& hover) noexcept;
	// The damage numbers to float, placed by the presentation at the render
	// boundary (they age and drift on the client's clock).
	void updateDamage(const FullEngineCoopClientPassiveDamageNumbers& damage) noexcept;

	FullEngineCoopClientPassiveUiRenderResult render() noexcept;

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
