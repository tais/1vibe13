#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_SECTOR_PICTURE_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_SECTOR_PICTURE_H

#include <Multiplayer/CoopSectorPicture.h>

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

// Draws what the server says a sector looks like now over the map's own
// picture: tiles that changed, clouds, corpses with their blood, and the items
// in sight, with stock's pictures and stock's layers. All of it is only to look
// at. Nothing here can go off, hurt somebody, be picked up or rot, and none of
// the game's random numbers are used.
//
// Nothing here fails. What this installation cannot draw is left out and
// counted, and tried again with the next change.
class FullEngineCoopClientPresentationSectorPicture final
{
public:
	enum class Changed : std::uint8_t
	{
		Nothing,
		Things,		// drawn with the light that lies on their tile
		Walls		// light falls in another way now
	};

	// Makes the drawn world look like exactly these pages. The world must be
	// the static presentation world the pages speak for, with its rooms already
	// revealed. Doors are drawn shut where a tile changed.
	Changed draw(const CoopSession::CoopSectorPictureStore& picture) noexcept;
	// The next picture of smoke, fire and burning wrecks.
	void animate() noexcept;
	// The player chose another way to draw smoke, blood or items since.
	bool optionsChanged() const noexcept;
	// The world is gone, and everything drawn here with it.
	void forget() noexcept;

	std::uint32_t leftOut() const noexcept { return leftOut_; }

private:
	using Pictures = std::array<std::vector<std::uint16_t>, CoopSession::CoopSectorLayers>;
	struct Tile
	{
		std::uint8_t layers = 0;
		Pictures pictures;
	};
	struct Cloud
	{
		std::uint8_t type = 0;
		bool thinning = false;
	};
	struct Corpse
	{
		CoopSession::CoopSectorCorpse is;
		std::int32_t slot = -1;
	};
	struct Options
	{
		bool blood = false, movingSmoke = false, glowingItems = false;
	};
	static Options options() noexcept;

	Changed drawTerrain(const CoopSession::CoopSectorPictureStore& picture);
	bool drawClouds(const CoopSession::CoopSectorPictureStore& picture);
	bool drawCorpses(const CoopSession::CoopSectorPictureStore& picture);
	bool drawItems(const CoopSession::CoopSectorPictureStore& picture);

	// By grid number: what is drawn now, and what the map file had in the
	// layers that are drawn another way.
	std::map<std::int32_t, Tile> tiles_, mapFile_;
	std::map<std::pair<std::int32_t, bool>, Cloud> clouds_;
	std::vector<Corpse> corpses_;
	std::vector<CoopSession::CoopSectorItem> items_;
	Options drawnWith_;
	bool drawn_ = false;
	std::uint32_t leftOut_ = 0;
};

#endif
