#include "Auto Resolve Coop.h"
#include "Auto Resolve Internal.h"

#include "Assignments.h"
#include "Campaign Types.h"
#include "Game Clock.h"
#include "gameloop.h"
#include "MessageBoxScreen.h"
#include "Morale.h"
#include "Music Control.h"
#include "Overhead Types.h"
#include "PreBattle Interface.h"
#include "PreBattlePreparation.h"
#include "Queen Command.h"
#include "screenids.h"
#include "Sound Control.h"
#include "Creature Spreading.h"
#include "Strategic Movement.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "Town Militia.h"
#include "Vehicles.h"

#include <algorithm>
#include <array>
#include <cstring>

extern INT16 gsEnemyGainedControlOfSectorID;
void MapScreenDefaultOkBoxCallback( UINT8 bExitValue );

namespace
{
bool gfPacedBattle = false;
NativePacedBattleSpeed gPacedSpeed = NativePacedBattleSpeed::Play;
// The battle's clock: only the time it was stepped.
UINT32 guiPacedClock = 0;
UINT64 guiLastStep = 0;
// The window opens first, as stock's grows over the map for a second.
UINT32 guiPacedOpening = 0;
// Nobody can win: once the players get another look, and again while they can leave.
unsigned gStalls = 0;

constexpr UINT32 OPENING_MS = 1200;
constexpr UINT32 LONGEST_STEP_MS = 250;

std::array<NativePacedBattleSound, PACED_BATTLE_SOUNDS> gSounds{};
UINT32 guiNewestSound = 0;
UINT8 gubHits[ 3 ][ MAX_AR_TEAM_SIZE ];

// The squads that won and only passed through.
std::array<UINT8, 256> gArrivals{};
std::size_t gArrivalCount = 0;

// Stock keeps its autoresolve screen open: soldiers are made, removed and buried by it.
struct PacedBattleScope
{
	PacedBattleScope() : screen( OverrideCurrentScreen( AUTORESOLVE_SCREEN ) ) { guiAutoResolveClock = guiPacedClock; }
	~PacedBattleScope() { guiAutoResolveClock = 0; }
	ScopedCurrentScreenOverride screen;
};

void Record( NativePacedBattleSoundKind kind, UINT32 uiSound, INT32 iCell, UINT32 uiVolume )
{
	NativePacedBattleSound sound;
	sound.uiNumber = ++guiNewestSound;
	sound.kind = kind;
	sound.usSound = static_cast<UINT16>( uiSound );
	sound.ubCell = static_cast<UINT8>( iCell );
	sound.ubVolume = static_cast<UINT8>( (std::min)( uiVolume, 127u ) );
	gSounds[ ( sound.uiNumber - 1 ) % gSounds.size() ] = sound;
}

INT32 CellIn( const SOLDIERCELL *pTeam, INT32 iCount, const SOLDIERCELL *pCell )
{
	for( INT32 i = 0; i < iCount; ++i )
		if( &pTeam[ i ] == pCell ) return i;
	return -1;
}

void CountHits( SOLDIERCELL *pTeam, INT32 iCount, UINT8 *pHits )
{
	for( INT32 i = 0; i < iCount; ++i )
	{
		if( pTeam[ i ].uiFlags & CELL_HITBYATTACKER ) ++pHits[ i ];
		pTeam[ i ].uiFlags &= ~( CELL_HITBYATTACKER | CELL_DIRTY );
	}
}

void Start( UINT8 ubSectorX, UINT8 ubSectorY, BOOLEAN fWakeUp )
{
	std::memset( gubHits, 0, sizeof( gubHits ) );
	gSounds = {}; guiNewestSound = 0;
	gArrivalCount = 0;
	guiPacedClock = 1; guiPacedOpening = OPENING_MS; guiLastStep = 0;
	gStalls = 0;
	gPacedSpeed = NativePacedBattleSpeed::Play;
	gfPersistantPBI = TRUE; // stock's soldiers are only made for such a battle
	const PacedBattleScope scope;
	gfPacedBattle = true;
	SetUpHeadlessAutoResolve( ubSectorX, ubSectorY, fWakeUp );
	SetMusicMode( MUSIC_TACTICAL_ENEMYPRESENT ); // as the pre-battle interface does, which opens this one
}

void HandleBattleEnd()
{
	if( gpAR->ubBattleStatus == BATTLE_IN_PROGRESS || gpAR->fMoraleEventsHandled ) return;
	HandleAutoResolveBattleEnd();
	// Flugente: in any case, reset creature attack variables
	ResetCreatureAttackVariables();
}

void RejectSurrender()
{
	gpAR->fPlayerRejectedSurrenderOffer = TRUE;
	gpAR->fPendingSurrender = FALSE;
}

// The players can still end a battle that nobody wins.
bool SomebodyCanLeave()
{
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
		if( gpMercs[ i ].pSoldier->vitals().health() && !( gpMercs[ i ].uiFlags & CELL_RETREATED ) )
			return NativeBattleMercsCanRetreat();
	return false;
}
}

