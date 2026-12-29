#include "FullEngineCoopClientPresentationRuntime.h"

#include "CoopClientLanding.h"
#include "CoopClientAtmosphere.h"
#include "CoopClientBattleEvents.h"
#include "CoopClientMessages.h"
#include "CoopClientOverheadMap.h"
#include "CoopClientRadar.h"
#include "CoopClientSectorPicture.h"
#include "CoopClientBattleView.h"
#include "CoopClientPlacement.h"
#include "CoopClientVehicleSeats.h"
#include "FullEngineCoopClientPresentationActorProxyBank.h"
#include "FullEngineCoopClientPresentationClickResolver.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationInventory.h"
#include "FullEngineCoopClientPresentationLoot.h"
#include "FullEngineCoopClientPresentationPassiveUi.h"
#include "FullEngineCoopClientPresentationStaticGeometry.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientScreen.h"
#include "FullEngineCoopClientViewLevel.h"
#include "CoopClientMapPeople.h"
#include "CoopClientMercRecords.h"
#include "CoopClientShop.h"
#include "CoopClientStockPanels.h"
#include "CoopClientStockScreens.h"
#include "FullEngineCoopClientWalkPolicy.h"

#include "GameSettings.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "Overhead.h"
#include "Radar Screen.h"
#include "Render Dirty.h"
#include "Render Fun.h"
#include "Soldier Find.h"
#include "TacticalActor.h"
#include "TacticalActorLighting.h"
#include "english.h"
#include "lighting.h"
#include "local.h"
#include "renderworld.h"
#include "input.h"
#include "tiledef.h"
#include "vsurface.h"
#include "himage.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
// Stock's merc panel is higher than its team panel, and has the radar in another place.
FullEngineCoopClientPassiveUiRect CaptureRadarWindow() noexcept
{
	const bool merc = CoopClientMercPanelShown();
	const std::int32_t left = merc ? RADAR_WINDOW_SM_X : RADAR_WINDOW_TM_X;
	const std::int32_t top = merc ? RADAR_WINDOW_SM_Y : RADAR_WINDOW_TM_Y;
	return {left, top, left + RADAR_WINDOW_WIDTH, top + RADAR_WINDOW_HEIGHT};
}

FullEngineCoopClientPassiveUiLayout CapturePassiveUiLayout() noexcept
{
	return {
		SCREEN_WIDTH,
		SCREEN_HEIGHT,
		{INTERFACE_START_X, CoopClientMercPanelShown() ? INV_INTERFACE_START_Y : INTERFACE_START_Y,
			INTERFACE_START_X + INTERFACE_WIDTH,
			INTERFACE_START_Y + INTERFACE_HEIGHT},
		CaptureRadarWindow()};
}

FullEngineCoopClientPassiveUiProjection
CapturePassiveUiProjection() noexcept
{
	return {
		CaptureRadarWindow(),
		gdScaleX,
		gdScaleY,
		gsCX - gsTLX - 2 * gCenterWorldX + 2 * gCenterWorldY,
		gsCY - gsTLY - gCenterWorldX - gCenterWorldY,
		gsRenderCenterX,
		gsRenderCenterY,
		gsVIEWPORT_END_X - gsVIEWPORT_START_X,
		gsVIEWPORT_END_Y - gsVIEWPORT_START_Y};
}

FullEngineCoopClientPresentationViewportTransform
CapturePresentationViewportTransform() noexcept
{
	return {
		gsVIEWPORT_START_X,
		gsVIEWPORT_WINDOW_START_Y,
		gsVIEWPORT_END_X,
		gsVIEWPORT_WINDOW_END_Y,
		(gsVIEWPORT_END_X - gsVIEWPORT_START_X) / 2,
		(gsVIEWPORT_END_Y - gsVIEWPORT_START_Y) / 2,
		gsRenderCenterX,
		gsRenderCenterY,
		gsRenderWorldOffsetX,
		gsRenderWorldOffsetY,
		gsRenderHeight};
}

FullEngineCoopClientPresentationRadarTransform
CapturePresentationRadarTransform() noexcept
{
	const FullEngineCoopClientPassiveUiProjection projection =
		CapturePassiveUiProjection();
	return {
		projection.radar.left,
		projection.radar.top,
		projection.radar.right,
		projection.radar.bottom,
		projection.scaleX,
		projection.scaleY,
		projection.markerOriginX,
		projection.markerOriginY};
}

bool LootMapHeight(std::int32_t grid, std::uint16_t& height, void* context) noexcept
{
	const auto* plan = static_cast<const FullEngineCoopClientPresentationMapPlan*>(context);
	if (!plan || grid < 0 || std::size_t(grid) >= plan->worldCellCount()) return false;
	const auto& heights = plan->section(FullEngineCoopClientPresentationMapSection::Heights);
	const auto& bytes = plan->bytes();
	if (!heights.validFor(bytes.size()) || std::size_t(grid) * 2 >= heights.size) return false;
	// Match static geometry replay: the second legacy byte is adjacency, not height.
	height = bytes[heights.offset + std::size_t(grid) * 2];
	return true;
}

struct LootSurface { PIXEL* pixels; std::size_t stride; };
bool LootPixel(std::int32_t x, std::int32_t y,
	FullEngineCoopClientPresentationLootPaint paint, void* context) noexcept
{
	if (x < 0 || y < 0 || x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT) return false;
	auto& surface = *static_cast<LootSurface*>(context);
	using Paint = FullEngineCoopClientPresentationLootPaint;
	const PIXEL color = paint == Paint::Item ? Get16BPPColor(FROMRGB(255, 210, 70)) :
		paint == Paint::Medical ? Get16BPPColor(FROMRGB(90, 255, 150)) :
		paint == Paint::Hover ? Get16BPPColor(FROMRGB(255, 255, 255)) :
		Get16BPPColor(FROMRGB(8, 12, 8));
	surface.pixels[std::size_t(y) * surface.stride + x] = color;
	return true;
}

// The merc as drawn now, for the circles that point at them.
TacticalActor* DrawnBattleActor(TacticalEntityId actor) noexcept;

