#ifndef COOP_CLIENT_TACTICAL_KEYS_H
#define COOP_CLIENT_TACTICAL_KEYS_H

#include "CoopClientWorldUse.h"

// Stock's tactical keys that only change what this player sees: the look at the next enemy
// (E, Enter) and the switches for the tree tops (T), the tooltips (Shift+D), the camera that
// goes along (Alt+F), the formation (Ctrl+Alt+G), the glow of items (Ctrl+Alt+I) and its red
// (Ctrl+*), the lights the mercs carry (G), the wire frames (Ctrl+Alt+W) and the raised
// cursor (Home). The server hears of none of them. N picks another person under the mouse, and
// Ctrl+Q asks for the other angle of the grenade launchers, which everybody shares.

// Stock's lines, for off and on.
struct CoopClientKeyWords
{
	const wchar_t* noEnemies = nullptr;
	const wchar_t* treeTops[2] = {};
	const wchar_t* tooltips[2] = {};
	const wchar_t* tracking[2] = {};
	const wchar_t* formation[2] = {};
	const wchar_t* wireFrames[2] = {};
	const wchar_t* raisedCursor[2] = {};
	const wchar_t* mercLights[2] = {};
};
void AttachCoopClientTacticalKeys(const CoopClientKeyWords& words, void (*tell)(const wchar_t* text)) noexcept;
// True when the key was one of these. `ourTurn`: a battle in turns, and the players' turn.
bool HandleCoopClientTacticalKey(const InputAtom& event, const CoopClientUseView& view, bool ourTurn) noexcept;
// Every frame: the camera goes along with the selected merc while the option is on.
void FollowCoopClientWalk(const CoopClientUseView& view) noexcept;

// The slot stock's cycle goes to: the next one after `last` that `counts`, from the start
// again behind the end. -1: there is none.
template <typename Counts>
int CoopClientNextSlot(int last, int first, int end, Counts counts)
{
	for (int slot = (last < first ? first : last + 1); slot < end; ++slot)
		if (counts(slot)) return slot;
	for (int slot = first; slot <= last && slot < end; ++slot)
		if (counts(slot)) return slot;
	return -1;
}

#endif