void RecordAutoResolveSample( UINT32 usNum, UINT32 ubVolume )
{
	if( gfPacedBattle ) Record( NativePacedBattleSoundKind::Sample, usNum, 0, ubVolume );
}

void RecordAutoResolveBattleSound( const SOLDIERCELL *pCell, UINT8 ubSound )
{
	if( !gfPacedBattle ) return;
	INT32 iCell = CellIn( gpMercs, gpAR->ubMercs, pCell );
	if( iCell >= 0 ) return Record( NativePacedBattleSoundKind::MercVoice, ubSound, iCell, 0 );
	iCell = CellIn( gpCivs, gpAR->ubCivs, pCell );
	if( iCell >= 0 ) return Record( NativePacedBattleSoundKind::MilitiaVoice, ubSound, iCell, 0 );
	iCell = CellIn( gpEnemies, gpAR->ubEnemies, pCell );
	if( iCell >= 0 ) Record( NativePacedBattleSoundKind::EnemyVoice, ubSound, iCell, 0 );
}

UINT32 NewestPacedBattleSound() noexcept
{
	return guiNewestSound;
}

std::size_t CopyPacedBattleSounds( NativePacedBattleSound (&sounds)[ PACED_BATTLE_SOUNDS ] ) noexcept
{
	const std::size_t count = (std::min)( static_cast<std::size_t>( guiNewestSound ), gSounds.size() );
	for( std::size_t i = 0; i < count; ++i )
		sounds[ i ] = gSounds[ ( guiNewestSound - count + i ) % gSounds.size() ];
	return count;
}

UINT8 PacedBattleHits( NativePacedBattleTeam team, INT32 iCell ) noexcept
{
	return iCell >= 0 && iCell < MAX_AR_TEAM_SIZE ? gubHits[ static_cast<unsigned>( team ) ][ iCell ] : 0;
}

bool IsPacedBattleActive() noexcept
{
	return gfPacedBattle;
}

NativePacedBattleStart BeginPreparedPacedBattle()
{
	if( gpAR || gfHeadlessAutoResolve || gfPacedBattle || gfPreBattleInterfaceActive || !IsHeadlessPreBattleActive() || !ResolvePreBattleGroup() ||
		!gfPersistantPBI || gubPBSectorZ || gubPBSectorX < 1 || gubPBSectorX > 16 || gubPBSectorY < 1 || gubPBSectorY > 16 ||
		GetCurrentScreen() != MAP_SCREEN || GetPendingNewScreen() == MSG_BOX_SCREEN )
		return NativePacedBattleStart::InvalidContext;
	if( !HeadlessPreBattleOffersAutoResolve() )
		return NativePacedBattleStart::UnsupportedContext;
	Start( gubPBSectorX, gubPBSectorY, FALSE );
	return NativePacedBattleStart::Started;
}

