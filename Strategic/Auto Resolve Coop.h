#ifndef __AUTO_RESOLVE_COOP_H
#define __AUTO_RESOLVE_COOP_H

#include "types.h"
#include "Auto Resolve.h"

#include <cstddef>

// A dedicated co-op server fights stock's autoresolve at stock's pace, one step a frame, so
// that its players can watch the battle and press the buttons. The battle, its rules and
// its results are those of "Auto Resolve.cpp"; nothing here has a screen.

enum class NativePacedBattleStart : unsigned char { Started, InvalidContext, UnsupportedContext };
// The battle the headless pre-battle interface prepared: stock's Autoresolve button.
NativePacedBattleStart BeginPreparedPacedBattle();
// The battle of militia or unconscious mercs alone, for which stock opens autoresolve by
// itself. Refuses what RunHeadlessMilitiaAutoResolve refuses.
NativePacedBattleStart BeginMilitiaPacedBattle( GROUP& attacker );
// The same against creatures, or a raid.
NativePacedBattleStart BeginCreaturePacedBattle( UINT8 ubSectorX, UINT8 ubSectorY );
bool IsPacedBattleActive() noexcept;

// One frame, at the caller's own real time: a long gap counts as a short one.
void StepPacedBattle( UINT64 uiNowMilliseconds );

// Stock's buttons.
enum class NativePacedBattleSpeed : unsigned char { Play, Fast, Finish };
void PausePacedBattle();
void PlayPacedBattle( NativePacedBattleSpeed speed );
NativePacedBattleSpeed PacedBattleSpeed() noexcept;
// The mercs in these cells lay down their arms, and the enemy's offer is answered by them.
void LayDownArmsInPacedBattle( BOOLEAN (*fSurrenders)( INT32 iCell ) );
// Everybody has answered the offer: the battle goes on for those who refused, if any.
void EndPacedBattleSurrenderOffer();

// Stock's medical button after a victory (DetermineBandageButtonState, AutoBandageMercs).
enum class NativePacedBattleBandage : unsigned char { None, NobodyBleeds, NoDoctor, NoKit, Allowed };
NativePacedBattleBandage PacedBattleBandage();
// Whether everybody was bandaged.
bool BandageAfterPacedBattle();

// The rest of the battle in one go, for a server that stops. False: nobody can win it.
bool FinishPacedBattleAtOnce();
// Stock's Done button, for a battle that is over: casualties, promotions, loyalty and the
// time the battle took. The caller applies a lost sector (ApplyHeadlessAutoResolveSectorLoss)
// and then lets the squads that won go on.
NativeHeadlessAutoResolveResult ClosePacedBattle( NativeHeadlessAutoResolveSummary& summary );
// After that, with the map back: squads that were only passing through go on, and one may
// stop for somebody they meet (stock's PlayerGroupArrivedSafelyInSector).
void ContinueAfterPacedBattle();

// What the players would hear, by a rising number.
enum class NativePacedBattleSoundKind : unsigned char { Sample, Stream, MercVoice, MilitiaVoice, EnemyVoice };
struct NativePacedBattleSound
{
	UINT32 uiNumber = 0;
	NativePacedBattleSoundKind kind = NativePacedBattleSoundKind::Sample;
	UINT16 usSound = 0;
	UINT8 ubCell = 0, ubVolume = 0;
};
inline constexpr std::size_t PACED_BATTLE_SOUNDS = 32;
// The number of the newest one; 0 = none yet in this battle.
UINT32 NewestPacedBattleSound() noexcept;
// The last ones, oldest first; returns how many.
std::size_t CopyPacedBattleSounds( NativePacedBattleSound (&sounds)[ PACED_BATTLE_SOUNDS ] ) noexcept;

// How often somebody was hit: a client lets the face flash when it changes.
enum class NativePacedBattleTeam : unsigned char { Mercs, Militia, Enemies };
UINT8 PacedBattleHits( NativePacedBattleTeam team, INT32 iCell ) noexcept;

#endif
