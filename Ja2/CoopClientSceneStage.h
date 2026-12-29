#ifndef COOP_CLIENT_SCENE_STAGE_H
#define COOP_CLIENT_SCENE_STAGE_H

#include <Multiplayer/CoopScenePlayer.h>

#include <cstdint>
#include <memory>
#include <vector>

// The room of a scene on the client: the sector's own map file and the people in it, drawn
// by stock's world renderer. It takes the place of the tactical view, which must be shut
// down first (ShutdownFullEngineCoopClientPresentation) and comes back afterwards.
class CoopClientSceneStage
{
public:
	CoopClientSceneStage() noexcept;
	~CoopClientSceneStage();
	CoopClientSceneStage(const CoopClientSceneStage&) = delete;
	CoopClientSceneStage& operator=(const CoopClientSceneStage&) = delete;

	// False, and nothing changed, when this installation cannot show it.
	bool open(const CoopSession::CoopScene& scene) noexcept;
	void close() noexcept;

	// Stock's pictures for what somebody does; none when their body has none.
	CoopSession::CoopSceneMotion motion(std::uint8_t person, CoopSession::CoopSceneMove move) const;
	// Between the walls and the furniture.
	std::vector<std::int32_t> route(std::int32_t from, std::int32_t to, const std::vector<std::int32_t>& taken) const;

	// The world with everybody as they stand now, into the frame buffer.
	bool draw(const CoopSession::CoopScenePlayer& player) noexcept;

private:
	struct World;
	std::unique_ptr<World> world_;
};

#endif