NativePacedBattleStart BeginMilitiaPacedBattle( GROUP& attacker )
{
	using Result = NativeHeadlessAutoResolveResult;
	if( gfPacedBattle ) return NativePacedBattleStart::InvalidContext;
	bool unconscious = false;
	const Result refused = CheckMilitiaAutoResolve( attacker, unconscious );
	if( refused != Result::Victory )
		return refused == Result::InvalidContext ? NativePacedBattleStart::InvalidContext : NativePacedBattleStart::UnsupportedContext;
	SetEnemyEncounterCode( NativeGroupAttackEncounterCode( attacker ) );
	if( !SetPreBattleGroup( &attacker ) )
		return NativePacedBattleStart::InvalidContext;
	Start( attacker.ubSectorX, attacker.ubSectorY, unconscious );
	return NativePacedBattleStart::Started;
}

NativePacedBattleStart BeginCreaturePacedBattle( UINT8 ubSectorX, UINT8 ubSectorY )
{
	using Result = NativeHeadlessAutoResolveResult;
	if( gfPacedBattle ) return NativePacedBattleStart::InvalidContext;
	bool unconscious = false;
	const Result refused = CheckCreatureAutoResolve( ubSectorX, ubSectorY, unconscious );
	if( refused != Result::Victory )
		return refused == Result::InvalidContext ? NativePacedBattleStart::InvalidContext : NativePacedBattleStart::UnsupportedContext;
	SetEnemyEncounterCode( CreatureAttackEncounterCode() );
	Start( ubSectorX, ubSectorY, unconscious );
	return NativePacedBattleStart::Started;
}

void StepPacedBattle( UINT64 uiNowMilliseconds )
{
	if( !gfPacedBattle || !gpAR ) return;
	const UINT32 uiPassed = guiLastStep && uiNowMilliseconds > guiLastStep ?
		static_cast<UINT32>( (std::min)( uiNowMilliseconds - guiLastStep, static_cast<UINT64>( LONGEST_STEP_MS ) ) ) : 0;
	guiLastStep = uiNowMilliseconds;
	// The clock stands still while the players consider the enemy's offer.
	if( gpAR->ubBattleStatus != BATTLE_IN_PROGRESS || gpAR->fPendingSurrender ) return;
	if( guiPacedOpening )
	{
		guiPacedOpening -= (std::min)( guiPacedOpening, uiPassed );
		return;
	}
	guiPacedClock += uiPassed;
	const PacedBattleScope scope;
	ProcessBattleFrame();
	CountHits( gpMercs, gpAR->ubMercs, gubHits[ 0 ] );
	CountHits( gpCivs, gpAR->ubCivs, gubHits[ 1 ] );
	CountHits( gpEnemies, gpAR->ubEnemies, gubHits[ 2 ] );
	if( gfHeadlessAutoResolveStalled && ( ++gStalls == 1 || SomebodyCanLeave() ) )
	{
		// Stock's Finish button would go on for ever. The players may still call their
		// mercs back.
		gfHeadlessAutoResolveStalled = false;
		guiHeadlessAutoResolveLimit += HEADLESS_AUTORESOLVE_MAX_MS;
		PlayPacedBattle( NativePacedBattleSpeed::Play );
		PausePacedBattle();
	}
	HandleBattleEnd();
}

void PausePacedBattle()
{
	if( gfPacedBattle && gpAR ) gpAR->fPaused = TRUE;
}

