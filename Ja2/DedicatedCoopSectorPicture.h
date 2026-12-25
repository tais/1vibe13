#ifndef JA2_DEDICATED_COOP_SECTOR_PICTURE_H
#define JA2_DEDICATED_COOP_SECTOR_PICTURE_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSectorPicture.h>

// Remembers from now on what every map file says when it is loaded, before
// anything that happened in the sector is put back into it. Must be called
// before the first sector is loaded; the changes of a world loaded before are
// not told.
void WatchDedicatedCoopSectorMaps() noexcept;
// What it does with each: from now on the loaded world, as it is now, is the
// one its changes are told against.
void RememberDedicatedCoopSectorMap() noexcept;

// Read-only observation of the loaded world: every tile whose pictures are no
// longer the map file's, the clouds, the corpses the team has seen and the
// items that lie in sight. What stands under a roof nobody has looked under
// yet is left out until the team does. Without a loaded world `world` has no
// generation and `pages` is empty. Returns null on success, or a diagnostic;
// what could not be read is then left out.
const char* CaptureDedicatedCoopSectorPicture(CoopSession::CoopSectorWorld& world,
	CoopSession::CoopSectorPages& pages) noexcept;

// The four chapters of the shared book that hold this picture. Never throws.
void WriteDedicatedCoopSectorPicture(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
