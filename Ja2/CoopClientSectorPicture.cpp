#include "CoopClientSectorPicture.h"

#include "FullEngineCoopClientRuntime.h"

#include <cstdio>

const CoopSession::CoopSectorPicture* CoopClientSectorPicture(const TacticalWorldSnapshot& snapshot,
	std::uint64_t worldGeneration) noexcept
{
	static CoopSession::CoopSectorPicture picture;
	const CoopSession::CoopBookStore* const book = GetFullEngineCoopClientRuntime().book();
	if (book == nullptr || !worldGeneration || snapshot.epoch() != worldGeneration) return nullptr;
	CoopSession::CoopSectorWorld world;
	world.generation = worldGeneration;
	world.x = snapshot.sector().x; world.y = snapshot.sector().y; world.z = snapshot.sector().z;
	world.columns = snapshot.dimensions().columns; world.rows = snapshot.dimensions().rows;
	try
	{
		const std::uint64_t before = picture.serial();
		if (!picture.read(*book, world)) return nullptr;
		if (picture.serial() != before && picture.leftOut())
			std::fprintf(stderr, "[co-op client] %u pages of the sector's picture make no sense\n", picture.leftOut());
		return &picture;
	}
	catch (...)
	{
		return nullptr;
	}
}