void PlayPacedBattle( NativePacedBattleSpeed speed )
{
	if( !gfPacedBattle || !gpAR ) return;
	gPacedSpeed = speed;
	gpAR->fPaused = FALSE;
	switch( speed )
	{
		case NativePacedBattleSpeed::Play: gpAR->uiTimeSlice = 1000 * gpAR->ubTimeModifierPercentage / 100; break;
		case NativePacedBattleSpeed::Fast: gpAR->uiTimeSlice = 4000; break;
		case NativePacedBattleSpeed::Finish:
			gpAR->uiTimeSlice = 0xffffffff;
			if( gpAR->fSound ) Record( NativePacedBattleSoundKind::Stream, AUTORESOLVE_FINISHFX, 0, HIGHVOLUME );
			gpAR->fSound = FALSE;
			break;
	}
}

NativePacedBattleSpeed PacedBattleSpeed() noexcept
{
	return gPacedSpeed;
}

void LayDownArmsInPacedBattle( BOOLEAN (*fSurrenders)( INT32 iCell ) )
{
	if( !gfPacedBattle || !gpAR || !gpAR->fPendingSurrender ) return;
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
	{
		SOLDIERCELL& cell = gpMercs[ i ];
		if( cell.uiFlags & CELL_RETREATED || !cell.pSoldier->vitals().health() || !fSurrenders( i ) ) continue;
		// Out of the battle, as somebody who got away is, but still here.
		cell.uiFlags &= ~CELL_RETREATING;
		cell.uiFlags |= CELL_RETREATED | CELL_SURRENDERED | CELL_DIRTY;
		gpAR->usPlayerAttack -= cell.usAttack;
		cell.usAttack = 0;
		gpAR->usPlayerDefence -= cell.usDefence;
		cell.usDefence = 0;
	}
}

void EndPacedBattleSurrenderOffer()
{
	if( !gfPacedBattle || !gpAR || !gpAR->fPendingSurrender ) return;
	RejectSurrender();
}

NativePacedBattleBandage PacedBattleBandage()
{
	if( !gfPacedBattle || !gpAR || gpAR->ubBattleStatus != BATTLE_VICTORY || !gpAR->ubAliveMercs ) return NativePacedBattleBandage::None;
	bool fBleeding = false, fDoctor = false;
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
	{
		TacticalActor& merc = *gpMercs[ i ].pSoldier;
		if( merc.vitals().bleeding() && merc.vitals().health() ) fBleeding = true;
		if( merc.vitals().health() >= OKLIFE && !merc.collapseState().tactical() && merc.statistics().medical() > 0 ) fDoctor = true;
	}
	return !fBleeding ? NativePacedBattleBandage::NobodyBleeds : !fDoctor ? NativePacedBattleBandage::NoDoctor :
		!FindMedicalKit() ? NativePacedBattleBandage::NoKit : NativePacedBattleBandage::Allowed;
}

bool BandageAfterPacedBattle()
{
	if( PacedBattleBandage() != NativePacedBattleBandage::Allowed ) return false;
	const PacedBattleScope scope;
	return AutoBandageMercs() != FALSE;
}

bool SettleAutoResolvePrisoners()
{
	bool fPrisoners = false, fEscaped = false;
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
	{
		if( !gpMercs[ i ].pSoldier->vitals().health() || !( gpMercs[ i ].uiFlags & CELL_RETREATED ) ) continue;
		( gpMercs[ i ].uiFlags & CELL_SURRENDERED ? fPrisoners : fEscaped ) = true;
	}
	if( !fPrisoners ) return false;
	BeginCaptureSquence();
	if( !fEscaped ) return true; // stock's own capture follows, for all of them
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
	{
		SOLDIERCELL& cell = gpMercs[ i ];
		if( !( cell.uiFlags & CELL_SURRENDERED ) || !cell.pSoldier->vitals().health() ) continue;
		HandleMoraleEvent( cell.pSoldier, MORALE_MERC_CAPTURED, gpAR->ubSectorX, gpAR->ubSectorY, 0 );
		EnemyCapturesPlayerSoldier( cell.pSoldier );
		cell.uiFlags &= ~CELL_RETREATED; // nobody who got away
	}
	EndCaptureSequence();
	return false;
}