class Ja2PresentationWorldAdapter final :
	public FullEngineCoopClientPresentationWorldAdapter
{
public:
	// `interfaceFollows`: a new revision is about to be materialized and its
	// interface synchronized, which validates these assignments against that
	// revision's snapshot. Checking them against the previous revision's model
	// here would reject an actor that only exists from the new one on (an NPC
	// recruited mid-world becomes a new player-team actor in the same baseline
	// that assigns it).
	void configureFocus(
		const std::array<TacticalEntityId,
			CoopSession::MaximumCoopTacticalAssignedActors>& assignedActors,
		std::size_t assignedActorCount, bool interfaceFollows) noexcept
	{
		assignmentConfigurationValid_ = false;
		assignedActors_.fill({});
		assignedActorCount_ = 0;
		if (assignedActorCount > assignedActors_.size()) return;
		for (std::size_t index = 0; index < assignedActorCount; ++index)
			assignedActors_[index] = assignedActors[index];
		assignedActorCount_ = assignedActorCount;
		assignmentConfigurationValid_ = true;
		if (passiveUi_.ready())
		{
			bool focusStillAssigned = false;
			for (std::size_t index = 0; index < assignedActorCount_; ++index)
				focusStillAssigned = focusStillAssigned ||
					assignedActors_[index] == focusedActor_;
			if (!focusStillAssigned)
			{
				focusedActor_ = {};
				gusSelectedSoldier = NOBODY;
			}
			if (!interfaceFollows && !passiveUi_.updateAssignments(assignedActors_.data(),
					assignedActorCount_, focusedActor_))
			{
				assignmentConfigurationValid_ = false;
				lastFailureDetail_ =
					"passive UI assignment refresh failed";
			}
		}
	}

	bool loadStaticGeometry(
		const FullEngineCoopClientPresentationMapPlan& mapPlan,
		const TacticalWorldSnapshot& snapshot) noexcept override
	{
		lastFailureDetail_ = "none";
		LeaveCoopClientPlacement(); // it may still have this map loaded for its picture
		// Stock's loading picture and bar, while this takes the client's time.
		const TacticalSectorSnapshot& sector = snapshot.sector();
		BeginCoopClientSectorLoad(sector.x, sector.y, sector.z);
		const auto result = geometry_.load(mapPlan, snapshot.lighting());
		EndCoopClientSectorLoad();
		if (result !=
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPresentationStaticGeometryResultName(result);
			return false;
		}

		// Logical-body composition derives layers from inventory and other local
		// TacticalActor state which intentionally is not replicated. Disable that
		// optional renderer path while presentation proxies are installed so the
		// exact authority-published animation surface and palette are consumed.
		if (!optionCaptured_)
		{
			previousLogicalBodyTypes_ =
				gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] != FALSE;
			optionCaptured_ = true;
		}
		gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] = FALSE;
		playAreaHeight_ = mapPlan.playAreaHeight();
		applyViewLevel();
		return true;
	}

	bool materializeReplica(
		const TacticalWorldSnapshot& snapshot) noexcept override
	{
		if (!geometry_.loaded())
		{
			lastFailureDetail_ = "static geometry is not loaded";
			return false;
		}
		const auto lightingResult =
			geometry_.synchronizeLighting(snapshot.lighting());
		if (lightingResult !=
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPresentationStaticGeometryResultName(
					lightingResult);
			return false;
		}
		const auto doorResult =
			geometry_.synchronizeDoors(snapshot.doors());
		if (doorResult !=
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPresentationStaticGeometryResultName(
					doorResult);
			return false;
		}
		// The strategic map's people go before the sector's come.
		CoopClientMapPeopleMakeRoom();
		// What the mercs carry and their loaded faces go from the old soldiers to the new.
		GetCoopClientMercRecords().undress();
		// Somebody who just went out of sight stays while they fade, as in stock.
		TacticalWorldSnapshot fading;
		const bool leaving = AddCoopClientLeavingPeople(snapshot, fading) && actors_.materialize(fading) ==
			FullEngineCoopClientPresentationActorProxyResult::Success;
		const auto result = leaving ? FullEngineCoopClientPresentationActorProxyResult::Success
			: actors_.materialize(snapshot);
		GetCoopClientMercRecords().dress();
		if (result !=
			FullEngineCoopClientPresentationActorProxyResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPresentationActorProxyResultName(result);
			return false;
		}
		// Whoever walks goes on from where they are drawn now.
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		walk_.observe(leaving ? fading : snapshot, snapshot.epoch(), now);
		(void)showWalk(now);
		CoopClientBattlePeopleChanged();
		return true;
	}

	bool revealRooms(
		const CoopSession::CoopRevealedRooms& rooms) noexcept override
	{
		const auto result = geometry_.revealRooms(rooms);
		if (result ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
			return true;
		lastFailureDetail_ =
			FullEngineCoopClientPresentationStaticGeometryResultName(result);
		return false;
	}

	bool synchronizeLamps(
		const CoopSession::CoopLamps& lamps) noexcept override
	{
		const auto result = geometry_.synchronizeLamps(lamps);
		if (result ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
			return true;
		lastFailureDetail_ =
			FullEngineCoopClientPresentationStaticGeometryResultName(result);
		return false;
	}

	bool synchronizeMineFlags(
		const CoopSession::CoopMineFlags& flags) noexcept override
	{
		const auto result = geometry_.synchronizeMineFlags(flags);
		if (result ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
			return true;
		lastFailureDetail_ =
			FullEngineCoopClientPresentationStaticGeometryResultName(result);
		return false;
	}

	bool synchronizeSectorPicture(
		const CoopSession::CoopSectorPicture& picture,
		const TacticalWorldSnapshot& snapshot) noexcept override
	{
		const auto result = geometry_.synchronizeSectorPicture(picture, snapshot.doors());
		if (result ==
			FullEngineCoopClientPresentationStaticGeometryResult::Success)
			return true;
		lastFailureDetail_ =
			FullEngineCoopClientPresentationStaticGeometryResultName(result);
		return false;
	}

	bool synchronizeInterface(
		const TacticalWorldSnapshot& snapshot) noexcept override
	{
		if (!assignmentConfigurationValid_ || !geometry_.loaded() ||
			!actors_.active() ||
			actors_.worldGeneration() != snapshot.epoch())
		{
			lastFailureDetail_ = "renderer proxy world does not match snapshot";
			return false;
		}
		if (!selectionCaptured_)
		{
			previousSelectedSoldier_ = gusSelectedSoldier;
			selectionCaptured_ = true;
		}
		if (!refreshFocus(snapshot, false, true))
		{
			lastFailureDetail_ = "presentation camera initialization failed";
			return false;
		}
		followViewLevel(snapshot);
		const auto uiResult = passiveUi_.synchronize(snapshot,
			assignedActors_.data(), assignedActorCount_, focusedActor_,
			CapturePassiveUiLayout());
		if (uiResult != FullEngineCoopClientPassiveUiResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPassiveUiResultName(uiResult);
			return false;
		}
		interfaceReady_ = true;
		return true;
	}

	void teardown() noexcept override
	{
		interfaceReady_ = false;
		// Stock's shop and panels go first: they show the soldiers and faces that go below.
		SuspendCoopClientShop();
		CloseCoopClientStockPanels();
		CloseCoopClientMessages();
		// Its small tiles use the colours of the sector's own tile set.
		ReleaseCoopClientOverheadMap();
		cameraInitialized_ = false;
		cameraPolicy_.reset();
		focusedActor_ = {};
		EndCoopClientLanding();
		// The effects on the drawn world are guests of it: out before it goes.
		ClearCoopClientBattleEvents();
		walk_.clear();
		slideGrid_ = -1;
		heldFocus_ = {};
		passiveUi_.teardown();
		lootDrawn_ = {};
		lootRedraw_.reset();
		if (selectionCaptured_)
		{
			gusSelectedSoldier = previousSelectedSoldier_;
			selectionCaptured_ = false;
		}
		viewLevel_.reset();
		playAreaHeight_ = 0;
		applyViewLevel();
		GetCoopClientMercRecords().undress();
		ResetCoopClientBattleView();
		actors_.teardown();
		geometry_.teardown();
		if (optionCaptured_)
		{
			gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] =
				previousLogicalBodyTypes_ ? TRUE : FALSE;
			optionCaptured_ = false;
		}
		SetRenderFlags(RENDER_FLAG_FULL);
	}

	void refreshFocus() noexcept
	{
		if (!interfaceReady_) return;
		FullEngineCoopClientPresentationView view;
		if (GetFullEngineCoopClientRuntime().presentationView(view) &&
			view.snapshot != nullptr && !view.resynchronizing)
		{
			(void)refreshFocus(*view.snapshot, false, false);
			followViewLevel(*view.snapshot);
			passiveUi_.updateSelected(focusedActor_);
		}
	}

	std::int8_t viewLevel() const noexcept { return viewLevel_.level(); }

	bool toggleViewLevel() noexcept
	{
		if (!interfaceReady_) return false;
		viewLevel_.toggle();
		applyViewLevel();
		return true;
	}

	// Stock's radar and overhead map put the middle of the view on a point of
	// the world.
	bool centerCameraAtPoint(std::uint64_t worldGeneration,
		std::int64_t worldX, std::int64_t worldY) noexcept
	{
		// Whoever moves the camera themselves ends a glide.
		slideGrid_ = -1;
		if (!interfaceReady_ || !cameraInitialized_ ||
			cameraPolicy_.worldGeneration() != worldGeneration ||
			cameraPolicy_.focusedActor() != focusedActor_)
			return false;
		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing ||
			view.state.worldGeneration != worldGeneration ||
			passiveWorldGeneration() != worldGeneration)
			return false;
		if (worldX < (std::numeric_limits<INT16>::min)() ||
			worldX > (std::numeric_limits<INT16>::max)() ||
			worldY < (std::numeric_limits<INT16>::min)() ||
			worldY > (std::numeric_limits<INT16>::max)())
			return false;
		if (!ApplyScrollingForStaticPresentation(
				static_cast<INT16>(worldX), static_cast<INT16>(worldY),
				TRUE, FALSE) ||
			!cameraPolicy_.detach(worldGeneration, focusedActor_))
			return false;
		SetRenderFlags(RENDER_FLAG_FULL);
		return true;
	}

	bool centerCameraAtGrid(std::uint64_t worldGeneration,
		std::int32_t grid) noexcept
	{
		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr ||
			!view.snapshot->dimensions().contains(grid))
			return false;
		const TacticalWorldDimensions dimensions = view.snapshot->dimensions();
		const std::int64_t column = grid % dimensions.columns;
		const std::int64_t row = grid / dimensions.columns;
		return centerCameraAtPoint(worldGeneration,
			column * TacticalWorldCellSize + TacticalWorldCellSize / 2,
			row * TacticalWorldCellSize + TacticalWorldCellSize / 2);
	}

	// Stock arrow-key scrolling: the camera moves a few tiles in the screen
	// direction of (deltaRow, deltaColumn) and stops following the selected
	// merc (Home follows it again). Clamped to the map.
	static constexpr int ScrollStepTiles = 3;

	bool scrollCamera(std::uint64_t worldGeneration,
		int deltaRow, int deltaColumn) noexcept
	{
		constexpr int StepTiles = ScrollStepTiles;
		FullEngineCoopClientPresentationView view;
		if (!interfaceReady_ || !cameraInitialized_ || deltaRow < -1 || deltaRow > 1 ||
			deltaColumn < -1 || deltaColumn > 1 ||
			!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.state.worldGeneration != worldGeneration)
			return false;
		const TacticalWorldDimensions dimensions = view.snapshot->dimensions();
		if (!dimensions.valid() || gsRenderCenterX < 0 || gsRenderCenterY < 0) return false;
		const std::int64_t column = (std::min)(static_cast<std::int64_t>(dimensions.columns) - 1,
			(std::max)(std::int64_t{0}, static_cast<std::int64_t>(gsRenderCenterX / TacticalWorldCellSize) +
				deltaColumn * StepTiles));
		const std::int64_t row = (std::min)(static_cast<std::int64_t>(dimensions.rows) - 1,
			(std::max)(std::int64_t{0}, static_cast<std::int64_t>(gsRenderCenterY / TacticalWorldCellSize) +
				deltaRow * StepTiles));
		return centerCameraAtGrid(worldGeneration,
			static_cast<std::int32_t>(row * dimensions.columns + column));
	}

	bool cameraAtEdge(std::uint64_t worldGeneration,
		int deltaRow, int deltaColumn) const noexcept
	{
		FullEngineCoopClientPresentationView view;
		if (!interfaceReady_ || !cameraInitialized_ || deltaRow < -1 || deltaRow > 1 ||
			deltaColumn < -1 || deltaColumn > 1 || (deltaRow == 0 && deltaColumn == 0) ||
			!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.state.worldGeneration != worldGeneration ||
			passiveWorldGeneration() != worldGeneration || gsRenderCenterX < 0 || gsRenderCenterY < 0)
			return false;
		// One scroll step, as stock raises its arrows when its own step fails:
		// the limit's forced correction snaps to a cell and may stop short of
		// the exact edge, so a single cell could still fit.
		const std::int64_t worldX = static_cast<std::int64_t>(gsRenderCenterX) +
			deltaColumn * ScrollStepTiles * TacticalWorldCellSize;
		const std::int64_t worldY = static_cast<std::int64_t>(gsRenderCenterY) +
			deltaRow * ScrollStepTiles * TacticalWorldCellSize;
		if (worldX < 0 || worldY < 0 || worldX > (std::numeric_limits<INT16>::max)() ||
			worldY > (std::numeric_limits<INT16>::max)())
			return true;
		// Check only, no adjustment: FALSE when the step leaves the limits.
		return !ApplyScrollingForStaticPresentation(static_cast<INT16>(worldX), static_cast<INT16>(worldY),
			FALSE, TRUE);
	}

	// Stock's LocateSoldier and SlideTo: its circles round the person, and unless they are
	// in view the camera goes there, at once or gliding.
	bool showPerson(std::uint64_t worldGeneration, TacticalEntityId person, bool glide) noexcept
	{
		const TacticalActor* const actor = battleActor(person);
		if (!interfaceReady_ || actor == nullptr || actors_.worldGeneration() != worldGeneration) return false;
		PointCoopClientBattleAt(person);
		const std::int32_t grid = actor->position().gridNo();
		if (TileIsOutOfBounds(grid) || GridNoOnScreen(grid)) return true;
		if (!glide) return centerCameraAtGrid(worldGeneration, grid);
		if (cameraPolicy_.worldGeneration() != worldGeneration || !cameraPolicy_.detach(worldGeneration, focusedActor_)) return false;
		slideGrid_ = grid;
		slideHome_ = person == focusedActor_;
		slidAt_ = FullEngineCoopClientMessageClock();
		return true;
	}

	// Stock selects a merc without moving the view.
	void holdCamera(TacticalEntityId next) noexcept { heldFocus_ = next; }

	bool recenterCameraOnSelectedActor(
		std::uint64_t worldGeneration) noexcept
	{
		if (!interfaceReady_ || worldGeneration == 0) return false;
		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing ||
			view.state.worldGeneration != worldGeneration ||
			passiveWorldGeneration() != worldGeneration)
			return false;
		slideGrid_ = -1;
		return refreshFocus(*view.snapshot, true, false);
	}

	// Everybody is drawn where they are between two snapshots. True when the merc
	// the camera follows is drawn elsewhere than before.
	bool showWalk(std::uint64_t now) noexcept
	{
		if (walk_.worldGeneration() == 0 || walk_.worldGeneration() != actors_.worldGeneration()) return false;
		bool followed = false;
		walk_.show(now, [&](TacticalEntityId actor, const FullEngineCoopClientWalkPolicy::Place& place) {
			TacticalActor* const drawn = actors_.directory().authorityActorAt(actor.slot) == actor ?
				actors_.proxy(actor.slot) : nullptr;
			if (drawn == nullptr) return;
			const INT16 height = static_cast<INT16>(std::lround(place.height));
			if (drawn->position().worldX() == place.x && drawn->position().worldY() == place.y &&
				drawn->position().heightAdjustment() == height) return;
			drawn->position().setWorldCoordinates(place.x, place.y);
			drawn->position().heightAdjustment() = height;
			if (actor == focusedActor_) followed = true;
		});
		return followed;
	}

	// Stock moves the camera to what happens: at once (LocateSoldier) or in a glide
	// (SlideTo), and only when that is out of view.
	void followBattle(std::uint64_t worldGeneration, std::uint64_t now) noexcept
	{
		// Stock's fast scrolling: about thirty tiles a second.
		constexpr double UnitsPerMs = 0.3;
		CoopClientBattleCamera camera;
		while (TakeCoopClientBattleCamera(camera))
		{
			if (camera.to == CoopClientBattleCamera::To::Selected)
			{
				// The player's turn: to the merc they lead, unless they are in view.
				const TacticalActor* const own = battleActor(focusedActor_);
				if (own == nullptr) continue;
				PointCoopClientBattleAt(focusedActor_);
				const std::int32_t home = own->position().gridNo();
				if (TileIsOutOfBounds(home) || GridNoOnScreen(home)) continue;
				slideGrid_ = home;
				slideHome_ = true;
				slidAt_ = now;
				continue;
			}
			std::int32_t grid = camera.grid;
			if (camera.to == CoopClientBattleCamera::To::Person)
				if (const TacticalActor* const person = battleActor(camera.actor)) grid = person->position().gridNo();
			if (TileIsOutOfBounds(grid) || GridNoOnScreen(grid)) continue;
			if (!camera.slide) (void)centerCameraAtGrid(worldGeneration, grid);
			else if (cameraPolicy_.worldGeneration() == worldGeneration && cameraPolicy_.detach(worldGeneration, focusedActor_))
			{
				slideGrid_ = grid;
				slideHome_ = false;
				slidAt_ = now;
			}
		}
		if (TileIsOutOfBounds(slideGrid_)) return;
		const std::uint64_t since = now > slidAt_ ? now - slidAt_ : 0;
		if (since == 0) return;
		slidAt_ = now;
		INT16 toX = 0, toY = 0;
		ConvertGridNoToCenterCellXY(slideGrid_, &toX, &toY);
		const double x = toX - gsRenderCenterX, y = toY - gsRenderCenterY;
		const double distance = std::sqrt(x * x + y * y);
		const double step = (std::max)(1.0, UnitsPerMs * static_cast<double>((std::min)(since, std::uint64_t{100})));
		const INT16 beforeX = gsRenderCenterX, beforeY = gsRenderCenterY;
		const bool last = distance <= step;
		const INT16 nextX = last ? toX : static_cast<INT16>(beforeX + std::lround(x * step / distance));
		const INT16 nextY = last ? toY : static_cast<INT16>(beforeY + std::lround(y * step / distance));
		if (!ApplyScrollingForStaticPresentation(nextX, nextY, TRUE, FALSE) || last || (!slideHome_ && GridNoOnScreen(slideGrid_)) ||
			(gsRenderCenterX == beforeX && gsRenderCenterY == beforeY))
		{
			slideGrid_ = -1;
			// Home again it follows them, as before the battle took it away.
			if (slideHome_) (void)cameraPolicy_.attach(worldGeneration, focusedActor_);
		}
		SetRenderFlags(RENDER_FLAG_FULL);
	}

	TacticalActor* battleActor(TacticalEntityId actor) noexcept
	{
		return actor.valid() && actors_.directory().authorityActorAt(actor.slot) == actor ? actors_.proxy(actor.slot) : nullptr;
	}

	// HandlePlayerTogglingLightEffects: what the mercs carry in the dark is for this picture only.
	void showPersonalLights(const TacticalWorldSnapshot& snapshot) noexcept
	{
		std::array<CoopClientPersonalLight, MaximumCoopClientPersonalLights> lights{};
		std::size_t count = 0;
		if (gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT] && ubAmbientLightLevel >= MIN_AMB_LEVEL_FOR_MERC_LIGHTS)
			for (const TacticalActorSnapshot& actor : snapshot.actors())
			{
				if (count == lights.size()) break;
				if (actor.team != gbPlayerNum || !actor.active || !actor.inSector || actor.life < OKLIFE) continue;
				if (TacticalActor* const merc = battleActor(actor.id))
					lights[count++] = {TacticalActorLighting::personalLightFile(*merc), actor.grid, actor.level > 0};
			}
		SetCoopClientPersonalLights(lights.data(), count);
	}

	void prepareWorldFrame() noexcept
	{
		prepareStockPanels();
		FullEngineCoopClientPresentationView view;
		if (interfaceReady_ && GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot != nullptr &&
			!view.resynchronizing && view.state.worldGeneration == actors_.worldGeneration())
		{
			const std::uint64_t now = FullEngineCoopClientMessageClock();
			if (showWalk(now)) (void)refreshFocus(*view.snapshot, false, true);
			followBattle(view.state.worldGeneration, now);
			showPersonalLights(*view.snapshot);
			ShowCoopClientBattleEvents(view.state.worldGeneration);
		}
		FullEngineCoopClientPresentationLootModel current;
		(void)prepareLoot(current);
		if (interfaceReady_ && actors_.active() && GetFullEngineCoopClientRuntime().presentationView(view) &&
			view.snapshot != nullptr && !view.resynchronizing &&
			DressCoopClientLanding(actors_, *view.snapshot, view.state.worldGeneration)) SetRenderFlags(RENDER_FLAG_FULL);
		if (lootRedraw_.beforeWorld(current.count != 0)) SetRenderFlags(RENDER_FLAG_FULL);
		// The player's own choice of how smoke, blood and items look.
		if (geometry_.sectorPictureOptionsChanged() && GetFullEngineCoopClientRuntime().presentationView(view) &&
			view.snapshot != nullptr && view.state.worldGeneration == passiveWorldGeneration())
			if (const auto* const picture = CoopClientSectorPicture(*view.snapshot, view.state.worldGeneration))
				(void)geometry_.synchronizeSectorPicture(*picture, view.snapshot->doors());
		geometry_.animateSectorPicture();
		(void)geometry_.synchronizeLightning(CoopClientLightningNow());
		// Stock's rings, footsteps and tile marks stand in the world for this one picture;
		// the overhead map has none.
		if (interfaceReady_ && !CoopClientOverheadMapOpen() && GetFullEngineCoopClientRuntime().presentationView(view) &&
			view.snapshot != nullptr && !view.resynchronizing)
			BeginCoopClientBattleWorld(*view.snapshot, focusedActor_, previousLogicalBodyTypes_);
	}

	bool captureLoot(FullEngineCoopClientPresentationLootModel& output) const noexcept
	{
		if (!interfaceReady_) return false;
		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) || !lootCurrent(view)) return false;
		output = lootDrawn_;
		return true;
	}

	// The drawn actor under the mouse now (10.5b), from the live mouse, camera
	// and snapshot. The mouse and the camera move without any tactical revision.
	static bool chooseHover(const FullEngineCoopClientPresentationView& view,
		FullEngineCoopClientHoverLabel& hover) noexcept
	{
		if (CoopClientOverheadMapOpen())
		{
			hover = {};
			return false;
		}
		// FindSoldier: with Shift held only somebody on the tile itself counts, so that a
		// click beside the feet walks there.
		const bool onTile = _KeyDown(SHIFT) != FALSE;
		FullEngineCoopClientHoverCycle& cycle = HoverCycle();
		const std::int32_t tile = onTile || cycle.active() ? tileUnderMouse() : -1;
		if (!chooseAmong(view, hover, [&](const TacticalActorSnapshot& actor) noexcept {
				return onTile ? actor.grid == tile : cycle.counts(actor.id); }))
		{
			hover = {};
			return false;
		}
		if (!onTile) cycle.chosen(hover.actor.valid(), tile);
		NameCoopClientVehicle(*view.snapshot, hover);
		return true;
	}

	static FullEngineCoopClientHoverCycle& HoverCycle() noexcept
	{
		static FullEngineCoopClientHoverCycle cycle;
		return cycle;
	}

	static std::int32_t tileUnderMouse() noexcept
	{
		SGPPoint mouse{};
		GetMousePos(&mouse);
		FullEngineCoopClientPresentationClick under;
		return ResolveFullEngineCoopClientPresentationClick(mouse.iX, mouse.iY, under) &&
			under.kind == FullEngineCoopClientPresentationClickKind::WorldGrid ? under.grid : -1;
	}

	template <class Counts>
	static bool chooseAmong(const FullEngineCoopClientPresentationView& view, FullEngineCoopClientHoverLabel& hover,
		Counts counts) noexcept
	{
		SGPPoint mouse{};
		GetMousePos(&mouse);
		const FullEngineCoopClientPresentationMapPlan* const plan = view.mapPlan;
		if (plan == nullptr || !ChooseFullEngineCoopClientHoverLabel(*view.snapshot,
				CapturePresentationViewportTransform(), mouse.iX, mouse.iY,
				[plan](std::int32_t grid, std::uint16_t& height) noexcept {
					return LootMapHeight(grid, height, const_cast<FullEngineCoopClientPresentationMapPlan*>(plan));
				}, hover, &CoopClientBattlePictureBox, counts)) return false;
		return true;
	}

	bool nextHover() const
	{
		FullEngineCoopClientPresentationView view;
		if (!interfaceReady_ || !GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing || CoopClientOverheadMapOpen())
			return false;
		return HoverCycle().next(tileUnderMouse(), [&view](auto left) {
			FullEngineCoopClientHoverLabel hover;
			return chooseAmong(view, hover, [&left](const TacticalActorSnapshot& actor) noexcept { return left(actor.id); })
				? hover.actor : TacticalEntityId{};
		});
	}

	bool captureHover(FullEngineCoopClientHoverLabel& output) const noexcept
	{
		if (!interfaceReady_ || !passiveUi_.ready()) return false;
		output = passiveUi_.model().hover;
		return true;
	}

	// The same choice for input, made when the input is handled: a world
	// update rebuilds the drawn model (and its label) before the next render,
	// and stock finds the soldier under the mouse at input time too (11.1).
	bool resolveHover(FullEngineCoopClientHoverLabel& output) const noexcept
	{
		FullEngineCoopClientPresentationView view;
		if (!interfaceReady_ || !GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing)
			return false;
		return chooseHover(view, output);
	}

	bool projectActor(TacticalEntityId actor, FullEngineCoopClientActorScreenBox& body,
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits>& name) const noexcept
	{
		FullEngineCoopClientPresentationView view;
		if (!interfaceReady_ || !GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing || view.mapPlan == nullptr)
			return false;
		for (const TacticalActorSnapshot& candidate : view.snapshot->actors())
		{
			if (candidate.id != actor) continue;
			std::uint16_t height = 0;
			if (!IsFullEngineCoopClientDrawnActor(candidate, view.snapshot->dimensions()) ||
				!LootMapHeight(candidate.grid, height,
					const_cast<FullEngineCoopClientPresentationMapPlan*>(view.mapPlan)) ||
				!ProjectFullEngineCoopClientActorBody(CapturePresentationViewportTransform(),
					candidate, height, body))
				return false;
			CoopClientBattlePictureBox(candidate, body);
			name = candidate.presentation.displayNameUtf16;
			return true;
		}
		return false;
	}

	bool captureDamage(FullEngineCoopClientPassiveDamageNumbers& output) const noexcept
	{
		if (!interfaceReady_ || !passiveUi_.ready()) return false;
		output = passiveUi_.model().damage;
		return true;
	}

	bool renderInterface() noexcept
	{
		EndCoopClientBattleWorld();
		if (!assignmentConfigurationValid_ || !interfaceReady_ ||
			!passiveUi_.ready())
		{
			lastFailureDetail_ = "passive native interface is not ready";
			return false;
		}
		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
			view.snapshot == nullptr || view.resynchronizing)
		{
			lastFailureDetail_ = "passive presentation view refresh failed";
			return false;
		}
		FullEngineCoopClientPresentationControlFeedbackInput controlInput;
		if (!CaptureFullEngineCoopClientPresentationControlFeedback(
				view.state.worldGeneration, view.assignedActors.data(),
				view.assignedActorCount, controlInput) ||
			!passiveUi_.updateControlFeedback(*view.snapshot, controlInput))
		{
			lastFailureDetail_ = "passive control-feedback refresh failed";
			return false;
		}
		FullEngineCoopClientPresentationCommandFeedbackInput commandInput{
			view.state.worldGeneration,
			view.outstandingCommandId,
			view.hasLastReceipt,
			view.lastReceipt};
		(void)CaptureFullEngineCoopClientPresentationLocalFailure(
			commandInput.localFailureWorldGeneration,
			commandInput.localFailure);
		if (!passiveUi_.updateCommandFeedback(commandInput))
		{
			lastFailureDetail_ = "passive command-feedback refresh failed";
			return false;
		}
		// Stock's panel before everything that lies over the world: what a tooltip of the
		// panel covers is kept from here.
		if (CoopClientStockPanelsShown() && !RenderCoopClientStockPanels())
			(void)passiveUi_.updatePanel(CapturePassiveUiLayout());
		// Stock's overhead map covers the view: nothing that belongs to a tile
		// or to a person's body is drawn over it.
		const bool overheadMap = CoopClientOverheadMapOpen();
		if (!overheadMap) DrawCoopClientLanding();
		if (!overheadMap && !renderLoot())
		{
			lastFailureDetail_ = "passive nearby-loot overlay rendering failed";
			return false;
		}
		// Stock hides its message lines while its talk panel is up
		// (HideMessagesDuringNPCDialogue), and the panel holds the mouse, so
		// no actor under it is labelled either (11.27a).
		CoopSession::CoopConversation conversation;
		const bool talking = GetFullEngineCoopClientRuntime().conversation(conversation) &&
			conversation.conversation != 0;
		// The drawn actor under the mouse (10.5b), every frame.
		FullEngineCoopClientHoverLabel hover;
		if (!talking) (void)chooseHover(view, hover);
		hover.labelled = !overheadMap && DrawCoopClientBattleLabels(*view.snapshot, hover.actor);
		passiveUi_.updateHover(hover);
		const FullEngineCoopClientPresentationMapPlan* const plan = view.mapPlan;
		// Life lost since the previous snapshot floats as stock's damage
		// numbers (10.6b), placed beside the body and drifting up and right.
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		// The server tells them itself with the battle events; without those the
		// lower life in the snapshot does.
		damageTracker_.observe(*view.snapshot, view.state.worldGeneration, now,
			CoopClientBattleLifeIsTold(view.state.worldGeneration));
		CoopClientBattleLife life;
		while (TakeCoopClientBattleLife(life))
			for (const TacticalActorSnapshot& hurt : view.snapshot->actors())
				if (hurt.id == life.actor) damageTracker_.add(hurt, life.lost, life.hidden, now);
		std::array<FullEngineCoopClientDamageNumber, FullEngineCoopClientDamageNumbers> shown{};
		const std::size_t shownCount = damageTracker_.shown(now, shown);
		FullEngineCoopClientPassiveDamageNumbers damage;
		for (std::size_t index = 0; plan != nullptr && !overheadMap && index < shownCount; ++index)
		{
			std::uint16_t height = 0;
			FullEngineCoopClientActorScreenBox body;
			if (!LootMapHeight(shown[index].pose.grid, height,
					const_cast<FullEngineCoopClientPresentationMapPlan*>(plan)) ||
				!ProjectFullEngineCoopClientActorBody(CapturePresentationViewportTransform(),
					shown[index].pose, height, body))
				continue;
			const std::int32_t drift = shown[index].drift(now);
			const std::int32_t x = body.right - 4 + drift, y = body.top + 8 - drift;
			damage.numbers[damage.count++] = {shown[index].pose.id, x, y, shown[index].damage, shown[index].hidden};
			// The next frame takes it away again, also when the view stands still.
			const std::int32_t right = (std::min)(x + 48, static_cast<std::int32_t>(gsVIEWPORT_END_X));
			const std::int32_t bottom = (std::min)(y + 14, static_cast<std::int32_t>(gsVIEWPORT_WINDOW_END_Y));
			if (x < 0 || y < 0 || x >= right || y >= bottom) continue;
			const INT32 back = RegisterBackgroundRect(BGND_FLAG_SINGLE, NULL, static_cast<INT16>(x),
				static_cast<INT16>(y), static_cast<INT16>(right), static_cast<INT16>(bottom));
			if (back != -1) SetBackgroundRectFilled(back);
		}
		passiveUi_.updateDamage(damage);
		const auto result = passiveUi_.render(CapturePassiveUiProjection());
		if (result != FullEngineCoopClientPassiveUiRenderResult::Success)
		{
			lastFailureDetail_ =
				FullEngineCoopClientPassiveUiRenderResultName(result);
			interfaceReady_ = false;
			return false;
		}
		if (!overheadMap) RenderCoopClientBattleMarks(&DrawnBattleActor);
		RenderCoopClientRadar(*view.snapshot);
		// Stock's message lines, the server's and the client's own, stand over
		// the world and its panels, and under every box.
		if (const auto* const owner = view.inventoryFor(focusedActor_)) newInventory_ = owner->usesNewInventory;
		RenderCoopClientMessages(view.state.worldGeneration, talking, overheadMap, newInventory_);
		if (!overheadMap) RenderFullEngineCoopClientCampaignStatus();
		RenderCoopClientStockPanelTips();
		RenderFullEngineCoopClientBoxes();
		return true;
	}

	bool resolveInventoryClick(std::int32_t x, std::int32_t y,
		FullEngineCoopClientPresentationInventoryClick& output) const noexcept
	{
		output = {};
		FullEngineCoopClientPresentationInventoryControls controls;
		// No merc panel up, or the point is beside it or on its radar.
		if (!CaptureFullEngineCoopClientPresentationInventoryControls(controls) || !controls.open ||
			!CoopClientMercPanelShown() || !CoopClientStockPanelsAt(x, y))
			return true;
		// An open but incoherent modal must not become a terrain click while
		// the screen is synchronizing its ownership/world/selection choices.
		output.consumed = true;
		FullEngineCoopClientPresentationView view;
		FullEngineCoopClientPresentationInventoryModel inventory;
		FullEngineCoopClientPresentationInventoryLayout layout;
		if (!assignmentConfigurationValid_ || !interfaceReady_ || !passiveUi_.ready() ||
			!GetFullEngineCoopClientRuntime().presentationView(view) ||
			!prepareInventory(view, controls, inventory, layout)) return true;
		output = HitTestFullEngineCoopClientPresentationInventory(inventory, layout, x, y);
		return true;
	}

	bool resolveClick(std::int32_t screenX, std::int32_t screenY,
		FullEngineCoopClientPresentationClick& output) const noexcept
	{
		if (!assignmentConfigurationValid_ || !interfaceReady_ ||
			!passiveUi_.ready() || CoopClientOverheadMapOpen())
			return false;
		const FullEngineCoopClientPassiveUiModel& model = passiveUi_.model();
		const FullEngineCoopClientPassiveUiLayout& layout = passiveUi_.layout();
		if (model.worldGeneration == 0 || !model.dimensions.valid() ||
			!layout.valid())
			return false;

		FullEngineCoopClientPresentationView view;
		if (!GetFullEngineCoopClientRuntime().presentationView(view) || !view.mapPlan) return false;
		// Of stock's panel only the faces are clicked here; its buttons went before.
		if (CoopClientStockPanelsAt(screenX, screenY))
		{
			CoopClientPanelPart part{};
			const TacticalEntityId merc = CoopClientStockPanelMercAt(screenX, screenY, part);
			if (!merc.valid() || part != CoopClientPanelPart::Face ||
				std::find(view.assignedActors.begin(), view.assignedActors.begin() +
					static_cast<std::ptrdiff_t>(view.assignedActorCount), merc) ==
					view.assignedActors.begin() + static_cast<std::ptrdiff_t>(view.assignedActorCount))
				return false;
			output = {};
			output.kind = FullEngineCoopClientPresentationClickKind::RosterActor;
			output.actor = merc;
			return true;
		}
		const bool currentLoot = lootCurrent(view);
		const FullEngineCoopClientPresentationGround ground{LootMapHeight,
			const_cast<FullEngineCoopClientPresentationMapPlan*>(view.mapPlan), viewLevel_.level(), ROOF_LEVEL_HEIGHT};
		FullEngineCoopClientPresentationClick candidate;
		if (!ResolveFullEngineCoopClientPresentationClick(
			model, layout, CapturePresentationRadarTransform(),
			CapturePresentationViewportTransform(),
			screenX, screenY, candidate, currentLoot ? &lootDrawn_ : nullptr, &ground)) return false;
		// A hint drawn before a view/camera change remains a consumed miss until
		// the next render clears it, never an unrelated underlying terrain move.
		FullEngineCoopClientPresentationLootHit stale;
		if (!currentLoot && candidate.kind == FullEngineCoopClientPresentationClickKind::WorldGrid &&
			(HitTestFullEngineCoopClientPresentationLoot(lootDrawn_, screenX, screenY, stale) ||
			 lootDrawn_.captionRect.contains(screenX, screenY))) return false;
		output = candidate;
		return true;
	}

	std::uint64_t passiveWorldGeneration() const noexcept
	{
		return passiveUi_.ready() ? passiveUi_.model().worldGeneration : 0;
	}

	const char* lastFailureDetail() const noexcept
	{
		return lastFailureDetail_;
	}

