#ifndef UTILS_BATTLE_EVENT_OBSERVER_H
#define UTILS_BATTLE_EVENT_OBSERVER_H

#include "types.h"

struct TAG_anitile;
struct TAG_anitile_params;
class REAL_OBJECT;
class TacticalActor;

// What stock shows and sounds while a battle goes on, told to one listener at the moment
// stock starts it. The dedicated co-op server listens: it has no screen and no sound, and
// its players' computers show the same. Without a listener nothing changes.
//
// A listener only takes notes. It is called from deep inside stock's own work, so it may
// not move, change or decide anything there.
class BattleEventObserver
{
public:
	// One sound, by its number or, with a number of NO_SAMPLE, by its file. `uiVolume` is
	// what it has close by, `sPlace` its tile or -1 when it comes from nowhere. Answers with a
	// number to end it by, or with NO_SAMPLE.
	virtual UINT32 soundStarted( UINT32 uiNumber, const CHAR8 *pFile, UINT32 uiVolume, UINT32 uiLoops,
		INT32 sPlace, UINT32 uiDelay ) = 0;
	// Stock cuts short what soundStarted gave this number.
	virtual void soundEnded( UINT32 uiSound ) = 0;
	// A shout or cry of somebody. `fCuts` ends their previous one.
	virtual void voiceStarted( const TacticalActor& actor, const CHAR8 *pFile, UINT32 uiVolume,
		BOOLEAN fSofterFarAway, BOOLEAN fCuts ) = 0;
	virtual void animationStarted( const TAG_anitile_params& params, TAG_anitile& animation ) = 0;
	// At the muzzle, after every step, and when it is over. Only bullets that count.
	virtual void bulletFlies( INT32 iBullet ) = 0;
	virtual void bulletEnds( INT32 iBullet ) = 0;
	// The same for a thrown, dropped or launched thing.
	virtual void objectFlies( const REAL_OBJECT& object ) = 0;
	virtual void objectEnds( const REAL_OBJECT& object ) = 0;
	// The light of a shot, on the tile in front of the shooter.
	virtual void muzzleLit( const TacticalActor& actor, INT32 sGridNo ) = 0;
	// The circles stock draws to point at somebody, at a place and at items.
	virtual void personMarked( const TacticalActor& actor, BOOLEAN fShort ) = 0;
	virtual void placeMarked( INT32 sGridNo, INT8 bLevel ) = 0;
	virtual void itemsMarked( INT32 sGridNo, INT8 bLevel ) = 0;
	// Where stock moves the camera when that place is not in view.
	virtual void cameraToPerson( const TacticalActor& actor, BOOLEAN fSlide ) = 0;
	virtual void cameraToPlace( INT32 sGridNo, BOOLEAN fSlide ) = 0;
	// It is the player's turn: the camera glides to the merc they lead, with the circles.
	virtual void cameraToSelected() = 0;
	// Where a merc's shot missed. Every player has their own setting for whether they see it.
	virtual void cameraToMiss( const TacticalActor& shooter, INT32 sGridNo ) = 0;
	// The number that floats beside somebody: life lost, or given back below zero.
	virtual void lifeShown( const TacticalActor& actor, INT32 iLost ) = 0;

protected:
	~BattleEventObserver() = default;
};

inline BattleEventObserver *gpBattleEventObserver = NULL;

// While somebody listens, SoundDir answers with the place itself: the server looks at no
// part of the map, and every player at another one.
constexpr UINT32 PLACED_SOUND_MARK = 0x40000000u;
constexpr UINT32 PlacedSoundPan( INT32 sGridNo )
{
	return PLACED_SOUND_MARK | static_cast<UINT32>( sGridNo );
}
constexpr INT32 PlaceOfSoundPan( UINT32 uiPan )
{
	return ( uiPan & PLACED_SOUND_MARK ) != 0 ? static_cast<INT32>( uiPan & ~PLACED_SOUND_MARK ) : -1;
}

#endif