bool FinishPacedBattleAtOnce()
{
	if( !gfPacedBattle || !gpAR ) return true;
	const PacedBattleScope scope;
	gpAR->fPaused = FALSE;
	gpAR->fSound = FALSE;
	gpAR->fInstantFinish = TRUE;
	gpAR->uiTimeSlice = 0xffffffff;
	if( !gpAR->uiCurrTime ) gpAR->uiCurrTime = guiPacedClock;
	for( int pass = 0; pass < 8 && gpAR->ubBattleStatus == BATTLE_IN_PROGRESS && !gfHeadlessAutoResolveStalled; ++pass )
	{
		if( gpAR->fPendingSurrender ) RejectSurrender();
		ProcessBattleFrame();
	}
	HandleBattleEnd();
	return gpAR->ubBattleStatus != BATTLE_IN_PROGRESS;
}

void PostponeAutoResolveArrival( UINT8 ubGroupID )
{
	if( gArrivalCount < gArrivals.size() ) gArrivals[ gArrivalCount++ ] = ubGroupID;
}

NativeHeadlessAutoResolveResult ClosePacedBattle( NativeHeadlessAutoResolveSummary& summary )
{
	using Result = NativeHeadlessAutoResolveResult;
	summary = {};
	if( !gfPacedBattle || !gpAR ) return Result::InvalidContext;
	HandleBattleEnd();
	summary.militia = gpAR->ubCivs;
	summary.enemies = gpAR->ubEnemies;
	summary.mercs = gpAR->ubMercs;
	summary.sectorLost = gsEnemyGainedControlOfSectorID >= 0;
	for( INT32 i = 0; i < gpAR->ubMercs; ++i )
		if( !gpMercs[ i ].pSoldier->vitals().health() ) ++summary.mercsKilled;
	for( INT32 i = 0; i < gpAR->ubCivs; ++i )
		if( gpCivs[ i ].pSoldier && gpCivs[ i ].pSoldier->vitals().health() < OKLIFE / 2 ) ++summary.militiaLost;
	for( INT32 i = 0; i < gpAR->ubEnemies; ++i )
		if( gpEnemies[ i ].pSoldier && gpEnemies[ i ].pSoldier->vitals().health() < OKLIFE ) ++summary.enemiesKilled;
	summary.battleSeconds = gpAR->uiTotalElapsedBattleTimeInMilliseconds / 1000;
	const UINT8 status = gpAR->ubBattleStatus;
	{
		const PacedBattleScope scope;
		RemoveAutoResolveInterface( TRUE );
	}
	// As closing stock's pre-battle interface does.
	gfPersistantPBI = FALSE;
	gfBlitBattleSectorLocator = FALSE;
	gfCantRetreatInPBI = FALSE;
	gfHeadlessAutoResolve = false;
	gfHeadlessAutoResolveStalled = false;
	gfPacedBattle = false;
	switch( status )
	{
		case BATTLE_VICTORY: return Result::Victory;
		case BATTLE_DEFEAT: return Result::Defeat;
		case BATTLE_SURRENDERED:
		case BATTLE_CAPTURED: return Result::Captured;
		case BATTLE_RETREAT: return Result::Retreat;
		default: return Result::Stalled;
	}
}

void ContinueAfterPacedBattle()
{
	const std::size_t count = gArrivalCount;
	gArrivalCount = 0;
	for( std::size_t i = 0; i < count; ++i )
		if( GROUP* const group = GetGroup( gArrivals[ i ] ); group && group->usGroupTeam == OUR_TEAM && group->pPlayerList )
			PlayerGroupArrivedSafelyInSector( group, i == 0 );
	// Stock's map screen tells about promoted militia next.
	if( gbMilitiaPromotions )
	{
		CHAR16 str[ 512 ];
		BuildMilitiaPromotionsString( str );
		DoScreenIndependantMessageBox( str, MSG_BOX_FLAG_OK, MapScreenDefaultOkBoxCallback );
	}
}
