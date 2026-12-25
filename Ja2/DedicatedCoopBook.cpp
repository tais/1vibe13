#include "DedicatedCoopBook.h"

#include "DedicatedCoopSkills.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Skills, 0, &WriteDedicatedCoopSkills},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopSkillOrder::Look, &LookAtDedicatedCoopSkills},
		{CoopSession::CoopSkillOrder::Use, &UseDedicatedCoopSkill},
		{CoopSession::CoopSkillOrder::Display, &ShowDedicatedCoopDisplay},
		{CoopSession::CoopSkillOrder::Plan, &PlanDedicatedCoopFortification},
		{CoopSession::CoopSkillOrder::Ahead, &ActDedicatedCoopAhead},
		{CoopSession::CoopSkillOrder::Robot, &EquipDedicatedCoopRobot},
	};
	return rows;
}
