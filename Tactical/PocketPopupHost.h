#ifndef TACTICAL_POCKET_POPUP_HOST_H
#define TACTICAL_POCKET_POPUP_HOST_H

#include "types.h"

// Stock's menu over an empty pocket of the selected merc on the map (PocketPopupDefault,
// PocketPopupFull): what of the open sector inventory goes in there, and magazines out of
// its boxes of rounds. In a program that only shows the game, the co-op client, a choice may
// change nothing: while a host is bound it hears what was chosen, and the menu goes away.
//
// Nothing is ever bound in the game itself or on the server. (Tactical/ItemBoxHost.h does
// the same for the item's box.)

class OBJECTTYPE;

struct PocketPopupHost
{
	// The least worn of a pile, as many as the pocket takes. The sector inventory may have
	// been filled anew since the menu opened: the address only says which pile it was.
	void (*place)( const OBJECTTYPE* pPile, UINT16 usPocket ) = nullptr;
	// Magazines of a kind, out of this box of rounds.
	void (*magazines)( const OBJECTTYPE* pBox, UINT16 usMagazine, UINT16 usPocket ) = nullptr;
};

inline const PocketPopupHost* gpPocketPopupHost = nullptr;

// Null takes it away again. The host must outlive its being bound.
inline void BindPocketPopupHost( const PocketPopupHost* pHost ) { gpPocketPopupHost = pHost; }

// Interface Items.cpp has the menu.
BOOLEAN PocketPopupShown( );
void HidePocketPopup( );

#endif
