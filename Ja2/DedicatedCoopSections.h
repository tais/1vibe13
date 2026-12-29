#ifndef DEDICATED_COOP_SECTIONS_H
#define DEDICATED_COOP_SECTIONS_H

#include <Multiplayer/CoopBookServer.h>

// The server's side of the campaign stream (Multiplayer/CoopCampaignSections.h): reads the
// sections from the running campaign, one after the other, and gives every player what
// they do not have yet.
void WriteDedicatedCoopSections(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopSectionsHave(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

// This order just changed the campaign: every section is read again before the player's
// next pages go out, and their last page says that the order is in them.
void DedicatedCoopSectionsChanged(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
