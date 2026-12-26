#ifndef TACTICAL_ITEM_BOX_HOST_H
#define TACTICAL_ITEM_BOX_HOST_H

#include "types.h"

// Stock's item description box, its stack popup and its key ring in a program that only
// shows the game: the co-op client (Ja2/CoopClientItemBox.h). There the box shows a copy of
// what the server told, so no click in it may change anything. While a host is bound every
// click that would do so tells the host what it was and stops there; the tabs, the
// arrows, the tooltips and the opening of an attachment's own box go on as always.
//
// Nothing is ever bound in the game itself or on the server: every line there is a test
// that fails. (Tactical/PanelHost.h does the same for the panels.)

class OBJECTTYPE;

enum class ItemBoxPress : UINT8
{
	Ammunition,        // the button with the rounds in it
	Attachment,        // a left click on the place `which` for attachments
	Arm,               // the transformation menu: arm or disarm the bomb, set off the grenade
	GrenadeMode,       // ... let the grenade wait, or not
	SplitCrate,        // ... the magazines out of the crate
	Transform,         // ... entry `which` of Transform[]
	TakeMoney,         // Done in the money box, with `which` dollars taken out
	TooMuchMoney,      // more than a pocket holds
	StackCell,         // a left click on cell `which` of the stack popup
	StackCellBox,      // ... with the right button
	KeyCell,           // a left click on place `which` of the key ring
	KeyCellBox,        // ... with the right button
	KeyRing,           // the ring of keys in the merc's panel
};

struct ItemBoxHost
{
	void (*press)( ItemBoxPress press, UINT32 which ) = nullptr;
	// The thing a box's copy was made of when the merc wears or carries it, else null.
	OBJECTTYPE* (*original)( const OBJECTTYPE* pObject ) = nullptr;
};

inline const ItemBoxHost* gpItemBoxHost = nullptr;

// Null takes it away again. The host must outlive its being bound.
inline void BindItemBoxHost( const ItemBoxHost* pHost ) { gpItemBoxHost = pHost; }

inline BOOLEAN ItemBoxHosted( ) { return gpItemBoxHost != nullptr; }

// TRUE when stock must leave it at that.
inline BOOLEAN ItemBoxHostTakes( ItemBoxPress press, UINT32 which = 0 )
{
	if ( !gpItemBoxHost ) return FALSE;
	if ( gpItemBoxHost->press ) gpItemBoxHost->press( press, which );
	return TRUE;
}

inline OBJECTTYPE* ItemBoxHostOriginal( const OBJECTTYPE* pObject )
{
	return gpItemBoxHost && gpItemBoxHost->original ? gpItemBoxHost->original( pObject ) : nullptr;
}

#endif
