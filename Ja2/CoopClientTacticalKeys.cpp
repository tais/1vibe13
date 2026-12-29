#include "CoopClientTacticalKeys.h"

#include "CoopClientBattleView.h"
#include "CoopClientPages.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "GameSettings.h"
#include "Music Control.h"
#include "Overhead.h"
#include "Overhead Types.h"
#include "english.h"
#include "input.h"
#include "message.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "worldman.h"

#include <array>

namespace
{
CoopClientKeyWords words;
void (*tell)(const wchar_t* text) = nullptr;

// Where the two cycles stand: E for each merc, Enter for everybody.
std::array<int, TOTAL_SOLDIERS> seenLast{};
int knownLast = -1;
std::uint64_t cyclesWorld = 0;

// The tile the camera last went along to.
TacticalEntityId followed;
std::int32_t followedTile = -1;

void Say(const wchar_t* text) noexcept
{
	if (text && *text)
		(void)GetFullEngineCoopClientRuntime().addLocalMessage(FullEngineCoopClientLocalLine(text, FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
}
bool Switch(int option, const wchar_t* const (&lines)[2]) noexcept
{
	BOOLEAN& value = gGameSettings.fOptions[option];
	value = value ? FALSE : TRUE;
	Say(lines[value ? 1 : 0]);
	return value != FALSE;
}

const TacticalActorSnapshot* InSlot(const TacticalWorldSnapshot& snapshot, int slot) noexcept
{
	for (const TacticalActorSnapshot& actor : snapshot.actors())
		if (actor.id.slot == slot) return &actor;
	return nullptr;
}
bool Enemy(const TacticalActorSnapshot* actor) noexcept
{
	return actor && actor->active && actor->inSector && actor->hostileToPlayerTeam && actor->life > 0;
}

// SlideTo and ChangeInterfaceLevel.
void Show(const CoopClientUseView& view, int slot) noexcept
{
	const TacticalActorSnapshot* const enemy = InSlot(*view.snapshot, slot);
	if (!enemy) return;
	(void)CenterFullEngineCoopClientPresentationCameraAtGrid(view.world, enemy->grid);
	if ((FullEngineCoopClientPresentationViewLevel() > 0) != (enemy->level > 0)) (void)ToggleFullEngineCoopClientPresentationViewLevel();
}

// CycleVisibleEnemies: those this merc sees now.
void NextSeenEnemy(const CoopClientUseView& view) noexcept
{
	if (!view.selected.valid() || view.selected.slot >= seenLast.size()) return;
	int& last = seenLast[view.selected.slot];
	const int next = CoopClientNextSlot(last, 0, TOTAL_SOLDIERS, [&view](int slot) {
		const TacticalActorSnapshot* const enemy = InSlot(*view.snapshot, slot);
		return Enemy(enemy) && CoopClientBattleSees(view.selected, enemy->id);
	});
	if (next < 0)
	{
		if (tell) tell(words.noEnemies);
		return;
	}
	last = next;
	Show(view, next);
}
// CycleThroughKnownEnemies: everybody on this screen.
void NextKnownEnemy(const CoopClientUseView& view) noexcept
{
	const int next = CoopClientNextSlot(knownLast, 0, TOTAL_SOLDIERS,
		[&view](int slot) { return Enemy(InSlot(*view.snapshot, slot)); });
	if (next < 0) return;
	knownLast = next;
	Show(view, next);
}

// ToggleTreeTops; the pictures follow the option as when a map is loaded.
void SwitchTreeTops() noexcept
{
	if (Switch(TOPTION_TOGGLE_TREE_TOPS, words.treeTops)) gTacticalStatus.uiFlags &= ~NOHIDE_REDUNDENCY;
	else gTacticalStatus.uiFlags |= NOHIDE_REDUNDENCY;
	SetTreeTopStateForMap();
	InvalidateWorldRedundency();
}

bool Key(const InputAtom& event, const CoopClientUseView& view, bool ourTurn) noexcept
{
	if (event.usEvent != KEY_DOWN || !view.keys || !view.snapshot) return false;
	const bool ctrl = (event.usKeyState & CTRL_DOWN) != 0, alt = (event.usKeyState & ALT_DOWN) != 0;
	if (cyclesWorld != view.world)
	{
		seenLast.fill(-1);
		knownLast = -1;
		cyclesWorld = view.world;
	}
	static const wchar_t* const quiet[2] = {};
	switch (event.usParam)
	{
		case 'e':
			if (ctrl || alt) return false;
			NextSeenEnemy(view);
			return true;
		case ENTER:
			if (ctrl || alt || !ourTurn) return false;
			NextKnownEnemy(view);
			return true;
		case 't':
			if (ctrl || alt) return false;
			SwitchTreeTops();
			return true;
		case 'D':
			if (ctrl || alt) return false;
			(void)Switch(TOPTION_ALLOW_SOLDIER_TOOLTIPS, words.tooltips);
			return true;
		case 'f':
			if (ctrl || !alt) return false;
			(void)Switch(TOPTION_TRACKING_MODE, words.tracking);
			return true;
		case 'g':
			if (!ctrl && !alt)
			{
				(void)Switch(TOPTION_MERC_CASTS_LIGHT, words.mercLights);
				SetRenderFlags(RENDER_FLAG_FULL);
				return true;
			}
			if (!ctrl || !alt) return false;
			(void)Switch(TOPTION_MERCENARY_FORMATIONS, words.formation);
			return true;
		case 'i':
			if (!ctrl || !alt) return false;
			(void)Switch(TOPTION_GLOW_ITEMS, quiet);
			SetRenderFlags(RENDER_FLAG_FULL);
			return true;
		// The angle of the grenade launchers is the same for everybody.
		case 'q':
			if (!ctrl || alt) return false;
			ToggleCoopClientSharedOption(TOPTION_GL_HIGH_ANGLE);
			return true;
		case '*':
			if (!ctrl) return false;
			gTacticalStatus.uiFlags ^= RED_ITEM_GLOW_ON;
			SetRenderFlags(RENDER_FLAG_FULL);
			return true;
		case 'n':
			if (ctrl || alt) return false;
			(void)NextFullEngineCoopClientPresentationHover();
			return true;
		case 'w':
			if (!ctrl || !alt) return false;
			(void)Switch(TOPTION_TOGGLE_WIREFRAME, words.wireFrames);
			SetRenderFlags(RENDER_FLAG_FULL);
			return true;
		// Stock has the other direction in its test builds only.
		case '-':
			if (ctrl || !alt) return false;
			(void)MusicSetVolume(MusicGetVolume() > 20 ? MusicGetVolume() - 20 : 0);
			return true;
		case HOME:
			(void)Switch(TOPTION_3D_CURSOR, words.raisedCursor);
			return true;
	}
	return false;
}
}

void AttachCoopClientTacticalKeys(const CoopClientKeyWords& stock, void (*say)(const wchar_t* text)) noexcept
{
	words = stock;
	tell = say;
}

bool HandleCoopClientTacticalKey(const InputAtom& event, const CoopClientUseView& view, bool ourTurn) noexcept
{
	return Key(event, view, ourTurn);
}

void FollowCoopClientWalk(const CoopClientUseView& view) noexcept
{
	const TacticalActorSnapshot* const merc = view.snapshot && view.selected.valid() ? view.snapshot->find(view.selected) : nullptr;
	const bool walked = merc && followed == merc->id && followedTile >= 0 && followedTile != merc->grid;
	followed = merc ? merc->id : TacticalEntityId{};
	followedTile = merc ? merc->grid : -1;
	if (walked && gGameSettings.fOptions[TOPTION_TRACKING_MODE])
		(void)RecenterFullEngineCoopClientPresentationCameraOnSelectedActor(view.world);
}