private:
	// Stock's own panel for this frame. Where the world's window ends and where the radar
	// hangs goes by which of the two is up.
	void prepareStockPanels() noexcept
	{
		if (!interfaceReady_ || !passiveUi_.ready()) return;
		CoopClientStockPanelsView panels;
		if (CaptureCoopClientStockPanelsView(panels) &&
			panels.world == passiveWorldGeneration())
			PrepareCoopClientStockPanels(panels);
		(void)passiveUi_.updatePanel(CapturePassiveUiLayout());
	}

	void followViewLevel(const TacticalWorldSnapshot& snapshot) noexcept
	{
		const TacticalActorSnapshot* const merc = snapshot.find(focusedActor_);
		viewLevel_.follow(actors_.worldGeneration(), focusedActor_, merc ? merc->level : std::int8_t{0});
		applyViewLevel();
	}

	// Stock's ChangeInterfaceLevel and SetInterfaceHeightLevel: the world is
	// drawn lower by the height of its own ground and, with the roofs in view,
	// by theirs, and then every roof shows, also those of looked-into rooms.
	void applyViewLevel() noexcept
	{
		const INT16 level = viewLevel_.level();
		const INT16 height = static_cast<INT16>(playAreaHeight_ + level * ROOF_LEVEL_HEIGHT);
		if (gsInterfaceLevel == level && gsRenderHeight == height) return;
		gsInterfaceLevel = level;
		gsRenderHeight = height;
		if (level != 0) gTacticalStatus.uiFlags |= SHOW_ALL_ROOFS;
		else gTacticalStatus.uiFlags &= ~SHOW_ALL_ROOFS;
		if (geometry_.loaded()) InvalidateWorldRedundency();
		SetRenderFlags(RENDER_FLAG_FULL);
	}

	bool prepareLoot(FullEngineCoopClientPresentationLootModel& output) const noexcept
	{
		FullEngineCoopClientPresentationView view;
		FullEngineCoopClientPresentationControlFeedbackInput controls;
		FullEngineCoopClientPresentationInventoryControls inventory;
		if (!interfaceReady_ || !assignmentConfigurationValid_ || !passiveUi_.ready() ||
			!GetFullEngineCoopClientRuntime().presentationView(view) || !view.snapshot || view.resynchronizing ||
			view.state.worldGeneration != passiveWorldGeneration() || !view.mapPlan ||
			!CaptureFullEngineCoopClientPresentationControlFeedback(view.state.worldGeneration,
				view.assignedActors.data(), view.assignedActorCount, controls) ||
			controls.mode != FullEngineCoopClientPresentationControlMode::None ||
			controls.selectedActor != focusedActor_ ||
			!CaptureFullEngineCoopClientPresentationInventoryControls(inventory) ||
			(inventory.open && !CoopClientMercPanelShown())) return false;
		const auto* owner = view.inventoryFor(focusedActor_);
		// Stock's mouse finds items on the level in view.
		if (owner && owner->groundLevel != viewLevel_.level()) return false;
		auto viewport = CapturePresentationViewportTransform();
		// Every marker, hit and caption stays clear of the panel's edge.
		viewport.viewportBottom = std::min(viewport.viewportBottom, passiveUi_.layout().panel.top - 24);
		return owner && BuildFullEngineCoopClientPresentationLootModel(*view.snapshot, *owner,
			view.assignedActors.data(), view.assignedActorCount, focusedActor_,
			viewport, WALL_HEIGHT, LootMapHeight,
			const_cast<FullEngineCoopClientPresentationMapPlan*>(view.mapPlan), output);
	}

	bool lootCurrent(const FullEngineCoopClientPresentationView& view) const noexcept
	{
		const auto* owner = view.inventoryFor(GetFullEngineCoopClientSelectedActor());
		return !view.resynchronizing && view.snapshot && owner &&
			lootDrawnTransform_ == CapturePresentationViewportTransform() &&
			IsFullEngineCoopClientPresentationLootContextCurrent(lootDrawn_.context, *view.snapshot,
				*owner, view.assignedActors.data(), view.assignedActorCount,
				GetFullEngineCoopClientSelectedActor());
	}

	bool renderLoot() noexcept
	{
		FullEngineCoopClientPresentationLootModel candidate;
		(void)prepareLoot(candidate);
		if (candidate.count)
		{
			SGPPoint mouse{};
			GetMousePos(&mouse);
			UpdateFullEngineCoopClientPresentationLootHover(candidate, mouse.iX, mouse.iY);
			UINT32 pitch = 0;
			auto* pixels = reinterpret_cast<PIXEL*>(LockVideoSurface(FRAME_BUFFER, &pitch));
			if (!pixels) return false;
			LootSurface surface{pixels, pitch / sizeof(PIXEL)};
			const bool rasterized = pitch % sizeof(PIXEL) == 0 &&
				std::uint64_t(SCREEN_WIDTH) * sizeof(PIXEL) <= pitch &&
				RasterFullEngineCoopClientPresentationLoot(candidate, LootPixel, &surface);
			UnLockVideoSurface(FRAME_BUFFER);
			if (!rasterized) return false;
			if (candidate.captionRect.right > candidate.captionRect.left)
			{
				const auto& r = candidate.captionRect;
				if (!DrawFullEngineCoopClientLootCaption(candidate.caption.data(), {r.left, r.top, r.right, r.bottom}))
					return false;
			}
		}
		lootDrawn_ = candidate;
		lootDrawnTransform_ = CapturePresentationViewportTransform();
		lootRedraw_.afterWorld(candidate.count != 0);
		return true;
	}

	bool prepareInventory(const FullEngineCoopClientPresentationView& view,
		const FullEngineCoopClientPresentationInventoryControls& controls,
		FullEngineCoopClientPresentationInventoryModel& inventory,
		FullEngineCoopClientPresentationInventoryLayout& layout) const noexcept
	{
		if (view.snapshot == nullptr || view.resynchronizing ||
			(controls.transferSource.valid() ? controls.transferSource : controls.actor) != focusedActor_ ||
			controls.worldGeneration != passiveWorldGeneration() ||
			view.state.worldGeneration != controls.worldGeneration) return false;
		const auto* owner = view.inventoryFor(controls.actor);
		if (!owner || !BuildFullEngineCoopClientPresentationInventoryModel(
				*view.snapshot, *owner, controls, inventory)) return false;
		if (INTERFACE_WIDTH != 640 && INTERFACE_WIDTH != 800 && INTERFACE_WIDTH != 1024)
			return false;
		return BuildFullEngineCoopClientPresentationInventoryLayout(
			SCREEN_WIDTH, SCREEN_HEIGHT, static_cast<std::uint16_t>(INTERFACE_WIDTH),
			inventory.newInventory, layout);
	}

	const TacticalActor* resolveFocus(
		TacticalEntityId requested,
		TacticalEntityId& resolved) const noexcept
	{
		std::array<TacticalEntityId,
			CoopSession::MaximumCoopTacticalAssignedActors> materialized{};
		std::size_t materializedCount = 0;
		for (std::size_t index = 0; index < assignedActorCount_; ++index)
		{
			const TacticalEntityId candidate = assignedActors_[index];
			if (!candidate.valid() ||
				actors_.directory().authorityActorAt(candidate.slot) != candidate ||
				actors_.proxy(candidate.slot) == nullptr)
				continue;
			materialized[materializedCount++] = candidate;
		}

		resolved = FullEngineCoopClientPresentationFocusPolicy::select(
			requested, focusedActor_, assignedActors_.data(), assignedActorCount_,
			materialized.data(), materializedCount);
		return resolved.valid() ? actors_.proxy(resolved.slot) : nullptr;
	}

	bool refreshFocus(const TacticalWorldSnapshot&,
		bool forceCamera, bool replicaRefresh) noexcept
	{
		const std::uint64_t worldGeneration = actors_.worldGeneration();
		TacticalEntityId resolved;
		const TacticalActor* actor = resolveFocus(
			GetFullEngineCoopClientSelectedActor(), resolved);
		const bool cameraWorldChanged =
			cameraPolicy_.worldGeneration() != worldGeneration;
		const bool focusChanged = resolved != focusedActor_;
		const bool held = focusChanged && resolved.valid() && resolved == heldFocus_ &&
			cameraInitialized_ && !cameraWorldChanged;
		if (focusChanged) heldFocus_ = {};
		const bool following =
			cameraPolicy_.synchronize(worldGeneration, resolved) &&
			!(held && cameraPolicy_.detach(worldGeneration, resolved));
		const bool shouldCenter = forceCamera || !cameraInitialized_ ||
			cameraWorldChanged || (focusChanged && !held) || (replicaRefresh && following);
		// Whoever puts it somewhere ends a glide.
		if (shouldCenter || held) slideGrid_ = -1;
		if (actor == nullptr)
		{
			gusSelectedSoldier = NOBODY;
			focusedActor_ = {};
			if (!shouldCenter) return true;
			if (!ApplyScrollingForStaticPresentation(
					gCenterWorldX, gCenterWorldY, TRUE, FALSE))
				return false;
			if (forceCamera &&
				!cameraPolicy_.attach(worldGeneration, focusedActor_))
				return false;
			cameraInitialized_ = true;
			SetRenderFlags(RENDER_FLAG_FULL);
			return true;
		}

		gusSelectedSoldier = actor->identity().id();
		focusedActor_ = resolved;
		if (!shouldCenter) return true;
		const double worldX = actor->position().worldX();
		const double worldY = actor->position().worldY();
		if (!std::isfinite(worldX) || !std::isfinite(worldY) ||
			worldX < (std::numeric_limits<INT16>::min)() ||
			worldX > (std::numeric_limits<INT16>::max)() ||
			worldY < (std::numeric_limits<INT16>::min)() ||
			worldY > (std::numeric_limits<INT16>::max)())
			return false;
		if (!ApplyScrollingForStaticPresentation(
				static_cast<INT16>(std::lround(worldX)),
				static_cast<INT16>(std::lround(worldY)), TRUE, FALSE))
		{
			if (!ApplyScrollingForStaticPresentation(
					gCenterWorldX, gCenterWorldY, TRUE, FALSE))
				return false;
		}
		if (forceCamera &&
			!cameraPolicy_.attach(worldGeneration, focusedActor_))
			return false;
		cameraInitialized_ = true;
		SetRenderFlags(RENDER_FLAG_FULL);
		return true;
	}

	FullEngineCoopClientPresentationStaticGeometry geometry_;
	FullEngineCoopClientPresentationActorProxyBank actors_;
	FullEngineCoopClientPresentationPassiveUi passiveUi_;
	FullEngineCoopClientDamageTracker damageTracker_;
	FullEngineCoopClientWalkPolicy walk_;
	// Where the camera glides to, or -1; and whether that is the merc it follows.
	std::int32_t slideGrid_ = -1;
	bool slideHome_ = false;
	std::uint64_t slidAt_ = 0;
	// Whom the player selects without the camera going there.
	TacticalEntityId heldFocus_;
	FullEngineCoopClientPresentationLootModel lootDrawn_;
	FullEngineCoopClientPresentationViewportTransform lootDrawnTransform_;
	FullEngineCoopClientPresentationLootRedrawPolicy lootRedraw_;
	std::array<TacticalEntityId,
		CoopSession::MaximumCoopTacticalAssignedActors> assignedActors_{};
	std::size_t assignedActorCount_ = 0;
	TacticalEntityId focusedActor_;
	SoldierID previousSelectedSoldier_ = NOBODY;
	const char* lastFailureDetail_ = "none";
	bool previousLogicalBodyTypes_ = false;
	bool optionCaptured_ = false;
	bool selectionCaptured_ = false;
	// The campaign's inventory: stock's message lines stand higher above the
	// taller panel of the new one.
	bool newInventory_ = true;
	FullEngineCoopClientViewLevelPolicy viewLevel_;
	std::uint8_t playAreaHeight_ = 0;
	bool interfaceReady_ = false;
	bool cameraInitialized_ = false;
	bool assignmentConfigurationValid_ = false;
	FullEngineCoopClientPresentationCameraPolicy cameraPolicy_;
};

