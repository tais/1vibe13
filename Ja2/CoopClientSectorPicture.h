#ifndef COOP_CLIENT_SECTOR_PICTURE_H
#define COOP_CLIENT_SECTOR_PICTURE_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopSectorPicture.h>

#include <cstdint>

// What the server's book says the sector of this snapshot looks like now, or null
// while a part of it is still on its way.
const CoopSession::CoopSectorPicture* CoopClientSectorPicture(const TacticalWorldSnapshot& snapshot,
	std::uint64_t worldGeneration) noexcept;

#endif
