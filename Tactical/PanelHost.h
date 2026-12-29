#ifndef TACTICAL_PANEL_HOST_H
#define TACTICAL_PANEL_HOST_H

#include "types.h"

// Stock's team panel and merc panel in a program that only shows the game: the co-op
// client. There the soldiers behind the panels are copies of the server's, so a button may
// not do anything to them. While a host is bound
//   - every button, once it is let go, tells the host which one it was and stops there
//     (TacticalPanelHostTakes); the host makes the order of it that a player may give.
//   - the regions under the faces, the hands and the slots do nothing at all
//     (TacticalPanelHosted); the client finds those itself from where they are.
//   - what only the server can know, such as whether the merc can climb here, is asked of
//     the host (TacticalPanelHostSays), and so is the seat of whoever rides
//     (TacticalPanelHostSeat): the list of the vehicles is the server's.
// Nothing is ever bound in the game itself or on the server: there every line below is a
// test that fails, and stock goes on as it always did.
//
// A new screen of the client that shows stock buttons over these soldiers needs the same
// one line in each of its callbacks, right after the button is let go:
//     if ( TacticalPanelHostTakes( TacticalPanelAction::Climb, pSoldier ) ) return;

class TacticalActor;

enum class TacticalPanelAction : UINT8
{
	None,
	EndTurn,
	Map,
	Squads,
	Options,
	Pause,
	StanceUp,
	StanceDown,
	Climb,
	Stealth,
	FireMode,
	Look,
	HandCursor,
	Talk,
	Mute,
	ViewLevel,
	PreviousMerc,
	NextMerc,
	DropPack,
	Zipper,
};

enum class TacticalPanelFact : UINT8
{
	CanClimb,       // the climb button
	CanGoLower,     // the stance down button
	LeftPack,       // the merc's pack lies somewhere: the button says "take it"
};

struct TacticalPanelHost
{
	// pSoldier is whose panel it is, or null for a button of the whole team.
	void (*press)( TacticalPanelAction action, TacticalActor* pSoldier ) = nullptr;
	BOOLEAN (*says)( TacticalPanelFact fact, const TacticalActor& soldier ) = nullptr;
	// The name of the seat the soldier sits in, or null.
	const CHAR16* (*seat)( const TacticalActor& soldier ) = nullptr;
};

inline const TacticalPanelHost* gpTacticalPanelHost = nullptr;

// Null takes it away again. The host must outlive its being bound.
inline void BindTacticalPanelHost( const TacticalPanelHost* pHost ) { gpTacticalPanelHost = pHost; }

inline BOOLEAN TacticalPanelHosted( ) { return gpTacticalPanelHost != nullptr; }

// TRUE when stock must leave it at that, also when the host has no use for the button.
inline BOOLEAN TacticalPanelHostTakes( TacticalPanelAction action, TacticalActor* pSoldier = nullptr )
{
	if ( !gpTacticalPanelHost ) return FALSE;
	if ( gpTacticalPanelHost->press ) gpTacticalPanelHost->press( action, pSoldier );
	return TRUE;
}

inline BOOLEAN TacticalPanelHostSays( TacticalPanelFact fact, const TacticalActor& soldier )
{
	return gpTacticalPanelHost && gpTacticalPanelHost->says && gpTacticalPanelHost->says( fact, soldier );
}

inline const CHAR16* TacticalPanelHostSeat( const TacticalActor& soldier )
{
	return gpTacticalPanelHost && gpTacticalPanelHost->seat ? gpTacticalPanelHost->seat( soldier ) : nullptr;
}

#endif