struct PresentationComposition
{
	FullEngineCoopClientPresentationWorldHost host;
	Ja2PresentationWorldAdapter adapter;
	FullEngineCoopClientPresentationWorldResult result =
		FullEngineCoopClientPresentationWorldResult::Waiting;
	CoopSession::CoopTacticalStateIdentity failedState{};
	std::uint64_t reportedReadyWorldGeneration = 0;
	bool failedStateLatched = false;
	bool failureReported = false;
};

PresentationComposition& Composition() noexcept
{
	static PresentationComposition composition;
	return composition;
}

TacticalActor* DrawnBattleActor(TacticalEntityId actor) noexcept
{
	return Composition().adapter.battleActor(actor);
}

bool SameAttempt(const CoopSession::CoopTacticalStateIdentity& left,
	const CoopSession::CoopTacticalStateIdentity& right) noexcept
{
	return left.sessionEpoch == right.sessionEpoch &&
		left.worldGeneration == right.worldGeneration &&
		left.revision == right.revision && left.turnSerial == right.turnSerial;
}
}

namespace
{
// Stock's laptop puts the campaign's mercs into the soldier table that a sector needs for its
// own people, so a loaded sector goes away while the laptop is open. After that it is loaded
// again when the player goes back to it, not already behind the map.
bool SectorPutAway() noexcept
{
	static bool away = false;
	away = CoopClientStockScreenOpen() || (away && FullEngineCoopClientMapViewOpen());
	return away;
}
}

