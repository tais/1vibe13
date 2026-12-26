#include "CoopClientMercPicks.h"

#include "CoopClientBattleEvents.h"
#include "CoopClientBattleView.h"
#include "FullEngineCoopClientPresentationRuntime.h"

#include "GameSettings.h"
#include "english.h"
#include "input.h"

#include <utility>
#include <vector>

namespace
{
constexpr std::int16_t StandingLife = 15; // stock's OKLIFE

CoopClientMercPickHands hands;
// Whose number of enemies was clicked last, and which enemy was shown.
TacticalEntityId watcher, enemyShown;

const TacticalActorSnapshot* Find(const CoopClientMercPickView& view, TacticalEntityId merc) noexcept
{
	return view.snapshot && merc.valid() ? view.snapshot->find(merc) : nullptr;
}

// Selected, and the view stays: stock's InternalSelectSoldier.
bool Select(TacticalEntityId merc) noexcept
{
	if (!hands.select || !hands.select(merc)) return false;
	HoldFullEngineCoopClientPresentationCamera(merc);
	return true;
}

// Stock's Space: selected, pointed at, and into view.
void Lead(const CoopClientMercPickView& view, TacticalEntityId merc, bool sayNewSquad) noexcept
{
	if (!merc.valid()) return;
	const std::int16_t before = CoopClientStockPanelsSquadOf(view.selected), now = CoopClientStockPanelsSquadOf(merc);
	const TacticalActorSnapshot* const actor = Find(view, merc);
	if (!actor || (actor->life >= StandingLife && !Select(merc))) return;
	if (sayNewSquad && now != before && now >= 0 && hands.squadShown) hands.squadShown(now);
	(void)ShowFullEngineCoopClientPresentationPerson(view.world, merc, false);
}

void Pick(const CoopClientMercPickView& view, TacticalEntityId merc, bool alt, bool always) noexcept
{
	const TacticalActorSnapshot* const actor = Find(view, merc);
	if (!actor) return;
	CoopClientMercPickAsked asked;
	asked.selected = merc == view.selected;
	asked.standing = actor->life >= StandingLife;
	asked.alt = alt;
	asked.rings = CoopClientBattlePointsAt(merc);
	asked.always = always;
	asked.oldWay = gGameSettings.fOptions[TOPTION_OLD_SELECTION_METHOD] != FALSE;
	switch (PickCoopClientMerc(asked))
	{
		case CoopClientMercPick::Point: (void)ShowFullEngineCoopClientPresentationPerson(view.world, merc, false); break;
		case CoopClientMercPick::Glide: (void)ShowFullEngineCoopClientPresentationPerson(view.world, merc, true); break;
		case CoopClientMercPick::Select:
			if (!Select(merc) && hands.someoneElses) hands.someoneElses(merc);
			break;
	}
}

// Stock's CycleVisibleEnemies.
bool ShowNextEnemy(const CoopClientMercPickView& view, TacticalEntityId merc)
{
	std::vector<TacticalEntityId> seen;
	const TacticalActorSnapshot* const looks = Find(view, merc);
	if (!looks) return false;
	for (const TacticalActorSnapshot& actor : view.snapshot->actors())
		if (actor.active && actor.inSector && actor.life > 0 && actor.team != looks->team && CoopClientBattleSees(merc, actor.id))
			seen.push_back(actor.id);
	const TacticalEntityId next = NextCoopClientSeenPerson(std::move(seen), watcher == merc ? enemyShown : TacticalEntityId{});
	if (!next.valid()) return false;
	watcher = merc;
	enemyShown = next;
	(void)ShowFullEngineCoopClientPresentationPerson(view.world, next, true);
	if (const TacticalActorSnapshot* const enemy = Find(view, next))
		if ((enemy->level > 0) != (FullEngineCoopClientPresentationViewLevel() > 0))
			(void)ToggleFullEngineCoopClientPresentationViewLevel();
	return true;
}

bool Key(const InputAtom& event, const CoopClientMercPickView& view)
{
	const bool alt = (event.usKeyState & ALT_DOWN) != 0, ctrl = (event.usKeyState & CTRL_DOWN) != 0,
		shift = (event.usKeyState & SHIFT_DOWN) != 0;
	const UINT32 key = event.usParam;
	if (key == SPACE)
	{
		if (alt || ctrl) return true;
		if (shift) Lead(view, CoopClientStockPanelsNextSquad(), true);
		else StepCoopClientMerc(view, true);
		return true;
	}
	if ((key == LEFTARROW || key == RIGHTARROW) && ctrl)
	{
		MoveCoopClientStockPanelsFace(view.selected, key == RIGHTARROW);
		return true;
	}
	if ((key == 't' || key == 'T') && alt && shift && !ctrl)
	{
		SortCoopClientStockPanelsFaces(CoopClientStockPanelsSquadOf(view.selected));
		return true;
	}
	if (key >= F1 && key <= F10 && !alt && !ctrl)
	{
		const TacticalEntityId merc = CoopClientStockPanelsFace(key - F1);
		if (merc.valid()) Pick(view, merc, false, !shift);
		return true;
	}
	if (key >= '0' && key <= '9' && !alt && !ctrl)
	{
		const TacticalEntityId merc = CoopClientStockPanelsSquadByKey(key == '0' ? 9 : key - '1');
		if (!merc.valid()) return true;
		const std::int16_t squad = CoopClientStockPanelsSquadOf(merc);
		SortCoopClientStockPanelsFaces(squad);
		if (squad != CoopClientStockPanelsSquadOf(view.selected) && Select(merc) && hands.squadShown) hands.squadShown(squad);
		return true;
	}
	return false;
}
}

void AttachCoopClientMercPicks(const CoopClientMercPickHands& screen) noexcept { hands = screen; }

void StepCoopClientMerc(const CoopClientMercPickView& view, bool forward) noexcept
{
	const TacticalEntityId next = CoopClientStockPanelsStep(view.selected, forward,
		gGameSettings.fOptions[TOPTION_SPACE_SELECTS_NEXT_SQUAD] != FALSE);
	// With nobody else to go to stock points at the merc who is selected already.
	Lead(view, next.valid() ? next : view.selected, forward);
}

bool HandleCoopClientMercKey(const InputAtom& event, const CoopClientMercPickView& view) noexcept
{
	if (event.usEvent != KEY_DOWN || !view.snapshot || !CoopClientStockPanelsShown()) return false;
	try { return Key(event, view); }
	catch (...) { return false; }
}

bool ClickCoopClientMerc(const CoopClientMercPickView& view, TacticalEntityId merc, CoopClientPanelPart part, bool alt) noexcept
{
	if (!view.snapshot || !merc.valid()) return false;
	try
	{
		if (part == CoopClientPanelPart::Enemies && ShowNextEnemy(view, merc)) return true;
		if (part != CoopClientPanelPart::Enemies && part != CoopClientPanelPart::Face) return false;
		Pick(view, merc, alt, false);
		return true;
	}
	catch (...) { return false; }
}
