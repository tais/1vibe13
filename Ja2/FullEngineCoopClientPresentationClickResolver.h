#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CLICK_RESOLVER_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CLICK_RESOLVER_H

#include <cstdint>

struct FullEngineCoopClientPassiveUiLayout;
struct FullEngineCoopClientPassiveUiModel;
struct FullEngineCoopClientPresentationClick;
struct FullEngineCoopClientPresentationGround;
struct FullEngineCoopClientPresentationViewportTransform;

// The tile at one point of the logical screen. The faces and buttons of stock's panel are
// found by stock's own regions before this (CoopClientStockPanelMercAt), and the radar has
// its own clicks (HandleCoopClientRadarInput): a point on it is no tile.
// `ground` is the terrain under the view; without one it is flat.
// Failure leaves output unchanged.
bool ResolveFullEngineCoopClientPresentationClick(
	const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	const FullEngineCoopClientPresentationViewportTransform& viewport,
	std::int32_t screenX,
	std::int32_t screenY,
	FullEngineCoopClientPresentationClick& output,
	const FullEngineCoopClientPresentationGround* ground = nullptr) noexcept;

#endif
