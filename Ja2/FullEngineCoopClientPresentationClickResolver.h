#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CLICK_RESOLVER_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CLICK_RESOLVER_H

#include <cstdint>

struct FullEngineCoopClientPassiveUiLayout;
struct FullEngineCoopClientPassiveUiModel;
struct FullEngineCoopClientPresentationClick;
struct FullEngineCoopClientPresentationGround;
struct FullEngineCoopClientPresentationRadarTransform;
struct FullEngineCoopClientPresentationViewportTransform;
struct FullEngineCoopClientPresentationLootModel;

// Resolves one logical-screen point from an already-owned passive UI model.
// The radar goes before the terrain when rectangles overlap; the faces of stock's
// panel are found by stock's own regions before this (CoopClientStockPanelMercAt).
// `ground` is the terrain under the view; without one it is flat.
// Failure leaves output unchanged.
bool ResolveFullEngineCoopClientPresentationClick(
	const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	const FullEngineCoopClientPresentationRadarTransform& radar,
	const FullEngineCoopClientPresentationViewportTransform& viewport,
	std::int32_t screenX,
	std::int32_t screenY,
	FullEngineCoopClientPresentationClick& output,
	const FullEngineCoopClientPresentationLootModel* loot = nullptr,
	const FullEngineCoopClientPresentationGround* ground = nullptr) noexcept;

#endif