bool SynchronizeFullEngineCoopClientPresentation() noexcept
{
	PresentationComposition& composition = Composition();
	FullEngineCoopClientPresentationView view;
	if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
		view.snapshot == nullptr || view.mapPlan == nullptr ||
		view.resynchronizing ||
		SectorPutAway() ||
		// The map's zoom or the last sector's fade is not over yet.
		CoopClientSceneHoldsSectorLoad())
	{
		composition.host.reset(composition.adapter);
		composition.result =
			FullEngineCoopClientPresentationWorldResult::Waiting;
		composition.failedStateLatched = false;
		composition.failureReported = false;
		return false;
	}

	if (composition.failedStateLatched &&
		SameAttempt(composition.failedState, view.state))
		return false;
	composition.failedStateLatched = false;
	composition.failureReported = false;
	composition.adapter.configureFocus(
		view.assignedActors, view.assignedActorCount,
		view.state.revision != composition.host.materializedRevision());
	composition.result = composition.host.synchronize(
		FullEngineCoopClientPresentationWorldCommit{
			view.snapshot,
			view.mapPlan,
			view.state.sessionEpoch,
			view.state.worldGeneration,
			view.state.revision,
			view.state.turnSerial,
			view.resynchronizing,
			view.revealedRooms,
			view.lamps,
			view.mineFlags,
			CoopClientSectorPicture(*view.snapshot, view.state.worldGeneration)},
		composition.adapter);
	if (composition.result ==
		FullEngineCoopClientPresentationWorldResult::Ready)
	{
		if (composition.reportedReadyWorldGeneration !=
			view.state.worldGeneration)
		{
			std::fprintf(stderr,
				"[co-op client] tactical presentation ready: world=%llu; "
				"revision=%llu; map=%s\n",
				static_cast<unsigned long long>(
					view.state.worldGeneration),
				static_cast<unsigned long long>(view.state.revision),
				view.snapshot->sector().mapAssetKey.c_str());
			composition.reportedReadyWorldGeneration =
				view.state.worldGeneration;
		}
		return true;
	}
	if (composition.result !=
		FullEngineCoopClientPresentationWorldResult::Waiting)
	{
		composition.failedState = view.state;
		composition.failedStateLatched = true;
		if (!composition.failureReported)
		{
			std::fprintf(stderr,
				"[co-op client] tactical presentation rejected revision %llu: "
				"host=%u; detail=%s\n",
				static_cast<unsigned long long>(view.state.revision),
				static_cast<unsigned>(composition.result),
				composition.adapter.lastFailureDetail());
			composition.failureReported = true;
		}
	}
	return false;
}

