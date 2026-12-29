#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_STATIC_GEOMETRY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_STATIC_GEOMETRY_H

#include "FullEngineCoopClientPresentationMapPlan.h"
#include "FullEngineCoopClientPresentationSectorPicture.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopLamps.h>
#include <Multiplayer/CoopMineFlags.h>
#include <Multiplayer/CoopRevealedRooms.h>

#include <array>
#include <cstdint>
#include <vector>

enum class FullEngineCoopClientPresentationStaticGeometryResult : std::uint8_t
{
	Success,
	AlreadyLoaded,
	NotLoaded,
	InvalidPlan,
	InvalidAuthorityLighting,
	MapTranslationActive,
	WorldOwnershipConflict,
	WorldPreparationFailure,
	TilesetLoadFailure,
	InvalidTileReference,
	LayerInsertionFailure,
	RendererInitializationFailure
};

const char* FullEngineCoopClientPresentationStaticGeometryResultName(
	FullEngineCoopClientPresentationStaticGeometryResult result) noexcept;

// Production Phase-B materializer for the immutable Phase-A map plan. It owns
// only static TileEngine presentation state and never reopens the VFS asset.
// Actor/door proxies and normal interface synchronization remain later phases.
class FullEngineCoopClientPresentationStaticGeometry final
{
public:
	FullEngineCoopClientPresentationStaticGeometry() = default;
	~FullEngineCoopClientPresentationStaticGeometry();

	FullEngineCoopClientPresentationStaticGeometry(
		const FullEngineCoopClientPresentationStaticGeometry&) = delete;
	FullEngineCoopClientPresentationStaticGeometry& operator=(
		const FullEngineCoopClientPresentationStaticGeometry&) = delete;
	FullEngineCoopClientPresentationStaticGeometry(
		FullEngineCoopClientPresentationStaticGeometry&&) = delete;
	FullEngineCoopClientPresentationStaticGeometry& operator=(
		FullEngineCoopClientPresentationStaticGeometry&&) = delete;

	FullEngineCoopClientPresentationStaticGeometryResult load(
		const FullEngineCoopClientPresentationMapPlan& plan,
		const TacticalWorldLightingSnapshot& authorityLighting) noexcept;
	// Applies a later committed authority ambient to the retained static world,
	// with the lamps it had.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeLighting(
		const TacticalWorldLightingSnapshot& authorityLighting) noexcept;

	// A flash of lightning makes the world this many shades brighter than the
	// authority's ambient, but never brighter than the brightest; 0 without one.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeLightning(std::uint8_t brighter) noexcept;

	// Shows every door, crate, locker and cupboard as open or closed as the
	// authority has it. One this map does not have is left alone.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeDoors(
		const std::vector<TacticalDoorSnapshot>& doors) noexcept;

	// Takes the roofs off the rooms the team has looked into, with stock's own
	// RemoveRoomRoof. A roof that is off stays off until the world is replaced.
	FullEngineCoopClientPresentationStaticGeometryResult revealRooms(
		const CoopSession::CoopRevealedRooms& rooms) noexcept;

	// Lights the world with exactly these lamps, which the authority says burn.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeLamps(
		const CoopSession::CoopLamps& lamps) noexcept;

	// Puts stock's blue flag on exactly these tiles, the ones the authority says
	// carry one, and takes every other one of its flags away.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeMineFlags(
		const CoopSession::CoopMineFlags& flags) noexcept;
	// Draws the sector as the authority says it looks now: what was blown up or
	// built, clouds, corpses with their blood, and the items in sight. The doors
	// come from the same snapshot as in synchronizeDoors.
	FullEngineCoopClientPresentationStaticGeometryResult synchronizeSectorPicture(
		const CoopSession::CoopSectorPicture& picture,
		const std::vector<TacticalDoorSnapshot>& doors) noexcept;
	bool sectorPictureOptionsChanged() const noexcept { return loaded_ && sectorPicture_.optionsChanged(); }
	// Before a frame: smoke and fire move on.
	void animateSectorPicture() noexcept { if (loaded_) sectorPicture_.animate(); }
	std::uint32_t sectorPictureLeftOut() const noexcept { return sectorPicture_.leftOut(); }

	// Safe after success, after any failed load, and when already empty.
	void teardown() noexcept;

	bool loaded() const noexcept { return loaded_; }

	// The map's objects that stand where another one does: left out, as the
	// native loader leaves them out of the server's world.
	std::uint32_t structuresLeftOut() const noexcept { return structuresLeftOut_; }

private:
	void rollback() noexcept;
	bool drawLamps() const noexcept;
	bool showAmbient() const noexcept;

	std::uint8_t previousAmbientLightLevel_ = 0;
	std::uint8_t ambientLightLevel_ = 0;
	std::uint8_t lightning_ = 0;
	std::uint8_t previousLightColorCount_ = 0;
	std::array<std::uint32_t, 2> previousLightColors_{};
	std::uint32_t previousRenderFlags_ = 0;
	bool previousBasement_ = false;
	bool previousCaves_ = false;
	bool previousEnvironmentCaptured_ = false;
	bool lightColorsMutated_ = false;
	bool worldPrepared_ = false;
	bool environmentMutated_ = false;
	bool loaded_ = false;
	std::uint32_t structuresLeftOut_ = 0;
	CoopSession::CoopLamps lamps_;
	// The tiles whose flag this class put up.
	std::vector<std::int32_t> mineFlags_;
	FullEngineCoopClientPresentationSectorPicture sectorPicture_;
};

// The picture of the furniture standing on this ground tile lies under the
// screen point (stock's LogMouseOverInteractiveTile test). A table or crate is
// drawn over the tiles behind it, so the point's own ground tile says nothing.
bool FullEngineCoopClientFurniturePictureAt(
	std::int32_t grid, std::int32_t screenX, std::int32_t screenY) noexcept;

// The same for the picture of the door on this ground tile, which reaches well above the
// tile: where the picture ends below, so that of two doors the front one can be told, or -1.
// A door no uncovered room lies beside is under a roof and not to be seen.
std::int32_t FullEngineCoopClientDoorPictureAt(
	std::int32_t grid, std::int32_t screenX, std::int32_t screenY) noexcept;

#endif
