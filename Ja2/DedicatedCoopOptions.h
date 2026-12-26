#ifndef JA2_DEDICATED_COOP_OPTIONS_H
#define JA2_DEDICATED_COOP_OPTIONS_H

#include <Multiplayer/CoopBookServer.h>

// The options that belong to the campaign (Multiplayer/CoopOptions.h). Any player may
// change them, and everybody reads who did.
void WriteDedicatedCoopOptions(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopSharedOption(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

#endif