void RefreshFullEngineCoopClientPresentationFocus() noexcept
{
	Composition().adapter.refreshFocus();
}

bool CenterFullEngineCoopClientPresentationCameraAtGrid(
	std::uint64_t worldGeneration, std::int32_t grid) noexcept
{
	PresentationComposition& composition = Composition();
	return composition.result ==
			FullEngineCoopClientPresentationWorldResult::Ready &&
		composition.host.readiness().ready() &&
		composition.adapter.centerCameraAtGrid(worldGeneration, grid);
}

bool CenterFullEngineCoopClientPresentationCameraAtPoint(
	std::uint64_t worldGeneration, std::int32_t worldX, std::int32_t worldY) noexcept
{
	PresentationComposition& composition = Composition();
	return composition.result ==
			FullEngineCoopClientPresentationWorldResult::Ready &&
		composition.host.readiness().ready() &&
		composition.adapter.centerCameraAtPoint(worldGeneration, worldX, worldY);
}

bool ShowFullEngineCoopClientPresentationPerson(
	std::uint64_t worldGeneration, TacticalEntityId person, bool glide) noexcept
{
	PresentationComposition& composition = Composition();
	return composition.result ==
			FullEngineCoopClientPresentationWorldResult::Ready &&
		composition.host.readiness().ready() &&
		composition.adapter.showPerson(worldGeneration, person, glide);
}

