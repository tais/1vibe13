#ifndef JA2_DEDICATED_COOP_EXIT_GRIDS_H
#define JA2_DEDICATED_COOP_EXIT_GRIDS_H

#include <Multiplayer/CoopExitGrids.h>

// Read-only observation of the loaded world's live exit-grid table
// (ExitGridTable: the map's exits, the ones replayed from the sector's map
// temp file and every one added in play) for replication to clients. Fills
// `output` without session or revision: not loaded when no world is, else the
// world's identity and its exits by ascending grid. Returns null on success, or
// a diagnostic with the table marked unavailable (clients keep their map file).
const char* CaptureDedicatedCoopExitGrids(CoopSession::CoopExitGrids& output) noexcept;

#endif
