#ifndef JA2_DEDICATED_COOP_SKILLS_H
#define JA2_DEDICATED_COOP_SKILLS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSkills.h>

#include <Engine/Adapters/JA2/TacticalEntity.h>

// The chapter Skills of the shared book on the server (Multiplayer/CoopSkills.h). Whether
// a merc may use a skill, what it costs and what it does is asked of and done by stock's
// own functions; the boxes stock opens on the way are answered with the order.

void WriteDedicatedCoopSkills(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer LookAtDedicatedCoopSkills(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer UseDedicatedCoopSkill(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
// "Hide" and "Get intel" of the skills menu: the only merc in an enemy sector vanishes among
// the enemies, and the sector is left with nobody in it. An accepted order is taken by the
// frame loop, which carries it out once nothing in the sector is half done.
struct DedicatedCoopHiding
{
	TacticalEntityId merc;
	CoopSession::CoopSkill skill = CoopSession::CoopSkill::Hide;
};
bool TakeDedicatedCoopHiding(DedicatedCoopHiding& hiding) noexcept;
void DropDedicatedCoopHiding() noexcept;
bool DedicatedCoopHidingAccepted() noexcept;
// Whether stock still lets the merc do it: alone, unseen, and taken for one of them.
bool DedicatedCoopMayHide(const DedicatedCoopHiding& hiding) noexcept;
// Stock's own way into hiding, up to the unloaded sector. False: it went wrong half way.
bool HideDedicatedCoopMerc(const DedicatedCoopHiding& hiding) noexcept;
CoopSession::CoopBookAnswer ShowDedicatedCoopDisplay(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer PlanDedicatedCoopFortification(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ActDedicatedCoopAhead(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer EquipDedicatedCoopRobot(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