void HoldFullEngineCoopClientPresentationCamera(TacticalEntityId next) noexcept
{
	Composition().adapter.holdCamera(next);
}

std::int8_t FullEngineCoopClientPresentationViewLevel() noexcept
{
	return Composition().adapter.viewLevel();
}

bool ToggleFullEngineCoopClientPresentationViewLevel() noexcept
{
	PresentationComposition& composition = Composition();
	return composition.result ==
			FullEngineCoopClientPresentationWorldResult::Ready &&
		composition.host.readiness().ready() &&
		composition.adapter.toggleViewLevel();
}

bool RecenterFullEngineCoopClientPresentationCameraOnSelectedActor(
	std::uint64_t worldGeneration) noexcept
{
	PresentationComposition& composition = Composition();
	return composition.result ==
			FullEngineCoopClientPresentationWorldResult::Ready &&
		composition.host.readiness().ready() &&
		composition.adapter.recenterCameraOnSelectedActor(worldGeneration);
}

bool ResolveFullEngineCoopClientPresentationClick(
	std::int32_t screenX,
	std::int32_t screenY,
	FullEngineCoopClientPresentationClick& output) noexcept
{
	PresentationComposition& composition = Composition();
	if (composition.result !=
			FullEngineCoopClientPresentationWorldResult::Ready ||
		!composition.host.readiness().ready())
		return false;
	FullEngineCoopClientPresentationView view;
	if (!GetFullEngineCoopClientRuntime().presentationView(view) ||
		view.snapshot == nullptr || view.resynchronizing ||
		view.state.worldGeneration !=
			composition.adapter.passiveWorldGeneration())
		return false;
	return composition.adapter.resolveClick(screenX, screenY, output);
}

