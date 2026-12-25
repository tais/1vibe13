#ifndef JA2_DEDICATED_COOP_SKILLS_H
#define JA2_DEDICATED_COOP_SKILLS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSkills.h>

// The chapter Skills of the shared book on the server (Multiplayer/CoopSkills.h). Whether
// a merc may use a skill, what it costs and what it does is asked of and done by stock's
// own functions; the boxes stock opens on the way are answered with the order.

void WriteDedicatedCoopSkills(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer LookAtDedicatedCoopSkills(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer UseDedicatedCoopSkill(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ShowDedicatedCoopDisplay(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer PlanDedicatedCoopFortification(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ActDedicatedCoopAhead(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer EquipDedicatedCoopRobot(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
