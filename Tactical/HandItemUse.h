#ifndef HAND_ITEM_USE_H
#define HAND_ITEM_USE_H

#include "types.h"

#include <Engine/Adapters/JA2/HandItemQuestion.h>

class TacticalActor;
class OBJECTTYPE;

// Stock's use of the item in hand on a tile or on whoever stands there, for a
// server whose players click on another machine. HandleItem (Handle Items.cpp)
// decides, walks and begins in one go, and reads the mouse and the level in
// view while it does; here the same branches are first looked at, in stock's
// order and with stock's rules, and then begun with the same stock functions.
enum class HandItemUseKind : UINT8
{
	None,       // stock has no such use for this item
	CutFence,
	DisarmWire,
	Repair,
	Refuel,
	TakeBlood,
	Fortify,
	Handcuff,
	Photo,
	Apply,
	DrawBlood,
	Splint,
	AttachCan,
	Remote,
	PlantBomb,
	Corpse,
	XRay
};

enum class HandItemUseResult : UINT8
{
	Ready,          // from where the merc stands
	Walk,           // from actionGrid, once the merc is there
	NothingThere,   // nothing to use it on
	Refused,        // someone or something stock refuses
	Broken,
	NoDetonator,
	AlreadyArmed,
	NoBuilding,     // stock's "no building with the enemy around"
	TooFewPoints,
	NoPath
};

struct HandItemUsePlan
{
	HandItemUseKind kind = HandItemUseKind::None;
	HandItemUseResult result = HandItemUseResult::NothingThere;
	// What stock asks the player on the way, answered beforehand here.
	HandItemQuestion question = HandItemQuestion::None;
	INT32 actionGrid = -1;  // the tile the merc uses it from
	INT32 usedGrid = -1;    // the tile stock's begin function gets
	INT8 level = 0;
	UINT8 direction = 0;
	INT16 cost = 0;         // the walk and the use, as stock's cursor adds them up
};

// What the merc's item in hand would do there. Changes nothing: the paths are
// looked for in a probe scope and no dice are rolled.
HandItemUsePlan PlanHandItemUse(TacticalActor& merc, INT32 grid, INT8 level) noexcept;

// Whether `answer` is one stock would act on (only a corpse refuses some).
bool HandItemAnswerPossible(const HandItemUsePlan& plan, UINT8 answer) noexcept;

// Begins a use that is Ready. An answer stock would ask for is held until the
// animation reaches the box (TakeHandItemAnswer). False when stock did nothing.
bool BeginHandItemUse(TacticalActor& merc, const HandItemUsePlan& plan, UINT8 answer) noexcept;

// The box stock puts up for the bomb, the tripwire or the detonator in hand
// (StartBombMessageBox); None when it puts up none or only an OK box.
HandItemQuestion BombBoxQuestion(const OBJECTTYPE& object) noexcept;

// True in the process whose players answer on their own machines: no box of
// this kind may open there.
bool HandItemAnswersComeWithTheOrder() noexcept;

// The answer held for this merc and this question, once.
bool TakeHandItemAnswer(const TacticalActor& merc, HandItemQuestion question, UINT8& answer) noexcept;

#endif