bool RenderFullEngineCoopClientPassiveInterface() noexcept
{
	return Composition().adapter.renderInterface();
}

void PrepareFullEngineCoopClientPassiveWorldFrame() noexcept
{
	Composition().adapter.prepareWorldFrame();
}

bool CaptureFullEngineCoopClientPresentationLoot(
	FullEngineCoopClientPresentationLootModel& output) noexcept
{
	return Composition().adapter.captureLoot(output);
}

bool ScrollFullEngineCoopClientPresentationCamera(
	std::uint64_t worldGeneration, int deltaRow, int deltaColumn) noexcept
{
	return Composition().adapter.scrollCamera(worldGeneration, deltaRow, deltaColumn);
}

bool FullEngineCoopClientPresentationCameraAtEdge(
	std::uint64_t worldGeneration, int deltaRow, int deltaColumn) noexcept
{
	return Composition().adapter.cameraAtEdge(worldGeneration, deltaRow, deltaColumn);
}

bool CaptureFullEngineCoopClientPresentationMessages(FullEngineCoopClientMessageView& output) noexcept
{
	return CaptureCoopClientMessages(output);
}

bool CaptureFullEngineCoopClientPresentationHover(FullEngineCoopClientHoverLabel& output) noexcept
{
	return Composition().adapter.captureHover(output);
}

bool ResolveFullEngineCoopClientPresentationHover(FullEngineCoopClientHoverLabel& output) noexcept
{
	return Composition().adapter.resolveHover(output);
}

bool NextFullEngineCoopClientPresentationHover() noexcept
{
	return Composition().adapter.nextHover();
}

bool CaptureFullEngineCoopClientPresentationDamage(FullEngineCoopClientPassiveDamageNumbers& output) noexcept
{
	return Composition().adapter.captureDamage(output);
}

bool ProjectFullEngineCoopClientPresentationActor(TacticalEntityId actor,
	FullEngineCoopClientActorScreenBox& body,
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits>& name) noexcept
{
	return Composition().adapter.projectActor(actor, body, name);
}

bool ResolveFullEngineCoopClientPresentationInventoryClick(
	std::int32_t screenX, std::int32_t screenY,
	FullEngineCoopClientPresentationInventoryClick& output) noexcept
{
	PresentationComposition& composition = Composition();
	if (composition.result != FullEngineCoopClientPresentationWorldResult::Ready ||
		!composition.host.readiness().ready())
	{
		output = {true, FullEngineCoopClientInventoryNoSlot};
		return false;
	}
	return composition.adapter.resolveInventoryClick(screenX, screenY, output);
}

FullEngineCoopClientGameScreenPresentationReadiness
GetFullEngineCoopClientPresentationReadiness() noexcept
{
	return Composition().host.readiness();
}

FullEngineCoopClientPresentationWorldResult
GetFullEngineCoopClientPresentationResult() noexcept
{
	return Composition().result;
}

const char* GetFullEngineCoopClientPresentationFailureDetail() noexcept
{
	return Composition().adapter.lastFailureDetail();
}

void ShutdownFullEngineCoopClientPresentation() noexcept
{
	// A scene takes the screen from the laptop as well.
	CloseCoopClientStockScreen();
	PresentationComposition& composition = Composition();
	composition.host.reset(composition.adapter);
	composition.result =
		FullEngineCoopClientPresentationWorldResult::Waiting;
	composition.reportedReadyWorldGeneration = 0;
	composition.failedStateLatched = false;
	composition.failureReported = false;
}
