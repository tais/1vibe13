#include "TacticalActorDamageResolution.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
	#include "builddefines.h"
#include "TacticalWorldAdapter.h"
	#include "sgp_bounded_string.h"
	#include "Bullets.h"
	#include <stdio.h>
	#include <string.h>
	#include "WCheck.h"
	#include "stdlib.h"
	#include "DEBUG.H"
	#include "math.h"
	#include "worlddef.h"
	#include "worldman.h"
	#include "renderworld.h"
	#include "Assignments.h"
	#include "TacticalActor.h"
	#include "TacticalActorStateFlags.h"
	#include "SoldierRepository.h"
	#include "Animation Control.h"
	#include "Animation Data.h"
	#include "Isometric Utils.h"
	#include "Event Pump.h"
	#include "Timer Control.h"
	#include "Render Fun.h" 
	#include "Render Dirty.h"
	#include "mousesystem.h"
	#include "Interface.h"
	#include "sysutil.h"
	#include "FileMan.h"
	#include "Points.h"
	#include "random.h"
	#include "ai.h"
	#include "Interactive Tiles.h"
	#include "Soldier Ani.h"
	#include "english.h"
	#include "Overhead.h"
	#include "Soldier Profile.h"
	#include "Game Clock.h"
	#include "Soldier Create.h"
	#include "Merc Hiring.h"
	#include "Game Event Hook.h"
	#include "message.h"
	#include "strategicmap.h"
	#include "strategic.h"
	#include "Items.h"
	#include "Soldier Add.h"
	#include "history.h"
	#include "Squads.h"
	#include "Strategic Merc Handler.h"
	#include "Dialogue Control.h"
	#include "Map Screen Interface.h"
	#include "Map Screen Interface Map.h"
	#include "screenids.h"
	#include "jascreens.h"
	#include "Text.h"
	#include "Merc Contract.h"
	#include "LaptopSave.h"
	#include "personnel.h"
	#include "Auto Resolve.h"
	#include "Map Screen Interface Bottom.h"
	#include "Quests.h"
	#include "GameSettings.h"
	#include "mercs.h"
	#include "Handle Doors.h"
	#include "Campaign Types.h"
	#include "Tactical Save.h"
	#include "BobbyRMailOrder.h"
	#include "finances.h"
	#include "TeamTurns.h"
	#include "gameloop.h"
	#include "Options Screen.h"
#include "physics.h"
#include "Explosion Control.h"
#include "SmokeEffects.h"
#include "MPChatScreen.h"
#include "sgp_logger.h"
#include "InterruptWire.h"
#include "LegacyServerIngress.h"
#include <array>
#include "Simulation Commands.h"
#include "TacticalEntityHost.h"
#include "TacticalActorPendingActionTypes.h"

#include "SdlNetTransport.h"
#include <assert.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <limits>
#include <stdlib.h>
#include "Music Control.h"
#include "Map Edgepoints.h"

using namespace ja2::mp;
using namespace ja2::mp::net;

#include "fresh_header.h"
#include "network.h"
#include "opplist.h"

#include "Tactical Placement GUI.h"
#include "PreBattle Interface.h"
#include "mapscreen.h"

#include "MessageBoxScreen.h"
#include "CampaignMercenaryPolicy.h"
#include "GameContext.h"

#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>
#include <vfs/Core/vfs_profile.h>
#include <vfs/Core/vfs_file_raii.h>
#include <vfs/Core/vfs_os_functions.h>
#include <vfs/Core/File/vfs_file.h>
#include "transfer_rules.h"

#include "Keys.h"
#include "types.h"
#include "connect.h"
#include "message.h"
#include "Event Pump.h"
#include "Soldier Init List.h"
#include "Overhead.h"
#include "Weapons.h"
#include "Merc Hiring.h"
#include "Soldier Profile.h"
#include "environment.h"
#include "lighting.h"
#include "laptop.h"
#include "Interface Panels.h"
#include "Game Init.h"
#include "Debug Control.h"
#include "MPConnectScreen.h"
#include "INIReader.h"
#include "Map Screen Interface Border.h"

extern CHAR16 gzFileTransferDirectory[100];

// WANNE: FILE TRANSFER
BOOLEAN		fClientReceivedAllFiles;
STRING512	client_executableDir;
STRING512	client_fileTransferDirectoryPath;	// the clients file transfer directory absolut path
STRING512	server_fileTransferDirectoryPath;	// the server file transfer directory absolut path
INT16		fileTransferProgress = 0;
INT16		serverSyncClientsDirectory = 0;

unsigned char GetPacketIdentifier(SdlNetEvent *p);
unsigned char packetIdentifier;

// OJW - 20090405
STRING512	gCurrentTransferFilename;
INT32		gCurrentTransferBytes = 0;
INT32		gTotalTransferBytes = 0;

extern BOOLEAN gfTemporaryDisablingOfLoadPendingFlag;

extern INT8 SquadMovementGroups[ ];
SdlNetPeer *client;
// WANNE: FILE TRANSFER
SdlNetFileTransfer fltClient;	// flt2

// --- MP wire-hardening helpers (PR-1) -------------------------------------
// Every recieveX/sendX RPC handler receives a heap buffer sized to the actual
// wire payload, then casts it to one fixed MP v3.2 structure. Those packet
// layouts have no extension mechanism, so reject both truncation and trailing
// bytes before the cast. This also keeps the client boundary aligned with the
// embedded and standalone server ingress policy.
#define RPC_REQUIRE_BYTES(p,T) do { \
	if (!(p) || !LegacyMessageHasExactPayload( \
		(p)->data, (p)->size, sizeof(T))) return; \
} while (0)

// Resolve a wire soldier id without relying on SoldierID's constructors. A raw
// RPC memcpy can leave the index anywhere in 0..65535.
static TacticalActor* ResolveMerc(UINT16 i)
{
	if ( i >= TOTAL_SOLDIERS )
		return NULL;
	return GetJa2SoldierRepository().resolve(i);
}

// Most movement/action handlers require an actor that is still live.
static TacticalActor* SafeMerc(UINT16 i)
{
	TacticalActor* soldier = ResolveMerc(i);
	return ( soldier && soldier->roster().active() )
		? soldier
		: NULL;
}

static TacticalActor* SafeMercInSector(UINT16 i)
{
	TacticalActor* soldier = SafeMerc(i);
	return ( soldier && soldier->roster().inSector() )
		? soldier
		: NULL;
}

// gAnimControl[] / TacticalActorAnimationTransitions::initializeAnimation() are indexed by animation state;
// any wire value >= NUMANIMATIONSTATES is an OOB read / invalid anim init.
static BOOLEAN IsValidAnimState(UINT16 s)
{
	return s < NUMANIMATIONSTATES;
}

static bool IsValidLegacyGridNo(INT32 gridNo)
{
	return gridNo >= 0 && gridNo < WORLD_MAX;
}

static bool IsValidLegacyWorldLevel(INT32 level)
{
	return level >= FIRST_LEVEL && level <= SECOND_LEVEL;
}

static bool IsValidLegacyItem(UINT16 item)
{
	return item > 0 && item < MAXITEMS && item < gMAXITEMS_READ;
}

static bool IsValidLegacyExplosiveItem(UINT16 item)
{
	return IsValidLegacyItem(item) && Item[item].ubClassIndex <= MAXITEMS;
}

static bool IsLegacySmokeExplosiveType(UINT8 type)
{
	switch ( type )
	{
		case EXPLOSV_MUSTGAS:
		case EXPLOSV_BURNABLEGAS:
		case EXPLOSV_TEARGAS:
		case EXPLOSV_SMOKE:
		case EXPLOSV_CREATUREGAS:
		case EXPLOSV_SIGNAL_SMOKE:
		case EXPLOSV_SMOKE_DEBRIS:
		case EXPLOSV_SMOKE_FIRERETARDANT:
			return true;
		default:
			return false;
	}
}

static bool IsFiniteLegacyWorldPosition(FLOAT worldX, FLOAT worldY, FLOAT worldZ)
{
	return std::isfinite(worldX) && std::isfinite(worldY) &&
		std::isfinite(worldZ) && worldX >= 0.0f && worldY >= 0.0f &&
		WORLD_COORD_COLS > 0 && WORLD_COORD_ROWS > 0 &&
		worldX < static_cast<FLOAT>(WORLD_COORD_COLS) &&
		worldY < static_cast<FLOAT>(WORLD_COORD_ROWS) &&
		worldZ >= static_cast<FLOAT>(std::numeric_limits<INT16>::min()) &&
		worldZ <= static_cast<FLOAT>(std::numeric_limits<INT16>::max());
}

static bool IsFiniteLegacyPhysicsForce(FLOAT force)
{
	return std::isfinite(force) &&
		force >= static_cast<FLOAT>(std::numeric_limits<INT16>::min()) &&
		force <= static_cast<FLOAT>(std::numeric_limits<INT16>::max());
}

static bool IsValidLegacyFixedWorldPosition(INT64 fixedX, INT64 fixedY,
	INT64 fixedZ)
{
	if ( fixedX < 0 || fixedY < 0 )
		return false;
	const INT64 worldX = fixedX / FIXEDPT_FRACTIONAL_RESOLUTION;
	const INT64 worldY = fixedY / FIXEDPT_FRACTIONAL_RESOLUTION;
	const INT64 worldZ = fixedZ / FIXEDPT_FRACTIONAL_RESOLUTION;
	return worldX >= 0 && worldY >= 0 && worldX < WORLD_COORD_COLS &&
		worldY < WORLD_COORD_ROWS &&
		worldZ >= std::numeric_limits<INT16>::min() &&
		worldZ <= std::numeric_limits<INT16>::max();
}

static bool IsValidLegacyFixedIncrement(INT64 increment)
{
	const INT64 whole = increment / FIXEDPT_FRACTIONAL_RESOLUTION;
	return whole >= std::numeric_limits<INT16>::min() &&
		whole <= std::numeric_limits<INT16>::max();
}
// --------------------------------------------------------------------------

class ClientTransferCB : public SdlNetFileReceiver
{
	public:
		// This method gets called for each file when it is completly received by the client.
		// Now the file will be saved on the client
		bool OnFile(SdlNetFileInfo *onFileStruct)
		{

			if(!transferRules)
			{
				transferRules = new CTransferRules();
				transferRules->initFromTxtFile("transfer_rules.txt");
			}
			// Get the directory path of the file and output it to the user!
			char* targetFileName = ExtractFilename(onFileStruct->fileName);
			//ScreenMsg( FONT_BCOLOR_ORANGE, MSG_CHAT, MPClientMessage[58], targetFileName);

			vfs::Path fileName(onFileStruct->fileName);
			vfs::String::str_t const& valid_str = fileName.c_wcs();
			vfs::String::size_t pos = valid_str.find(L":");
			if(pos != vfs::String::str_t::npos)
			{
				// absolute path?? these are invalid and the server is not supposed to send us such paths
				// potentialy malicious server -> output error
				return false;
			}
			if(valid_str.substr(0,2) == vfs::Const::DOTDOT())
			{
				// trying to break out from the profile?
				// potentialy malicious server -> output error
				return false;
			}
			if(transferRules && (transferRules->applyRule(valid_str) == CTransferRules::DENY))
			{
				// sent file was on our ignore list
				// it may be OK that the server's list and the clients' lists diverge
				// send message to server that we cannot accept this file
				return false;
			}

			strcpy(gCurrentTransferFilename,onFileStruct->fileName);
			
			try
			{
				vfs::COpenWriteFile wfile(fileName,true,true);
				wfile->write(onFileStruct->fileData,onFileStruct->finalDataLength);
			}
			catch(vfs::Exception& ex)
			{
				SGP_ERROR(ex.what());
				ScreenMsg( FONT_BCOLOR_BLUE, MSG_CHAT, MPClientMessage[70], targetFileName);				
			}

			//ScreenMsg( FONT_BCOLOR_ORANGE, MSG_MPSYSTEM, L"Saved file local in %S", file);

			// The transport owns the borrowed data for the duration of this callback.
			return true;
		}

		// WANNE: FILE TRANSFER: This method gets called each periodically
		virtual void OnFileProgress(SdlNetFileInfo *onFileStruct,unsigned int partCount,unsigned int partTotal,unsigned int partLength, char *firstDataChunk)
		{
			static UINT32 iNextTransferProgressUpdateTime;

			gCurrentTransferBytes += (INT32)(onFileStruct->finalDataLength * (float)(1.0f/(float)partTotal));

			if (guiBaseJA2NoPauseClock >= iNextTransferProgressUpdateTime)
			{
				// Display a server-relative name when the advertised filename really
				// starts with that prefix. The old generic replacement helper used an
				// unbounded sprintf into a static buffer and removed matches from the
				// middle of paths as well.
				const char* relativeFname = onFileStruct->fileName;
				const size_t serverPrefixLength = strlen(server_fileTransferDirectoryPath);
				if (serverPrefixLength > 0 &&
				    strncmp(relativeFname, server_fileTransferDirectoryPath, serverPrefixLength) == 0)
				{
					relativeFname += serverPrefixLength;
				}
				snprintf(gCurrentTransferFilename, sizeof(gCurrentTransferFilename), "%s", relativeFname);

				iNextTransferProgressUpdateTime = guiBaseJA2NoPauseClock + 100;
				// update all clients of our file transfer progress
				INT8 currentProgress = (INT8)(100.0f * (float)((float)gCurrentTransferBytes/(float)gTotalTransferBytes));

				SetConnectScreenSubMessageA(gCurrentTransferFilename); // setting this also causes connect screen to refresh

				if (recieved_settings && CLIENT_NUM > 0 && CLIENT_NUM <= 4)
				{
					client_progress[CLIENT_NUM-1] = currentProgress;
					client_downloading[CLIENT_NUM-1] = 1;
					fDrawCharacterList = true;

					progress_struct prog;
					prog.client_num = CLIENT_NUM;
					prog.downloading = 1;
					prog.progress = currentProgress;

					client->SendMessage("sendDOWNLOADSTATUS", (const char*)&prog, sizeof(progress_struct), AnyConnection, true);
				}
			}

			/*INT16 currentProgress = 100 * partCount/partTotal;
			INT16 fileTransferProgressNew = 0;

			// WANNE: FILE TRANSFER: Only output (0, 25, 50, 75) percentage
			if (currentProgress < 25)
				fileTransferProgressNew = 0;
			else if (currentProgress < 50)
				fileTransferProgressNew = 25;
			else if (currentProgress < 75)
				fileTransferProgressNew = 50;
			else
				fileTransferProgressNew = 75;

			if (fileTransferProgressNew != fileTransferProgress)
			{
				char* targetFileName = ExtractFilename(onFileStruct->fileName);
				fileTransferProgress = fileTransferProgressNew;
				ScreenMsg( FONT_BCOLOR_BROWN, MSG_MPSYSTEM, MPClientMessage[59], targetFileName, fileTransferProgress);
			}*/


			//ScreenMsg( FONT_BLUE, MSG_MPSYSTEM, L"(%i%%) %S", 100*partCount/partTotal, onFileStruct->fileName);
			//ScreenMsg( FONT_BLUE, MSG_MPSYSTEM, L"%i (%i%%) %i/%i %S %ib->%ib / %ib->%ib\n", onFileStruct->setID, 100*partCount/partTotal, onFileStruct->fileIndex+1, onFileStruct->setCount, onFileStruct->fileName, onFileStruct->compressedTransmissionLength, onFileStruct->finalDataLength, onFileStruct->setTotalCompressedTransmissionLength, onFileStruct->setTotalFinalLength, firstDataChunk);

			//printf("%i (%i%%) %i/%i %s %ib->%ib / %ib->%ib\n", onFileStruct->setID, 100*partCount/partTotal, onFileStruct->fileIndex+1, onFileStruct->setCount, onFileStruct->fileName, onFileStruct->compressedTransmissionLength, onFileStruct->finalDataLength, onFileStruct->setTotalCompressedTransmissionLength, onFileStruct->setTotalFinalLength, firstDataChunk);
		}

		virtual bool OnDownloadComplete(void)
		{
			//printf("Download complete.\n");
			if (serverSyncClientsDirectory)
			{
				ScreenMsg( FONT_RED, MSG_MPSYSTEM, MPClientMessage[60]);
				SetConnectScreenSubMessageW(MPClientMessage[60]); // setting this also causes connect screen to refresh

				//fileTransferProgress = 0;
				if(transferRules)
				{
					delete transferRules;
					transferRules = NULL;
				}

				if (recieved_settings && CLIENT_NUM > 0 && CLIENT_NUM <= 4)
				{
					// notify ourselves
					client_progress[CLIENT_NUM-1] = 0;
					client_downloading[CLIENT_NUM-1] = 0;
					// notify others
					progress_struct prog;
					prog.client_num = CLIENT_NUM;
					prog.downloading = 0; // notify clients we have finished
					prog.progress = 0;

					fDrawCharacterList = true;

					client->SendMessage("sendDOWNLOADSTATUS", (const char*)&prog, sizeof(progress_struct), AnyConnection, true);
				}
			}

			// Set a flag that we have received all the files. This is used that when another client connects we do not want to receive the files again!
			fClientReceivedAllFiles = TRUE;

			// Returning false automatically deallocates the automatically allocated handler that was created by DirectoryDeltaTransfer
			return false;
		}

	private:
		char *ExtractFilename(char *pathname) 
		{
			char *s;

			if ((s=strrchr(pathname, '\\')) != NULL) s++;
			else if ((s=strrchr(pathname, '/')) != NULL) s++;
			else if ((s=strrchr(pathname, ':')) != NULL) s++;
			else s = pathname;
			return s;
		}

		// client has an ignore list too, as the server doesn't have to play by the rules
		static CTransferRules* transferRules;

} transferCallback;


CTransferRules* ClientTransferCB::transferRules = NULL;


ClientTransferCB transferCBClient;

// OJW - 20081222
player_stats gMPPlayerStats[5];

// Arbiter-driven banner state: when the server grants an enemy interrupt against
// us, our turn is paused but our LOCAL turn machine (StartPlayerTeamTurn, the
// per-frame turn timer, a late EndInterrupt) keeps trying to re-assert the green
// "PLAYER'S TURN" bar -- which made the GUI lie that we could still act (the bug
// only showed on the FIRST interrupt of a turn, a pure ordering race). This holds
// the interrupting team (0 = not interrupted); AddTopMessage forces any green bar
// to the enemy-interrupt bar while it is non-zero. Cleared on resume_turn / new turn.
int gMpEnemyInterruptTeam = 0;
bool gMpSerializedInterruptActive = false;
bool gMpLocalSerializedInterruptHolder = false;
SoldierID gMpSerializedInterruptTarget = NOBODY;
static bool gMpSerializedInterruptReleaseRequested = false;
static SoldierID gMpSerializedInterruptTargetWire = NOBODY;

static void ClearSerializedInterruptClientState()
{
	gMpSerializedInterruptActive = false;
	gMpLocalSerializedInterruptHolder = false;
	gMpSerializedInterruptTarget = NOBODY;
	gMpSerializedInterruptReleaseRequested = false;
	gMpSerializedInterruptTargetWire = NOBODY;
	gMpEnemyInterruptTeam = 0;
}

// OJW - 20090503 - get rid of compile error
#pragma pack (1)

typedef struct
{
	UINT8		ubProfileID;
	int		team;
	BOOLEAN fCopyProfileItemsOver;
	INT8 bTeam;

} send_hire_struct;

typedef struct
{
	UINT16	ubProfileID;

} send_dismiss_struct;

typedef struct
{
	SoldierID	usSoldierID;
	FLOAT		dNewXPos;
	FLOAT		dNewYPos;

} gui_pos;

typedef struct
{
	SoldierID	usSoldierID;
	INT16		usNewDirection;

} gui_dir;

typedef struct
{	
	UINT8 tsnetbTeam;
	UINT8 tsubNextTeam;
} turn_struct;

// PORTABLE WIRE FORMAT (H17): AI_STRUCT (SOLDIERCREATE_STRUCT + OBJECTTYPE slot[55]) is gone.
// It embedded std::vector/std::list and a TacticalActor* whose layout is STL/ABI-specific and
// which leaked sender heap pointers over the wire. See SerializeAI/DeserializeAI below.

// PORTABLE WIRE FORMAT (H16): the old netb_struct shipped the WHOLE BULLET struct, which
// embeds heap pointers (LEVELNODE* pNodes[60], TacticalActor* pFirer, ANITILE* x2) and is not
// pack(1) -- so its size/offsets differ 32<->64-bit and by ABI, AND it leaked sender heap
// addresses over the wire. The receiver only ever reconstructs from a handful of scalars,
// so carry exactly those in an in-memory bullet_wire and serialize it field-by-field below.
struct bullet_wire
{
	INT32   iBullet;
	UINT16  ubFirerID;            // SoldierID.i (already MP-encoded by the sender)
	UINT16  usFlags;
	UINT16  usHandItem;
	INT8    bStartCubesAboveLevelZ;
	INT8    bEndCubesAboveLevelZ;
	UINT8   fCheckForRoof;
	UINT8   fAimed;
	UINT16  ubItemStatus;
	INT16   sHitBy;
	INT32   sTargetGridNo;
	INT32   iImpact;
	INT32   iRange;
	INT32   iDistanceLimit;
	INT64   qCurrX;              // FIXEDPT
	INT64   qCurrY;
	INT64   qCurrZ;
	INT64   qIncrX;
	INT64   qIncrY;
	INT64   qIncrZ;
	double  ddHorizAngle;
};
// SerializeBullet byte budget: 4 +2+2+2 +1*4 +2+2 +4*4 +8*6 +8 = 90
#define BULLET_WIRE_BYTES 90

typedef struct
{
	SoldierID ubID;
	INT8 bTeam;
	UINT16 gubOutOfTurnPersons;
	UINT16 gubOutOfTurnOrder[MAXMERCS];
	BOOLEAN fMarkInterruptOccurred;
	SoldierID Interrupted;
} INT_STRUCT;

typedef struct
{
	UINT8 client_num;
	bool status;
	UINT8 ready_stage;
} ready_struct;

typedef struct
{
	INT32 remote_id;
	INT32 local_id;

}bullets_table;

typedef struct
	{
		UINT8 ubResult;
	}kickR;

typedef struct
{
	UINT8 client_num;
	BOOLEAN bToAll;
	// PORTABLE WIRE FORMAT (H15/M4): was `CHAR16 msg[512]` == `wchar_t[512]`, which is
	// 2048B on mac/linux (4B wchar) but 1024B on Windows (2B wchar) -- a Windows client and
	// a Linux peer could not exchange chat at all. Carry the text as fixed-width UTF-16LE
	// (uint16_t) and convert at the send/receive boundary (MPTextToWire / MPTextFromWire).
	uint16_t msg[512];
} chat_msg;
// 1 (client_num) + 1 (bToAll) + 512*2 (msg), packed -> 1026 bytes on every target.
static_assert(sizeof(chat_msg) == 1026, "chat_msg wire size changed");

// OJW - 20091002 - explosions
typedef struct
{
	float dLifeSpan;
	float dX;
	float dY;
	float dZ;
	float dForceX;
	float dForceY;
	float dForceZ;
	UINT32 sTargetGridNo;
	SoldierID ubID;
	UINT8 ubActionCode;
	UINT32 uiActionData;
	UINT16 usItem;
	INT32 RealObjectID; // the local ID on the initiating client
	bool IsThrownGrenade; // could be mortar
	UINT32 uiPreRandomIndex;
	// M12 - short-term inventory/ammo replication: carry the real thrown-object
	// state instead of reconstructing it from item defaults on the receiver.
	INT16 sItemStatus;       // (*pGameObj)[0]->data.objectStatus (status %)
	UINT16 usShotsLeft;      // (*pGameObj)[0]->data.gun.ubGunShotsLeft (loaded launcher shells)
	UINT8 ubNumberOfObjects; // stack count thrown / consumed
	// L1 - sequence number so a dropped/duplicated/out-of-order grenade event
	// cannot silently drift guiPreRandomIndex on the receiver.
	UINT32 uiGrenadeEventSeq;
} physics_object;

typedef struct
{
	float dX;
	float dY;
	float dZ;
	INT32 sGridNo;
	bool bWasDud;
	SoldierID ubOwnerID;
	INT32 RealObjectID; // the local ID on the initiating client
	UINT32 uiPreRandomIndex; // send out our current pre-random index
} grenade_result;

typedef struct
{
	UINT32 sGridNo;
	SoldierID ubID;
	UINT16 usItem;
	UINT8 ubItemStatus;
	UINT32 uiWorldIndex; // the local World Index of this bomb on its creators client
	UINT16 usFlags;
	UINT8 ubLevel;
	INT8 bDetonatorType;
	INT8 bDelayFreq;
} explosive_obj;

typedef struct
{
	SoldierID ubID;
	UINT32 uiWorldItemIndex;
	UINT8 ubMPTeamIndex;
	UINT32 uiPreRandomIndex; // send out our current pre-random index
} detonate_struct;

typedef struct
{
	UINT32 uiWorldItemIndex;
	UINT8 ubMPTeamIndex;
	SoldierID ubID;
	UINT32 sGridNo;
	UINT32 uiPreRandomIndex; // send out our current pre-random index
} disarm_struct;

typedef struct
{
	INT32 sGridNo;
	UINT8 ubRadius;
	UINT16 usItem;
	SoldierID ubOwner;
	BOOLEAN fSubsequent;
	INT8 bLevel;
	INT32 iSmokeEffectID;
	UINT32 uiPreRandomIndex;
} spreadeffect_struct;

typedef struct
{
	UINT8		ubDamageFunc; // 1 - gas damage , 2 - explosive damage
	SoldierID	ubSoldierID;
	UINT16		usExplosiveClassID;
	INT16		sSubsequent;
	BOOL			fRecompileMovementCosts;
	INT16		sWoundAmt;
	INT16		sBreathAmt;
	SoldierID	ubAttackerID;
	UINT16		usItem;
	INT32		sBombGridNo;
	UINT32		uiDist;
	UINT32		uiPreRandomIndex;
} explosiondamage_struct;

static_assert(sizeof(send_hire_struct) == LegacyHirePayloadBytes,
	"legacy hire wire size changed");
static_assert(sizeof(send_dismiss_struct) == LegacyDismissPayloadBytes,
	"legacy dismiss wire size changed");
static_assert(sizeof(gui_pos) == LegacyGuiPositionPayloadBytes,
	"legacy GUI-position wire size changed");
static_assert(sizeof(gui_dir) == LegacyGuiDirectionPayloadBytes,
	"legacy GUI-direction wire size changed");
static_assert(sizeof(turn_struct) == LegacyTurnPayloadBytes,
	"legacy turn wire size changed");
static_assert(sizeof(ready_struct) == LegacyReadyPayloadBytes,
	"legacy ready wire size changed");
static_assert(BULLET_WIRE_BYTES == LegacyBulletPayloadBytes,
	"legacy bullet wire size changed");
static_assert(sizeof(physics_object) == LegacyGrenadePayloadBytes,
	"legacy grenade wire size changed");
static_assert(sizeof(grenade_result) == LegacyGrenadeResultPayloadBytes,
	"legacy grenade-result wire size changed");
static_assert(sizeof(explosive_obj) == LegacyPlantExplosivePayloadBytes,
	"legacy planted-explosive wire size changed");
static_assert(sizeof(detonate_struct) == LegacyDetonateExplosivePayloadBytes,
	"legacy detonation wire size changed");
static_assert(sizeof(disarm_struct) == LegacyDisarmExplosivePayloadBytes,
	"legacy disarm wire size changed");
static_assert(sizeof(spreadeffect_struct) == LegacySpreadEffectPayloadBytes,
	"legacy spread-effect wire size changed");
static_assert(sizeof(explosiondamage_struct) ==
	LegacyExplosionDamagePayloadBytes,
	"legacy explosion-damage wire size changed");
static_assert(offsetof(send_hire_struct, team) == LegacyHireAllianceOffset &&
	offsetof(send_hire_struct, fCopyProfileItemsOver) ==
		LegacyHireCopyItemsOffset &&
	offsetof(send_hire_struct, bTeam) == LegacyHireTacticalTeamOffset,
	"legacy hire authority offsets changed");
static_assert(offsetof(send_dismiss_struct, ubProfileID) ==
	LegacyDismissActorOffset, "legacy dismiss actor offset changed");
static_assert(offsetof(gui_pos, usSoldierID) == LegacyGuiActorOffset &&
	offsetof(gui_dir, usSoldierID) == LegacyGuiActorOffset &&
	offsetof(gui_dir, usNewDirection) == LegacyGuiDirectionOffset,
	"legacy GUI authority offsets changed");
static_assert(offsetof(physics_object, ubID) == LegacyGrenadeActorOffset &&
	offsetof(physics_object, ubActionCode) ==
		LegacyGrenadeActionCodeOffset &&
	offsetof(physics_object, uiActionData) ==
		LegacyGrenadeActionDataOffset,
	"legacy grenade actor offset changed");
static_assert(offsetof(grenade_result, ubOwnerID) ==
	LegacyGrenadeResultActorOffset,
	"legacy grenade-result actor offset changed");
static_assert(offsetof(explosive_obj, sGridNo) ==
	LegacyPlantExplosiveGridOffset &&
	offsetof(explosive_obj, ubID) == LegacyPlantExplosiveActorOffset &&
	offsetof(explosive_obj, usItem) == LegacyPlantExplosiveItemOffset &&
	offsetof(explosive_obj, ubItemStatus) ==
		LegacyPlantExplosiveStatusOffset &&
	offsetof(explosive_obj, uiWorldIndex) ==
		LegacyPlantExplosiveWorldIndexOffset &&
	offsetof(explosive_obj, ubLevel) == LegacyPlantExplosiveLevelOffset &&
	offsetof(explosive_obj, bDetonatorType) ==
		LegacyPlantExplosiveDetonatorOffset,
	"legacy planted-explosive actor offset changed");
static_assert(offsetof(detonate_struct, ubID) ==
		LegacyDetonateExplosiveActorOffset &&
	offsetof(detonate_struct, uiWorldItemIndex) ==
		LegacyDetonateExplosiveWorldIndexOffset &&
	offsetof(detonate_struct, ubMPTeamIndex) ==
		LegacyDetonateExplosiveTeamOffset,
	"legacy detonation actor offset changed");
static_assert(offsetof(disarm_struct, uiWorldItemIndex) ==
		LegacyDisarmExplosiveWorldIndexOffset &&
	offsetof(disarm_struct, ubMPTeamIndex) ==
		LegacyDisarmExplosiveTeamOffset &&
	offsetof(disarm_struct, ubID) == LegacyDisarmExplosiveActorOffset &&
	offsetof(disarm_struct, sGridNo) == LegacyDisarmExplosiveGridOffset,
	"legacy disarm actor offset changed");
static_assert(offsetof(spreadeffect_struct, ubOwner) ==
	LegacySpreadEffectActorOffset,
	"legacy spread-effect actor offset changed");
static_assert(offsetof(explosiondamage_struct, ubSoldierID) ==
	LegacyExplosionDamageVictimOffset,
	"legacy explosion-damage victim offset changed");
static_assert(sizeof(kickR) == LegacyKickPayloadBytes,
	"legacy kick wire size changed");
static_assert(sizeof(chat_msg) == LegacyChatPayloadBytes,
	"legacy chat wire size changed");

// ---------------------------------------------------------------------------
// PORTABLE WIRE FORMAT helpers (H15/H16/H17/L6)
//
// The on-wire protocol must be byte-identical regardless of platform/ABI, so text and
// multi-byte scalars are serialized field-by-field at fixed widths rather than memcpy'd.
//
// Text is carried as fixed-width UTF-16LE (uint16_t code units), NOT CHAR16/wchar_t whose
// width changes per platform. Engine string buffers are wchar_t, so convert at the
// boundary: widen on receive, narrow on send. Both helpers always NUL-terminate.
// ---------------------------------------------------------------------------
static void MPTextToWire( uint16_t* dst, size_t dstCount, const wchar_t* src )
{
	if ( dstCount == 0 )
		return;
	size_t i = 0;
	for ( ; src && src[i] != L'\0' && i + 1 < dstCount; ++i )
		dst[i] = (uint16_t)src[i];	// truncate each code unit to 16 bits (UTF-16LE)
	dst[i] = 0;
	// zero the tail so the wire buffer is deterministic (no sender heap leakage)
	for ( size_t j = i + 1; j < dstCount; ++j )
		dst[j] = 0;
}

static void MPTextFromWire( wchar_t* dst, size_t dstCount, const uint16_t* src )
{
	if ( dstCount == 0 )
		return;
	size_t i = 0;
	for ( ; src && i + 1 < dstCount && src[i] != 0; ++i )
		dst[i] = (wchar_t)src[i];
	dst[i] = L'\0';
}

// ---------------------------------------------------------------------------
// Little-endian byte cursor for explicit field-by-field (de)serialization. All MP
// The private SDL3_net wire is little-endian; writing and reading
// byte-by-byte in LE order keeps the wire identical regardless of host endianness or
// struct padding. The reader is bounds-checked against the actual payload length so a
// short/malformed frame can never over-read past the heap buffer.
// ---------------------------------------------------------------------------
struct MPWireWriter
{
	uint8_t* p;
	size_t   cap;
	size_t   off;
	MPWireWriter( uint8_t* buf, size_t capacity ) : p(buf), cap(capacity), off(0) {}
	void put8 ( uint8_t  v ) { if ( off + 1 <= cap ) { p[off] = v; } off += 1; }
	void put16( uint16_t v ) { if ( off + 2 <= cap ) { p[off] = (uint8_t)(v); p[off+1] = (uint8_t)(v>>8); } off += 2; }
	void put32( uint32_t v ) { if ( off + 4 <= cap ) { for (int k=0;k<4;++k) p[off+k]=(uint8_t)(v>>(8*k)); } off += 4; }
	void put64( uint64_t v ) { if ( off + 8 <= cap ) { for (int k=0;k<8;++k) p[off+k]=(uint8_t)(v>>(8*k)); } off += 8; }
	void putbytes( const void* src, size_t n ) { if ( off + n <= cap ) memcpy( p + off, src, n ); off += n; }
};

struct MPWireReader
{
	const uint8_t* p;
	size_t         len;
	size_t         off;
	bool           ok;
	MPWireReader( const void* buf, size_t length ) : p((const uint8_t*)buf), len(length), off(0), ok(true) {}
	uint8_t  get8 () { if ( off + 1 > len ) { ok = false; return 0; } uint8_t  v = p[off]; off += 1; return v; }
	uint16_t get16() { if ( off + 2 > len ) { ok = false; return 0; } uint16_t v = (uint16_t)(p[off] | (p[off+1]<<8)); off += 2; return v; }
	uint32_t get32() { if ( off + 4 > len ) { ok = false; return 0; } uint32_t v = 0; for (int k=0;k<4;++k) v |= (uint32_t)p[off+k]<<(8*k); off += 4; return v; }
	uint64_t get64() { if ( off + 8 > len ) { ok = false; return 0; } uint64_t v = 0; for (int k=0;k<8;++k) v |= (uint64_t)p[off+k]<<(8*k); off += 8; return v; }
	void getbytes( void* dst, size_t n ) { if ( off + n > len ) { ok = false; memset( dst, 0, n ); return; } memcpy( dst, p + off, n ); off += n; }
};

// ---- INT_STRUCT wire (L6) -------------------------------------------------
// The interrupt struct embedded gubOutOfTurnOrder[MAXMERCS] (~2.5KB) and shipped the WHOLE
// array every time, even though only entries [0..gubOutOfTurnPersons] are ever consumed.
// Serialize the small fixed-width header plus exactly (gubOutOfTurnPersons+1) order entries.
// Header: ubID(u16) bTeam(u8) gubOutOfTurnPersons(u16) fMarkInterruptOccurred(u8) Interrupted(u16)
#define INT_WIRE_HEADER_BYTES 8
#define INT_WIRE_MAX_BYTES    (INT_WIRE_HEADER_BYTES + MAXMERCS * 2)

// Returns the number of bytes written to dst (dst must be >= INT_WIRE_MAX_BYTES).
static int SerializeINT( uint8_t* dst, size_t cap, const INT_STRUCT& src )
{
	UINT16 persons = src.gubOutOfTurnPersons;
	if ( persons >= MAXMERCS )
		persons = MAXMERCS - 1;	// never serialize past the array
	static_assert(MAXMERCS == MpInterruptWire::kSoldierSlots,
	              "client and coordinator interrupt soldier domains diverged");
	return (int)MpInterruptWire::Encode(
		dst, cap, src.ubID.i, (uint8_t)src.bTeam, persons,
		(uint8_t)src.fMarkInterruptOccurred, src.Interrupted.i,
		src.gubOutOfTurnOrder);
}

// Deserializes into dst. Zeroes the unused tail of gubOutOfTurnOrder so downstream loops
// over [0..gubOutOfTurnPersons] never read stale data. Returns false on a short/bad frame.
static bool DeserializeINT( INT_STRUCT& dst, const void* buf, size_t len )
{
	memset( &dst, 0, sizeof(dst) );
	MPWireReader r( buf, len );
	dst.ubID                  = (UINT16)r.get16();
	dst.bTeam                 = (INT8)r.get8();
	UINT16 persons            = r.get16();
	dst.fMarkInterruptOccurred= (BOOLEAN)r.get8();
	dst.Interrupted           = (UINT16)r.get16();
	if ( !r.ok )
		return false;
	if ( dst.bTeam < 0 || dst.bTeam > 9 )   // valid team range (banner tables are 10 rows [0..9])
		return false;
	if ( persons >= MAXMERCS )
		persons = MAXMERCS - 1;	// wire bound
	dst.gubOutOfTurnPersons = persons;
	for ( int i = 0; i <= (int)persons; ++i )
	{
		uint16_t v = r.get16();
		if ( !r.ok )
			return false;
		if ( v >= TOTAL_SOLDIERS )   // reject NOBODY/garbage ids before repository resolution (real ids + the 255 sentinel pass)
			return false;
		dst.gubOutOfTurnOrder[i] = v;
	}
	return true;
}

// ---- bullet_wire serialization (H16) --------------------------------------
// double is IEEE-754 on every target; carry its raw 64 bits in LE order.
static int SerializeBullet( uint8_t* dst, size_t cap, const bullet_wire& b )
{
	double   angle = b.ddHorizAngle;	// copy out of the (packed) struct before bit-casting
	uint64_t angleBits;
	memcpy( &angleBits, &angle, sizeof(angleBits) );
	MPWireWriter w( dst, cap );
	w.put32( (uint32_t)b.iBullet );
	w.put16( b.ubFirerID );
	w.put16( b.usFlags );
	w.put16( b.usHandItem );
	w.put8 ( (uint8_t)b.bStartCubesAboveLevelZ );
	w.put8 ( (uint8_t)b.bEndCubesAboveLevelZ );
	w.put8 ( b.fCheckForRoof );
	w.put8 ( b.fAimed );
	w.put16( b.ubItemStatus );
	w.put16( (uint16_t)b.sHitBy );
	w.put32( (uint32_t)b.sTargetGridNo );
	w.put32( (uint32_t)b.iImpact );
	w.put32( (uint32_t)b.iRange );
	w.put32( (uint32_t)b.iDistanceLimit );
	w.put64( (uint64_t)b.qCurrX );
	w.put64( (uint64_t)b.qCurrY );
	w.put64( (uint64_t)b.qCurrZ );
	w.put64( (uint64_t)b.qIncrX );
	w.put64( (uint64_t)b.qIncrY );
	w.put64( (uint64_t)b.qIncrZ );
	w.put64( angleBits );
	return (int)w.off;
}

static bool DeserializeBullet( bullet_wire& b, const void* buf, size_t len )
{
	memset( &b, 0, sizeof(b) );
	MPWireReader r( buf, len );
	b.iBullet               = (INT32)r.get32();
	b.ubFirerID             = r.get16();
	b.usFlags               = r.get16();
	b.usHandItem            = r.get16();
	b.bStartCubesAboveLevelZ= (INT8)r.get8();
	b.bEndCubesAboveLevelZ  = (INT8)r.get8();
	b.fCheckForRoof         = r.get8();
	b.fAimed                = r.get8();
	b.ubItemStatus          = r.get16();
	b.sHitBy                = (INT16)r.get16();
	b.sTargetGridNo         = (INT32)r.get32();
	b.iImpact               = (INT32)r.get32();
	b.iRange                = (INT32)r.get32();
	b.iDistanceLimit        = (INT32)r.get32();
	b.qCurrX                = (INT64)r.get64();
	b.qCurrY                = (INT64)r.get64();
	b.qCurrZ                = (INT64)r.get64();
	b.qIncrX                = (INT64)r.get64();
	b.qIncrY                = (INT64)r.get64();
	b.qIncrZ                = (INT64)r.get64();
	uint64_t angleBits      = r.get64();
	double   angle;
	memcpy( &angle, &angleBits, sizeof(angleBits) );
	b.ddHorizAngle          = angle;
	return r.ok;
}

// ---- AI_STRUCT wire (H17) -------------------------------------------------
// The old AI_STRUCT memcpy'd a SOLDIERCREATE_STRUCT (which embeds std::vector x3 in its
// Inventory, a TacticalActor* pExistingSoldier, and CHAR16 name[10]) plus 55 OBJECTTYPEs
// (each embedding a std::list). sizeof and every offset are STL/ABI-specific and the wire
// leaked sender heap pointers. The receiver only ever consumes the POD scalar prefix and
// {usItem, ubNumberOfObjects} per slot. Serialize EXACTLY those, field-by-field, fixed-width.
//
// AI_WIRE_SLOTS must match the loop counts in send_AI / recieveAI (the engine Inv has 55).
#define AI_WIRE_SLOTS 55
// header (POD scalars) + per-slot {usItem(u16), ubNumberOfObjects(u8), fFlags(u8)}
#define AI_WIRE_MAX_BYTES 1024

static int SerializeAI( uint8_t* dst, size_t cap, SOLDIERCREATE_STRUCT* s )
{
	MPWireWriter w( dst, cap );
	// --- profile / flags ---
	w.put8 ( (uint8_t)s->fStatic );
	w.put8 ( s->ubProfile );
	w.put8 ( (uint8_t)s->fPlayerMerc );
	w.put8 ( (uint8_t)s->fPlayerPlan );
	w.put8 ( (uint8_t)s->fCopyProfileItemsOver );
	// --- location ---
	w.put16( (uint16_t)s->sSectorX );
	w.put16( (uint16_t)s->sSectorY );
	w.put8 ( s->ubDirection );
	w.put32( (uint32_t)s->sInsertionGridNo );
	// --- team / body / orders ---
	w.put8 ( (uint8_t)s->bTeam );
	w.put8 ( (uint8_t)s->ubBodyType );
	w.put8 ( (uint8_t)s->bAttitude );
	w.put8 ( (uint8_t)s->bOrders );
	// --- attributes ---
	w.put8 ( (uint8_t)s->bLifeMax );
	w.put8 ( (uint8_t)s->bLife );
	w.put8 ( (uint8_t)s->bAgility );
	w.put8 ( (uint8_t)s->bDexterity );
	w.put8 ( (uint8_t)s->bExpLevel );
	w.put8 ( (uint8_t)s->bMarksmanship );
	w.put8 ( (uint8_t)s->bMedical );
	w.put8 ( (uint8_t)s->bMechanical );
	w.put8 ( (uint8_t)s->bExplosive );
	w.put8 ( (uint8_t)s->bLeadership );
	w.put8 ( (uint8_t)s->bStrength );
	w.put8 ( (uint8_t)s->bWisdom );
	w.put8 ( (uint8_t)s->bMorale );
	w.put8 ( (uint8_t)s->bAIMorale );
	// --- palettes (fixed CHAR8[30] each) ---
	w.putbytes( s->HeadPal,  sizeof(PaletteRepID) );
	w.putbytes( s->PantsPal, sizeof(PaletteRepID) );
	w.putbytes( s->VestPal,  sizeof(PaletteRepID) );
	w.putbytes( s->SkinPal,  sizeof(PaletteRepID) );
	w.putbytes( s->MiscPal,  sizeof(PaletteRepID) );
	// --- patrol waypoints (INT32 x MAXPATROLGRIDS) ---
	for ( int i = 0; i < MAXPATROLGRIDS; ++i )
		w.put32( (uint32_t)s->sPatrolGrid[i] );
	w.put8 ( (uint8_t)s->bPatrolCnt );
	// --- misc ---
	w.put8 ( (uint8_t)s->fVisible );
	// name: fixed-width UTF-16LE (NOT CHAR16/wchar_t) -- H15
	for ( int i = 0; i < 10; ++i )
		w.put16( (uint16_t)s->name[i] );
	w.put8 ( s->ubSoldierClass );
	w.put8 ( (uint8_t)s->fOnRoof );
	w.put8 ( (uint8_t)s->bSectorZ );
	// pExistingSoldier is a sender heap pointer -- NEVER serialized; receiver forces NULL.
	w.put8 ( (uint8_t)s->fUseExistingSoldier );
	w.put8 ( s->ubCivilianGroup );
	w.put8 ( (uint8_t)s->fKillSlotIfOwnerDies );
	w.put8 ( s->ubScheduleID );
	w.put8 ( (uint8_t)s->fUseGivenVehicle );
	w.put8 ( (uint8_t)s->bUseGivenVehicleID );
	w.put8 ( (uint8_t)s->fHasKeys );
	// --- inventory: only the POD scalars the receiver rebuilds from ---
	for ( int x = 0; x < AI_WIRE_SLOTS; ++x )
	{
		OBJECTTYPE& o = s->Inv[x];
		w.put16( o.usItem );
		w.put8 ( o.ubNumberOfObjects );
		w.put8 ( o.fFlags );
	}
	return (int)w.off;
}

// Per-slot inventory tuple the receiver reconstructs an OBJECTTYPE from.
struct ai_wire_slot { UINT16 usItem; UINT8 ubNumberOfObjects; UINT8 fFlags; };

// Deserialize into a POD-zeroed SOLDIERCREATE_STRUCT prefix (caller passes one that has had
// SIZEOF_SOLDIERCREATE_STRUCT_POD memset to 0) plus the slot tuples. Returns false on a
// short/bad frame.
static bool DeserializeAI( SOLDIERCREATE_STRUCT& s, ai_wire_slot* slots, const void* buf, size_t len )
{
	MPWireReader r( buf, len );
	s.fStatic              = (BOOLEAN)r.get8();
	s.ubProfile            = r.get8();
	s.fPlayerMerc          = (BOOLEAN)r.get8();
	s.fPlayerPlan          = (BOOLEAN)r.get8();
	s.fCopyProfileItemsOver= (BOOLEAN)r.get8();
	s.sSectorX             = (INT16)r.get16();
	s.sSectorY             = (INT16)r.get16();
	s.ubDirection          = r.get8();
	s.sInsertionGridNo     = (INT32)r.get32();
	s.bTeam                = (INT8)r.get8();
	s.ubBodyType           = (INT8)r.get8();
	s.bAttitude            = (INT8)r.get8();
	s.bOrders              = (INT8)r.get8();
	s.bLifeMax             = (INT8)r.get8();
	s.bLife                = (INT8)r.get8();
	s.bAgility             = (INT8)r.get8();
	s.bDexterity           = (INT8)r.get8();
	s.bExpLevel            = (INT8)r.get8();
	s.bMarksmanship        = (INT8)r.get8();
	s.bMedical             = (INT8)r.get8();
	s.bMechanical          = (INT8)r.get8();
	s.bExplosive           = (INT8)r.get8();
	s.bLeadership          = (INT8)r.get8();
	s.bStrength            = (INT8)r.get8();
	s.bWisdom              = (INT8)r.get8();
	s.bMorale              = (INT8)r.get8();
	s.bAIMorale            = (INT8)r.get8();
	r.getbytes( s.HeadPal,  sizeof(PaletteRepID) );
	r.getbytes( s.PantsPal, sizeof(PaletteRepID) );
	r.getbytes( s.VestPal,  sizeof(PaletteRepID) );
	r.getbytes( s.SkinPal,  sizeof(PaletteRepID) );
	r.getbytes( s.MiscPal,  sizeof(PaletteRepID) );
	for ( int i = 0; i < MAXPATROLGRIDS; ++i )
		s.sPatrolGrid[i] = (INT32)r.get32();
	s.bPatrolCnt           = (INT8)r.get8();
	s.fVisible             = (BOOLEAN)r.get8();
	for ( int i = 0; i < 10; ++i )
		s.name[i] = (CHAR16)r.get16();
	s.ubSoldierClass       = r.get8();
	s.fOnRoof              = (BOOLEAN)r.get8();
	s.bSectorZ             = (INT8)r.get8();
	s.pExistingSoldier     = NULL;	// never read a sender pointer
	s.fUseExistingSoldier  = (BOOLEAN)r.get8();
	s.ubCivilianGroup      = r.get8();
	s.fKillSlotIfOwnerDies = (BOOLEAN)r.get8();
	s.ubScheduleID         = r.get8();
	s.fUseGivenVehicle     = (BOOLEAN)r.get8();
	s.bUseGivenVehicleID   = (INT8)r.get8();
	s.fHasKeys             = (BOOLEAN)r.get8();
	for ( int x = 0; x < AI_WIRE_SLOTS; ++x )
	{
		slots[x].usItem            = r.get16();
		slots[x].ubNumberOfObjects = r.get8();
		slots[x].fFlags            = r.get8();
	}
	return r.ok;
}

bullets_table bTable[MAXTEAMS][NUM_BULLET_SLOTS];	// rows=global teams, cols=sender bullet slot (audit [40]/[48])

// L1 - grenade pre-random sync: the outgoing sequence is process-local, while
// each remote peer has its own counter. Track receive watermarks by canonical
// tactical team so a high sequence from one peer cannot suppress another.
static UINT32 guiGrenadeEventSeqOut = 0;
static std::array<UINT32, MAXTEAMS> guiLastGrenadeEventSeqInByTeam{};

static void ResetLegacyGrenadeSequenceState()
{
	guiGrenadeEventSeqOut = 0;
	guiLastGrenadeEventSeqInByTeam.fill(0);
}

char client_names[4][30];

char team_names[1][30];//hayden need client_names with AI

// OJW - 20081204
int	 client_ready[4];
int	 client_edges[5];
int	 client_teams[4];
int	 random_mercs[7];
// OJW - 20090305
int	 client_downloading[4];
int	 client_progress[4];
int		TEAM;

UINT8	netbTeam;

UINT16	ubID_prefix;

bool is_connected=false;
bool is_connecting=false;
bool is_client=false;
bool is_server=false;
bool is_networked=false;
bool is_host=false; // OJW - added 20081130 - new flag to signal our intention to host, coming in from the HOST screen
bool auto_retry=true;
int  giNumTries = MAX_CONNECT_RETRIES; // default is 5 retries
UINT32 giNextRetryTime = 0;
bool requested=false;
int kit[20];
bool allowlaptop=false;
bool gfIAmAdmin=false;   // dedicated-server admin (this client controls the lobby)
bool recieved_settings=false;
// OJW - 20090422
bool recieved_transfer_settings = false;
bool getReal=false;

int CLIENT_NUM;

// --------------------
// Global Client Variables
// --------------------
UINT8 cStartingSectorEdge;
char cKitBag[100];
char cClientName[30];
UINT8	gRandomStartingEdge;
UINT8	gRandomMercs;
char	cServerName[30];
char cGameDataSyncDirectory[100];
UINT8 cReportHiredMerc;
UINT8 cWeaponReadyBonus;
UINT8 cDisableSpectatorMode;
UINT8 gEnemyEnabled;
UINT8 gCreatureEnabled;
UINT8 gMilitiaEnabled;
UINT8 gCivEnabled;
UINT8 cAllowMercEquipment;
UINT8 cSameMercAllowed;
UINT8 cGameType;
UINT8 cMaxMercs;
FLOAT cDamageMultiplier;
UINT8 cMaxClients;
UINT8 cDisableMorale;
// --------------------

// --------------------
// Other client variables
// --------------------
bool goahead = 0;
int numready = 0;
int readystage = 0;
bool status = 0;
bool wiped;
UINT32 iScoreScreenTime = 0;
int iTeamsWiped = 0; // counts how many teams have wiped
bool is_game_over = false;
bool isOwnTeamWipedOut = false;
int iDisconnectedScreen = 0;
int bClosingChatBoxToStartGame = false;
UINT32 iCCStartGameTime = 0;
bool is_game_started = false;

void overide_callback( UINT8 ubResult );
void kick_callback( UINT8 ubResult );
void turn_callback (UINT8 ubResult);
void ChatCallback (UINT8 ubResult);
void HandleClientConnectionLost();
void disconnected_callback(UINT8 ubResult);

//hayden - i need this for message references
CHAR16 TeamNameStrings[][30] =
{
	L"You", // player's turn
	L"AI",
	L"Creature",
	L"Militia",
	L"Civilian",
	L"Player_Plan",// planning turn
	L"Client #1",//hayden
	L"Client #2",//hayden
	L"Client #3",//hayden
	L"Client #4",//hayden

};

// OJW - 20081222
void send_gameover( void );
void StartScoreScreen(); // this screen will send us to the multiplayer score screen

// OJW - 20090403
extern BOOLEAN		gfMPSScoreScreenCanContinue; // can the score screen continue

// OJW - 20090430
ConnectionId serverAddr;

// OJW - 20090507
settings_struct gMPServerSettings; // store a copy of our settings after we receive them
CHAR16			gszDisconnectReason[255]; // the reason we were disconnected from the server

static void FailDedicatedNetworkAutoStart(const char* reason) noexcept
{
	extern BOOLEAN gfDedicatedServerProcessFailed;
	extern BOOLEAN gfProgramIsRunning;
	std::fprintf(stderr, "[dedicated] ERROR: %s\n", reason);
	std::fflush(stderr);
	gfDedicatedServerProcessFailed = TRUE;
	gfProgramIsRunning = FALSE;
}

// OJW - added 20081130
// <TODO> - add retry timer and notification
void NetworkAutoStart()
{
	extern BOOLEAN gfDedicatedServer;

	if (!is_networked)
		return; // not networked, bad call

	if (!is_host || is_server) 
	{
		// is pure client or the server has been started
		// so do client connection checking...though probably not needed for the server client. cant hurt.

		// user JOIN'd game
		if (is_client && is_connected)
		{
			return; // should be set up and running
		}
		else if (is_connecting)
		{
			return; // we're waiting on a connection , do nothing
		}
		else
		{
			if (giNumTries <= 0 || !auto_retry)
			{
				if (gfDedicatedServer)
				{
					FailDedicatedNetworkAutoStart(
						"failed to self-connect the PvP host");
				}
				return; // dont auto-retry
			}

			if (guiBaseJA2NoPauseClock < giNextRetryTime)
				return; // we are waiting for a retry timer

			// try and connect
			giNumTries--;
			try
			{
				connect_client();
			}
			catch (const std::exception& error)
			{
				if (!gfDedicatedServer) throw;
				FailDedicatedNetworkAutoStart(error.what());
			}
			catch (...)
			{
				if (!gfDedicatedServer) throw;
				FailDedicatedNetworkAutoStart(
					"unexpected exception during PvP self-connect");
			}

			// next rety time is set in client_packet()
		}
	}
	else
	{
		// is host and server isnt started so start it
		try
		{
			start_server();
		}
		catch (const std::exception& error)
		{
			if (!gfDedicatedServer) throw;
			FailDedicatedNetworkAutoStart(error.what());
			return;
		}
		catch (...)
		{
			if (!gfDedicatedServer) throw;
			FailDedicatedNetworkAutoStart(
				"unexpected exception starting the PvP listener");
			return;
		}
		if (gfDedicatedServer && !is_server)
		{
			FailDedicatedNetworkAutoStart("failed to start the PvP listener");
		}
	}
}

void InvalidClientSettingsOkBoxCallback( UINT8 bExitValue )
{
	// yes, load the game
	if( bExitValue == MSG_BOX_RETURN_OK )
	{		
		// gracefully disconnect to the main menu
		client_disconnect();
		SetPendingNewScreen( MP_JOIN_SCREEN );
	}

	return;
}


// OJW - this is just a fudge for now and needs to be improved later
bool are_clients_downloading()
{
	bool bDownloading = false;
	for (int i=0; i < 4; i++)
	{
		if (client_downloading[i] == 1)
			bDownloading = true;
	}

	return bDownloading;
}



void HireRandomMercs()
{
	MERC_HIRE_STRUCT HireMercStruct;
	for (int i=0; i < cMaxMercs; i++)
	{
		memset(&HireMercStruct, 0, sizeof(MERC_HIRE_STRUCT));

		HireMercStruct.ubProfileID = random_mercs[i];// use the merc list recieved from the server

		//DEF: temp
		HireMercStruct.sSectorX = gsMercArriveSectorX;
		HireMercStruct.sSectorY = gsMercArriveSectorY;
		HireMercStruct.fUseLandingZoneForArrival = TRUE;
		HireMercStruct.ubInsertionCode	= INSERTION_CODE_ARRIVING_GAME;
		HireMercStruct.iTotalContractLength = 1;
		HireMercStruct.fCopyProfileItemsOver = true;

		gMercProfiles[ HireMercStruct.ubProfileID ].ubMiscFlags |= PROFILE_MISC_FLAG_ALREADY_USED_ITEMS;

		HireMerc(&HireMercStruct);
	}

	fDrawCharacterList = true;
	fTeamPanelDirty = true;
	ReBuildCharactersList();
}


//*****************
//RPC sends and recieves:
//********************

void send_path (  TacticalActor *pSoldier, INT32 sDestGridNo, UINT16 usMovementAnim, BOOLEAN fFromUI, BOOLEAN fForceRestartAnim  )
{
	if(pSoldier->identity().id() < 120)
	{
		//ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"Sending new path" );

		EV_S_SENDPATHTONETWORK SNetPath;

		if(pSoldier->identity().id() < 20)
			SNetPath.usSoldierID = (pSoldier->identity().id())+ubID_prefix;
		else
			SNetPath.usSoldierID = pSoldier->identity().id();
	
		SNetPath.sAtGridNo=pSoldier->position().gridNo();
				
		SNetPath.ubNewState=usMovementAnim;
		SNetPath.usCurrentPathIndex=pSoldier->pathing().pathIndex();
		memcpy(SNetPath.usPathData, pSoldier->pathing().path(), sizeof(UINT16)*30);
		SNetPath.usPathDataSize=pSoldier->pathing().pathSize();
		SNetPath.sDestGridNo=sDestGridNo;
			
		client->SendMessage("sendPATH", (const char*)&SNetPath, sizeof(EV_S_SENDPATHTONETWORK), AnyConnection, true);
	}
}

void recievePATH(SdlNetMessage *rpcParameters)
{
	//ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"Recieving new path," );
				
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_SENDPATHTONETWORK);	// short-frame guard (H6/H13)
	EV_S_SENDPATHTONETWORK* SNetPath = (EV_S_SENDPATHTONETWORK*)rpcParameters->data;

	// H6: ubNewState indexes gAnimControl[] / TacticalActorAnimationTransitions::initializeAnimation() -- bound it.
	if ( !IsValidAnimState( SNetPath->ubNewState ) )
		return;
	if ( SNetPath->usPathDataSize > TacticalReplicatedPathCapacity ||
		SNetPath->usCurrentPathIndex > SNetPath->usPathDataSize )
		return;

	TacticalActor *pSoldier = SafeMerc( SNetPath->usSoldierID );
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}

	(void)TryDispatchNetworkActorPathCommand(
		GetJa2TacticalEntityId(*pSoldier),
		SNetPath->sAtGridNo, SNetPath->sDestGridNo,
		SNetPath->ubNewState, SNetPath->usCurrentPathIndex,
		SNetPath->usPathData, SNetPath->usPathDataSize );
}


void send_stance ( TacticalActor *pSoldier, UINT8 ubDesiredStance )

{
	if(pSoldier->identity().id() < 120)
	{
		EV_S_CHANGESTANCE			SChangeStance;
		memset(&SChangeStance, 0, sizeof(SChangeStance));

		SChangeStance.ubNewStance   = ubDesiredStance;
		//SChangeStance.usSoldierID  = pSoldier->identity().id();
		

		if(pSoldier->identity().id() < 20)
			SChangeStance.usSoldierID = (pSoldier->identity().id())+ubID_prefix;
		else
			SChangeStance.usSoldierID = pSoldier->identity().id();


		SChangeStance.sXPos				= pSoldier->position().worldXInt();
		SChangeStance.sYPos				= pSoldier->position().worldYInt();
		SChangeStance.uiUniqueId = pSoldier -> identity().incarnation();

		//ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"change stance: %d",ubDesiredStance );
	
		client->SendMessage("sendSTANCE", (const char*)&SChangeStance, sizeof(EV_S_CHANGESTANCE), AnyConnection, true);
	}
}


void recieveSTANCE(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_CHANGESTANCE);


		EV_S_CHANGESTANCE* SChangeStance = (EV_S_CHANGESTANCE*)rpcParameters->data;
	
		TacticalActor *pSoldier = SafeMerc( SChangeStance->usSoldierID );
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}
	
		(void)TryDispatchNetworkChangeStanceCommand(
			GetJa2TacticalEntityId(*pSoldier),
			SChangeStance->ubNewStance );

		//SendChangeSoldierStanceEvent( pSoldier, SChangeStance->ubNewStance );
		//AddGameEvent( S_CHANGESTANCE, 0, &SChangeStance );
		//********* implemented using event pump system ... :)
}



void send_dir ( TacticalActor *pSoldier, UINT16 usDesiredDirection )

{
	if((is_server && pSoldier->identity().id() < 120) || (!is_server && pSoldier->identity().id() < 20))
	{

		EV_S_SETDESIREDDIRECTION	SSetDesiredDirection;

		//SSetDesiredDirection.usSoldierID = pSoldier->identity().id();
			

		if(pSoldier->identity().id() < 20)
			SSetDesiredDirection.usSoldierID = (pSoldier->identity().id())+ubID_prefix;
		else
			SSetDesiredDirection.usSoldierID = pSoldier->identity().id();

	

		SSetDesiredDirection.usDesiredDirection = usDesiredDirection;
		SSetDesiredDirection.uiUniqueId = pSoldier -> identity().incarnation();

		client->SendMessage("sendDIR", (const char*)&SSetDesiredDirection, sizeof(EV_S_SETDESIREDDIRECTION), AnyConnection, true);
	}
}


void recieveDIR(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_SETDESIREDDIRECTION);

		EV_S_SETDESIREDDIRECTION* SSetDesiredDirection = (EV_S_SETDESIREDDIRECTION*)rpcParameters->data;
			

		TacticalActor *pSoldier = SafeMerc( SSetDesiredDirection->usSoldierID );
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}
	if ( SSetDesiredDirection->usDesiredDirection >= TacticalDirectionCount )
		return;

		(void)TryDispatchNetworkSetFacingCommand(
			GetJa2TacticalEntityId(*pSoldier),
			static_cast<UINT8>( SSetDesiredDirection->usDesiredDirection ) );

		//AddGameEvent( S_SETDESIREDDIRECTION, 0, &SSetDesiredDirection );
		//********* implemented using event pump system ... :)
}

void send_fire( TacticalActor *pSoldier, INT32 sTargetGridNo )
{
	if(pSoldier->identity().id() < 120)
	{
	
	EV_S_BEGINFIREWEAPON SBeginFireWeapon;


		

	if(pSoldier->identity().id() < 20)
		SBeginFireWeapon.usSoldierID = (pSoldier->identity().id())+ubID_prefix;
	else
		SBeginFireWeapon.usSoldierID = pSoldier->identity().id();


	SBeginFireWeapon.sTargetGridNo = sTargetGridNo;
	SBeginFireWeapon.bTargetLevel = pSoldier->targeting().level();
	SBeginFireWeapon.bTargetCubeLevel = pSoldier->targeting().cubeLevel();
	SBeginFireWeapon.uiUniqueId = pSoldier->attackSelection().weapon();
		

	client->SendMessage("sendFIRE", (const char*)&SBeginFireWeapon, sizeof(EV_S_BEGINFIREWEAPON), AnyConnection, true);
	}
}

void send_attack_start( TacticalActor *pSoldier )
{
	if ( pSoldier == NULL || pSoldier->identity().id() >= 120 )
		return;
	SoldierID actor = pSoldier->identity().id();
	if ( actor < 20 )
		actor = SoldierID{ static_cast<std::uint16_t>( actor.i + ubID_prefix ) };
	client->SendMessage(
		"sendATTACKSTART", &actor, sizeof( actor ), AnyConnection, true );
}

void recieveFIRE(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_BEGINFIREWEAPON);
	EV_S_BEGINFIREWEAPON* SBeginFireWeapon = (EV_S_BEGINFIREWEAPON*)rpcParameters->data;
	//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"SendBeginFireWeaponEvent" );

	TacticalActor *pSoldier = SafeMerc( SBeginFireWeapon->usSoldierID );
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}

	(void)TryDispatchNetworkActorFireCommand(
		GetJa2TacticalEntityId(*pSoldier),
		SBeginFireWeapon->sTargetGridNo,
		SBeginFireWeapon->bTargetLevel,
		SBeginFireWeapon->bTargetCubeLevel,
		SBeginFireWeapon->uiUniqueId );
}



void send_hit(  EV_S_WEAPONHIT *SWeaponHit  )
{
	//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"sendHIT" );
	//EV_S_WEAPONHIT* pWeaponHit =  (EV_S_WEAPONHIT*)pEventData;
	EV_S_WEAPONHIT weaphit_struct;
			
	memcpy( &weaphit_struct , SWeaponHit, sizeof( EV_S_WEAPONHIT ));
	
	SoldierID usSoldierID = weaphit_struct.usSoldierID;

	if(SWeaponHit->usSoldierID < 20)weaphit_struct.usSoldierID = weaphit_struct.usSoldierID+ubID_prefix;
	if(SWeaponHit->ubAttackerID < 20)weaphit_struct.ubAttackerID = weaphit_struct.ubAttackerID+ubID_prefix;
		
	client->SendMessage("sendHIT", (const char*)&weaphit_struct, sizeof(EV_S_WEAPONHIT), AnyConnection, true);
}

void recieveHIT(SdlNetMessage *rpcParameters)
{
	//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"recieveHIT" );
		
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_WEAPONHIT);	// short-frame guard (H11/H13)
	EV_S_WEAPONHIT* SWeaponHit = (EV_S_WEAPONHIT*)rpcParameters->data;
	
	SoldierID usSoldierID;
	SoldierID ubAttackerID;

	usSoldierID = MPDecodeSoldierID(SWeaponHit->usSoldierID);
	ubAttackerID = MPDecodeSoldierID(SWeaponHit->ubAttackerID);

	// WeaponHit indexes item/weapon data, direction tables and the victim's world
	// tile, and dereferences any non-NOBODY attacker. Reject malformed wire data
	// before any of those operations.
	if ( !IsValidLegacyItem(SWeaponHit->usWeaponIndex) ||
		Item[SWeaponHit->usWeaponIndex].ubClassIndex > MAXITEMS ||
		SWeaponHit->sDamage < 0 || SWeaponHit->sBreathLoss < 0 ||
		SWeaponHit->sRange < 0 ||
		SWeaponHit->usDirection >= NUM_WORLD_DIRECTIONS ||
		SWeaponHit->ubLocation > AIM_SHOT_GLAND ||
		(SWeaponHit->fHit != FALSE && SWeaponHit->fHit != TRUE) ||
		(SWeaponHit->fStopped != FALSE && SWeaponHit->fStopped != TRUE) ||
		!IsFiniteLegacyWorldPosition(
			static_cast<FLOAT>(SWeaponHit->sXPos),
			static_cast<FLOAT>(SWeaponHit->sYPos),
			static_cast<FLOAT>(SWeaponHit->sZPos)) )
	{
		return;
	}

	if ( SafeMercInSector(usSoldierID.i) == NULL )
		return;
	TacticalActor* pAttacker = NULL;
	if ( ubAttackerID != NOBODY )
	{
		pAttacker = SafeMercInSector(ubAttackerID.i);
		if ( pAttacker == NULL )
			return;
	}

	WeaponHit( usSoldierID, SWeaponHit->usWeaponIndex, SWeaponHit->sDamage, SWeaponHit->sBreathLoss, SWeaponHit->usDirection, SWeaponHit->sXPos, SWeaponHit->sYPos, SWeaponHit->sZPos, SWeaponHit->sRange, ubAttackerID, SWeaponHit->fHit, SWeaponHit->ubSpecial, SWeaponHit->ubLocation );

	if(SWeaponHit->fStopped)
	{
		// bTable rows are written keyed by the FIRER's team with the raw wire id
		// (recieveBULLET); key the read the same way, bounded. The old code keyed
		// by the untranslated VICTIM -- wrong row.
		TacticalActor *pFirer = pAttacker;
		if ( pFirer != NULL && pFirer->roster().team() >= 0 && pFirer->roster().team() < MAXTEAMS
			&& SWeaponHit->iBullet >= 0 && SWeaponHit->iBullet < NUM_BULLET_SLOTS )
		{
			INT8 bTeam=pFirer->roster().team();
			INT32 iBullet = bTable[bTeam][SWeaponHit->iBullet].local_id;
			if ( iBullet >= 0 && iBullet < NUM_BULLET_SLOTS )
			{
				StopBullet( iBullet );
				RemoveBullet(iBullet);
			}
		}

		//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"removed bullet" );	
	}		
}


void send_dismiss(UINT16 ubCurrentSoldierID)
{
	send_dismiss_struct sDismissMerc;

	sDismissMerc.ubProfileID = ubCurrentSoldierID + ubID_prefix;

	client->SendMessage("sendDISMISS", (const char*)&sDismissMerc, sizeof(send_dismiss_struct), AnyConnection, true);
}

void send_hire( SoldierID iNewIndex, UINT8 ubCurrentSoldier, INT16 iTotalContractLength, BOOLEAN fCopyProfileItemsOver)
{
	send_hire_struct sHireMerc;

	sHireMerc.ubProfileID=ubCurrentSoldier;
	sHireMerc.team=TEAM;
	sHireMerc.fCopyProfileItemsOver=fCopyProfileItemsOver;
	sHireMerc.bTeam=netbTeam;

	TacticalActor *pSoldier = ResolveMerc(iNewIndex.i);
	if ( !pSoldier )
		return;

	mp_log_soldier( pSoldier, "hired (joined the team)" );   // -> coordinator log (verbose+)

	UINT8 sectorEdge = cStartingSectorEdge;
	
	// WANNE - MP: Center
	if (sectorEdge == MP_EDGE_CENTER)
		sectorEdge = INSERTION_CODE_CENTER;

	pSoldier->deployment().strategicInsertionCode() = sectorEdge;

	if(ubCurrentSoldier==64)//slay
	{
		pSoldier->identity().bodyType() = REGMALE;
		gMercProfiles[ pSoldier->identity().profile() ].ubBodyType = REGMALE;
	}

	ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[44], pSoldier->identity().name());

	AddCharacterToAnySquad( pSoldier );
	
	//add recruited flag
	gMercProfiles[ pSoldier->identity().profile() ].ubMiscFlags |= PROFILE_MISC_FLAG_RECRUITED;

	OBJECTTYPE		Object;
	int cnt;
	for (cnt=0; cnt<20;cnt++)
	{
		int item=kit[cnt];

		if(item > 0 && item < (int)gMAXITEMS_READ)
		{
			if ( CreateItem( (UINT16)item, 100, &Object ) )
				AutoPlaceObject( pSoldier, &Object, TRUE );
		}
	}

	client->SendMessage("sendHIRE", (const char*)&sHireMerc, sizeof(send_hire_struct), AnyConnection, true);
}

static void RemoveLegacyReplicatedSoldier(TacticalActor* soldier)
{
	if (!soldier || !soldier->roster().active()) return;
	const UINT8 profile = soldier->identity().profile();
	const SoldierID actorId = soldier->identity().id();
	if (!TacticalRemoveSoldier(actorId) || profile >= NUM_PROFILES) return;
	for (int candidate = 0; candidate < TOTAL_SOLDIERS; ++candidate)
	{
		TacticalActor* const remaining = SafeMerc(candidate);
		if (remaining && remaining->roster().active() &&
			remaining->identity().profile() == profile) return;
	}
	// recieveHIRE applies these multiplayer-only availability markers. Restore
	// them when the last replicated copy leaves so a later honest hire is not
	// rejected forever by stale client profile state.
	if (!cSameMercAllowed &&
		gMercProfiles[profile].bMercStatus == MERC_WORKING_ELSEWHERE)
		gMercProfiles[profile].bMercStatus = MERC_OK;
	gMercProfiles[profile].ubMiscFlags &= ~PROFILE_MISC_FLAG_RECRUITED;
}

void recieveDISMISS(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, send_dismiss_struct);
	send_dismiss_struct* sDismissMerc = (send_dismiss_struct*)rpcParameters->data;

	// Get soldier we should dismiss
	if ( sDismissMerc->ubProfileID >= TOTAL_SOLDIERS )
	{
		return;	// MP wire guard (mp_audit_findings.json)
	}
	TacticalActor * pSoldier =
		SafeMerc(sDismissMerc->ubProfileID);
	if ( pSoldier == NULL || !pSoldier->roster().active() )
	{
		return;
	}

	RemoveLegacyReplicatedSoldier(pSoldier);
}

void recieveHIRE(SdlNetMessage *rpcParameters)
{
	const CampaignMercenaryPolicy mercenaryPolicy(
		GetGameContext().capabilities());
	RPC_REQUIRE_BYTES(rpcParameters, send_hire_struct);	// short-frame guard (M6/H13)
	send_hire_struct* sHireMerc = (send_hire_struct*)rpcParameters->data;

	// M6: bTeam indexes gTacticalStatus.Team[] (writes) and client_names[bTeam-6];
	// ubProfileID indexes gMercProfiles[]. A bad wire value creates a mis-sided merc
	// and corrupts team state -- only accept the 4 LAN teams and a valid profile.
	if ( sHireMerc->bTeam < LAN_TEAM_ONE || sHireMerc->bTeam >= LAN_TEAM_ONE + 4 )
		return;
	if ( sHireMerc->ubProfileID >= NUM_PROFILES )
		return;

	TacticalActor	*pSoldier;
	SoldierID	iNewIndex;

	SOLDIERCREATE_STRUCT		MercCreateStruct;
	memset( (void*)&MercCreateStruct, 0, SIZEOF_SOLDIERCREATE_STRUCT_POD );
	BOOLEAN fReturn = FALSE;
	
	MercCreateStruct.ubProfile						= sHireMerc->ubProfileID;
	MercCreateStruct.fPlayerMerc					= 0;
	MercCreateStruct.sSectorX							= gsMercArriveSectorX;
	MercCreateStruct.sSectorY							= gsMercArriveSectorY;
	MercCreateStruct.bSectorZ							= 0;
	MercCreateStruct.bTeam								= sHireMerc->bTeam;
	MercCreateStruct.fCopyProfileItemsOver			= sHireMerc->fCopyProfileItemsOver;

	pSoldier = TacticalCreateSoldier( &MercCreateStruct, &iNewIndex );
	if ( pSoldier == NULL || iNewIndex == NOBODY )
	{
		return;	// creation refused (e.g. client-side AI skip) -- do not resolve NOBODY
	}

	// Spawn the enemy copy at its OWNER's starting edge (from the settings), not the
	// zeroed default -- otherwise every copy lands near OUR edge and the LOS engine
	// "sees" it at point-blank range, falsely triggering turn-based at game start.
	// (Exact tiles still re-sync via guiPOS once the owner moves.) Same field send_hire
	// sets on the owner's own merc.
	{
		int ownerIdx = (int)sHireMerc->bTeam - LAN_TEAM_ONE;   // 0..3 for LAN teams 6..9
		if ( ownerIdx >= 0 && ownerIdx < 5 )
		{
			UINT8 edge = (UINT8)client_edges[ ownerIdx ];
			pSoldier->deployment().strategicInsertionCode() = ( edge == MP_EDGE_CENTER ) ? (UINT8)INSERTION_CODE_CENTER : edge;
		}
	}
	pSoldier->status().flags() |= SOLDIER_PC;
	if ( cGameType == MP_TYPE_DEATHMATCH && pSoldier->roster().team() >= LAN_TEAM_ONE )
		pSoldier->roster().side() = 1;	// LAN squads must read as hostile side in DM (audit: morale)
	pSoldier->aiBehavior().neutral() = FALSE;
	gMercProfiles[ pSoldier->identity().profile() ].ubMiscFlags |= PROFILE_MISC_FLAG_RECRUITED;
	
	if(!cSameMercAllowed)
		gMercProfiles[ pSoldier->identity().profile() ].bMercStatus = MERC_WORKING_ELSEWHERE;

	pSoldier->roster().side()=0; //default coop only
	pSoldier->aiBehavior().neutral() = FALSE;
	gTacticalStatus.Team[MercCreateStruct.bTeam	].bSide=0;

#ifdef ENABLE_MP_FRIENDLY_PLAYERS_SHARE_SAME_FOV
	pSoldier->awareness().markVisible();
#endif

	if(mercenaryPolicy.isProfile(
			MercCreateStruct.ubProfile, CampaignProfileCode::Role::Slay))
	{
		pSoldier->identity().bodyType() = REGMALE;
		gMercProfiles[ pSoldier->identity().profile() ].ubBodyType = REGMALE;
	}	
	
	if(cGameType==MP_TYPE_DEATHMATCH)//all vs all only
	{
		pSoldier->roster().side()=1;

#ifdef ENABLE_MP_FRIENDLY_PLAYERS_SHARE_SAME_FOV
		pSoldier->awareness().markIndeterminate();
#endif

		gTacticalStatus.Team[MercCreateStruct.bTeam	].bSide=1;
	}
	if(cGameType==MP_TYPE_TEAMDEATMATCH) //allow teams
	{
		if(sHireMerc->team != TEAM)
		{
			pSoldier->roster().side()=1;

#ifdef ENABLE_MP_FRIENDLY_PLAYERS_SHARE_SAME_FOV
			pSoldier->awareness().markIndeterminate();
#endif

			gTacticalStatus.Team[MercCreateStruct.bTeam	].bSide=1;
		}
	}

	AddSoldierToSector( iNewIndex );

	if(cReportHiredMerc == 1)
	{	
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[5],MercCreateStruct.bTeam-5,client_names[MercCreateStruct.bTeam-6],pSoldier->identity().name() );
	}
	else 
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[6],MercCreateStruct.bTeam-5,client_names[MercCreateStruct.bTeam-6] );
	}
}

void send_gui_pos(TacticalActor *pSoldier,  FLOAT dNewXPos, FLOAT dNewYPos)
{
	gui_pos gnPOS;

	gnPOS.usSoldierID = pSoldier->identity().id() + ubID_prefix;
	
	gnPOS.dNewXPos = dNewXPos;
	gnPOS.dNewYPos = dNewYPos;

	client->SendMessage("sendguiPOS", (const char*)&gnPOS, sizeof(gui_pos), AnyConnection, true);
}

void recieveguiPOS(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, gui_pos);
	gui_pos* gnPOS = (gui_pos*)rpcParameters->data;

	TacticalActor *pSoldier =
		SafeMerc(gnPOS->usSoldierID.i);

	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		// Sector-load / placement race: the other player already broadcasts GUI
		// position/facing sync while this machine is still loading the sector --
		// the soldier slot may be inactive (stale pLevelNode garbage -> crash in
		// AddMercStructureInfoFromAnimSurface). Drop the cosmetic update.
		return;
	}

	// Do not project attacker-controlled floating-point values into an integer
	// grid before the checked placement boundary has rejected NaN, infinity and
	// coordinates outside the loaded world.
	if ( !TacticalActorWorldPlacement::setPosition(
		*pSoldier, gnPOS->dNewXPos, gnPOS->dNewYPos) )
	{
		return;
	}

	pSoldier->deployment().strategicInsertionData() =
		pSoldier->position().gridNo();
	pSoldier->deployment().strategicInsertionCode()=INSERTION_CODE_GRIDNO;
	pSoldier->deployment().insertionGrid() = pSoldier->deployment().strategicInsertionData();
}

void send_gui_dir(TacticalActor *pSoldier, UINT16	usNewDirection)
{	
	gui_dir gnDIR;

	gnDIR.usSoldierID = (pSoldier->identity().id())+ubID_prefix;
	gnDIR.usNewDirection = usNewDirection;
	
	client->SendMessage("sendguiDIR", (const char*)&gnDIR, sizeof(gui_dir), AnyConnection, true);
}

void recieveguiDIR(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, gui_dir);
	gui_dir* gnDIR = (gui_dir*)rpcParameters->data;

	TacticalActor *pSoldier =
		SafeMerc(gnDIR->usSoldierID.i);

	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		// Sector-load / placement race: the other player already broadcasts GUI
		// position/facing sync while this machine is still loading the sector --
		// the soldier slot may be inactive (stale pLevelNode garbage -> crash in
		// AddMercStructureInfoFromAnimSurface). Drop the cosmetic update.
		return;
	}

	if ( gnDIR->usNewDirection >= NUM_WORLD_DIRECTIONS )
	{
		return;   // direction off the wire must be 0..7
	}

	(void)TacticalActorOrientation::setDirection(*pSoldier, gnDIR->usNewDirection );
}


void send_EndTurn( UINT8 ubNextTeam )
{
	if(ubNextTeam==0)
	{
		// translate next team id for clients
		ubNextTeam=netbTeam;
	}
	
	turn_struct tStruct;

	if(is_server)
		Sawarded=false;

	tStruct.tsnetbTeam = netbTeam;
	tStruct.tsubNextTeam = ubNextTeam;
	
	if (client->SendMessage("sendEndTurn", (const char*)&tStruct,
			sizeof(turn_struct), AnyConnection, true) && is_server)
		RecordLegacyEmbeddedHostEndTurnProvenance(ubNextTeam);
}

void recieveEndTurn(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, turn_struct);	// short-frame guard (M7/H13)
	turn_struct* tStruct = (turn_struct*)rpcParameters->data;
	UINT8 sender_bTeam;
	UINT8 ubTeam;
	sender_bTeam=tStruct->tsnetbTeam;
	ubTeam=tStruct->tsubNextTeam;

	if(is_server)
		Sawarded=false;
	
	// if the message was recieved from the server..
	if(is_server || sender_bTeam==6)
	{
		if(ubTeam==netbTeam)ubTeam=0;
		// M7: ubTeam drives EndTurn()/BeginTeamTurn() (current team -> Team[]) -- bound it.
		if(ubTeam>=MAXTEAMS)
			return;
		if (gMpSerializedInterruptActive) ClearIntList();
		ClearSerializedInterruptClientState();
		const SimulationCommandDispatchResult turn =
			TryDispatchNetworkTurnCommand(
				ubTeam,
				!is_server && !(IsJa2TacticalCombatActive()),
				!is_server && is_client );
		if ( turn.submitted )
			requested=false ;//request for realtime made or not
	}
}

UINT8 numenemyLAN( UINT8 ubSectorX, UINT8 ubSectorY )
{
	TacticalActor *pSoldier;
	UINT8				cnt ; //first posible lan player
	UINT8				ubNumEnemies = 0;

	for ( cnt=120 ; cnt <= 155; cnt++ )
	{
		pSoldier = SafeMerc(cnt);
		if ( pSoldier && pSoldier->roster().inSector() &&
			pSoldier->vitals().health() > 0 )
		{
			if ( !pSoldier->aiBehavior().neutral() && (pSoldier->roster().side() != 0 ) )
			{
				ubNumEnemies++;
			}
		}	
	}

	return ubNumEnemies;
}

void send_AI( SOLDIERCREATE_STRUCT *pCreateStruct )
{
	// PORTABLE WIRE FORMAT (H17): serialize only the POD scalar prefix + per-slot
	// {usItem,ubNumberOfObjects,fFlags}. No std::vector/std::list/pointers cross the wire.
	uint8_t wire[AI_WIRE_MAX_BYTES];
	int wireBytes = SerializeAI( wire, sizeof(wire), pCreateStruct );
	if (wireBytes != static_cast<int>(LegacyAiPayloadBytes)) return;
	client->SendMessage("sendAI", (const char*)wire, wireBytes, AnyConnection, true);
}

void recieveAI (SdlNetMessage *rpcParameters)
{
	SoldierID iNewIndex;
	TacticalActor *pSoldier;

	SOLDIERCREATE_STRUCT new_standard_data;
	memset( (void*)&new_standard_data, 0, SIZEOF_SOLDIERCREATE_STRUCT_POD );

	// PORTABLE WIRE FORMAT (H17): deserialize the POD prefix + per-slot inventory tuples
	// from the fixed-width payload. pExistingSoldier is forced NULL (never a sender pointer);
	// the wire carries no std::vector/std::list. Drop short/bad frames.
	ai_wire_slot slots[AI_WIRE_SLOTS];
	if ( !DeserializeAI( new_standard_data, slots, rpcParameters->data, rpcParameters->size ) )
		return;
	new_standard_data.pExistingSoldier = NULL;   // raw pointer from the sender's address space -- never dereference
	new_standard_data.fUseExistingSoldier = FALSE;

	// M6: wire bTeam feeds TacticalCreateSoldier (Team classification); ubProfile
	// indexes gMercProfiles[]. AI can be on any engine team, so accept any valid team
	// but drop garbage. Validated after the portable deserialize fills new_standard_data.
	if ( new_standard_data.bTeam < 0 || new_standard_data.bTeam >= MAXTEAMS )
		return;
	if ( new_standard_data.ubProfile >= NUM_PROFILES )
		return;

	for(int x=0;x<AI_WIRE_SLOTS;x++)
	{
		// M6: usItem indexes Item[] inside CreateItems -- drop out-of-range items.
		if(slots[x].usItem != 0 && slots[x].usItem < MAXITEMS)
			CreateItems( slots[x].usItem, 100, slots[x].ubNumberOfObjects, &new_standard_data.Inv[x] );
	}

	new_standard_data.fPlayerPlan=1;

	pSoldier = TacticalCreateSoldier( &new_standard_data, &iNewIndex );
	if ( pSoldier == NULL || iNewIndex == NOBODY )
	{
		return;	// creation refused -- do not resolve NOBODY
	}
	pSoldier->status().flags() |= SOLDIER_PC;

	AddSoldierToSector( iNewIndex );
}

void send_ready ( void )
{
	ready_struct info;
	info.client_num = CLIENT_NUM;

	if(readystage==0)
	{
		info.ready_stage = 0;
		if(status==0)
		{
			info.status = 1; 
			status=1;
			numready = numready+1;
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[7],numready,cMaxClients );
			// OJW - 20081204
			client_ready[info.client_num-1]=1;
			fDrawCharacterList = true; // set the character list to be redrawn
		}
		else
		{
			info.status = 0; 
			status=0;
			numready = numready-1;
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[8],numready,cMaxClients );
			// OJW - 20081204
			client_ready[info.client_num-1]=0;
			fDrawCharacterList = true; // set the character list to be redrawn
		}	
	}
			
	if(is_server && numready == cMaxClients) //all ready. and server tells all to load...
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[9] );

		goahead=1;
		readystage=1;

		info.ready_stage = 1;
		info.status = 1; 					
	}	
			
	client->SendMessage("sendREADY", (const char*)&info, sizeof(ready_struct), AnyConnection, true);

	if(is_server && numready == cMaxClients)
	{
		status=0;//reset
		numready=0;
		start_battle();//server loads
	}
}

void recieveREADY (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, ready_struct);	// short-frame guard (H8/H13)
	ready_struct* info = (ready_struct*)rpcParameters->data;

	// H8: client_num indexes client_names[4]/client_ready[4] as [client_num-1];
	// an out-of-range wire byte is an OOB read/write. (1-based, 1..4.)
	if ( info->client_num < 1 || info->client_num > 4 )
		return;

	if(info->ready_stage==1)//recived ok for go ahead from server for level load
	{
		numready++;
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[10], info->client_num,client_names[info->client_num-1],numready,cMaxClients );
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[9] );
		status=0;//reset
		numready=0;
		goahead=1;
		start_battle();
	}
	else if (info->ready_stage != 36) // recieved status update from client
	{
		if (info->status==1)
		{
			numready = numready+1;
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[10], info->client_num,client_names[info->client_num-1],numready,cMaxClients );
			// OJW - 20081204
			client_ready[info->client_num-1]=1;
			fDrawCharacterList = true; // set the character list to be redrawn
		}
		else
		{
			numready = numready-1;
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[11], info->client_num,client_names[info->client_num-1],numready,cMaxClients );
			// OJW - 20081204
			client_ready[info->client_num-1]=0;
			fDrawCharacterList = true; // set the character list to be redrawn
		}
		
		if(is_server && numready == cMaxClients) //all ready. and server tells all to load...and loads himself
		{
			goahead=1;
			readystage=1;
			send_ready();
			start_battle();
		}
	}
	else if(info->ready_stage==36)//server allows laptop access
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[36] );
		allowlaptop=1;
		if (gRandomMercs)
			HireRandomMercs();

		// server is starting the game, adjust the games max players
		// this will allow the game to be started, rather than saying 2/4 players are connected
		// where there are only two players connected
		int iPlayersConnected = 0;
		for (int i=0; i< 4; i++)
			if (client_names[i] != NULL && strcmp(client_names[i],"") != 0)
				iPlayersConnected++;

		{
			// Coordinator model: a dedicated host is NOT a playing participant, so
			// it must not be counted among the players that ready / place / load.
			// Every barrier checks numready==cMaxClients; excluding the host here
			// means those barriers are satisfied by the real players alone.
			extern BOOLEAN gfDedicatedServer;
			cMaxClients = iPlayersConnected - ( gfDedicatedServer ? 1 : 0 );
		}
	}
}

void send_loaded (void)
{
	ready_struct info;
	info.client_num = CLIENT_NUM;
	info.ready_stage = 1;//done loading level
	info.status=1;

	numready++;
	if(numready==cMaxClients && is_server)
	{
		lockui(1);//unlock ui
		readystage=0;
		numready=0;

		info.ready_stage = 2;//done placing mercs
		info.status=1;
	}

	client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
}

void send_donegui ( UINT8 ubResult )
{
	if(ubResult==1 && status==0)
		return;//avoid double remove callback response from final message box removal
		
	ready_struct info;
	info.client_num = CLIENT_NUM;
	
	if(ubResult==1)
		DialogRemoved(1);//cleanup msgbox after not ready
	
	if(status==0)//now ready
	{
		status=1;
		numready++;
		info.ready_stage = 3;//done placing mercs
		info.status=1;
		
		SGPRect CenterRect = { 100 + xResOffset, 100 + yResOffset, SCREEN_WIDTH - 100 - xResOffset, 300 + yResOffset };
		DoMessageBox( MSG_BOX_BASIC_STYLE, MPClientMessage[12],  GetCurrentScreen(), MSG_BOX_FLAG_OK | MSG_BOX_FLAG_USE_CENTERING_RECT, send_donegui,  &CenterRect );

		if(numready==cMaxClients && is_server)//all done
		{
			numready=0;
			status=0;
			info.ready_stage = 4;//done placing mercs
			info.status=1;
			gMsgBox.bHandled = MSG_BOX_RETURN_OK;
			KillTacticalPlacementGUI(); //send and kill
			ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, MPClientMessage[13]);
		}
	}
	else if(status==1)//was ready
	{
		status=0;
		numready--;
		info.ready_stage = 3;//not done placing mercs
		info.status=0;
	}

	client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
}

void recieveGUI (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, ready_struct);
	ready_struct* info = (ready_struct*)rpcParameters->data;
	if ( info->client_num < 1 || info->client_num > 4 || info->ready_stage > 4 )
		return;

	if(info->ready_stage==1 && info->status==1)
	{
		numready++;
		if(numready==cMaxClients && is_server)
		{
			lockui(1);//unlock ui
			readystage=0;
			numready=0;

			ready_struct info;
			info.client_num = CLIENT_NUM;
			info.ready_stage = 2;//done placing mercs
			info.status=1;

			client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
		}
	}

	if(info->ready_stage==2 && info->status ==1)
	{
		lockui(1);//unlock ui
		readystage=0;
		numready=0;
	}

	if(info->ready_stage==3 && info->status==1)//recieved client done placement
	{
		numready++;
		if(numready==cMaxClients && is_server)//all done
		{
			numready=0;

			ready_struct info;
			info.client_num = CLIENT_NUM;
			info.ready_stage = 4;//all done placing mercs, kill all
			info.status=1;
			gMsgBox.bHandled = MSG_BOX_RETURN_OK;
			status=0;
			KillTacticalPlacementGUI();
			ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, MPClientMessage[13]);

			client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
		}
	}

	if(info->ready_stage==3 && info->status==0)//recieved client retracted place ready...
	{
		numready--;
	}

	if(info->ready_stage==4 && info->status==1)
	{
		gMsgBox.bHandled = MSG_BOX_RETURN_OK;
		KillTacticalPlacementGUI();
		ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, MPClientMessage[13]);
		numready=0;
		status=0;
	}
}

void recieveADMIN(SdlNetMessage *rpcParameters)
{
	gfIAmAdmin = true;
	ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"You are the server admin. Press 'G' to start the game once everyone has joined and readied." );
}

void send_admin_cmd(UINT8 cmd, const char* password)
{
	admin_cmd_struct ac;
	memset( &ac, 0, sizeof( ac ) );
	ac.cmd = cmd;
	if ( password ) strncpy( ac.password, password, 63 );
	client->SendMessage("adminCmd", (const char*)&ac, sizeof(admin_cmd_struct), AnyConnection, true);
}

void allowlaptop_callback ( UINT8 ubResult )
{
	if(ubResult==2)
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[36] );
		allowlaptop=1;

		ready_struct info;
		info.client_num = CLIENT_NUM;
		info.ready_stage=36;
		info.status=1;
		// The server opens the laptop/hiring phase on this READY. Preserve TCP
		// ordering so the random HIRE messages cannot arrive while that phase is
		// still closed.
		client->SendMessage("sendREADY", (const char*)&info, sizeof(ready_struct), AnyConnection, true);

		if (gRandomMercs)
			HireRandomMercs();

		// server client is starting the game, adjust the games max players
		// this will allow the game to be started, rather than saying 2/4 players are connected
		// where there are only two players connected
		int iPlayersConnected = 0;
		for (int i=0; i< 4; i++)
			if (client_names[i] != NULL && strcmp(client_names[i],"") != 0)
				iPlayersConnected++;

		{
			// Coordinator model: a dedicated host is NOT a playing participant, so
			// it must not be counted among the players that ready / place / load.
			// Every barrier checks numready==cMaxClients; excluding the host here
			// means those barriers are satisfied by the real players alone.
			extern BOOLEAN gfDedicatedServer;
			cMaxClients = iPlayersConnected - ( gfDedicatedServer ? 1 : 0 );
		}
	}
}

// Coordinator force-start. The admin pressing START is the authority to begin the
// battle, but the dedicated host never readies, so the auto-barrier (numready ==
// cMaxClients in recieveREADY) never trips. The admin path used to only call
// start_battle() on the host -- which loaded the host's empty sector while the real
// clients waited forever, because nothing ever broadcast the go-ahead to THEM.
// This mirrors the laptop-unlock broadcast above (allowlaptop_callback): send
// ready_stage=1 through the loopback client so the server re-broadcasts recieveREADY
// to every real client, whose recieveREADY(stage==1) then loads the sector locally.
// Called from the dedicated server's adminCmd START handler (server.cpp).
void mp_broadcast_force_start ( void )
{
	ready_struct info;
	memset( &info, 0, sizeof(info) );
	info.client_num = CLIENT_NUM;
	info.ready_stage = 1;   // "go ahead, load the level"
	info.status = 1;
	printf( "[dedicated] broadcasting force-start (ready_stage=1) to all clients\n" ); fflush( stdout );
	client->SendMessage("sendREADY", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
}

void StartBattleChatBoxClosedCallback(void)
{
	// The chat box has been closed, now we can start
	SetCurrentWorldSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ );
	is_game_started = true;
}

void start_battle ( void )
{ 
	{
		extern BOOLEAN gfDedicatedServer;
		if ( gfDedicatedServer )
		{
			int n = 0;
			for ( int i = 0; i < 4; i++ ) if ( strcmp( client_names[i], "" ) != 0 ) n++;
			printf( "[dedicated] start_battle: allowlaptop=%d players=%d goahead=%d\n", allowlaptop?1:0, n, goahead );
			fflush( stdout );
		}
	}
	if(!is_client)
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[14] );
	}
	else if(!allowlaptop && is_server)
	{
		bool numPlayersValid = TRUE;
		bool clientsFinishedDownloading = TRUE;
		bool teamsValid = TRUE;

		// check that another player is actually connected
		int iPlayersConnected = 0;
		for (int i=0; i< 4; i++)
			if (client_names[i] != NULL && strcmp(client_names[i],"") != 0)
				iPlayersConnected++;

		if (iPlayersConnected <= 1)
		{
			numPlayersValid = FALSE;

			// notify the server that at least one other player must be connected
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[51] );
		}
		else if (are_clients_downloading())
		{
			clientsFinishedDownloading = FALSE;

			// notify the server that some of the clients are still downloading
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[63] );
		}
		// WANNE - MP: If choosen team deathmatch, there must be at least 2 different teams
		else if (cGameType == MP_TYPE_TEAMDEATMATCH)
		{
			bool areTeamsValid = FALSE;
			int clientTeam = client_teams[0];

			for (int i = 1; i < iPlayersConnected; i++)
			{
				if (clientTeam != client_teams[i])
				{
					areTeamsValid = TRUE;
					break;
				}
			}

			if (!areTeamsValid)
			{
				teamsValid = FALSE;

				// notify the server that the teams are not different for the choosen team-deathmatch
				ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[68] );
			}	
		}

		// Go to "ready" state!
		if (numPlayersValid && clientsFinishedDownloading && teamsValid)
		{
			extern BOOLEAN gfDedicatedServer;
			if ( gfDedicatedServer )
			{
				// headless host: no one to answer the "start & allow laptops?"
				// prompt -- confirm it directly so clients get their laptop.
				allowlaptop_callback( 2 );
			}
			else
			{
				SGPRect CenterRect = { 100 + xResOffset, 100 + yResOffset, SCREEN_WIDTH - 100 - xResOffset, 300 + yResOffset };
				DoMessageBox( MSG_BOX_BASIC_STYLE, MPClientMessage[35],  GetCurrentScreen(), MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_USE_CENTERING_RECT, allowlaptop_callback,  &CenterRect );
			}
		}
	}
	else if(allowlaptop)
	{
		extern BOOLEAN gfDedicatedServer;
		if ( !gfDedicatedServer && NumberOfMercsOnPlayerTeam() ==0)
		{
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[15] );
		}
		else if(goahead==1)
		{	
			goahead=0; // this ensures that we dont reload the sector again the next time this function is called

			if (is_game_started)
				return; // 20090317 - OJW - there is a bug or out of sync condition that rarely somestimes causes a client to reach here
						// twice, and reload the sector, which causes an assertion failure on line 1782 of strategicmap.cpp in SetCurrentWorldSector()
						// therefore i'm adding this to make sure if they client loaded the map once, it wont do it again
			
			status=0;//reset
			numready=0;

			// Find first active soldier. This is needed, because if the soldier is dismissed it does not belong to any group
			TacticalActor *pSoldier = NULL;
			for (int i = 0; i <= 19; i++)
			{
				TacticalActor* candidate = SafeMerc(i);
				if (candidate)
				{
					pSoldier = candidate;
					break;
				}
			}

			GROUP* battleGroup = pSoldier
				? GetGroup(pSoldier->deployment().groupId()) : NULL;
			if ( battleGroup && SetPreBattleGroup(battleGroup) )
			{
				gubPBSectorX = battleGroup->ubSectorX;
				gubPBSectorY = battleGroup->ubSectorY;
				gubPBSectorZ = battleGroup->ubSectorZ;
				gfEnterTacticalPlacementGUI = 1;
			}
			else
			{
				// Dedicated/non-playing host: no mercs of our own. The battle
				// sector is the shared MP arrival sector; we load it as the world
				// authority but have nothing to place ourselves.
				ResetPreBattleGroup();
				gubPBSectorX = gsMercArriveSectorX;
				gubPBSectorY = gsMercArriveSectorY;
				gubPBSectorZ = 0;
				gfEnterTacticalPlacementGUI = 0;
			}
			// OJW - 20090205
			iTeamsWiped = 0; // reset the number of wiped teams to Zero

			UINT32	i;
			for(i=0; i<4;i++)
			{	
				CHAR16 name[30];
				int nm = mbstowcs( name, client_names[i], 30 - 1 );
				name[29] = L'\0';   // mbstowcs may leave a full buffer non-NUL-terminated -> bound the later %s
				//copy in client specified name for the player turn bar :)
				if(nm)
				{
					// OJW - 20090318 - fixed name copying bug with multiple games
					CHAR16 full[255];
					memset(full,0,sizeof(CHAR16)*255);
					swprintf(full, MPClientMessage[57],i+1,name);

					memcpy( TeamTurnString[ (i+6) ] , full, sizeof( CHAR16) * 255 );

					memcpy( TeamNameStrings[ (i+6) ] , name, sizeof( CHAR16) * 30 );
					//give me a copy too ;) - hayden
				}
			}

			// this closes the chat window if its open and the game is starting
			// if this is open then the client will crash when the screen returns
			if (GetCurrentScreen() == MP_CHAT_SCREEN)
			{
				gChatBox.bHandled = MSG_BOX_RETURN_NO;
				bClosingChatBoxToStartGame = true;
				iCCStartGameTime = guiBaseJA2NoPauseClock+1000;
			}
			else
			{
				SetCurrentWorldSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ );
				is_game_started = true;
			}
		}
		else
		{
			send_ready();
		}
	}
	else if(!allowlaptop && is_client && !is_server)
	{
	   ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[16] );
	}
}

void DropOffItemsInSector( UINT8 ubOrderNum )
{
	BOOLEAN	fSectorLoaded = FALSE;
	OBJECTTYPE		Object;
	UINT32	uiCount = 0;
	OBJECTTYPE	*pObject=NULL;
	UINT16	usNumberOfItems=0, usItem;
	UINT8		ubItemsDelivered, ubTempNumItems;
	UINT32	i;

	// determine if the sector is loaded
	if( ( gWorldSectorX == gsMercArriveSectorX ) && ( gWorldSectorY == gsMercArriveSectorY ) && ( gbWorldSectorZ == 0 ) )
		fSectorLoaded = TRUE;
	else
		fSectorLoaded = FALSE;

	SetSectorFlag( gsMercArriveSectorX, gsMercArriveSectorY, 0, SF_ALREADY_VISITED);//allows update of item count

	for(i=0; i<gpNewBobbyrShipments[ ubOrderNum ].ubNumberPurchases; i++)
	{
		// Count how many items were purchased
		usNumberOfItems += gpNewBobbyrShipments[ ubOrderNum ].BobbyRayPurchase[i].ubNumberPurchased;
	}

	//if we are NOT currently in the right sector
	if( !fSectorLoaded )
	{
		//build an array of objects to be added
		pObject = new OBJECTTYPE[ usNumberOfItems ];
		if( pObject == NULL )
			return;
	}

	uiCount = 0;

	//loop through the number of purchases
	for( i=0; i< gpNewBobbyrShipments->ubNumberPurchases; i++)
	{
		ubItemsDelivered = gpNewBobbyrShipments[ ubOrderNum ].BobbyRayPurchase[i].ubNumberPurchased;
		usItem = gpNewBobbyrShipments[ ubOrderNum ].BobbyRayPurchase[i].usItemIndex;

		while ( ubItemsDelivered )
		{
			// treat 0s as 1s :-)
			ubTempNumItems = __min( ubItemsDelivered, __max( 1, Item[ usItem ].ubPerPocket ) );
			CreateItems( usItem, gpNewBobbyrShipments[ ubOrderNum ].BobbyRayPurchase[i].bItemQuality, ubTempNumItems, &Object );

			// stack as many as possible
			if( fSectorLoaded )
			{
				AddItemToPool( 12880, &Object, 1, 0, WOLRD_ITEM_FIND_SWEETSPOT_FROM_GRIDNO | WORLD_ITEM_REACHABLE, 0 );
			}
			else
			{
				pObject[ uiCount ] = Object;
				uiCount++;
			}

			ubItemsDelivered -= ubTempNumItems;
		}
	}

	//if the sector WASNT loaded
	if( !fSectorLoaded )
	{
		//add all the items from the array that was built above

		//The item are to be added to the Top part of Drassen, grid loc's  10112, 9950
		if( !AddItemsToUnLoadedSector( gsMercArriveSectorX, gsMercArriveSectorY, 0, 12880, uiCount, pObject, 0, WOLRD_ITEM_FIND_SWEETSPOT_FROM_GRIDNO | WORLD_ITEM_REACHABLE, 0, 1, FALSE ) )
		{
			//error
			Assert( 0 );
		}
		delete[] pObject ;
		pObject = NULL;
	}

	//mark that the shipment has arrived
	gpNewBobbyrShipments[ ubOrderNum ].fActive = FALSE;
}

void send_stop (EV_S_STOP_MERC *SStopMerc) // used to stop a merc when he spots new enemies...
{
	EV_S_STOP_MERC stop_struct{};
	if(SStopMerc->usSoldierID < 120)
	{
		if(SStopMerc->usSoldierID < 20)
		{
			stop_struct.usSoldierID = (SStopMerc->usSoldierID)+ubID_prefix;
		}
		else
			stop_struct.usSoldierID = SStopMerc->usSoldierID;

		stop_struct.sGridNo=SStopMerc->sGridNo;
		stop_struct.ubDirection=SStopMerc->ubDirection;
		stop_struct.fset=SStopMerc->fset;
		
		if(stop_struct.fset==FALSE)
		{
			return;
		}

		stop_struct.sXPos=SStopMerc->sXPos;
		stop_struct.sYPos=SStopMerc->sYPos;
		client->SendMessage("sendSTOP", (const char*)&stop_struct, sizeof(EV_S_STOP_MERC), AnyConnection, true);
	}
}

void recieveSTOP (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_STOP_MERC);
	EV_S_STOP_MERC* SStopMerc =(EV_S_STOP_MERC*)rpcParameters->data;
	
	TacticalActor *pSoldier = SafeMerc( SStopMerc->usSoldierID );
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}

	(void)TryDispatchNetworkActorStopCommand(
		GetJa2TacticalEntityId(*pSoldier),
		SStopMerc->sGridNo,
		SStopMerc->sXPos, SStopMerc->sYPos,
		SStopMerc->ubDirection, SStopMerc->fset != FALSE );
}

// ---- diagnostic logging to the coordinator (serverLog RPC) -------------------
// Clients narrate things only they know (who sighted, who interrupts, ranges).
// The coordinator prints these centrally when VERBOSE_LOG is on.
void mp_log_event( const char* msg )
{
	if (!is_networked || !is_client || !client) return;
	char buf[256];
	strncpy( buf, msg, sizeof(buf) - 1 ); buf[sizeof(buf) - 1] = 0;
	client->SendMessage("serverLog", buf, strlen(buf) + 1, AnyConnection, true);
}
void mp_log_soldier( TacticalActor* pSoldier, const char* event )
{
	if (!is_networked || !is_client || !client || pSoldier == NULL) return;
	char name[32]; int i = 0;
	for (; pSoldier->identity().name()[i] && i < 31; i++) name[i] = (pSoldier->identity().name()[i] < 128) ? (char)pSoldier->identity().name()[i] : '?';
	name[i] = 0;
	char buf[256];
	snprintf( buf, sizeof(buf), "client#%d '%s' (id %d, team %d) %s",
	          CLIENT_NUM, name, (int)pSoldier->identity().id(), (int)pSoldier->roster().team(), event );
	mp_log_event( buf );
}

// Rich sighting log: which team/merc saw which enemy team/merc, and at what range.
// pSeen may be NULL (saw an enemy but the closest-seen lookup came up empty).
void mp_log_sighting( TacticalActor* pSighter, TacticalActor* pSeen, int range )
{
	if (!is_networked || !is_client || !client || pSighter == NULL) return;
	char sn[32], en[32]; int i;
	for (i = 0; pSighter->identity().name()[i] && i < 31; i++) sn[i] = (pSighter->identity().name()[i] < 128) ? (char)pSighter->identity().name()[i] : '?';
	sn[i] = 0;
	char buf[256];
	if (pSeen)
	{
		for (i = 0; pSeen->identity().name()[i] && i < 31; i++) en[i] = (pSeen->identity().name()[i] < 128) ? (char)pSeen->identity().name()[i] : '?';
		en[i] = 0;
		snprintf( buf, sizeof(buf),
		          "SIGHTING -> turn-based: client#%d team %d '%s'(id %d) sighted enemy team %d '%s'(id %d) at range %d",
		          CLIENT_NUM, (int)pSighter->roster().team(), sn, (int)pSighter->identity().id(),
		          (int)pSeen->roster().team(), en, (int)pSeen->identity().id(), range );
	}
	else
	{
		snprintf( buf, sizeof(buf),
		          "SIGHTING -> turn-based: client#%d team %d '%s'(id %d) sighted an enemy",
		          CLIENT_NUM, (int)pSighter->roster().team(), sn, (int)pSighter->identity().id() );
	}
	mp_log_event( buf );
}

void send_interrupt (
	TacticalActor *pSoldier,
	TacticalActor *pInterruptedSoldier)
{
	if (pSoldier == NULL) return;
	if (pInterruptedSoldier == NULL)
	{
		// Resume/nested interrupt paths do not carry the original function
		// argument, but the interrupt list records the actor that most recently
		// lost control. A UI selection is not authoritative here.
		pInterruptedSoldier = ResolveMerc(gubLastInterruptedGuy.i);
	}
	if (pInterruptedSoldier == NULL) return;
	INT_STRUCT INT = {};

	INT.ubID = pSoldier->identity().id();
	INT.bTeam = pSoldier->roster().team();
	memcpy(INT.gubOutOfTurnOrder, gubOutOfTurnOrder, sizeof(UINT16) * MAXMERCS);
	INT.gubOutOfTurnPersons = gubOutOfTurnPersons;
	INT.fMarkInterruptOccurred = FALSE;
	
	// The caller that resolved the interrupt knows the actor whose action was
	// interrupted. The selected soldier is only a UI cursor and can still name
	// one of our own mercs while a remote team owns the turn.
	INT.Interrupted = MPEncodeSoldierID(
		pInterruptedSoldier->identity().id());

	if(INT.bTeam==0)
	{
		INT.bTeam=netbTeam;
		INT.ubID=INT.ubID+ubID_prefix;
	}

	for(int i=0; i <= INT.gubOutOfTurnPersons; i++)
	{
		if(INT.gubOutOfTurnOrder[i] < 20)
		{
			INT.gubOutOfTurnOrder[i]=INT.gubOutOfTurnOrder[i]+ubID_prefix;
		}
	}
	
	// PORTABLE WIRE FORMAT (L6): serialize the fixed-width header + only the consumed
	// (gubOutOfTurnPersons+1) order entries instead of memcpy'ing the whole MAXMERCS array.
	uint8_t wire[INT_WIRE_MAX_BYTES];
	int wireBytes = SerializeINT( wire, sizeof(wire), INT );
	client->SendMessage("sendINTERRUPT", (const char*)wire, wireBytes, AnyConnection, true);
}

#ifdef INTERRUPT_MP_DEADLOCK_FIX
	static void PauseForRemoteInterruptGrant(
		const INT_STRUCT& interrupt, TacticalActor& interruptedActor)
	{
		// Every non-holder, including co-op targets and spectators, must obey the
		// serialized grant. Otherwise that client can keep acting locally while
		// the authority rejects its packets, leaving UI and simulation ownership
		// visibly divergent.
		if (interrupt.bTeam <= 0 || interrupt.bTeam > 9) return;
		for (SoldierID id = 0; id < MAX_NUM_SOLDIERS; ++id)
		{
			TacticalActor* actor = SafeMerc(id.i);
			if (actor && actor->roster().active())
				actor->turnState().captureMoved(actor->turnState().moved());
		}

		// Stop all moving LAN copies when the grant lands. Halting only one actor
		// leaves another remote mover cycling its walk animation and footsteps
		// throughout the interrupt.
		for (SoldierID id = 0; id < TOTAL_SOLDIERS; ++id)
		{
			TacticalActor* actor = SafeMerc(id.i);
			if (actor && actor->roster().active() && actor->roster().inSector() &&
				actor->roster().team() >= LAN_TEAM_ONE &&
				actor->position().gridNo() >= 0 &&
				actor->position().gridNo() < WORLD_MAX &&
				(gAnimControl[actor->animationPlayback().state()].uiFlags &
				 ANIM_MOVING))
			{
				(void)TacticalActorRouteExecution::stopAt(
					*actor, actor->position().gridNo(),
					actor->position().direction());
			}
		}

		(void)TacticalActorRouteExecution::haltForSighting(
			interruptedActor, true);
		FreezeInterfaceForEnemyTurn();
		SetJa2TacticalCurrentTeam(interrupt.bTeam);
		InitEnemyUIBar(0, 0);
		gMpEnemyInterruptTeam = interrupt.bTeam;
		AddTopMessage(COMPUTER_INTERRUPT_MESSAGE,
			TeamTurnString[interrupt.bTeam]);
		fInterfacePanelDirty = DIRTYLEVEL2;
		gTacticalStatus.fInterruptOccurred = TRUE;
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Interrupt with %s awarded to %s.",
			TeamNameStrings[interruptedActor.roster().team()],
			TeamNameStrings[interrupt.bTeam]);
	}

	void recieveINTERRUPT (SdlNetMessage *rpcParameters)
	{
		// Deserialize the coordinator-authored grant and resolve its exact paused
		// actor before changing any local tactical state.
		INT_STRUCT _intWire;
		if ( !DeserializeINT( _intWire, rpcParameters->data, rpcParameters->size ) )
			return;
		INT_STRUCT* INT = &_intWire;
		const UINT8 holderWireTeam = static_cast<UINT8>(INT->bTeam);
		if (holderWireTeam == 0 || holderWireTeam > 9 ||
			gMpSerializedInterruptActive) return;
		const SoldierID interruptedWire = INT->Interrupted;
		const SoldierID interruptedLocal =
			MPDecodeSoldierID(interruptedWire);
		TacticalActor* const pOpponent = SafeMerc(interruptedLocal.i);
		if (!pOpponent) return;

		const bool localPlayerHolder = holderWireTeam == netbTeam;
		const bool hostAiHolder =
			is_server && holderWireTeam > 0 && holderWireTeam < 6;
		gMpSerializedInterruptActive = true;
	gMpLocalSerializedInterruptHolder =
			localPlayerHolder || hostAiHolder;
	gMpSerializedInterruptReleaseRequested = false;
	gMpSerializedInterruptTargetWire = interruptedWire;
		gMpSerializedInterruptTarget = interruptedLocal;

		if (!gMpLocalSerializedInterruptHolder)
		{
			PauseForRemoteInterruptGrant(*INT, *pOpponent);
			return;
		}

		if (localPlayerHolder)
		{
			INT->bTeam = 0;
			INT->ubID = MPDecodeSoldierID(INT->ubID);
			AddTopMessage(PLAYER_INTERRUPT_MESSAGE, TeamTurnString[0]);
		}
		else
		{
			AddTopMessage(COMPUTER_INTERRUPT_MESSAGE,
				TeamTurnString[holderWireTeam]);
		}
		for (int i = 0; i <= INT->gubOutOfTurnPersons; ++i)
		{
			if (INT->gubOutOfTurnOrder[i] >= ubID_prefix &&
				INT->gubOutOfTurnOrder[i] < ubID_prefix + 7)
				INT->gubOutOfTurnOrder[i] -= ubID_prefix;
		}
		memcpy(gubOutOfTurnOrder, INT->gubOutOfTurnOrder,
			sizeof(UINT16) * MAXMERCS);
		gubOutOfTurnPersons = INT->gubOutOfTurnPersons;
		gubLastInterruptedGuy = interruptedLocal;
		TacticalActor* const pSoldier = SafeMerc(INT->ubID.i);
		if (!pSoldier)
		{
			ClearSerializedInterruptClientState();
			ClearIntList();
			return;
		}
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"Received interrupt between %s and %s.",
			TeamNameStrings[pOpponent->roster().team()],
			TeamNameStrings[holderWireTeam]);
		ManSeesMan(pSoldier, pOpponent, pOpponent->position().gridNo(),
			pOpponent->position().level(), 2, 1);
		StartInterrupt();
	}
#else

	void recieveINTERRUPT (SdlNetMessage *rpcParameters)
	{
		// PORTABLE WIRE FORMAT (L6): deserialize the fixed-width interrupt payload.
		INT_STRUCT _intWire;
		if ( !DeserializeINT( _intWire, rpcParameters->data, rpcParameters->size ) )
			return;
		INT_STRUCT* INT = &_intWire;
		// C1: clamp wire SoldierID before repository resolution.
			TacticalActor* pOpponent = SafeMerc(
				MPDecodeSoldierID(INT->Interrupted).i);
		if ( pOpponent == NULL )
			return;

		if(INT->bTeam==netbTeam)//for us
		{
			INT->bTeam=0;
			INT->ubID=INT->ubID - ubID_prefix;

			for(int i=0; i <= INT->gubOutOfTurnPersons; i++)//this loop translates soldier id's from what they are in someone else's game to what they are locally
			{
					if((INT->gubOutOfTurnOrder[i] >= ubID_prefix) && (INT->gubOutOfTurnOrder[i] < (ubID_prefix+7)))
				{
					INT->gubOutOfTurnOrder[i]=INT->gubOutOfTurnOrder[i]-ubID_prefix;
				}
			}
			memcpy(gubOutOfTurnOrder,INT->gubOutOfTurnOrder, sizeof(UINT8) * MAXMERCS);
			gubOutOfTurnPersons = INT->gubOutOfTurnPersons;


			AddTopMessage( PLAYER_INTERRUPT_MESSAGE, TeamTurnString[ INT->bTeam ] );
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Interrupt of %s awarded to %s.", TeamNameStrings[pOpponent->roster().team()], TeamNameStrings[INT->bTeam] );

		}

		// WANNE - MP: This seems to cause the HANG on AI interrupt where we have to press ALT + E on the server!
		if(	INT->bTeam != 0)//not for our team - hayden
		{
			
			//stop moving merc who was interrupted and init UI bar
			TacticalActor* pMerc = SafeMerc( INT->ubID.i );	// C1: wire id, clamp before deref
			if ( pMerc == NULL )
				return;
			(void)TacticalActorRouteExecution::haltForSighting(*pMerc, true);
			FreezeInterfaceForEnemyTurn();
			InitEnemyUIBar( 0, 0 );
			fInterfacePanelDirty = DIRTYLEVEL2;
			gTacticalStatus.fInterruptOccurred = TRUE;

			//this needed to add details of who's interrupt it is - hayden
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Interrupt with %s awarded to %s.", TeamNameStrings[pOpponent->roster().team()], TeamNameStrings[INT->bTeam] );//was MPClientMessage[17], can be reconnected if text updated and translated
		}
		else
		{
			//it for us ! :)
			if(INT->gubOutOfTurnPersons==0)//indicates finished interrupt maybe can just call end interrupt
			{
				//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"old int finish" );
			}
			else //start our interrupt turn
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Interrupt of %s awarded to you.", TeamNameStrings[pOpponent->roster().team()] );//was MPClientMessage[37], can be reconnected if text updated and translated

				TacticalActor* pSoldier = SafeMerc( INT->ubID.i );	// C1: wire id, clamp before deref
				if ( pSoldier == NULL )
					return;
				ManSeesMan(pSoldier,pOpponent,pOpponent->position().gridNo(),pOpponent->position().level(),2,1);
				StartInterrupt();
			}
		}
	}

#endif

void intAI (TacticalActor *pSoldier )
{
	//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"intAI with %s", TeamNameStrings[pSoldier->roster().team()] );//was MPClientMessage[17], can be reconnected if text updated and translated
	AddTopMessage( COMPUTER_INTERRUPT_MESSAGE, TeamTurnString[ pSoldier->roster().team() ] );
	gTacticalStatus.fInterruptOccurred = TRUE;		
}

void end_interrupt ( BOOLEAN fMarkInterruptOccurred )
{
	// Only the client that applied StartInterrupt for the authenticated grant
	// may author its release. The guard also makes repeated engine completion
	// callbacks idempotent while the reliable server ACK is in flight.
	if (!gMpSerializedInterruptActive ||
		!gMpLocalSerializedInterruptHolder ||
		gMpSerializedInterruptReleaseRequested) return;
	// C1: gubOutOfTurnOrder[] is populated from wire interrupt data; clamp the index
	// soldier before building the release packet.
	if ( gubOutOfTurnPersons >= MAXMERCS )
		return;
	TacticalActor * pSoldier = SafeMerc( gubOutOfTurnOrder[gubOutOfTurnPersons] );
	if ( pSoldier == NULL )
		return;

	INT_STRUCT INT = {};
	INT.ubID = pSoldier->identity().id();
	INT.bTeam = pSoldier->roster().team();
	memcpy(INT.gubOutOfTurnOrder, gubOutOfTurnOrder, sizeof(UINT16) * MAXMERCS);
	INT.gubOutOfTurnPersons = gubOutOfTurnPersons;
	INT.fMarkInterruptOccurred=fMarkInterruptOccurred;
	INT.Interrupted = NOBODY; // release does not name a newly interrupted soldier
	if(is_server)Sawarded=false;

	if(INT.bTeam==0)
	{
		INT.bTeam=netbTeam;
		INT.ubID=INT.ubID+ubID_prefix;
	}

	for(int i=0; i <= INT.gubOutOfTurnPersons; i++)
	{
		if(INT.gubOutOfTurnOrder[i] < 20)
		{
			INT.gubOutOfTurnOrder[i]=INT.gubOutOfTurnOrder[i]+ubID_prefix;
		}
	}

	// PORTABLE WIRE FORMAT (L6): serialize header + consumed order entries only.
	uint8_t wire[INT_WIRE_MAX_BYTES];
	int wireBytes = SerializeINT( wire, sizeof(wire), INT );
	if (wireBytes > 0 && client->SendMessage(
			"endINTERRUPT", (const char*)wire, wireBytes,
			AnyConnection, true))
		gMpSerializedInterruptReleaseRequested = true;
}

void resume_turn(SdlNetMessage *rpcParameters)
{
	// A release is the exact evolved one-level queue [END, paused actor]. Bind it
	// to the active grant so a delayed release cannot unwind a later grant.
	if (!rpcParameters || !MpInterruptWire::Validate(
			rpcParameters->data, rpcParameters->size, true) ||
		rpcParameters->size != 12 ||
		MpInterruptWire::Get16(rpcParameters->data, 3) != 1 ||
		MpInterruptWire::Get16(rpcParameters->data, 6) !=
			MpInterruptWire::kSoldierSlots ||
		!gMpSerializedInterruptActive ||
		MpInterruptWire::Get16(rpcParameters->data, 0) !=
			gMpSerializedInterruptTargetWire.i)
		return;
	INT_STRUCT _intWire;
	if ( !DeserializeINT( _intWire, rpcParameters->data, rpcParameters->size ) )
		return;
	INT_STRUCT* INT = &_intWire;
	if (INT->bTeam <= 0 || INT->bTeam > 9) return;
	if (is_server) Sawarded = false;

	const bool localHolderCompleted =
		gMpLocalSerializedInterruptHolder &&
		gMpSerializedInterruptReleaseRequested;
	const bool localOwnsPausedTeam = INT->bTeam == netbTeam ||
		(is_server && INT->bTeam > 0 && INT->bTeam <= 6);
	if (!localHolderCompleted &&
		(gMpLocalSerializedInterruptHolder || localOwnsPausedTeam))
	{
		for (int i = 0; i <= INT->gubOutOfTurnPersons; ++i)
		{
			if (INT->gubOutOfTurnOrder[i] >= ubID_prefix &&
				INT->gubOutOfTurnOrder[i] < ubID_prefix + 7)
				INT->gubOutOfTurnOrder[i] -= ubID_prefix;
		}
		memcpy(gubOutOfTurnOrder, INT->gubOutOfTurnOrder,
			sizeof(UINT16) * MAXMERCS);
		gubOutOfTurnPersons = INT->gubOutOfTurnPersons;
		gubLastInterruptedGuy = MPDecodeSoldierID(INT->ubID);
		gMpEnemyInterruptTeam = 0;
		EndInterrupt(INT->fMarkInterruptOccurred, FALSE);
	}
	else if (!localHolderCompleted)
	{
		// A third-party observer never entered StartInterrupt, but it did adopt
		// the holder's current team and UI lock. Restore the server-authored
		// paused authority explicitly on every release.
		ClearIntList();
		const UINT8 localResumeTeam =
			INT->bTeam == netbTeam ? 0 : static_cast<UINT8>(INT->bTeam);
		SetJa2TacticalCurrentTeam(localResumeTeam);
		FreezeInterfaceForEnemyTurn();
		InitEnemyUIBar(0, 0);
		AddTopMessage(COMPUTER_TURN_MESSAGE,
			TeamTurnString[INT->bTeam]);
		fInterfacePanelDirty = DIRTYLEVEL2;
		gTacticalStatus.fInterruptOccurred =
			INT->fMarkInterruptOccurred;
	}
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
		L"Resumed turn after interrupt of %s",
		TeamNameStrings[INT->bTeam]);
	ClearSerializedInterruptClientState();
}

void grid_display ( void ) //print mouse coordinates, helpfull for crate placement.
{
	INT16	sGridX, sGridY;
	UINT32 usMapPos;

	GetMouseXY( &sGridX, &sGridY );
	usMapPos = MAPROWCOLTOPOS( sGridY, sGridX );
	
	ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[19] );
	ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[20], sGridX, sGridY );
	ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[21], usMapPos );
}

void overide_callback( UINT8 ubResult )
{
	if(is_server)
	{
		if(ubResult==1)
		{
			allowlaptop=true;
		}

		if(ubResult==2)//overide stop #1 (awaiting client ready for launch/load)
		{	
			goahead=0;
			status=0;//reset
			numready=0;
			TacticalActor *pSoldier = SafeMerc(0);
			if ( !pSoldier )
				return;
			UINT8 ubGroupID = pSoldier->deployment().groupId();

			GROUP *pGroup = GetGroup( ubGroupID );
			if (pGroup && SetPreBattleGroup(pGroup))
			{
				gubPBSectorX = pGroup->ubSectorX;
				gubPBSectorY = pGroup->ubSectorY;
				gubPBSectorZ = pGroup->ubSectorZ;
				gfEnterTacticalPlacementGUI = 1;
			}
			else
			{
				ResetPreBattleGroup();
				gubPBSectorX = gsMercArriveSectorX;
				gubPBSectorY = gsMercArriveSectorY;
				gubPBSectorZ = 0;
				gfEnterTacticalPlacementGUI = 0;
			}
			goahead=1;
			readystage=1;
			ready_struct info; //send
			info.client_num = CLIENT_NUM;
			info.ready_stage = 1;
			info.status = 1; 		
			
			client->SendMessage("sendREADY", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
	
			status=0;//reset
			numready=0;
		
			SetCurrentWorldSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ ); //load
		}
		
		if(ubResult==3)
		{
			lockui(1);//unlock ui paused while wainting for loaders

			ready_struct info;
			info.client_num = CLIENT_NUM;
			readystage=0;
			numready=0;
			info.ready_stage = 2;//done placing mercs
			info.status=1;
			client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
		}

		if(ubResult==4) //overide waiting on merc placement
		{
			numready=0;

			ready_struct info; //send
			info.client_num = CLIENT_NUM;
			info.ready_stage = 4;//all done placing mercs, kill all
			info.status=1;
			gMsgBox.bHandled = MSG_BOX_RETURN_OK;
			status=0;
			KillTacticalPlacementGUI(); //kill
			ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, MPClientMessage[13]);

			client->SendMessage("sendGUI", (const char*)&info, sizeof(ready_struct), AnyConnection, true);
		}
	
		goahead = 0;
		numready = 0;
		readystage = 0;
		status = 0;
	}
}

void requestFILE_TRANSFER_SETTINGS(void)
{
	client->SendMessage("requestFILE_TRANSFER_SETTINGS", "", 0, AnyConnection, true);
}

// OJW - 20090430
// give clients a choice to accept the security risk
void allowDownloadCallback( UINT8 ubResult )
{
	if (ubResult == 2)
	{
		// yes
		// begin downloading of files
		setID = fltClient.SetupReceive(&transferCBClient, serverAddr);

		// Decimal UINT16 plus terminator ("65535\0"). The legacy 3-byte
		// buffer overflowed as soon as the transfer set ID reached 100.
		char buffer[6];
		snprintf(buffer, sizeof(buffer), "%u", (unsigned)setID);

		client->SendMessage("receiveSETID", (const char*) buffer, strlen(buffer) + 1, AnyConnection, true);
	}
	else
	{
		// no
		// gracefully disconnect to the main menu
		client_disconnect();
		SetPendingNewScreen( MP_JOIN_SCREEN );
	}
}

// THIS METHOD IS CALLED FROM THE SERVER WHENEVER A NEW CLIENT CONNECTS
void requestSETID(SdlNetMessage *rpcParameters)
{
	// WANNE: FILE TRANSFER
	if (!is_server)
	{
		if (is_connected) // added this here for version disconnections
		{
			// We did not recieved the files, get them!
			if (!fClientReceivedAllFiles)
			{
				serverAddr = rpcParameters->sender;
				
				SGPRect CenteringRect= {0 + xResOffset, 0 + yResOffset, SCREEN_WIDTH - xResOffset, SCREEN_HEIGHT - yResOffset };
				DoMessageBox( MSG_BOX_BASIC_STYLE , MPClientMessage[64] , GetCurrentScreen(), MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_USE_CENTERING_RECT, allowDownloadCallback, &CenteringRect );
			}
		}
	}
}

void requestSETTINGS(void)
{
	client_info cl_name{};
	sgp_strlcpy(cl_name.client_name, cClientName);
	cl_name.team = TEAM;
	cl_name.cl_edge = cStartingSectorEdge;

	// OJW - 20090507
	// send client version to server
	sgp_strlcpy(cl_name.client_version, MPVERSION);
	client->SendMessage("requestSETTINGS", (const char*)&cl_name, sizeof(client_info), AnyConnection, true);
}

// OJW: FILE TRANSFER: Clients get notified of other clients transfer progress
void recieveDOWNLOADSTATUS(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, progress_struct);
	progress_struct* prog = (progress_struct*)rpcParameters->data;
	if ( prog->client_num < 1 || prog->client_num > 4 || prog->downloading > 1 )
		return;
	int i = prog->client_num - 1;

	if (client_downloading[i] != prog->downloading)
	{
		if (prog->downloading == 0)
			ScreenMsg( FONT_RED, MSG_MPSYSTEM, (is_server? MPServerMessage[11] : MPClientMessage[61]), client_names[i]); // message client has recieved all files
		else
			ScreenMsg( FONT_RED, MSG_MPSYSTEM, (is_server? MPServerMessage[12] : MPClientMessage[62]), client_names[i]);// send message client has started downloading files
	}

	client_downloading[i] = prog->downloading;
	client_progress[i] = prog->progress;
	
	fDrawCharacterList = true;
}

// WANNE: FILE TRANSFER: Get executable Directory from Server. This is used to get corret file location on client side
//
// DESIGN NOTE (so this isn't re-misdiagnosed as the cause of a laptop "Downloading"
// freeze): this is a CONNECT-TIME handshake -- requestFILE_TRANSFER_SETTINGS() is sent
// exactly once, from SDLNET_CONNECTION_ACCEPTED, NOT when the laptop / AIM / Bobby
// Ray opens. And syncClientsDirectory == 0 is the INTENTIONAL "no file sync, no download
// dialog" mode, not a failure: we record the value and return; only == 1 does any sync.
// There is no "0 == fatal VFS error" path and no connect semaphore left dangling here.
void recieveFILE_TRANSFER_SETTINGS (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, filetransfersettings_struct);
	if (!is_server && recieved_transfer_settings == 0)
	{
		filetransfersettings_struct* fts = (filetransfersettings_struct*)rpcParameters->data;

		gCurrentTransferBytes = 0;
		gTotalTransferBytes = fts->totalTransferBytes;

		// Now get directory
		fts->fileTransferDirectory[sizeof(fts->fileTransferDirectory) - 1] = 0;
		sgp_strlcpy( server_fileTransferDirectoryPath, fts->fileTransferDirectory );
		vfs::Path profileRoot = vfs::Path(gzFileTransferDirectory) + vfs::Path(server_fileTransferDirectoryPath);

		/////////////////////////////////////////////////////////////////////
		SGP_TRYCATCH_RETHROW( ja2::mp::InitializeMultiplayerProfile(profileRoot), L"" );
		/////////////////////////////////////////////////////////////////////

		recieved_transfer_settings = 1;
		serverSyncClientsDirectory = fts->syncClientsDirectory;

		// We sync our MP game dir from the server
		if (fts->syncClientsDirectory == 1)
		{
			// profile is setup, nothing to do here
		}
	}
}

void recieveSETTINGS (SdlNetMessage *rpcParameters) //recive settings from server
{
	RPC_REQUIRE_BYTES(rpcParameters, settings_struct);
	int startingEdge = MP_EDGE_NORTH;

	settings_struct* cl_lan = (settings_struct*)rpcParameters->data;
	if ( cl_lan->client_num < 1 || cl_lan->client_num > 4 )
	{
		return;	// client_names[4] / Team[6..9] only valid for 1..4 (audit [36])
	}

	char szDefault[30];
	cl_lan->client_name[sizeof(cl_lan->client_name)-1] = 0;
	cl_lan->server_name[sizeof(cl_lan->server_name)-1] = 0;
	snprintf(szDefault, sizeof(szDefault), "%s", cl_lan->client_name);

	// OJW - 20081204
	// get complete client data from the server
	memcpy( client_edges, cl_lan->client_edges , sizeof(int) * 5);
	memcpy( client_teams, cl_lan->client_teams , sizeof(int) * 4);

	if(!recieved_settings && strcmp(cl_lan->client_name, cClientName)==0)
	{
		// This settings packet contains information and settings specifically for us
		recieved_settings=1;

		// save the settings so if we need to re-apply them after a reinitialisation ( after file transfer ) we can
		memcpy ( &gMPServerSettings , cl_lan , sizeof(settings_struct) );

		CLIENT_NUM=cl_lan->client_num;//assign client number from server

		netbTeam = (CLIENT_NUM)+5;
		ubID_prefix = gTacticalStatus.Team[ netbTeam ].bFirstID;//over here now

		{
			// if this client carries an ADMIN_PASSWORD in its own ja2_mp.ini, offer
			// it to claim admin on a password-protected server (sent once)
			static bool fSentAuth = false;
			if ( !fSentAuth )
			{
				fSentAuth = true;
				CIniReader adminIni(JA2MP_INI_FILENAME);
				const char* pw = adminIni.ReadString(JA2MP_INI_INITIAL_SECTION, JA2MP_ADMIN_PASSWORD, "");
				if ( pw && pw[0] != 0 )
					send_admin_cmd( ADMIN_CMD_AUTH, pw );
			}
		}

		memcpy( client_names , cl_lan->client_names, sizeof( char ) * 4 * 30 );
		for ( size_t i = 0; i < 4; ++i )
			client_names[i][sizeof(client_names[i]) - 1] = 0;
		
		if ( cl_lan->client_num >= 1 && cl_lan->client_num <= 4 )
			strcpy(client_names[cl_lan->client_num-1],szDefault);

		// OJW - 20081204
		// server_name arrives off the wire (untrusted); bound to cServerName[30] + NUL.
		sgp_strlcpy(cServerName, cl_lan->server_name);
		gRandomMercs = cl_lan->randomMercs;
		gRandomStartingEdge = cl_lan->randomStartingEdge;

		cStartingSectorEdge = cl_lan->startingSectorEdge;

		if(gRandomMercs)
		{
			// copy the random merc list locally
			memcpy(random_mercs,cl_lan->random_mercs,sizeof(int) * 7);
		}

		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[2] );
		

		cMaxClients=cl_lan->maxClients;
		memcpy( cKitBag, cl_lan->kitBag, sizeof(char)*100);
		
		int cnt;
		int numnum = 0;
		int kitnum = 0;
		char tempstring[8];
	memset( tempstring, 0, sizeof( tempstring ) );	// first token must parse from a clean buffer
		memset( &kit, 0, sizeof( int )*20 );
	
		if (strcmp(cKitBag, "") != 0)
		{
			for(cnt=0;  cnt < 100; cnt++)
			{
				char tempc = cKitBag[cnt];
				
				if( _strnicmp(&tempc, "[",1) == 0)
				{
					
					continue;
				}
				
				else if( _strnicmp(&tempc, ",",1) == 0)
				{
					numnum=0;

					if (kitnum < 20) kit[kitnum]=atoi(tempstring);
				memset( tempstring, 0, sizeof( tempstring ) );

					memset( tempstring, 0, sizeof( tempstring ) );

					kitnum++;
					continue;
				}
			
				else if( _strnicmp(&tempc, "]",1) == 0)
				{
					if (kitnum < 20) kit[kitnum]=atoi(tempstring);
					break;
				}
				else
				{
				if (numnum < (int)sizeof(tempstring) - 1)
					strncpy(&tempstring[numnum],&tempc,1);
				else
					continue;	// drop excess digits
				numnum++;
				}
			}
		}

		cDamageMultiplier=cl_lan->damageMultiplier;
		cSameMercAllowed=cl_lan->sameMercAllowed;
		

		gsMercArriveSectorX = gGameExternalOptions.ubDefaultArrivalSectorX = cl_lan->gsMercArriveSectorX;
		gsMercArriveSectorY = gGameExternalOptions.ubDefaultArrivalSectorY = cl_lan->gsMercArriveSectorY;


		// WANNE - BMP: We have to initialize the map size here!!
		InitializeWorldSize(gsMercArriveSectorX, gsMercArriveSectorY, 0);

		cGameType = cl_lan->gameType;
		cDisableMorale=cl_lan->disableMorale;
		ChangeSelectedMapSector( gsMercArriveSectorX, gsMercArriveSectorY, 0 );
		CHAR16 str[128];
		GetSectorIDString( gsMercArriveSectorX, gsMercArriveSectorY, 0, str, TRUE );
	
		// WANNE - MP: If time set to 0, then no time turns
		INT32 secs_per_tick;
		if (cl_lan->secondsPerTick == 0)
		{
			gGameOptions.fTurnTimeLimit=FALSE;
			secs_per_tick=1;
		}
		else
		{
			gGameOptions.fTurnTimeLimit=cl_lan->sofTurnTimeLimit;
			secs_per_tick=cl_lan->secondsPerTick;
		}
		
		PLAYER_TEAM_TIMER_SEC_PER_TICKS=secs_per_tick;

		INT32 clstarting_balance=cl_lan->startingCash;//set starting balance

		if(LaptopSaveInfo.iCurrentBalance<clstarting_balance)
		{
			AddTransactionToPlayersBook( ANONYMOUS_DEPOSIT, 0, GetWorldTotalMin(), clstarting_balance-LaptopSaveInfo.iCurrentBalance );
		}
		else
		{
			AddTransactionToPlayersBook( TRANSACTION_FEE, 0, GetWorldTotalMin(), clstarting_balance-LaptopSaveInfo.iCurrentBalance );
		}

		gGameOptions.fGunNut=cl_lan->sofGunNut;	
		gGameOptions.ubGameStyle=cl_lan->soubGameStyle;
		gGameOptions.ubDifficultyLevel=cl_lan->soubDifficultyLevel;
		gGameOptions.fNewTraitSystem = cl_lan->soubSkillTraits;
		gGameOptions.fIronManMode=cl_lan->sofIronManMode;
		gGameOptions.ubBobbyRayQuality=cl_lan->soubBobbyRayQuality;
		gGameOptions.ubBobbyRayQuantity=cl_lan->soubBobbyRayQuantity;

		// Set Bobby Ray "Under Construction"?
		if(!cl_lan->disableBobbyRay)
		{
			SetBookMark( BOBBYR_BOOKMARK );
			LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
		}

		// Enable "AIM" and "MERC" only if random merc is false!
		if (!cl_lan->randomMercs)
		{
			SetBookMark( AIM_BOOKMARK );
			SetBookMark( MERC_BOOKMARK );
		}

		if(!cl_lan->disableMercEquipment)
			cAllowMercEquipment = 1;

		cMaxMercs = cl_lan->maxMercs;		
		cReportHiredMerc = cl_lan->reportHiredMerc;

		// WANNE: Removed
		/*
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[24],str,cMaxClients,cMaxMercs,cGameType,cSameMercAllowed,cDamageMultiplier,gGameOptions.fTurnTimeLimit,secs_per_tick,cl_lan->disableBobbyRay,cl_lan->disableMercEquipment,cDisableMorale,0);		
		*/
	
		// WANNE - MP: I just added the NUM_SEC_IN_DAY so the game starts at Day 1 instead of Day 0
		gGameExternalOptions.iGameStartingTime= NUM_SEC_IN_DAY + int(cl_lan->startingTime*3600);
		// WANNE - MP: In mulitplayer the hired merc arrive immediatly, so iFirstArrivalDelay must be set to 0
		// This also fixed the bug of the wrong hired hours!
		gGameExternalOptions.iFirstArrivalDelay = 0;

		// Disable Reinforcements
		gGameExternalOptions.gfAllowReinforcements				= false;
		gGameExternalOptions.gfAllowReinforcementsOnlyInCity	= false;
				
		gGameSettings.fOptions[TOPTION_ALLOW_REAL_TIME_SNEAK] = false;
		gGameExternalOptions.fQuietRealTimeSneak = false;
		
		// WANNE: fix HOT DAY in night at arrival by night.
		// Explanation: If game starting time + first arrival delay < 07:00 (111600) -> we arrive before the sun rises or
		// if game starting time + first arrival delay >= 21:00 (162000) -> we arrive after the sun goes down
		if( (gGameExternalOptions.iGameStartingTime + gGameExternalOptions.	iFirstArrivalDelay) < 111600 ||
			(gGameExternalOptions.iGameStartingTime + gGameExternalOptions.iFirstArrivalDelay >= 162000))
		{ 
			// Default: Night
			gubEnvLightValue = 12; 
		}
		else
		{
			// Default: Day
			gubEnvLightValue = 3;
		}

		LightSetBaseLevel(gubEnvLightValue); 

		InitNewGameClock( );
					
		cWeaponReadyBonus = cl_lan->weaponReadyBonus;
		cDisableSpectatorMode = cl_lan->disableSpectatorMode;
		
		// -----------------
		// RW: Inventory
		switch (cl_lan->inventoryAttachment)
		{
			case 0:	// Old/Old
				gGameOptions.ubInventorySystem = INVENTORY_OLD;
				gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
				break;
			case 1:	// New/Old
				gGameOptions.ubInventorySystem = INVENTORY_NEW;
				gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
				break;
			case 2:	// New/New
				gGameOptions.ubInventorySystem = INVENTORY_NEW;
				gGameOptions.ubAttachmentSystem = ATTACHMENT_NEW;
				break;
		}

		gGameOptions.ubSquadSize = 6;
		
		// Server forces us to play with new Inventory, but NIV is not allowed on the client,
		// because of wrong resolution or other stuff
		if ( UsingNewInventorySystem() == true && !IsNIVModeValid(true) )
		{
			SGPRect CenteringRect= {0 + xResOffset, 0 + yResOffset, SCREEN_WIDTH-1 - 2 * xResOffset, SCREEN_HEIGHT-1 - 2 * yResOffset };
			DoMessageBox( MSG_BOX_BASIC_STYLE , MPClientMessage[69] , GetCurrentScreen(), MSG_BOX_FLAG_OK | MSG_BOX_FLAG_USE_CENTERING_RECT, InvalidClientSettingsOkBoxCallback, &CenteringRect );
		}
		else
		{
			// WANNE - MP: We have to re-initialize the correct interface
			// Have to initialize map UI Coordinates, because inventory panel layout location depends on them.
			initMapViewAndBorderCoordinates();
			if((UsingNewInventorySystem() == true))
			{
				InitNewInventorySystem();
				InitializeSMPanelCoordsNew();
				InitializeInvPanelCoordsNew();
			}
			else
			{
				gGameOptions.ubInventorySystem = INVENTORY_OLD;
				InitOldInventorySystem();
				InitializeSMPanelCoordsOld();
				InitializeInvPanelCoordsOld();
			}
			
			// WANNE - MP: We also have to reinitialize the merc profiles because
			// they depend on the inventory!
			LoadMercProfiles();

			InitializeFaceGearGraphics();

			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[26],cl_lan->client_num,szDefault );
			
			fDrawCharacterList = true; // set the character list to be redrawn
	
			if ( cl_lan->client_num >= 1 && cl_lan->client_num <= 4 )
				strcpy(client_names[cl_lan->client_num-1],szDefault);

			// OJW - 20091024 - extract random table
			if (!is_server)
				memcpy(guiPreRandomNums,cl_lan->random_table,sizeof(UINT32)*MAX_PREGENERATED_NUMS);			

			// WANNE: Turn on airspace mode (to switch maps) for the server!
			if (is_server)			
				TurnOnAirSpaceMode();			
		}
	}
	else 
	{
		fDrawCharacterList = true; // set the character list to be redrawn

		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[26],cl_lan->client_num,szDefault );
			
		if ( cl_lan->client_num >= 1 && cl_lan->client_num <= 4 )
			strcpy(client_names[cl_lan->client_num-1],szDefault);				
	}
}

void reapplySETTINGS()
{
	// reapply some settings that would be lost if a game is re-initialised
	// after joining ( from downloading files )

	// Stuff from connect_client()
	//**********************
	//here some nifty little tweaks
	LaptopSaveInfo.guiNumberOfMercPaymentsInDays += 20;
	LaptopSaveInfo.gubLastMercIndex = LAST_MERC_ID;
	
	LaptopSaveInfo.ubLastMercAvailableId = 7;
	gGameExternalOptions.fEnableSlayForever	=1;
	LaptopSaveInfo.gubPlayersMercAccountStatus = 4;
		
	// WANNE: This should fix the bug playing a "tilt" sound and showing the mini laptop graphic on the screen, when opening the laptop / option screen from map screen
	gfDontStartTransitionFromLaptop = TRUE;

	gMercProfiles[ 57 ].sSalary = 2000;
	gMercProfiles[ 58 ].sSalary = 1500;
	gMercProfiles[ 59 ].sSalary = 600;
	gMercProfiles[ 60 ].sSalary = 500;
	gMercProfiles[ 64 ].sSalary = 1500;
	gMercProfiles[ 72 ].sSalary = 1000;
	gMercProfiles[ 148 ].sSalary = 100;
	gMercProfiles[ 68 ].sSalary = 2200; //iggy;

	// Stuff from recieveSETTINGS
	gsMercArriveSectorX = gGameExternalOptions.ubDefaultArrivalSectorX = gMPServerSettings.gsMercArriveSectorX;
	gsMercArriveSectorY = gGameExternalOptions.ubDefaultArrivalSectorY = gMPServerSettings.gsMercArriveSectorY;

	cGameType=gMPServerSettings.gameType;
	cDisableMorale=gMPServerSettings.disableMorale;
	ChangeSelectedMapSector( gsMercArriveSectorX, gsMercArriveSectorY, 0 );
	CHAR16 str[128];
	GetSectorIDString( gsMercArriveSectorX, gsMercArriveSectorY, 0, str, TRUE );
	
	// WANNE - MP: If time set to 0, then no time turns
	INT32 secs_per_tick;
	if (gMPServerSettings.secondsPerTick == 0)
	{
		gGameOptions.fTurnTimeLimit=FALSE;
		secs_per_tick=1;
	}
	else
	{
		gGameOptions.fTurnTimeLimit=gMPServerSettings.sofTurnTimeLimit;
		secs_per_tick=gMPServerSettings.secondsPerTick;
	}
	
	PLAYER_TEAM_TIMER_SEC_PER_TICKS=secs_per_tick;

	INT32 clstarting_balance=gMPServerSettings.startingCash;//set starting balance

	if(LaptopSaveInfo.iCurrentBalance<clstarting_balance)
	{
		AddTransactionToPlayersBook( ANONYMOUS_DEPOSIT, 0, GetWorldTotalMin(), clstarting_balance-LaptopSaveInfo.iCurrentBalance );
	}
	else
	{
		AddTransactionToPlayersBook( TRANSACTION_FEE, 0, GetWorldTotalMin(), clstarting_balance-LaptopSaveInfo.iCurrentBalance );
	}

	gGameOptions.fGunNut=gMPServerSettings.sofGunNut;	
	gGameOptions.ubGameStyle=gMPServerSettings.soubGameStyle;
	gGameOptions.ubDifficultyLevel=gMPServerSettings.soubDifficultyLevel;
	gGameOptions.fNewTraitSystem = gMPServerSettings.soubSkillTraits;
	gGameOptions.fIronManMode=gMPServerSettings.sofIronManMode;
	gGameOptions.ubBobbyRayQuality=gMPServerSettings.soubBobbyRayQuality;
	gGameOptions.ubBobbyRayQuantity=gMPServerSettings.soubBobbyRayQuantity;

	// Set Bobby Ray "Under Construction"?
	if(!gMPServerSettings.disableBobbyRay)
	{
		SetBookMark( BOBBYR_BOOKMARK );
		LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
	}

	// Enable "AIM" and "MERC" only if random merc is false!
	if (!gMPServerSettings.randomMercs)
	{
		SetBookMark( AIM_BOOKMARK );
		SetBookMark( MERC_BOOKMARK );
	}

	if(!gMPServerSettings.disableMercEquipment)
		cAllowMercEquipment = 1;

	cMaxMercs = gMPServerSettings.maxMercs;	
	cReportHiredMerc = gMPServerSettings.reportHiredMerc;

	// WANNE - MP: I just added the NUM_SEC_IN_DAY so the game starts at Day 1 instead of Day 0
	gGameExternalOptions.iGameStartingTime= NUM_SEC_IN_DAY + int(gMPServerSettings.startingTime*3600);

	// WANNE - MP: In mulitplayer the hired merc arrive immediatly, so iFirstArrivalDelay must be set to 0
	// This also fixed the bug of the wrong hired hours!
	gGameExternalOptions.iFirstArrivalDelay = 0;

	// Disable Reinforcements
	gGameExternalOptions.gfAllowReinforcements				= false;
	gGameExternalOptions.gfAllowReinforcementsOnlyInCity	= false;
	
	// Disable Real-Time Mode
	// SANDRO - real-time sneak is in preferences
	//gGameExternalOptions.fAllowRealTimeSneak = false;
	gGameSettings.fOptions[TOPTION_ALLOW_REAL_TIME_SNEAK] = false;
	gGameExternalOptions.fQuietRealTimeSneak = false;
	
	// WANNE: fix HOT DAY in night at arrival by night.
	// Explanation: If game starting time + first arrival delay < 07:00 (111600) -> we arrive before the sun rises or
	// if game starting time + first arrival delay >= 21:00 (162000) -> we arrive after the sun goes down
	if( (gGameExternalOptions.iGameStartingTime + gGameExternalOptions.	iFirstArrivalDelay) < 111600 ||
		(gGameExternalOptions.iGameStartingTime + gGameExternalOptions.iFirstArrivalDelay >= 162000))
	{ 
		// Default: Night
		gubEnvLightValue = 12; 
	}
	else
	{
		// Default: Day
		gubEnvLightValue = 3;
	}

	LightSetBaseLevel(gubEnvLightValue); 

	InitNewGameClock( );
				
	cWeaponReadyBonus = gMPServerSettings.weaponReadyBonus;
	cDisableSpectatorMode = gMPServerSettings.disableSpectatorMode;
	
	// -----------------
	// RW: Inventory
	switch (gMPServerSettings.inventoryAttachment)
	{
		case 0:	// Old/Old
			gGameOptions.ubInventorySystem = INVENTORY_OLD;
			gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
			break;
		case 1:	// New/Old
			gGameOptions.ubInventorySystem = INVENTORY_NEW;
			gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
			break;
		case 2:	// New/New
			gGameOptions.ubInventorySystem = INVENTORY_NEW;
			gGameOptions.ubAttachmentSystem = ATTACHMENT_NEW;
			break;
	}

	gGameOptions.ubSquadSize = 6;
	
	// WANNE - MP: We have to re-initialize the correct interface
	// Have to initialize map UI Coordinates, because inventory panel layout location depends on them.
	initMapViewAndBorderCoordinates();
	if((UsingNewInventorySystem() == true) && IsNIVModeValid(true))
	{
		InitNewInventorySystem();
		InitializeSMPanelCoordsNew();
		InitializeInvPanelCoordsNew();
	}
	else
	{
		gGameOptions.ubInventorySystem = INVENTORY_OLD;
		InitOldInventorySystem();
		InitializeSMPanelCoordsOld();
		InitializeInvPanelCoordsOld();
	}

	// WANNE - MP: We also have to reinitialize the merc profiles because
	// they depend on the inventory!
	LoadMercProfiles();

	InitializeFaceGearGraphics();
	
	fDrawCharacterList = true; // set the character list to be redrawn
}

void recieveTEAMCHANGE( SdlNetMessage *rpcParameters )
{
	RPC_REQUIRE_BYTES(rpcParameters, teamchange_struct);	// short-frame guard (H9/H13)
	teamchange_struct* cl_lan = (teamchange_struct*)rpcParameters->data;
	// H9: client_num indexes client_teams[4] as [client_num-1] -- bound it.
	if ( cl_lan->client_num < 1 || cl_lan->client_num > 4 )
		return;

	if (!can_teamchange())
	{
		// error
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"An error occured in recieveTEAMCHANGE that should not occur");
	}
	else
	{
		// redraw the character list on the map screen
		fTeamPanelDirty = true; 
		fDrawCharacterList = true;
		client_teams[cl_lan->client_num-1] = cl_lan->newteam;
		if (cl_lan->client_num == CLIENT_NUM)
		{
			TEAM = cl_lan->newteam;
		}
	}
}

void recieveEDGECHANGE( SdlNetMessage *rpcParameters )
{
	RPC_REQUIRE_BYTES(rpcParameters, edgechange_struct);	// short-frame guard (H9/H13)
	edgechange_struct* cl_lan = (edgechange_struct*)rpcParameters->data;
	// H9: client_num indexes client_edges[5] as [client_num-1] -- bound it.
	if ( cl_lan->client_num < 1 || cl_lan->client_num > 5 )
		return;

	if (!can_edgechange())
	{
		// error
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"An error occured in recieveEDGECHANGE that should not occur");
	}
	else
	{
		// redraw the character list on the map screen
		fTeamPanelDirty = true;
		fDrawCharacterList = true;
		client_edges[cl_lan->client_num-1] = cl_lan->newedge;
		if (cl_lan->client_num == CLIENT_NUM)
		{
			// store the setting locally
			cStartingSectorEdge = cl_lan->newedge;
		}
	}
}

void recieveMAPCHANGE( SdlNetMessage *rpcParameters )
{
	mapchange_struct* cl_lan = (mapchange_struct*)rpcParameters->data;

	if (!is_client || allowlaptop)
	{
		// error
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"An error occured in recieveMAPCHANGE that should not occur");
	}
	else
	{
		// copy new map settings locally
		gsMercArriveSectorX = gGameExternalOptions.ubDefaultArrivalSectorX = cl_lan->gsMercArriveSectorX;
		gsMercArriveSectorY = gGameExternalOptions.ubDefaultArrivalSectorY = cl_lan->gsMercArriveSectorY;


		ChangeSelectedMapSector( gsMercArriveSectorX, gsMercArriveSectorY, 0 );

		// WANNE - BMP:
		InitializeWorldSize( gsMercArriveSectorX, gsMercArriveSectorY, 0 );

		gGameExternalOptions.iGameStartingTime= NUM_SEC_IN_DAY + int(cl_lan->startingTime*3600);

		CHAR16 str[128];
		GetSectorIDString( gsMercArriveSectorX, gsMercArriveSectorY, 0, str, TRUE );

		// notify clients of map change in console
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[46],str);
	}
}

// 20091002 - OJW - Explosives
void send_grenade (OBJECTTYPE *pGameObj, float dLifeLength, float xPos, float yPos, float zPos, float xForce, float yForce, float zForce, UINT32 sTargetGridNo, SoldierID ubOwner, UINT8 ubActionCode, UINT32 uiActionData, INT32 iRealObjectID, bool bIsThrownGrenade)
{
	if (ubActionCode > THROW_TARGET_MERC_CATCH)
		return;
	if (ubActionCode == THROW_TARGET_MERC_CATCH)
	{
		if (uiActionData >= TOTAL_SOLDIERS)
			return;
		uiActionData = MPEncodeSoldierID(
			SoldierID{static_cast<std::uint16_t>(uiActionData)}).i;
	}
	// Ownership is checked against the process-local roster.  Encoding first turns
	// our 0..19 slots into 120+ wire IDs, so normal player throws would never send.
	TacticalActor* pSoldier = ResolveMerc(ubOwner.i);
	if (pSoldier != NULL)
	{
		if (IsLocallyControlledMultiplayerActor(pSoldier))
		{
			physics_object gren;
			gren.dForceX = xForce;
			gren.dForceY = yForce;
			gren.dForceZ = zForce;
			gren.dX = xPos;
			gren.dY = yPos;
			gren.dZ = zPos;
			gren.dLifeSpan = dLifeLength;
			gren.ubActionCode = ubActionCode;
			gren.uiActionData = uiActionData;
			gren.ubID = MPEncodeSoldierID(ubOwner);
			gren.usItem = pGameObj->usItem;
			gren.sTargetGridNo = sTargetGridNo;
			gren.RealObjectID = iRealObjectID;
			gren.IsThrownGrenade = bIsThrownGrenade;
			gren.uiPreRandomIndex = guiPreRandomIndex;

			// M12 - transmit the real thrown-object state so the receiver no longer
			// rebuilds it as CreateItem(usItem,99,...) (default status, default
			// magazine). This is the structural root of the "fires the wrong round
			// count"/phantom-item reports. objectStatus is the top-level union value
			// (status %); ubGunShotsLeft lives in the gun sub-struct (a different
			// offset) and matters for loaded shells thrown from a launcher.
			if ( (*pGameObj)[0] != NULL )
			{
				gren.sItemStatus = (*pGameObj)[0]->data.objectStatus;
				gren.usShotsLeft = (*pGameObj)[0]->data.gun.ubGunShotsLeft;
			}
			else
			{
				gren.sItemStatus = 99;
				gren.usShotsLeft = 0;
			}
			gren.ubNumberOfObjects = pGameObj->ubNumberOfObjects;

			// L1 - stamp a monotonic sequence so the receiver can reject
			// dropped/duplicated/reordered events that would drift guiPreRandomIndex.
			gren.uiGrenadeEventSeq = ++guiGrenadeEventSeqOut;

#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - send_grenade ( usItem : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i )\n",gren.usItem, gren.sTargetGridNo , gren.ubID.i , guiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			client->SendMessage("sendGRENADE", (const char*)&gren, sizeof(physics_object), AnyConnection, true);
		}
	}
}

void recieveGRENADE (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, physics_object);	// short-frame guard (M8/H13)
	physics_object* gren = (physics_object*)rpcParameters->data;
	const UINT8 isThrown = *(reinterpret_cast<const UINT8*>(
		rpcParameters->data) + offsetof(physics_object, IsThrownGrenade));
	if ( isThrown > 1 || !IsValidLegacyItem(gren->usItem) ||
		gren->sTargetGridNo >= static_cast<UINT32>(WORLD_MAX) ||
		gren->ubActionCode > THROW_TARGET_MERC_CATCH ||
		(gren->ubActionCode == THROW_TARGET_MERC_CATCH &&
			gren->uiActionData >= TOTAL_SOLDIERS) ||
		!std::isfinite(gren->dLifeSpan) ||
		!IsFiniteLegacyWorldPosition(gren->dX, gren->dY, gren->dZ) ||
		!IsFiniteLegacyPhysicsForce(gren->dForceX) ||
		!IsFiniteLegacyPhysicsForce(gren->dForceY) ||
		!IsFiniteLegacyPhysicsForce(gren->dForceZ) )
	{
		return;
	}

	gren->ubID = MPDecodeSoldierID(gren->ubID);
	if (gren->ubActionCode == THROW_TARGET_MERC_CATCH)
	{
		const SoldierID catchTarget = MPDecodeSoldierID(
			SoldierID{static_cast<std::uint16_t>(gren->uiActionData)});
		if (!SafeMercInSector(catchTarget.i))
			return;
		gren->uiActionData = catchTarget.i;
	}

	TacticalActor* pThrower = SafeMercInSector(gren->ubID.i);
	if (pThrower != NULL)
	{
		const INT8 throwerTeam = pThrower->roster().team();
		if ( throwerTeam < 0 || throwerTeam >= MAXTEAMS )
			return;

		// L1 - only adopt the sender's pre-random cursor for an in-order, not-yet-seen
		// event from this canonical team. A dropped event never advances that team's
		// watermark, while another peer's independent counter cannot suppress it.
		UINT32& lastSequence = guiLastGrenadeEventSeqInByTeam[throwerTeam];
		if ( gren->uiGrenadeEventSeq <= lastSequence )
			return;
		lastSequence = gren->uiGrenadeEventSeq;
		guiPreRandomIndex = gren->uiPreRandomIndex;

		// grenade wasnt thrown by one of our guys, so we should do it on the client
		if (!IsLocallyControlledMultiplayerActor(pThrower))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - recieveGRENADE ( usItem : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i )\n",gren->usItem, gren->sTargetGridNo , gren->ubID.i , guiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			// M12 - short-term inventory/ammo replication: rebuild the thrown object
			// with the real status, round count and stack size sent over the wire,
			// instead of the old CreateItem(usItem,99,...) that always reconstructed
			// item defaults (the "fires the wrong round count"/phantom-item root).
			// The full periodic per-soldier inventory-delta sync is a follow-up.
			// A second item transaction cannot safely replace animation state that
			// is still in use. Reject it before mutating inventory or physics state.
			SoldierPendingItemComponent& pendingItem = pThrower->pendingItem();
			if ( pendingItem.hasObject() || pendingItem.hasThrowParameters() )
				return;

			OBJECTTYPE newObject;
			INT16 sItemStatus = gren->sItemStatus;
			// guard against an old/corrupt peer sending a zeroed status
			if ( sItemStatus <= 0 || sItemStatus > 100 )
				sItemStatus = 99;
			UINT8 ubNumObjects = ( gren->ubNumberOfObjects > 0 ) ? gren->ubNumberOfObjects : 1;
			CreateItems( gren->usItem, sItemStatus, ubNumObjects, &newObject );
			// Restore the loaded round count for launcher shells. ubGunShotsLeft lives
			// at a distinct offset in the data union, so it does not disturb the status
			// already written above; CreateItems leaves it at the item default.
			if ( newObject[0] != NULL )
				newObject[0]->data.gun.ubGunShotsLeft = gren->usShotsLeft;
			pendingItem.copyObject(newObject);

			// M12 - broadcast item consumption: mirror the throwing client, which
			// removed the thrown stack from its hand (Weapons.cpp:5064). Without this
			// the remote copy of the thrower keeps a phantom grenade in hand. Only
			// touch the hand slot when it still holds the same item, so a diverged
			// inventory is left untouched rather than corrupted.
			if ( pThrower->inventory()[ HANDPOS ].exists() && pThrower->inventory()[ HANDPOS ].usItem == gren->usItem )
			{
				pThrower->inventory()[ HANDPOS ].RemoveObjectsFromStack( ubNumObjects );
			}
			// this will create a grenade and launch it
			INT32 i = CreatePhysicalObject( pendingItem.object(), gren->dLifeSpan, gren->dX, gren->dY, gren->dZ, gren->dForceX, gren->dForceY, gren->dForceZ, pThrower->identity().id(), gren->ubActionCode, gren->uiActionData, false);
			// M8: CreatePhysicalObject returns -1 on slot exhaustion -> ObjectSlots[-1]
			// OOB write. Drop the frame (free the temp object) rather than write past the array.
			if ( i < 0 || i >= NUM_OBJECT_SLOTS )
			{
				pendingItem.clearThrowTransaction();
				return;
			}
			// save extra state info so we can check and feed it result later
			ObjectSlots[ i ].mpRealObjectID = gren->RealObjectID;
			ObjectSlots[ i ].mpTeam = pThrower->roster().team();
			ObjectSlots[ i ].mpIsFromRemoteClient = true;
			ObjectSlots[ i ].mpHaveClientResult = false;
			ObjectSlots[ i ].mpWasDud = false;

			// Do grenade animation (todo fix this for mortars)
			if (gren->IsThrownGrenade)
			{
				THROW_PARAMS& throwParameters = pendingItem.beginThrow();
				throwParameters.dForceX = gren->dForceX;
				throwParameters.dForceY = gren->dForceY;
				throwParameters.dForceZ = gren->dForceZ;
				throwParameters.dLifeSpan = gren->dLifeSpan;
				throwParameters.dX = gren->dX;
				throwParameters.dY = gren->dY;
				throwParameters.dZ = gren->dZ;
				throwParameters.ubActionCode = gren->ubActionCode;
				throwParameters.uiActionData = gren->uiActionData;

				pThrower->runtime().pendingAction.grenadeItem = 0;
				HandleSoldierThrowItem( pThrower, gren->sTargetGridNo );
			}
			else
			{
				pendingItem.clearObject();
			}
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg[128];
		sprintf(tmpMsg,"ERROR! - Invalid Soldier pointer from ubID %i in recieveGRENADE()", gren->ubID.i);
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg);
#endif
	}
}

// we send a grenade result out to the clients as it may have been a fizzer
void send_grenade_result (float xPos, float yPos, float zPos, INT32 sGridNo, SoldierID ubOwnerID, INT32 iRealObjectID, bool bIsDud)
{
	// Resolve before converting the local actor slot to its canonical wire ID.
	TacticalActor* pSoldier = ResolveMerc(ubOwnerID.i);
	if (pSoldier != NULL)
	{
		if (IsLocallyControlledMultiplayerActor(pSoldier))
		{
			grenade_result gres;
			gres.dX = xPos;
			gres.dY = yPos;
			gres.dZ = zPos;
			gres.sGridNo = sGridNo;
			gres.ubOwnerID = MPEncodeSoldierID(ubOwnerID);
			gres.RealObjectID = iRealObjectID;
			gres.bWasDud = bIsDud;
			gres.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf( tmpMPDbgString, "MP - send_grenade_result ( RealObjectID : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i )\n", gres.RealObjectID, gres.sGridNo, gres.ubOwnerID.i, guiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			client->SendMessage("sendGRENADERESULT", (const char*)&gres, sizeof(grenade_result), AnyConnection, true);
		}
	}
}

void recieveGRENADERESULT (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, grenade_result);   // short-frame over-read guard (sibling handlers have it)
	grenade_result* gres = (grenade_result*)rpcParameters->data;
	const UINT8 wasDud = *(reinterpret_cast<const UINT8*>(
		rpcParameters->data) + offsetof(grenade_result, bWasDud));
	if ( wasDud > 1 || !IsValidLegacyGridNo(gres->sGridNo) ||
		gres->RealObjectID < 0 || gres->RealObjectID >= NUM_OBJECT_SLOTS ||
		!IsFiniteLegacyWorldPosition(gres->dX, gres->dY, gres->dZ) )
	{
		return;
	}

	gres->ubOwnerID = MPDecodeSoldierID(gres->ubOwnerID);

	TacticalActor* pThrower = ResolveMerc(gres->ubOwnerID.i);
	if (pThrower != NULL)
	{
		// grenade wasnt thrown by one of our guys, so we should do it on the client
		if (!IsLocallyControlledMultiplayerActor(pThrower))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf( tmpMPDbgString, "MP - recieveGRENADERESULT ( RealObjectID : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i )\n", gres->RealObjectID, gres->sGridNo, gres->ubOwnerID.i, gres->uiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			bool bFound = false;
			INT32 usCnt;
			// loop through and find the local object we assigned for the remote grenade
			for( usCnt=0; usCnt<NUM_OBJECT_SLOTS; usCnt++ )
			{
				if ( ObjectSlots[usCnt].fAllocated &&
					ObjectSlots[usCnt].mpIsFromRemoteClient &&
					ObjectSlots[usCnt].mpTeam == pThrower->roster().team() &&
					ObjectSlots[usCnt].mpRealObjectID == gres->RealObjectID )
				{
					bFound = true;
					break;
				}
			}

			if (bFound)
			{
				// override the local predictions with the ones from the client that threw it
				ObjectSlots[ usCnt ].mpHaveClientResult = true;
				ObjectSlots[ usCnt ].mpWasDud = gres->bWasDud;
				ObjectSlots[ usCnt ].Position.x = gres->dX;
				ObjectSlots[ usCnt ].Position.y = gres->dY;
				ObjectSlots[ usCnt ].Position.z = gres->dZ;
				ObjectSlots[ usCnt ].sGridNo = gres->sGridNo;

				HandleArmedObjectImpact( &ObjectSlots[ usCnt ] );

				guiPreRandomIndex = gres->uiPreRandomIndex; // do this here because it should be in the same sequence as the sending computer which sends the grenade result at the end of HandleArmedObjectImpact()
			}
			else
			{
#ifdef JA2BETAVERSION
				char tmpMsg1[128];
				sprintf(tmpMsg1,"ERROR! - Couldnt find a local PhysicsObject for the RealObjectID %i sent remotely from Team %i in recievePLANTEXPLOSIVE()",gres->RealObjectID, pThrower->bTeam );
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
#endif
			}
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg[128];
		sprintf(tmpMsg,"ERROR! - Invalid Soldier pointer from ubID %i in recieveGRENADERESULT()", gres->ubOwnerID.i);
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg);
#endif
	}
}

static bool IsLegacySharedMapBomb(const WORLDBOMB& bomb)
{
	return bomb.iMPWorldItemIndex == -1 && bomb.ubMPTeamIndex == 0 &&
		!bomb.bIsFromRemotePlayer;
}

static bool ResolveLiveLegacyWorldBomb(
	UINT32 worldBombIndex, INT32& localItemIndex)
{
	if (worldBombIndex >= guiNumWorldBombs ||
		!gWorldBombs[worldBombIndex].fExists)
	{
		return false;
	}
	localItemIndex = gWorldBombs[worldBombIndex].iItemIndex;
	if (localItemIndex < 0 ||
		static_cast<std::size_t>(localItemIndex) >= gWorldItems.size())
	{
		return false;
	}
	const WORLDITEM& item = gWorldItems[localItemIndex];
	return item.fExists && (item.usFlags & WORLD_ITEM_ARMED_BOMB) != 0 &&
		item.object.exists() && item.object[0] != NULL &&
		IsValidLegacyGridNo(item.sGridNo) &&
		IsValidLegacyWorldLevel(item.ubLevel);
}

static bool LegacyWorldBombMatchesWireKey(
	const WORLDBOMB& bomb, UINT8 originTeam, UINT32 worldItemIndex)
{
	if (IsLegacySharedMapBomb(bomb))
	{
		return originTeam == 0 && bomb.iItemIndex >= 0 &&
			static_cast<UINT32>(bomb.iItemIndex) == worldItemIndex;
	}
	if (originTeam == 0) return false;
	if (bomb.bIsFromRemotePlayer)
	{
		return bomb.ubMPTeamIndex == originTeam &&
			bomb.iMPWorldItemIndex >= 0 &&
			static_cast<UINT32>(bomb.iMPWorldItemIndex) == worldItemIndex;
	}
	const UINT8 localOriginTeam = bomb.ubMPTeamIndex == 0
		? netbTeam : bomb.ubMPTeamIndex;
	return localOriginTeam == originTeam && bomb.iItemIndex >= 0 &&
		static_cast<UINT32>(bomb.iItemIndex) == worldItemIndex;
}

void send_plant_explosive (SoldierID ubID,UINT16 usItem,UINT8 ubItemStatus,UINT16 usFlags, UINT32 sGridNo,UINT8 ubLevel, UINT32 uiWorldItemIndex)
{
	if (uiWorldItemIndex >= gWorldItems.size() ||
		uiWorldItemIndex >= LegacySharedExplosiveWorldIndexLimit ||
		!gWorldItems[uiWorldItemIndex].fExists ||
		!gWorldItems[uiWorldItemIndex].object.exists() ||
		gWorldItems[uiWorldItemIndex].object[0] == NULL)
	{
		return;
	}
	explosive_obj exp;

	exp.sGridNo = sGridNo;
	exp.ubID = MPEncodeSoldierID(ubID);
	exp.usItem = usItem;
	exp.ubItemStatus = ubItemStatus;
	exp.usFlags = usFlags;
	exp.uiWorldIndex = uiWorldItemIndex;
	exp.ubLevel = ubLevel;
	exp.bDetonatorType = gWorldItems[ uiWorldItemIndex ].object[0]->data.misc.bDetonatorType;
	if (exp.bDetonatorType == BOMB_REMOTE)
		exp.bDelayFreq = gWorldItems[ uiWorldItemIndex ].object[0]->data.misc.bFrequency;
	else
		exp.bDelayFreq = gWorldItems[ uiWorldItemIndex ].object[0]->data.misc.bDelay;

#ifdef JA2BETAVERSION
	CHAR tmpMPDbgString[512];
	sprintf(tmpMPDbgString,"MP - send_plant_explosive ( usItem : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i , uiWorldItemIndex : %i )\n",exp.usItem, exp.sGridNo , exp.ubID.i , guiPreRandomIndex , uiWorldItemIndex );
	MPDebugMsg(tmpMPDbgString);
#endif

	client->SendMessage("sendPLANTEXPLOSIVE", (const char*)&exp, sizeof(explosive_obj), AnyConnection, true);
}

void recievePLANTEXPLOSIVE (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, explosive_obj);
	explosive_obj* exp = (explosive_obj*)rpcParameters->data;
	if ( !IsValidLegacyItem(exp->usItem) ||
		exp->sGridNo >= static_cast<UINT32>(WORLD_MAX) ||
		exp->uiWorldIndex >= LegacySharedExplosiveWorldIndexLimit ||
		!IsValidLegacyWorldLevel(exp->ubLevel) ||
		exp->bDetonatorType < BOMB_TIMED ||
		exp->bDetonatorType > BOMB_SWITCH )
	{
		return;
	}

	exp->ubID = MPDecodeSoldierID( exp->ubID );

	TacticalActor* pSoldier = SafeMercInSector(exp->ubID.i);
	if (pSoldier != NULL)
	{
		// explosive wasnt planted on our client, so we should do it on the client
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf( tmpMPDbgString, "MP - recievePLANTEXPLOSIVE ( usItem : %i , sGridNo : %i , ubSoldierID : %i , uiPreRandomIndex : %i )\n", exp->usItem, exp->sGridNo, exp->ubID.i, guiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
#endif

			// this is a bit of a hack until we do the inventory sync
			OBJECTTYPE newObj;
			if ( !CreateItem(exp->usItem, exp->ubItemStatus, &newObj) )
				return;
			INT32 iNewItemIndex;
			OBJECTTYPE* pObj = AddItemToPoolAndGetIndex( exp->sGridNo,
				&newObj, VISIBLE, exp->ubLevel, exp->usFlags, 0,
				exp->ubID, &iNewItemIndex );
			if ( pObj == NULL || (*pObj)[0] == NULL || iNewItemIndex < 0 ||
				static_cast<std::size_t>(iNewItemIndex) >= gWorldItems.size() )
			{
				return;
			}
			// need to save Item Type metadata agaist the world item
			(*pObj)[0]->data.misc.ubBombOwner = exp->ubID + 2; // this is a hack the designers put into the game, storing the side as well (which isnt relevant in MP, but still have to do it)
			(*pObj)[0]->data.misc.usBombItem = exp->usItem;
			(*pObj)[0]->data.misc.bDetonatorType = exp->bDetonatorType;
			if (exp->bDetonatorType == BOMB_REMOTE)
				(*pObj)[0]->data.misc.bFrequency = exp->bDelayFreq;
			else
				(*pObj)[0]->data.misc.bDelay = exp->bDelayFreq;

			(*pObj)[0]->data.ubDirection = DIRECTION_IRRELEVANT;
			(*pObj)[0]->data.ubWireNetworkFlag = (TRIPWIRE_NETWORK_OWNER_ENEMY|TRIPWIRE_NETWORK_NET_1|TRIPWIRE_NETWORK_LVL_1);
			(*pObj)[0]->data.bDefuseFrequency = 0;
			
			// save old clients WorldID if we can
			// loop through world bombs and find the one linked to the item we just created
			UINT32 uiCount;
			bool bFound = false;
			for(uiCount=0; uiCount < guiNumWorldBombs; uiCount++)
			{
				if ( gWorldBombs[ uiCount ].fExists == TRUE && gWorldBombs[ uiCount ].iItemIndex == iNewItemIndex)
				{
					bFound = true;
					gWorldBombs[uiCount].iMPWorldItemIndex = exp->uiWorldIndex;
					gWorldBombs[uiCount].ubMPTeamIndex = pSoldier->roster().team();
					gWorldBombs[uiCount].bIsFromRemotePlayer = true;
					break;
				}
			}

			if (!bFound)
			{
				// Do not leave an unlinked replicated PLANT behind with the
				// pre-placed-map sentinel. That would let a later origin-zero claim
				// reinterpret a player-authored bomb as shared map state.
				RemoveItemFromPool(
					exp->sGridNo, iNewItemIndex, exp->ubLevel);
#ifdef JA2BETAVERSION
				// this is a local failure really and will probably NEVER happen
				char tmpMsg1[128];
				sprintf(tmpMsg1,"ERROR! - Couldnt link our local WorldBomb to the ID sent remotely from Team %i in recievePLANTEXPLOSIVE()", pSoldier->roster().team() );
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
#endif
			}
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg[128];
		sprintf(tmpMsg,"ERROR! - Invalid Soldier pointer from ubID %i in recievePLANTEXPLOSIVE()",exp->ubID.i);
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg);
#endif
	}
}

void send_detonate_explosive (UINT32 uiWorldIndex, SoldierID ubID)
{
	// Resolve the local actor before translating its ID. Team-0 mercs live at
	// local slots 0..19; resolving the encoded 120+ wire slot drops every normal
	// player detonation before it can be sent.
	TacticalActor* pSoldier = ResolveMerc(ubID.i);
	// Timed, switch, and chain detonations can have no triggering actor. Attribute
	// those packets to the bomb's real owner so legacy receivers (which require an
	// actor to identify the originating team) can still materialize the event.
	if (!pSoldier && ubID == NOBODY &&
		uiWorldIndex < gWorldItems.size() &&
		gWorldItems[uiWorldIndex].fExists)
	{
		SoldierID owner = gWorldItems[uiWorldIndex].soldierID;
		if (owner == NOBODY && gWorldItems[uiWorldIndex].object.exists() &&
			gWorldItems[uiWorldIndex].object[0] != NULL)
		{
			const int encodedOwner = static_cast<int>(
				gWorldItems[uiWorldIndex].object[0]->data.misc.ubBombOwner) - 2;
			if (encodedOwner >= 0 && encodedOwner < TOTAL_SOLDIERS)
				owner = SoldierID{static_cast<UINT16>(encodedOwner)};
		}
		pSoldier = ResolveMerc(owner.i);
		if (pSoldier) ubID = owner;
	}
	if (pSoldier != NULL)
	{
		// explosive detonated on this client, notify the other clients
		if (IsLocallyControlledMultiplayerActor(pSoldier))
		{
			// find the appropriate world bomb for the world item
			INT32 uiBombIndex = -1;
			UINT32 uiCount;
			for(uiCount=0; uiCount < guiNumWorldBombs; uiCount++)
			{
				if (gWorldBombs[uiCount].fExists &&
					gWorldBombs[uiCount].iItemIndex == uiWorldIndex)
				{
					uiBombIndex = uiCount;
					break;
				}
			}

			if (uiBombIndex > -1)
			{
				detonate_struct det;
				det.ubID = MPEncodeSoldierID(ubID);
				const bool sharedMapBomb =
					IsLegacySharedMapBomb(gWorldBombs[uiBombIndex]);
				if (sharedMapBomb &&
					uiWorldIndex >= LegacySharedExplosiveWorldIndexLimit)
				{
					return;
				}
				const UINT8 storedOriginTeam =
					gWorldBombs[uiBombIndex].ubMPTeamIndex;
				// The server ledger is namespaced by the planter, not by whoever
				// happened to trigger the bomb.  The embedded host controls player
				// team 0 and AI teams 1..5, so those can be different local actors.
				det.ubMPTeamIndex = sharedMapBomb ? 0 :
					(storedOriginTeam == 0 ? netbTeam : storedOriginTeam);

				if (sharedMapBomb)
				{
					// Map-authored bombs have no PLANT packet or creator-local
					// namespace. Their map item index is shared by all peers.
					det.uiWorldItemIndex = uiWorldIndex;
				}
				else if ( gWorldBombs[ uiBombIndex ].bIsFromRemotePlayer )
				{
					// it is possible for players from other teams to set off a bomb that does not belong to them if they fail disarming it
					// but we must send the ID for the world item of the bomb that all the other clients recognise
					det.uiWorldItemIndex = gWorldBombs[ uiBombIndex ].iMPWorldItemIndex;
				}
				else
				{
					// it is a bomb that originated on our client
					det.uiWorldItemIndex = uiWorldIndex;
				}
				det.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
				CHAR tmpMPDbgString[512];
				snprintf(tmpMPDbgString, sizeof(tmpMPDbgString), "MP - send_detonate_explosive ( MPTeam : %i , uiWorldIndex : %i , uiPreRandomIndex : %i )\n",det.ubMPTeamIndex, det.uiWorldItemIndex , det.uiPreRandomIndex );
				MPDebugMsg(tmpMPDbgString);
				gfMPDebugOutputRandoms = true;
#endif

				const bool queued = client->SendMessage(
					"sendDETONATEEXPLOSIVE", (const char*)&det,
					sizeof(detonate_struct), AnyConnection, true);
				if (queued && is_server && sharedMapBomb)
				{
					(void)RegisterLegacyEmbeddedHostSharedBombDetonation(
						uiWorldIndex, det.ubID);
				}
			}
			else
			{
				char tmpMsg1[128];
				snprintf(tmpMsg1, sizeof(tmpMsg1), "ERROR! - Cant find a local WorldBomb for WorldIndex (locally) %i in send_detonate_explosive()",uiWorldIndex);
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
			}
		}
	}
}

void recieveDETONATEEXPLOSIVE (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, detonate_struct);
	detonate_struct* det = (detonate_struct*)rpcParameters->data;
	if ( det->ubMPTeamIndex >= MAXTEAMS ||
		(det->ubMPTeamIndex == 0 &&
		 det->uiWorldItemIndex >= LegacySharedExplosiveWorldIndexLimit) )
		return;

	det->ubID = MPDecodeSoldierID(det->ubID);

	// A timed, switch, or chain detonation may arrive after its attributed
	// planter has died, fallen unconscious, or left the sector. The authenticated
	// server ledger already proved the bomb key; retain the actor only for stable
	// origin-team/echo classification instead of requiring live tactical action.
	TacticalActor* pSoldier = ResolveMerc(det->ubID.i);
	if (pSoldier != NULL)
	{
		// if explosive detonation didnt originate from this client then its need to be performed here
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - recieveDETONATEEXPLOSIVE ( MPTeam : %i , uiWorldIndex : %i , uiPreRandomIndex : %i , ubID : %i )\n",det->ubMPTeamIndex, det->uiWorldItemIndex , det->uiPreRandomIndex , det->ubID.i );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			UINT32 uiCount;
			bool bFound = false;
			for(uiCount=0; uiCount < guiNumWorldBombs; uiCount++)
			{
				if (gWorldBombs[uiCount].fExists == TRUE &&
					LegacyWorldBombMatchesWireKey(gWorldBombs[uiCount],
						det->ubMPTeamIndex, det->uiWorldItemIndex))
				{
					INT32 localItemIndex = -1;
					if (!ResolveLiveLegacyWorldBomb(uiCount, localItemIndex))
					{
						return;
					}
					bFound = true;
					// Synchronize only after an authenticated relay resolves to a
					// live bomb. A forged/missing key must not perturb local RNG.
					guiPreRandomIndex = det->uiPreRandomIndex;
					AddBombToQueue(uiCount, guiBaseJA2Clock, TRUE); // blow up now :)
					break;
				}
			}

			if (!bFound)
			{
#ifdef JA2BETAVERSION
				char tmpMsg1[128];
				sprintf(tmpMsg1,"ERROR! - Cant find a local WorldBomb for remote WorldIndex %i from Team %i in recieveDETONATEEXPLOSIVE()",det->uiWorldItemIndex,det->ubMPTeamIndex );
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
#endif
			}
		}
	}
}

void send_disarm_explosive(UINT32 sGridNo, UINT32 uiWorldItem, SoldierID ubID)
{
	// Keep the local ID for lookup; encode only the packet field after the actor
	// has been resolved (see send_detonate_explosive above).
	TacticalActor* pSoldier = ResolveMerc(ubID.i);
	if (pSoldier != NULL)
	{
		// explosive disarmed on this client, notify the other clients
		if (IsLocallyControlledMultiplayerActor(pSoldier))
		{
			// find the appropriate world bomb for the world item
			INT32 uiBombIndex = -1;
			UINT32 uiCount;
			for(uiCount=0; uiCount < guiNumWorldBombs; uiCount++)
			{
				if (gWorldBombs[uiCount].fExists &&
					gWorldBombs[uiCount].iItemIndex == uiWorldItem)
				{
					uiBombIndex = uiCount;
					break;
				}
			}

			if (uiBombIndex > -1)
			{
				disarm_struct disarm;
				disarm.ubID = MPEncodeSoldierID(ubID);
				const bool sharedMapBomb =
					IsLegacySharedMapBomb(gWorldBombs[uiBombIndex]);
				if (sharedMapBomb &&
					uiWorldItem >= LegacySharedExplosiveWorldIndexLimit)
				{
					return;
				}
				const UINT8 storedOriginTeam =
					gWorldBombs[uiBombIndex].ubMPTeamIndex;
				// Disarming authority belongs to the acting actor, while the bomb
				// namespace remains the original planter's namespace.
				disarm.ubMPTeamIndex = sharedMapBomb ? 0 :
					(storedOriginTeam == 0 ? netbTeam : storedOriginTeam);
				if (sharedMapBomb)
				{
					disarm.uiWorldItemIndex = uiWorldItem;
				}
				else if ( gWorldBombs[ uiBombIndex ].bIsFromRemotePlayer )
				{
					// it is possible for players from other teams to defuse a bomb in the world
					// but we must send the ID for the world item of the bomb that all the other clients recognise
					disarm.uiWorldItemIndex = gWorldBombs[ uiBombIndex ].iMPWorldItemIndex;
				}
				else
				{
					disarm.uiWorldItemIndex = uiWorldItem;
				}
				disarm.sGridNo = sGridNo;
				disarm.uiPreRandomIndex = guiPreRandomIndex;

	#ifdef JA2BETAVERSION
				CHAR tmpMPDbgString[512];
				snprintf(tmpMPDbgString, sizeof(tmpMPDbgString), "MP - send_disarm_explosive ( MPTeam : %i , uiWorldIndex : %i , uiPreRandomIndex : %i , sGridNo : %i )\n", disarm.ubMPTeamIndex, disarm.uiWorldItemIndex , disarm.uiPreRandomIndex, disarm.sGridNo);
				MPDebugMsg(tmpMPDbgString);
				gfMPDebugOutputRandoms = true;
	#endif

				const bool queued = client->SendMessage(
					"sendDISARMEXPLOSIVE", (const char*)&disarm,
					sizeof(disarm_struct), AnyConnection, true);
				if (queued && is_server && sharedMapBomb)
				{
					(void)RegisterLegacyEmbeddedHostSharedBombDisarm(
						sGridNo, uiWorldItem, disarm.ubID);
				}
			}
			else
			{
				char tmpMsg1[128];
				snprintf(tmpMsg1, sizeof(tmpMsg1), "ERROR! - Cant find a local WorldBomb for WorldIndex (locally) %i in send_disarm_explosive()",uiWorldItem);
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
			}
		}
	}
}

void recieveDISARMEXPLOSIVE (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, disarm_struct);
	disarm_struct* disarm = (disarm_struct*)rpcParameters->data;
	if ( disarm->ubMPTeamIndex >= MAXTEAMS ||
		disarm->sGridNo >= static_cast<UINT32>(WORLD_MAX) ||
		(disarm->ubMPTeamIndex == 0 &&
		 disarm->uiWorldItemIndex >= LegacySharedExplosiveWorldIndexLimit) )
	{
		return;
	}

	disarm->ubID = MPDecodeSoldierID(disarm->ubID);

	TacticalActor* pSoldier = SafeMercInSector(disarm->ubID.i);
	if (pSoldier != NULL)
	{
		// if explosive disarm didnt originate from this client then its need to be performed here
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - recieveDISARMEXPLOSIVE ( MPTeam : %i , uiWorldItemIndex : %i , uiPreRandomIndex : %i , ubID : %i , sGridNo : %i )\n",disarm->ubMPTeamIndex, disarm->uiWorldItemIndex , disarm->uiPreRandomIndex , disarm->ubID.i, disarm->sGridNo );
			MPDebugMsg(tmpMPDbgString);
			gfMPDebugOutputRandoms = true;
#endif

			UINT32 uiCount;
			bool bFound = false;
			for(uiCount=0; uiCount < guiNumWorldBombs; uiCount++)
			{
				if ( gWorldBombs[ uiCount ].fExists == TRUE &&
					 LegacyWorldBombMatchesWireKey(gWorldBombs[uiCount],
						disarm->ubMPTeamIndex, disarm->uiWorldItemIndex) )
				{
					INT32 localItemIndex = -1;
					if (!ResolveLiveLegacyWorldBomb(uiCount, localItemIndex) ||
						gWorldItems[localItemIndex].sGridNo !=
							static_cast<INT32>(disarm->sGridNo))
					{
						return;
					}
					bFound = true;
					// A missing/wrong-grid claim must not alter deterministic RNG.
					guiPreRandomIndex = disarm->uiPreRandomIndex;
					// print out a screen message if it was our bomb
					if (disarm->ubMPTeamIndex == netbTeam)
					{
						TacticalActor * pBombOwner = ResolveMerc(
							gWorldItems[localItemIndex].soldierID.i);
						if (pBombOwner != NULL)
						{
							ScreenMsg( FONT_LTBLUE , MSG_MPSYSTEM , MPClientMessage[71], pBombOwner->identity().name(), pSoldier->identity().name());
						}
					}

					// removing from the item pool will remove world item and world bomb
					UINT8 ubLevel = gWorldItems[localItemIndex].ubLevel;
					if ( !IsValidLegacyWorldLevel(ubLevel) )
						return;
					RemoveItemFromPool( disarm->sGridNo, localItemIndex, ubLevel );
					break;
				}
			}

			if (!bFound)
			{
#ifdef JA2BETAVERSION
				char tmpMsg1[128];
				sprintf(tmpMsg1,"ERROR! - Cant find a local WorldBomb for remote WorldIndex %i from Team %i in recieveDISARMEXPLOSIVE()",disarm->uiWorldItemIndex,disarm->ubMPTeamIndex );
				//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
				MPDebugMsg(tmpMsg1);
#endif
			}
		}
	}
}

void send_spreadeffect ( INT32 sGridNo, UINT8 ubRadius, UINT16 usItem, SoldierID ubOwner, BOOLEAN fSubsequent, INT8 bLevel, INT32 iSmokeEffectID )
{
	spreadeffect_struct sef;

	sef.sGridNo = sGridNo;
	sef.ubRadius = ubRadius;
	sef.usItem = usItem;
	sef.ubOwner = MPEncodeSoldierID(ubOwner);
	sef.fSubsequent = fSubsequent;
	sef.bLevel = bLevel;
	sef.iSmokeEffectID = iSmokeEffectID;
	sef.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
	CHAR tmpMPDbgString[512];
	sprintf(tmpMPDbgString,"MP - send_spreadeffect ( sGridNo : %i , ubRadius : %i , usItem : %i , ubOwner : %i , fSubsequent : %i , bLevel : %i , iSmokeEffectID : %i , uiPreRandomIndex : %i )\n",sef.sGridNo, sef.ubRadius ,sef.usItem, sef.ubOwner.i, sef.fSubsequent, sef.bLevel, sef.iSmokeEffectID, sef.uiPreRandomIndex );
	MPDebugMsg(tmpMPDbgString);
#endif

	client->SendMessage("sendSPREADEFFECT", (const char*)&sef, sizeof(spreadeffect_struct), AnyConnection, true);
}

void recieveSPREADEFFECT (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, spreadeffect_struct);
	spreadeffect_struct* sef = (spreadeffect_struct*)rpcParameters->data;
	if ( !IsValidLegacyGridNo(sef->sGridNo) ||
		!IsValidLegacyWorldLevel(sef->bLevel) ||
		!IsValidLegacyExplosiveItem(sef->usItem) ||
		sef->fSubsequent > REDO_SPREAD_EFFECT ||
		sef->iSmokeEffectID < -1 ||
		sef->iSmokeEffectID >= NUM_SMOKE_EFFECT_SLOTS ||
		sef->ubRadius > Explosive[Item[sef->usItem].ubClassIndex].ubRadius )
	{
		return;
	}

	const bool addsSmoke =
		sef->fSubsequent != ERASE_SPREAD_EFFECT &&
		sef->fSubsequent != REDO_SPREAD_EFFECT;
	if ( addsSmoke && sef->iSmokeEffectID < 0 &&
		IsLegacySmokeExplosiveType(
			Explosive[Item[sef->usItem].ubClassIndex].ubType) )
	{
		// AddSmokeEffectToTile indexes gSmokeEffectData with this value.
		return;
	}

	sef->ubOwner = MPDecodeSoldierID(sef->ubOwner);

	TacticalActor* pSoldier = ResolveMerc(sef->ubOwner.i);
	if (pSoldier != NULL)
	{

		// spread effect didnt originate from us
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - recieveSPREADEFFECT ( sGridNo : %i , ubRadius : %i , usItem : %i , ubOwner : %i , fSubsequent : %i , bLevel : %i , iSmokeEffectID : %i , uiPreRandomIndex : %i )\n",sef->sGridNo, sef->ubRadius ,sef->usItem, sef->ubOwner.i, sef->fSubsequent, sef->bLevel, sef->iSmokeEffectID, sef->uiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
#endif

			guiPreRandomIndex = sef->uiPreRandomIndex; // syncronise random number generator

			// translate SmokeEffectID
			if (sef->iSmokeEffectID >= 0)
			{
				UINT32 uiCount;
				bool bFound = false;
				for(uiCount=0; uiCount < guiNumSmokeEffects && uiCount < NUM_SMOKE_EFFECT_SLOTS; uiCount++)
				{
					if ( gSmokeEffectData[ uiCount ].fAllocated == TRUE && gSmokeEffectData[ uiCount ].iMPTeamIndex == pSoldier->roster().team() && gSmokeEffectData[ uiCount ].iMPSmokeEffectID == sef->iSmokeEffectID)
					{
						bFound = true;
						SpreadEffect( sef->sGridNo, sef->ubRadius, sef->usItem, sef->ubOwner, sef->fSubsequent, sef->bLevel, uiCount, TRUE);
						break;
					}
				}

				if (!bFound)
				{
#ifdef JA2BETAVERSION
					char tmpMsg1[128];
					sprintf(tmpMsg1,"ERROR! - Cant find a local SmokeEffectID for remote ID %i from team %i in recieveSPREADEFFECT()",sef->iSmokeEffectID, pSoldier->roster().team());
					//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
					MPDebugMsg(tmpMsg1);
#endif
				}
			}
			else
			{
				SpreadEffect( sef->sGridNo, sef->ubRadius, sef->usItem, sef->ubOwner, sef->fSubsequent, sef->bLevel, sef->iSmokeEffectID, TRUE);
			}
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg2[128];
		sprintf(tmpMsg2,"ERROR! - Invalid Soldier pointer from ubID %i in recieveSPREADEFFECT()",sef->ubOwner.i );
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg2);
#endif
	}
}

void send_newsmokeeffect(INT32 sGridNo, UINT16 usItem, INT8 bLevel, SoldierID ubOwner, INT32 iSmokeEffectID)
{
	// i'm reusing this struct, the parameters are essentially the same
	spreadeffect_struct sef{};

	sef.sGridNo = sGridNo;
	sef.usItem = usItem;
	sef.ubOwner = MPEncodeSoldierID(ubOwner);
	sef.bLevel = bLevel;
	sef.iSmokeEffectID = iSmokeEffectID;
	sef.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
	CHAR tmpMPDbgString[512];
	sprintf(tmpMPDbgString,"MP - send_newsmokeeffect ( sGridNo : %i , usItem : %i , ubOwner : %i , bLevel : %i , iSmokeEffectID : %i , uiPreRandomIndex : %i )\n",sef.sGridNo, sef.usItem, sef.ubOwner.i, sef.bLevel, sef.iSmokeEffectID, sef.uiPreRandomIndex );
	MPDebugMsg(tmpMPDbgString);
#endif

	client->SendMessage("sendNEWSMOKEEFFECT", (const char*)&sef, sizeof(spreadeffect_struct), AnyConnection, true);
}

void recieveNEWSMOKEEFFECT (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, spreadeffect_struct);
	spreadeffect_struct* sef = (spreadeffect_struct*)rpcParameters->data;
	if ( !IsValidLegacyGridNo(sef->sGridNo) ||
		!IsValidLegacyWorldLevel(sef->bLevel) ||
		!IsValidLegacyExplosiveItem(sef->usItem) ||
		sef->iSmokeEffectID < 0 ||
		sef->iSmokeEffectID >= NUM_SMOKE_EFFECT_SLOTS ||
		!IsLegacySmokeExplosiveType(
			Explosive[Item[sef->usItem].ubClassIndex].ubType) )
	{
		return;
	}

	// translate any of our soldier ids back to the correct local copy
	sef->ubOwner = MPDecodeSoldierID(sef->ubOwner);

	TacticalActor* pSoldier = ResolveMerc(sef->ubOwner.i);
	if (pSoldier != NULL)
	{
		// new smoke effect didnt originate from us
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString,"MP - recieveNEWSMOKEEFFECT ( sGridNo : %i , usItem : %i , ubOwner : %i , bLevel : %i , iSmokeEffectID : %i , uiPreRandomIndex : %i )\n",sef->sGridNo, sef->usItem, sef->ubOwner.i, sef->bLevel, sef->iSmokeEffectID, sef->uiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
#endif

			guiPreRandomIndex = sef->uiPreRandomIndex;

			// start new smoke effect
			INT32 iNewSmokeIndex = NewSmokeEffect( sef->sGridNo, sef->usItem, sef->bLevel, sef->ubOwner, TRUE );
			if ( iNewSmokeIndex < 0 ||
				iNewSmokeIndex >= NUM_SMOKE_EFFECT_SLOTS )
			{
				return;
			}

			// attach remote id to local smoke effect
			gSmokeEffectData[iNewSmokeIndex].iMPTeamIndex = pSoldier->roster().team();
			gSmokeEffectData[iNewSmokeIndex].iMPSmokeEffectID = sef->iSmokeEffectID;
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg[128];
		sprintf(tmpMsg,"ERROR! - Invalid Soldier pointer from ubID %i in recieveNEWSMOKEEFFECT()",sef->ubOwner.i );
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg);
#endif
	}
}

void send_gasdamage( TacticalActor * pSoldier, UINT16 usExplosiveClassID, INT16 sSubsequent, BOOLEAN fRecompileMovementCosts, INT16 sWoundAmt, INT16 sBreathAmt, SoldierID ubOwner )
{
	explosiondamage_struct exp{};
	exp.ubDamageFunc = 1;
	exp.ubSoldierID = MPEncodeSoldierID(pSoldier->identity().id());
	exp.usExplosiveClassID = usExplosiveClassID;
	exp.sSubsequent = sSubsequent;
	exp.fRecompileMovementCosts = fRecompileMovementCosts;
	exp.sWoundAmt = sWoundAmt;
	exp.sBreathAmt = sBreathAmt;
	exp.ubAttackerID = MPEncodeSoldierID(ubOwner);
	exp.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
	CHAR tmpMPDbgString[512];
	sprintf(tmpMPDbgString, "MP - send_gasdamage ( ubSoldierID : %i , usExplosiveClassID : %i , sSubsequent : %i , recompileMoveCosts : %i , sWoundAmt : %i , sBreathAmt : %i , ubOwner : %i )\n", exp.ubSoldierID.i, usExplosiveClassID , sSubsequent , fRecompileMovementCosts , sWoundAmt , sBreathAmt , exp.ubAttackerID.i );
	MPDebugMsg(tmpMPDbgString);
#endif

	client->SendMessage("sendEXPLOSIONDAMAGE", (const char*)&exp, sizeof(explosiondamage_struct), AnyConnection, true);
}

void send_explosivedamage( SoldierID ubPerson, SoldierID ubOwner, INT32 sBombGridNo, INT16 sWoundAmt, INT16 sBreathAmt, UINT32 uiDist, UINT16 usItem, INT16 sSubsequent )
{
	explosiondamage_struct exp{};
	exp.ubDamageFunc = 2;
	exp.ubSoldierID = MPEncodeSoldierID(ubPerson);
	exp.usItem = usItem;
	exp.uiDist = uiDist;
	exp.sSubsequent = sSubsequent;
	exp.sBombGridNo = sBombGridNo;
	exp.sWoundAmt = sWoundAmt;
	exp.sBreathAmt = sBreathAmt;
	exp.ubAttackerID = MPEncodeSoldierID(ubOwner);
	exp.uiPreRandomIndex = guiPreRandomIndex;

#ifdef JA2BETAVERSION
	CHAR tmpMPDbgString[512];
	sprintf(tmpMPDbgString, "MP - send_explosivedamage ( ubPerson : %i , ubOwner : %i , sBombGridNo : %i , sWoundAmt : %i , sBreathAmt : %i , uiDist : %i , usItem : %i , sSubs : %i )\n", ubPerson.i, ubOwner.i, sBombGridNo , sWoundAmt , sBreathAmt , uiDist , usItem , sSubsequent );
	MPDebugMsg(tmpMPDbgString);
#endif

	client->SendMessage("sendEXPLOSIONDAMAGE", (const char*)&exp, sizeof(explosiondamage_struct), AnyConnection, true);
}

void recieveEXPLOSIONDAMAGE (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, explosiondamage_struct);	// short-frame guard (H5/H13)
	explosiondamage_struct* exp = (explosiondamage_struct*)rpcParameters->data;

	if ( exp->ubDamageFunc != 1 && exp->ubDamageFunc != 2 )
		return;
	if ( exp->sSubsequent < 0 ||
		exp->sSubsequent > REDO_SPREAD_EFFECT ||
		exp->sWoundAmt < 0 || exp->sBreathAmt < 0 )
	{
		return;
	}
	// Gas packets carry the already-resolved Explosive[] class; blast packets
	// carry the item. Validate only the discriminator-specific index.
	if ( exp->ubDamageFunc == 1 && exp->usExplosiveClassID > MAXITEMS )
		return;
	if ( exp->ubDamageFunc == 2 &&
		( !IsValidLegacyExplosiveItem(exp->usItem) ||
			!IsValidLegacyGridNo(exp->sBombGridNo) ||
			exp->uiDist >
				Explosive[Item[exp->usItem].ubClassIndex].ubRadius ) )
	{
		return;
	}

	exp->ubSoldierID = MPDecodeSoldierID(exp->ubSoldierID);
	exp->ubAttackerID = MPDecodeSoldierID(exp->ubAttackerID);


	TacticalActor* pSoldier = SafeMercInSector(exp->ubSoldierID.i);
	if (pSoldier != NULL)
	{
		// damage isnt for our merc (or we wouldve handled it locally) or it is for an AI but we are NOT the server
		if (!IsLocallyControlledMultiplayerActor(pSoldier))
		{
#ifdef JA2BETAVERSION
			CHAR tmpMPDbgString[512];
			sprintf(tmpMPDbgString, "MP - recieveEXPLOSIONDAMAGE ( ubDamageFunc : %i , ubSoldierID : %i , ubAttackerID : %i , usItem : %i , usExplosiveClassID : %i , sWoundAmt : %i , sBreathAmt : %i , uiDist : %i , sSubs : %i , sBombGridNo : %i , uiPreRandomIndex : %i )\n", exp->ubDamageFunc , exp->ubSoldierID.i, exp->ubAttackerID.i, exp->usItem , exp->usExplosiveClassID , exp->sWoundAmt , exp->sBreathAmt , exp->uiDist , exp->sSubsequent , exp->sBombGridNo , exp->uiPreRandomIndex );
			MPDebugMsg(tmpMPDbgString);
#endif

			guiPreRandomIndex = exp->uiPreRandomIndex;

			if (exp->ubDamageFunc == 1)
			{
				//EXPLOSIVETYPE* pExplosive = &(Explosive[ exp->usExplosiveClassID ] );
				//DishOutGasDamage(pSoldier, pExplosive, exp->sSubsequent , exp->fRecompileMovementCosts , exp->sWoundAmt , exp->sBreathAmt , exp->ubAttackerID , TRUE );

				// can use DishOutGasDamage() as it is dependant on the local state of the gas cloud which is not always in sync
				// but we have the definite results of damage on a merc, so :
				TacticalActorDamageResolution::takeDamage(*pSoldier,  ANIM_STAND, exp->sWoundAmt, exp->sBreathAmt, Explosive[exp->usExplosiveClassID].ubType == EXPLOSV_BURNABLEGAS ? TAKE_DAMAGE_GAS_FIRE : TAKE_DAMAGE_GAS_NOTFIRE, NOBODY, NOWHERE, 0, TRUE );
			}
			else if (exp->ubDamageFunc == 2)
			{
				DamageSoldierFromBlast( exp->ubSoldierID, exp->ubAttackerID, exp->sBombGridNo, exp->sWoundAmt, exp->sBreathAmt, exp->uiDist, exp->usItem, exp->sSubsequent, TRUE);
			}
		}
	}
	else
	{
#ifdef JA2BETAVERSION
		char tmpMsg[128];
		sprintf(tmpMsg, "ERROR! - Invalid Soldier pointer from ubID %i in recieveEXPLOSIONDAMAGE()", exp->ubAttackerID.i );
		//ScreenMsg(FONT_RED,MSG_MPSYSTEM,tmpMsg);
		MPDebugMsg(tmpMsg);
#endif
	}
}


void send_bullet(  BULLET * pBullet,UINT16 usHandItem )
{
	// PORTABLE WIRE FORMAT (H16): copy only the consumed scalars into bullet_wire and
	// serialize field-by-field. No heap pointers / no ABI-variant struct layout cross the
	// wire. The firer id is MP-encoded exactly as before.
	bullet_wire b;
	memset( &b, 0, sizeof(b) );
	b.iBullet                = pBullet->iBullet;
	b.ubFirerID              = pBullet->ubFirerID.i;
	if ( pBullet->ubFirerID < 20 )
		b.ubFirerID = b.ubFirerID + ubID_prefix;
	b.usFlags                = pBullet->usFlags;
	b.usHandItem             = usHandItem;
	b.bStartCubesAboveLevelZ = pBullet->bStartCubesAboveLevelZ;
	b.bEndCubesAboveLevelZ   = pBullet->bEndCubesAboveLevelZ;
	b.fCheckForRoof          = pBullet->fCheckForRoof;
	b.fAimed                 = pBullet->fAimed;
	b.ubItemStatus           = pBullet->ubItemStatus;
	b.sHitBy                 = pBullet->sHitBy;
	b.sTargetGridNo          = pBullet->sTargetGridNo;
	b.iImpact                = pBullet->iImpact;
	b.iRange                 = pBullet->iRange;
	b.iDistanceLimit         = pBullet->iDistanceLimit;
	b.qCurrX                 = pBullet->qCurrX;
	b.qCurrY                 = pBullet->qCurrY;
	b.qCurrZ                 = pBullet->qCurrZ;
	b.qIncrX                 = pBullet->qIncrX;
	b.qIncrY                 = pBullet->qIncrY;
	b.qIncrZ                 = pBullet->qIncrZ;
	b.ddHorizAngle           = pBullet->ddHorizAngle;

	uint8_t wire[BULLET_WIRE_BYTES];
	int wireBytes = SerializeBullet( wire, sizeof(wire), b );
	client->SendMessage("sendBULLET", (const char*)wire, wireBytes, AnyConnection, true);
}

void recieveBULLET(SdlNetMessage *rpcParameters)
{
	// PORTABLE WIRE FORMAT (H16): deserialize the fixed-width bullet payload. Drop short frames.
	bullet_wire b;
	if ( !DeserializeBullet( b, rpcParameters->data, rpcParameters->size ) )
		return;
	const INT64 maxWorldDistance =
		static_cast<INT64>(WORLD_COORD_COLS) + WORLD_COORD_ROWS;
	if ( !IsValidLegacyItem(b.usHandItem) ||
		!IsValidLegacyGridNo(b.sTargetGridNo) || b.iImpact < 0 ||
		b.iImpact > std::numeric_limits<UINT8>::max() ||
		b.iRange <= 0 || b.iRange > maxWorldDistance ||
		b.iDistanceLimit < 0 || b.iDistanceLimit > maxWorldDistance ||
		!std::isfinite(b.ddHorizAngle) ||
		!IsValidLegacyFixedWorldPosition(b.qCurrX, b.qCurrY, b.qCurrZ) ||
		!IsValidLegacyFixedIncrement(b.qIncrX) ||
		!IsValidLegacyFixedIncrement(b.qIncrY) ||
		!IsValidLegacyFixedIncrement(b.qIncrZ) )
	{
		return;
	}

	INT32 net_iBullet=b.iBullet;
	if ( net_iBullet < 0 || net_iBullet >= NUM_BULLET_SLOTS )
	{
		return;	// wire bullet slot out of range
	}

	SoldierID firerID = (UINT16)b.ubFirerID;	// run the clamping ctor on the wire id
	TacticalActor * pFirer = NULL;
	INT8 bTeam = OUR_TEAM;
	if ( firerID != NOBODY )
	{
		pFirer = SafeMercInSector(firerID.i);
		if ( !pFirer )
			return;
		bTeam=pFirer->roster().team();
	}
	if ( bTeam < 0 || bTeam >= MAXTEAMS )
		return;	// wire team out of range -> would OOB bTable[]

	BULLET * pBullet;

	INT32 iBullet = CreateBullet( firerID, 0, b.usFlags, b.usHandItem );

	if ( iBullet < 0 )
		return;	// slot exhaustion -> GetBulletPtr(-1) would OOB (H7-adjacent)

#ifdef BETAVERSION
	if (iBullet == -1)
	{
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"Failed to create bullet");
	}
#endif

	// H7: CreateBullet returns -1 on slot exhaustion; GetBulletPtr(-1) -> &gBullets[-1]
	// OOB write. Drop the frame rather than write ~17 fields past the array.
	if ( iBullet < 0 )
		return;

	//add bullet to bullet table for translation
	bTable[bTeam][net_iBullet].remote_id = net_iBullet;
	bTable[bTeam][net_iBullet].local_id = iBullet;

	pBullet = GetBulletPtr( iBullet );

	//ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"Created Bullet Id: %d",iBullet);

	pBullet->fCheckForRoof=b.fCheckForRoof;
	pBullet->qIncrX=b.qIncrX;
	pBullet->qIncrY=b.qIncrY;
	pBullet->qIncrZ=b.qIncrZ;
	pBullet->sHitBy=b.sHitBy;
	pBullet->ddHorizAngle=b.ddHorizAngle;
	pBullet->fAimed=b.fAimed;
	pBullet->ubItemStatus=b.ubItemStatus;
	pBullet->qCurrX=b.qCurrX;
	pBullet->qCurrY=b.qCurrY;
	pBullet->qCurrZ=b.qCurrZ;
	pBullet->iImpact=b.iImpact;
	pBullet->iRange=b.iRange;
	pBullet->sTargetGridNo=b.sTargetGridNo;
	pBullet->bStartCubesAboveLevelZ=b.bStartCubesAboveLevelZ;
	pBullet->bEndCubesAboveLevelZ=b.bEndCubesAboveLevelZ;
	pBullet->iDistanceLimit=b.iDistanceLimit;

	if ( pFirer != NULL )
		FireBullet( pFirer->identity().id(), pBullet, FALSE );
	else
		FireBullet( NOBODY, pBullet, FALSE );	// NOBODY-firer bullets are legal (bullets.h)
}

void send_changestate (EV_S_CHANGESTATE * SChangeState)
{
	EV_S_CHANGESTATE new_state;
	memset(&new_state, 0, sizeof(new_state));
	new_state.usTargetGridNo = SChangeState->usTargetGridNo;
	new_state.uiUniqueId = SChangeState->uiUniqueId;
	new_state.usSoldierID = SChangeState->usSoldierID;
	new_state.usNewState = SChangeState->usNewState;
	new_state.sXPos = SChangeState->sXPos;
	new_state.sYPos = SChangeState->sYPos;
	new_state.usStartingAniCode = SChangeState->usStartingAniCode;
	new_state.fForce = SChangeState->fForce;
	new_state.usNewDirection = SChangeState->usNewDirection;

	if(new_state.usSoldierID < 20)
		new_state.usSoldierID = new_state.usSoldierID+ubID_prefix;
	
	client->SendMessage("sendSTATE", (const char*)&new_state, sizeof(EV_S_CHANGESTATE), AnyConnection, true);
}

void recieveSTATE(SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_CHANGESTATE);	// short-frame guard (H6/H13)
	EV_S_CHANGESTATE*	new_state = (EV_S_CHANGESTATE*)rpcParameters->data;

	// H6: usNewState indexes gAnimControl[] and drives TacticalActorAnimationTransitions::initializeAnimation() --
	// an out-of-range wire value is an OOB read + invalid anim init.
	if ( !IsValidAnimState( new_state->usNewState ) )
		return;

	TacticalActor * pSoldier =
		SafeMerc(new_state->usSoldierID.i);
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}

	if(pSoldier->roster().active())
	{
		// Start first AID
		if(new_state->usNewState==START_AID)
		{
			(void)TacticalActorWorldPlacement::setPosition(*pSoldier, new_state->sXPos, new_state->sYPos ,FALSE, FALSE, FALSE );
			(void)TacticalActorOrientation::setDirection(*pSoldier, 	new_state->usNewDirection );
			// SANDRO - we can now bandage mercs when prone, so change stance only if standing
			if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_STAND )
			{
				(void)TacticalActorOrientation::changeStance(*pSoldier, ANIM_CROUCH );
			}

		}
		// SANDRO - if ordered to bandage in prone position...
		else if (new_state->usNewState==START_AID_PRN)
		{
			(void)TacticalActorWorldPlacement::setPosition(*pSoldier, new_state->sXPos, new_state->sYPos ,FALSE, FALSE, FALSE );
			(void)TacticalActorOrientation::setDirection(*pSoldier, 	new_state->usNewDirection );
			if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != ANIM_PRONE )
			{
				(void)TacticalActorOrientation::changeStance(*pSoldier, ANIM_PRONE );
			}
		}
		// Start cutting fence
		else if (new_state->usNewState==CUTTING_FENCE)
		{
			// The usTargetGridNo holds the GridNo of the fence tile
			pSoldier->targeting().gridNo() = new_state->usTargetGridNo;

			(void)TacticalActorWorldPlacement::setPosition(*pSoldier, new_state->sXPos, new_state->sYPos ,FALSE, FALSE, FALSE );
			(void)TacticalActorOrientation::changeStance(*pSoldier, ANIM_CROUCH );
			(void)TacticalActorOrientation::setDirection(*pSoldier, 	new_state->usNewDirection );
		}

		// MP echo guard: already collapsed locally -- don't stand him up and replay
		// the fall (anim + thump + AP/BP) when the owner's collapse echo arrives. (audit [27])
		if ( pSoldier->collapseState().tactical() &&
			gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE &&
			gAnimControl[ new_state->usNewState ].ubEndHeight == ANIM_PRONE &&
			gAnimControl[ new_state->usNewState ].ubHeight != ANIM_PRONE )
		{
			return;
		}
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  new_state->usNewState, new_state->usStartingAniCode, new_state->fForce );
	}
}

void send_death( TacticalActor *pSoldier )
{
	death_struct nDeath;
	nDeath.soldier_id = pSoldier->identity().id();
	nDeath.attacker_id = pSoldier->combatResult().currentAttacker();

	// Translate soldier id for other clients if the soldier was one of ours
	if(pSoldier->identity().id()<20)nDeath.soldier_id=nDeath.soldier_id+ubID_prefix;
	
	// if soldier died from bleeding
	if(pSoldier->combatResult().currentAttacker() >= NOBODY)
	{
		if (pSoldier->combatResult().previousAttacker() < NOBODY)
			nDeath.attacker_id = pSoldier->combatResult().previousAttacker();
		else if (pSoldier->combatResult().earlierAttacker() < NOBODY)
			nDeath.attacker_id = pSoldier->combatResult().earlierAttacker();
	}

	TacticalActor * pAttacker =
		ResolveMerc(nDeath.attacker_id.i);
	INT8 pA_bTeam=CLIENT_NUM;
	CHAR16	pA_name[ 10 ];
	INT8 pS_bTeam=CLIENT_NUM;
	CHAR16	pS_name[ 10 ];

	// OJW - 20081222
	// save stats
	if(pAttacker)
	{
		// if attacker was one of our own mercs, use the last hostile attacker as the killer if there is one
		if (pAttacker->roster().team() == pSoldier->roster().team() && pSoldier->combatResult().previousAttacker() < NOBODY)
		{
			TacticalActor* candidate =
				ResolveMerc(pSoldier->combatResult().previousAttacker().i);
			if ( candidate )
				pAttacker = candidate;
			// check if the new attacker was also a friendly...
			if (pAttacker->roster().team() == pSoldier->roster().team() && pSoldier->combatResult().earlierAttacker() < NOBODY)
			{
				candidate =
					ResolveMerc(
						pSoldier->combatResult().earlierAttacker().i);
				if ( candidate )
					pAttacker = candidate;
			}
			// if its still a friendly, use the original attacker id...for posterity
			// guy must snore too loudly if all his mates wanna kill him :)
			if (pAttacker->roster().team() == pSoldier->roster().team() && pSoldier->combatResult().currentAttacker() != NOBODY)
			{
				candidate =
					ResolveMerc(pSoldier->combatResult().currentAttacker().i);
				if ( candidate )
					pAttacker = candidate;
			}

			nDeath.attacker_id = pAttacker->identity().id();
		}
	
		// Translate attacker id for other clients if attacker was one of ours
		if(pAttacker->identity().id()<20)nDeath.attacker_id=pAttacker->identity().id()+ubID_prefix;

		pA_bTeam=pAttacker->roster().team();
		memcpy(pA_name,pAttacker->identity().name(),sizeof(CHAR16)*10);

		if (pA_bTeam==1 && cGameType==MP_TYPE_COOP)
		{
			// CO-OP Kill by an enemy ai
			pA_bTeam = 5; // the server subtracts 1 from these numbers to score in scoreboard, AI is index 4
		}
		else
		{
			// Any mode, kill by a players merc
			if(pA_bTeam>5)
				pA_bTeam=pA_bTeam-5;

			if(pA_bTeam==0)
				pA_bTeam= CLIENT_NUM;
		}
	}

	if(pSoldier)
	{
		pS_bTeam=pSoldier->roster().team();
		memcpy(pS_name,pSoldier->identity().name(),sizeof(CHAR16)*10);
		if(pS_bTeam==1 && cGameType==MP_TYPE_COOP) 
		{
			// CO-OP Death of an enemy ai
			pS_bTeam = 5; // the server subtracts 1 from these numbers to score in scoreboard, AI is index 4
		}
		else
		{
			// Any mode death of a players merc
			if(pS_bTeam>5)
				pS_bTeam=pS_bTeam-5;

			if(pS_bTeam==0)
				pS_bTeam=CLIENT_NUM;
		}
	}

	nDeath.attacker_team = pA_bTeam;
	nDeath.soldier_team = pS_bTeam;

	// notify other clients of death
	client->SendMessage("sendDEATH", (const char*)&nDeath, sizeof(death_struct), AnyConnection, true);
	
	// print kill notice to screen	
	if (pSoldier && pSoldier->roster().team()==1)
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[67]);	
	else  
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[28],pS_name,(pS_bTeam),client_names[(pS_bTeam-1)],pA_name,(pA_bTeam),client_names[(pA_bTeam-1)] );

#ifdef JA2BETAVERSION
    if (pSoldier)  {
	    char s_name[10];
	    char a_name[10];
	    WideCharToMultiByte(CP_UTF8,0,pS_name,-1, s_name,10,NULL,NULL);
	    WideCharToMultiByte(CP_UTF8,0,pA_name,-1, a_name,10,NULL,NULL);
	
	    if (pSoldier->roster().team()==1)
		    MPDebugMsg( String ( "MPDEBUG SEND - Enemy AI #%d was killed by ('%s' - %d) (client %d - '%s')\n",nDeath.soldier_id,a_name,nDeath.attacker_id,pA_bTeam,client_names[pA_bTeam-1]) );
	    else if (pAttacker && pAttacker->roster().team()==1)
		    MPDebugMsg( String ( "MPDEBUG SEND - '%s' (client %d - '%S') was killed by '%s' (client %d - '%s')\n",s_name,pS_bTeam,client_names[(pS_bTeam-1)],a_name,pA_bTeam,"Queens Army") );
	    else 
		    MPDebugMsg( String ( "MPDEBUG SEND - '%s' (client %d - '%S') was killed by '%s' (client %d - '%s')\n",s_name,pS_bTeam,client_names[(pS_bTeam-1)],a_name,pA_bTeam,client_names[(pA_bTeam-1)]) );
    }
#endif
}

void recieveDEATH (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, death_struct);	// short-frame guard (M2/H13)
	death_struct* nDeath = (death_struct*)rpcParameters->data;
	TacticalActor * pSoldier =
		ResolveMerc(nDeath->soldier_id.i);
	if ( pSoldier == NULL )
	{
		return;	// MP wire guard: unknown victim id (mp_audit_findings.json)
	}

	SoldierID ubAttackerID = MPDecodeSoldierID(nDeath->attacker_id);

	TacticalActor * pAttacker =
		ResolveMerc(ubAttackerID.i);
	// M2: pA_bTeam/pS_bTeam are used as client_names[x-1] indices unconditionally;
	// default them to our own (valid) client number so a missing attacker / unset
	// branch can't index the array with garbage.
	INT8 pA_bTeam=CLIENT_NUM;
	CHAR16	pA_name[ 10 ] = {0};
	INT8 pS_bTeam=CLIENT_NUM;
	CHAR16	pS_name[ 10 ] = {0};

	if(pAttacker)
	{
		pA_bTeam=pAttacker->roster().team();
		memcpy(pA_name,pAttacker->identity().name(),sizeof(CHAR16)*10);
		
		if(pA_bTeam>5)
			pA_bTeam=pA_bTeam-5;
		if(pA_bTeam==0)
			pA_bTeam=CLIENT_NUM;
		// M2: keep the client_names[pA_bTeam-1] index in range [0,3].
		if(pA_bTeam<1 || pA_bTeam>4)
			pA_bTeam=CLIENT_NUM;
	}

	if(pSoldier)
	{
		pS_bTeam=pSoldier->roster().team();
		memcpy(pS_name,pSoldier->identity().name(),sizeof(CHAR16)*10);
		
		if(pS_bTeam>5)
			pS_bTeam=pS_bTeam-5;
		if(pS_bTeam==0)
			pS_bTeam=CLIENT_NUM;
		// M2: keep the client_names[pS_bTeam-1] index in range [0,3].
		if(pS_bTeam<1 || pS_bTeam>4)
			pS_bTeam=CLIENT_NUM;
	}
			
	if(pSoldier->roster().active())
	{
		pSoldier->animationPlayback().state()=50;

		#ifdef JA2BETAVERSION
			ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"made merc corpse/dead");	
		#endif

		RemoveManAsTarget(pSoldier);
		TurnSoldierIntoCorpse( pSoldier, TRUE, TRUE );
	

		if ( CheckForEndOfBattle( FALSE ) )
		{
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[72]);
		}

		if (pSoldier->roster().team()==1)
			ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[67]);	
		else 
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[28],pS_name,(pS_bTeam),client_names[(pS_bTeam-1)],pA_name,(pA_bTeam),client_names[(pA_bTeam-1)] );
	}
	else
	{
		#ifdef JA2BETAVERSION
			ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, L"merc already corpse/dead");	
		#endif

		if (pSoldier->roster().team()==1)
			ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[67]);	
		
		CheckForEndOfBattle( FALSE );
	}

#ifdef JA2BETAVERSION
	char s_name[10];
	char a_name[10];
	WideCharToMultiByte(CP_UTF8,0,pS_name,-1, s_name,10,NULL,NULL);
	WideCharToMultiByte(CP_UTF8,0,pA_name,-1, a_name,10,NULL,NULL);
	
	if (pSoldier->roster().team()==1)
		MPDebugMsg( String ( "MPDEBUG RECV - Enemy AI #%d was killed by ('%s' - #%d) (client %d - '%s')\n",nDeath->soldier_id,a_name,nDeath->attacker_id,pA_bTeam,client_names[pA_bTeam-1]) );
	else if (pAttacker && pAttacker->roster().team()==1) 	// M2: pAttacker may be NULL here
		MPDebugMsg( String ( "MPDEBUG RECV - '%s' (client %d - '%s') was killed by '%s' (client %d - '%s')\n",s_name,pS_bTeam,client_names[(pS_bTeam-1)],a_name,pA_bTeam,"Queens Army") );
	else 
		MPDebugMsg( String ( "MPDEBUG RECV - '%s' (client %d - '%s') was killed by '%s' (client %d - '%s')\n",s_name,pS_bTeam,client_names[(pS_bTeam-1)],a_name,pA_bTeam,client_names[(pA_bTeam-1)]) );
#endif
}

void send_hitstruct(EV_S_STRUCTUREHIT	*	SStructureHit)
{
	EV_S_STRUCTUREHIT struct_hit;
	memset(&struct_hit, 0, sizeof(struct_hit));
	struct_hit.iImpact = SStructureHit->iImpact;
	struct_hit.iBullet = SStructureHit->iBullet;
	struct_hit.sXPos = SStructureHit->sXPos;
	struct_hit.sYPos = SStructureHit->sYPos;
	struct_hit.sZPos = SStructureHit->sZPos;
	struct_hit.usWeaponIndex = SStructureHit->usWeaponIndex;
	struct_hit.bWeaponStatus = SStructureHit->bWeaponStatus;
	struct_hit.ubAttackerID = SStructureHit->ubAttackerID;
	struct_hit.usStructureID = SStructureHit->usStructureID;
	struct_hit.fStopped = SStructureHit->fStopped;
	if(SStructureHit->ubAttackerID <20)struct_hit.ubAttackerID = SStructureHit->ubAttackerID+ubID_prefix;
			
	client->SendMessage("sendhitSTRUCT", (const char*)&struct_hit, sizeof(EV_S_STRUCTUREHIT), AnyConnection, true);
}

void send_hitwindow(EV_S_WINDOWHIT * SWindowHit)
{
	EV_S_WINDOWHIT window_hit;
	memset(&window_hit, 0, sizeof(window_hit));
	window_hit.sGridNo = SWindowHit->sGridNo;
	window_hit.iBullet = SWindowHit->iBullet;
	window_hit.usStructureID = SWindowHit->usStructureID;
	window_hit.fBlowWindowSouth = SWindowHit->fBlowWindowSouth;
	window_hit.fLargeForce = SWindowHit->fLargeForce;
	window_hit.ubAttackerID = SWindowHit->ubAttackerID;
	
	if(SWindowHit->ubAttackerID <20)
		window_hit.ubAttackerID = SWindowHit->ubAttackerID+ubID_prefix;
			
	client->SendMessage("sendhitWINDOW", (const char*)&window_hit, sizeof(EV_S_WINDOWHIT), AnyConnection, true);
}

void send_miss(EV_S_MISS * SMiss)
{
	EV_S_MISS shot_miss;
	memset(&shot_miss, 0, sizeof(shot_miss));
	shot_miss.iBullet = SMiss->iBullet;
	shot_miss.ubAttackerID = SMiss->ubAttackerID;
	
	if(SMiss->ubAttackerID <20)
		shot_miss.ubAttackerID = SMiss->ubAttackerID+ubID_prefix;
			
	client->SendMessage("sendMISS", (const char*)&shot_miss, sizeof(EV_S_MISS), AnyConnection, true);
}

void recievehitSTRUCT  (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_STRUCTUREHIT);	// short-frame guard (H1/H13)
	EV_S_STRUCTUREHIT* struct_hit = (EV_S_STRUCTUREHIT*)rpcParameters->data;
	// H1: attacker is a wire SoldierID -- resolve safely, range-check before bTable[][].
	TacticalActor *pSoldier = SafeMerc( struct_hit->ubAttackerID.i );
	if ( pSoldier == NULL
		|| pSoldier->roster().team() < 0 || pSoldier->roster().team() >= MAXTEAMS
		|| struct_hit->iBullet < 0 || struct_hit->iBullet >= NUM_BULLET_SLOTS )
		return;
	INT8 bTeam=pSoldier->roster().team();
	INT32 iBullet = bTable[bTeam][struct_hit->iBullet].local_id;

	if(struct_hit->fStopped)
		StopBullet( iBullet );
	
	StructureHit( iBullet, struct_hit->usWeaponIndex, struct_hit->bWeaponStatus, struct_hit->ubAttackerID, struct_hit->sXPos, struct_hit->sYPos, struct_hit->sZPos, struct_hit->usStructureID, struct_hit->iImpact, struct_hit->fStopped );
	
	if(struct_hit->fStopped)
		RemoveBullet(iBullet);
}

void recievehitWINDOW  (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_WINDOWHIT);	// short-frame guard (H3/H13)
	EV_S_WINDOWHIT* window_hit = (EV_S_WINDOWHIT*)rpcParameters->data;
	// H3: wire gridno walks gpWorldLevelData[] (WORLD_MAX-sized) -- bound it.
	if ( window_hit->sGridNo < 0 || window_hit->sGridNo >= WORLD_MAX )
		return;
	WindowHit( window_hit->sGridNo, window_hit->usStructureID, window_hit->fBlowWindowSouth, window_hit->fLargeForce );
}

void recieveMISS  (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_MISS);	// short-frame guard (H2/H13)
	EV_S_MISS* shot_miss = (EV_S_MISS*)rpcParameters->data;

	// H2: attacker is a wire SoldierID -- resolve safely, range-check before bTable[][].
	TacticalActor *pSoldier = SafeMerc( shot_miss->ubAttackerID.i );
	if ( pSoldier == NULL
		|| pSoldier->roster().team() < 0 || pSoldier->roster().team() >= MAXTEAMS
		|| shot_miss->iBullet < 0 || shot_miss->iBullet >= NUM_BULLET_SLOTS )
		return;
	INT8 bTeam=pSoldier->roster().team();
	INT32 iBullet = bTable[bTeam][shot_miss->iBullet].local_id;

	ShotMiss( shot_miss->ubAttackerID, iBullet );
}

BOOLEAN check_status (void)// any 'enemies' and clients left to fight ??
{
	TacticalActor *pSoldier;
	int soldiers= 0 ;
	int numActiveSides = 0;
	
	int dm_teams[4] = {0 , 0 , 0 , 0};

	for(int x=0;x < MAXTEAMS; x++)
	{
		soldiers=0;

		for( SoldierID cnt = gTacticalStatus.Team[ x ].bFirstID;cnt <= gTacticalStatus.Team[ x ].bLastID; ++cnt)
		{
			pSoldier = SafeMerc(cnt.i);
			if(pSoldier && pSoldier->vitals().health() >= OKLIFE &&
				pSoldier->roster().inSector())
			{
				soldiers++;
			}
		}

		if(soldiers>0)
		{
			(void)SetTacticalTeamPopulation(
				static_cast<INT8>( x ),
				static_cast<INT16>( soldiers ),
				TRUE );

			if (cGameType==MP_TYPE_TEAMDEATMATCH && (x==0 || x>5))
			{
				// store the number of active DM teams, and number of players per team still alive
				int cl_num = CLIENT_NUM; // 1 based
				if (x>5) cl_num = x - 5;
				dm_teams[ client_teams[ cl_num - 1 ] ]++;
			}
			else if (cGameType != MP_TYPE_TEAMDEATMATCH)
			{
				// count number of active teams
				numActiveSides++;
			}
		}
		else
		{
			(void)SetTacticalTeamPopulation(
				static_cast<INT8>( x ), 0, FALSE );
		}
	}

	if( (IsTacticalTeamActive( 0 ) == 0) && wiped==0)//server's team has been knocked out
	{		
		wiped=1;
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[40] );
		if(!cDisableSpectatorMode)
		{
			gTacticalStatus.uiFlags |= SHOW_ALL_MERCS;//hayden
			ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[41] );
		}
		else 
		{
			ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, MPClientMessage[73]);
		}

		teamwiped();
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[42] );
	}

	if (cGameType == MP_TYPE_DEATHMATCH)
	{
		// check game end for DeathMatch
		return (numActiveSides > 1);
	}
	else if (cGameType == MP_TYPE_TEAMDEATMATCH)
	{
		// check game end for Team Deathmatch
		// count how many active deathmatch teams are alive (two players could be alive but might be on the same TEAM)
		for (int i=0; i < 4; i++)
		{
			if (dm_teams[i] > 0)
			{
				numActiveSides++;
			}
		}

		return (numActiveSides > 1);
	}
	else if (cGameType == MP_TYPE_COOP)
	{
		// check for game end for CO-OP
		// If any player team is alive && the number of enemies > 0 then continue game (true), else quit (false) 
		return ((IsTacticalTeamActive( 0 )==1 || IsTacticalTeamActive( 6 )==1 || IsTacticalTeamActive( 7 )==1 || IsTacticalTeamActive( 8 )==1 || IsTacticalTeamActive( 9 )==1  )&& NumEnemyInSector() > 0);
	}

	// dont stop the game by default
	return true;	
}

void UpdateSoldierToNetwork ( TacticalActor *pSoldier )
{
	//this send stats to other clients at intervals
	SoldierID id = pSoldier->identity().id();
	UINT32 time = GetJA2Clock();

	if(id < 20 || (is_server && id <120))
	{
		if(!pSoldier->replication().hasLastUpdate())
		{
			pSoldier->replication().recordUpdate(time);
		}
		if(pSoldier->replication().updateTimedOut(time, 2000) && pSoldier->vitals().health()!=0)
		{
			pSoldier->replication().recordUpdate(time);

			EV_S_UPDATENETWORKSOLDIER SUpdateNetworkSoldier{};

			SUpdateNetworkSoldier.usSoldierID=pSoldier->identity().id();
			
			if(pSoldier->identity().id() < 20)
				SUpdateNetworkSoldier.usSoldierID=pSoldier->identity().id()+ubID_prefix;
			
			SUpdateNetworkSoldier.sAtGridNo=pSoldier->position().gridNo();
			SUpdateNetworkSoldier.bActionPoints=pSoldier->actionPoints().current();	// owner-authoritative AP, reconciled on copies (DeductPoints no longer spends AP on copies)
			SUpdateNetworkSoldier.bBreath=pSoldier->vitals().breath();
			SUpdateNetworkSoldier.ubDirection=pSoldier->position().direction();

			SUpdateNetworkSoldier.bLife=pSoldier->vitals().health();
			SUpdateNetworkSoldier.bBleeding=pSoldier->vitals().bleeding();
			SUpdateNetworkSoldier.ubNewStance= gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight;
			
			if((gTacticalStatus.combatUI.ubTopMessageType == PLAYER_TURN_MESSAGE || gTacticalStatus.combatUI.ubTopMessageType == PLAYER_INTERRUPT_MESSAGE || ((gTacticalStatus.combatUI.ubTopMessageType == COMPUTER_INTERRUPT_MESSAGE || gTacticalStatus.combatUI.ubTopMessageType == COMPUTER_TURN_MESSAGE )&& is_server)) && IsJa2TacticalTurnBasedCombat())//update progress bar, not supporting coop yet...
			{
				SUpdateNetworkSoldier.usTactialTurnLimitCounter = gTacticalStatus.usTactialTurnLimitCounter;
				SUpdateNetworkSoldier.usTactialTurnLimitMax = gTacticalStatus.usTactialTurnLimitMax;
			}
			else
			{
				SUpdateNetworkSoldier.usTactialTurnLimitCounter = 9999;
				SUpdateNetworkSoldier.usTactialTurnLimitMax = 0;
			}
			
			client->SendMessage("updatenetworksoldier", (const char*)&SUpdateNetworkSoldier, sizeof(EV_S_UPDATENETWORKSOLDIER), AnyConnection, true);
		}
	}
}

void UpdateSoldierFromNetwork  (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_UPDATENETWORKSOLDIER);
	EV_S_UPDATENETWORKSOLDIER* SUpdateNetworkSoldier = (EV_S_UPDATENETWORKSOLDIER*)rpcParameters->data;

	TacticalActor *pSoldier =
		SafeMerc(SUpdateNetworkSoldier->usSoldierID.i);
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}
	pSoldier->actionPoints().current()=SUpdateNetworkSoldier->bActionPoints;	// owner-authoritative AP; DeductPoints does not spend AP on remote copies
	pSoldier->vitals().breath()=SUpdateNetworkSoldier->bBreath;
	pSoldier->vitals().health()=SUpdateNetworkSoldier->bLife;

	INT16  sCellX, sCellY;
	ConvertGridNoToCenterCellXY(SUpdateNetworkSoldier->sAtGridNo, &sCellX, &sCellY);

	if( pSoldier->position().gridNo() != SUpdateNetworkSoldier->sAtGridNo)
	{
		(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sCellX, sCellY ,FALSE, FALSE, FALSE );//new syncing call to correct network lag/drift
	}

	if(pSoldier->position().direction() != SUpdateNetworkSoldier->ubDirection)
	{
		(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, SUpdateNetworkSoldier->ubDirection );
	}
	if(gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != SUpdateNetworkSoldier->ubNewStance && pSoldier->collapseState().tactical() != TRUE)
	{
		(void)TacticalActorOrientation::changeStance(*pSoldier, SUpdateNetworkSoldier->ubNewStance );
	}
		
	pSoldier->vitals().bleeding()=SUpdateNetworkSoldier->bBleeding;

	if( (SUpdateNetworkSoldier->usTactialTurnLimitCounter != 9999) && (gTacticalStatus.combatUI.ubTopMessageType != PLAYER_TURN_MESSAGE) && (gTacticalStatus.combatUI.ubTopMessageType != PLAYER_INTERRUPT_MESSAGE))
	{
		gTacticalStatus.usTactialTurnLimitCounter = SUpdateNetworkSoldier->usTactialTurnLimitCounter;
		gTacticalStatus.usTactialTurnLimitMax = SUpdateNetworkSoldier->usTactialTurnLimitMax;
	}
}


void kick_player (void)
{
	if(is_server)
	{		
		CHAR16 Cmsg[255];

		if (cMaxClients == 2)
			swprintf(Cmsg, MPClientMessage[74], client_names[1],"<?>","<?>");
		else if (cMaxClients == 3)
			swprintf(Cmsg, MPClientMessage[74], client_names[1],client_names[2],"<?>");
		else 
			swprintf(Cmsg, MPClientMessage[74], client_names[1],client_names[2],client_names[3]);
		
		SGPRect CenterRect = { 100 + xResOffset, 100 + yResOffset, SCREEN_WIDTH - xResOffset, 300 + yResOffset };

		DoMessageBox( MSG_BOX_BASIC_STYLE, Cmsg,  GetCurrentScreen(), MSG_BOX_FLAG_FOUR_NUMBERED_BUTTONS | MSG_BOX_FLAG_USE_CENTERING_RECT, kick_callback,  &CenterRect );
	}
	else	
		ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, MPClientMessage[22] );
	
}

void kick_callback (UINT8 ubResult)
{	
	if (is_server)
	{
		// Pressed '1'
		if(ubResult ==1)
		{
			// WANNE: Nothing should happen			
		}
		else 
		{
			if (ubResult <= cMaxClients)
			{
				kickR kick;
				kick.ubResult=ubResult+5;
				
				client->SendMessage("Snull_team", (const char*)&kick, sizeof(kickR), AnyConnection, true);

				// If the team that should be kicked has the turn, give the turn to the server
				if (GetJa2TacticalCurrentTeam() == kick.ubResult)
				{					
					EndTurn(0);
				}
			}
			else
			{
				// The client to which we should give the turn doe not exists. Do nothinig!
			}
		}		
	}
}

void null_team (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, kickR);
	kickR* kick = (kickR*)rpcParameters->data;
	if ( kick->ubResult < 6 || kick->ubResult > 9 )
		return;
	ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, MPClientMessage[29],(kick->ubResult-5),client_names[kick->ubResult-6] );
	SoldierID fID = gTacticalStatus.Team[ kick->ubResult ].bFirstID;
	SoldierID lID = gTacticalStatus.Team[ kick->ubResult ].bLastID;
	
	if(kick->ubResult==netbTeam)
		fID=0,lID=19;
	
	SoldierID cnt;
	for ( cnt=fID ; cnt <= lID; ++cnt )
	{
		TacticalRemoveSoldier( cnt );
	}

	if (kick->ubResult==netbTeam)
	{		
		gTacticalStatus.uiFlags |= SHOW_ALL_MERCS;//hayden
		ScreenMsg( FONT_YELLOW, MSG_MPSYSTEM, MPClientMessage[41] );
	}	
}

void overide_turn (void)
{
	if(is_server)
	{
		//manual overide command for server
		CHAR16 Cmsg[255];
		
		if (cMaxClients == 2)
			swprintf(Cmsg, MPClientMessage[30], client_names[1],"<?>","<?>");
		else if (cMaxClients == 3)
			swprintf(Cmsg, MPClientMessage[30], client_names[1],client_names[2],"<?>");
		else 
			swprintf(Cmsg, MPClientMessage[30], client_names[1],client_names[2],client_names[3]);
			
		SGPRect CenterRect = { 100 + xResOffset, 100 + yResOffset, SCREEN_WIDTH - 100 - xResOffset, 300 + yResOffset };
		
		DoMessageBox( MSG_BOX_BASIC_STYLE, Cmsg,  GetCurrentScreen(), MSG_BOX_FLAG_FOUR_NUMBERED_BUTTONS | MSG_BOX_FLAG_USE_CENTERING_RECT | MSG_BOX_FLAG_OK, turn_callback,  &CenterRect );
	}
	else	
		ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, MPClientMessage[22] );
}

void turn_callback (UINT8 ubResult)
{
	if(is_server)
	{				
		// Pressed '1'
		if(ubResult ==1)
		{
			// WANNE: Nothing should happen. Do not give the turn to the server!
			//EndTurn( 0 );
		}
		else 
		{
			if (ubResult <= cMaxClients)
			{
				ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, MPClientMessage[31],ubResult );
	
				if(!( IsJa2TacticalCombatActive() ))
				{
					SetJa2TacticalCombatMode( true );
				}

				EndTurn( ubResult+5 );
			}
			else
			{
				// The client to which we should give the turn doe not exists. Do nothinig!
			}
		}
	}
}

void send_fireweapon (EV_S_FIREWEAPON  *SFireWeapon)
{
	EV_S_FIREWEAPON sFire{};

	if(SFireWeapon->usSoldierID < 20)
		sFire.usSoldierID = (SFireWeapon->usSoldierID)+ubID_prefix;
	else
		sFire.usSoldierID = SFireWeapon->usSoldierID;

	sFire.sTargetGridNo=SFireWeapon->sTargetGridNo;
	sFire.bTargetCubeLevel=SFireWeapon->bTargetCubeLevel;
	sFire.bTargetLevel=SFireWeapon->bTargetLevel;

	client->SendMessage("sendFIREW", (const char*)&sFire, sizeof(EV_S_FIREWEAPON), AnyConnection, true);
}

void recieve_fireweapon (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, EV_S_FIREWEAPON);
	EV_S_FIREWEAPON* SFireWeapon = (EV_S_FIREWEAPON*)rpcParameters->data;

	TacticalActor *pSoldier =
		SafeMerc(SFireWeapon->usSoldierID.i);
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}

	pSoldier->targeting().gridNo() = SFireWeapon->sTargetGridNo;
	pSoldier->targeting().level() = SFireWeapon->bTargetLevel;
	pSoldier->targeting().cubeLevel() = SFireWeapon->bTargetCubeLevel;
	FireWeapon( pSoldier, SFireWeapon->sTargetGridNo  );
}

void send_door ( TacticalActor *pSoldier, INT32 sGridNo, BOOLEAN fNoAnimations )
{
	if((is_server && pSoldier->identity().id()<120) || (!is_server && is_client && pSoldier->identity().id()<20) || (!is_server && !is_client) )
	{
		doors sDoor{};
		sDoor.ubID=MPEncodeSoldierID(pSoldier->identity().id());
		sDoor.sGridNo=sGridNo;
		sDoor.fNoAnimations=fNoAnimations;
		
		client->SendMessage("sendDOOR", (const char*)&sDoor, sizeof(doors), AnyConnection, true);
	}
}

void recieve_door (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, doors);
	doors* sDoor = (doors*)rpcParameters->data;

	TacticalActor *pSoldier = SafeMerc(sDoor->ubID.i);
	if ( pSoldier == NULL || !pSoldier->roster().active() || !pSoldier->roster().inSector() )
	{
		return;	// MP wire guard: ignore events for soldiers not in our world (mp_audit_findings.json)
	}
	BOOLEAN fNoAnimations = FALSE;

	if ( !AllMercsLookForDoor( sDoor->sGridNo, FALSE ) )//check for los
	{
		fNoAnimations = TRUE;
	}

	HandleDoorChangeFromGridNo( pSoldier, sDoor->sGridNo, fNoAnimations );
}

void recieveCHATMSG(SdlNetMessage* rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, chat_msg);	// short-frame guard (M4/H13)
	chat_msg* cmsg = (chat_msg*)rpcParameters->data;

	// PORTABLE WIRE FORMAT (H15): widen fixed-width UTF-16LE back to the engine's wchar_t.
	// MPTextFromWire always NUL-terminates, fixing the unterminated-msg over-read (M4).
	wchar_t szChat[512];
	MPTextFromWire(szChat, 512, cmsg->msg);

	if (cGameType==MP_TYPE_TEAMDEATMATCH && cmsg->bToAll == false)
	{
		// wire guard (M4): client_num indexes client_teams[4]; clamp before the read
		if (cmsg->client_num < 1 || cmsg->client_num > 4)
			return;
		// If Team deathmatch && msg is allies only
		if (client_teams[cmsg->client_num-1] == TEAM)
		{
			// only display on an ally client
			ChatLogMessage( CHAT_FONT_COLOR, MSG_CHAT, L"%ls", szChat);
		}
	}
	else
	{
		// display to all clients
		ChatLogMessage( CHAT_FONT_COLOR, MSG_CHAT, L"%ls", szChat);
	}
}

/// OJW - 20081223
// recieveDISCONNECT - Handle disconnection
void recieveDISCONNECT(SdlNetMessage* rpcParameters)
{
	if (!rpcParameters || rpcParameters->size != sizeof(int))
		return;
	// for starters - we shouldnt get a message for ourselves :)
	int cl_num = 0;
	memcpy(&cl_num, rpcParameters->data, sizeof(cl_num));
	// H10: cl_num indexes client_names[4]/client_ready[4]/client_teams[4] as [cl_num-1]
	// and Team[cl_num+5]; an out-of-range wire byte is an OOB write/read. (1..4.)
	if ( cl_num < 1 || cl_num > 4 )
		return;
	const UINT8 disconnectedTeam = static_cast<UINT8>(cl_num + 5);
	guiLastGrenadeEventSeqInByTeam[disconnectedTeam] = 0;

	wchar_t szPlayerName[30];
	memset(szPlayerName,0,30*sizeof(wchar_t));
	mbstowcs( szPlayerName,client_names[cl_num-1],30);
	ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[47], szPlayerName );

	// clear our records from this client
	memset(client_names[cl_num-1], 0, sizeof(client_names[cl_num-1]));
	if (!is_game_started && client_ready[cl_num-1] != 0 && numready > 0)
		--numready;
	memset(&client_ready[cl_num-1],0,sizeof(int));
	memset(&client_teams[cl_num-1],0,sizeof(int));
	int connectedParticipants = 0;
	for (int slot = 0; slot < 4; ++slot)
		if (client_names[slot][0] != '\0') ++connectedParticipants;
	extern BOOLEAN gfDedicatedServer;
	if (is_server && gfDedicatedServer && connectedParticipants > 0)
		--connectedParticipants;
	cMaxClients = static_cast<UINT8>(connectedParticipants);

	// Hires are replicated as soon as the laptop phase opens. A peer can leave
	// before the tactical screen exists, so screen-specific combat cleanup alone
	// leaves its already-created squad behind as unowned ghosts. Remove replicas
	// in every non-tactical phase; a sender never receives its own disconnect,
	// and the explicit team check protects the local team-0 remapping as well.
	if ( disconnectedTeam != netbTeam &&
		(!is_game_started || GetCurrentScreen() != GAME_SCREEN) )
	{
		for ( SoldierID actorId = gTacticalStatus.Team[disconnectedTeam].bFirstID;
		      actorId <= gTacticalStatus.Team[disconnectedTeam].bLastID;
		      ++actorId )
		{
			TacticalActor* actor = SafeMerc(actorId.i);
			if ( actor && actor->roster().active() &&
				actor->roster().team() == disconnectedTeam )
				RemoveLegacyReplicatedSoldier(actor);
		}
	}

	if (GetCurrentScreen() == MAP_SCREEN && !(IsJa2TacticalCombatActive()))
	{
		// in the map screen and not in combat
		// refresh player list to remove from the game
		fDrawCharacterList = true; // set the character list to be redrawn
		fTeamPanelDirty = true; // redraw the background
	}
	else if (GetCurrentScreen() == GAME_SCREEN) // <TODO> get a more valid check that the game is in progress here
	{
		// in tactical screen and in combat
		// kill the dead clients mercs out of the game

		UINT8 iNetbTeam = disconnectedTeam;
		UINT16 iubID_prefix = gTacticalStatus.Team[ iNetbTeam ].bFirstID;//over here now

		// kill any alive soldiers for the disconnected team
		INT32				cnt = 0;

		for ( cnt = 0; cnt < TOTAL_SOLDIERS; cnt++ )
		{
			TacticalActor *pTeamSoldier =
				GetJa2SoldierRepository().resolve(cnt);
			if ( pTeamSoldier && pTeamSoldier->roster().active() &&
				pTeamSoldier->roster().inSector() &&
				!( pTeamSoldier->status().flags() &
					SOLDIER_DEAD ) )
			{
				// Checkf for any more bacguys
				if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().team() == iNetbTeam ) )
				{
					// KIll......
					TacticalActorDamageResolution::takeDamage(*pTeamSoldier,  ANIM_CROUCH, pTeamSoldier->vitals().health(), 100, TAKE_DAMAGE_BLOODLOSS, NOBODY, NOWHERE, 0, TRUE );
				}
			}
		}

		// if it was that teams turn then end it
		if(is_server)
		{
			if(GetJa2TacticalCurrentTeam()==iNetbTeam)EndTurn( iNetbTeam+1 );
		}
	}
}

// OJW - 20090507
// this function stores a reason from the server that we were disconnected
void recieveDISCONNECTREASON(SdlNetMessage *rpcParameters )
{
	CHAR16* reason = (CHAR16*)rpcParameters->data;
	size_t availChars = (size_t)(rpcParameters->size) / sizeof(CHAR16);   // don't over-read past the frame
	size_t n = (availChars < 254) ? availChars : 254;
	wcsncpy(gszDisconnectReason, reason, n);
	gszDisconnectReason[n] = L'\0';

	is_connected=false;
	auto_retry = false;
}

void disconnected_callback(UINT8 ubResult)
{
	if (iDisconnectedScreen == MAP_SCREEN)
	{
		// clean up all resources and exit from map to main menu
		RequestTriggerExitFromMapscreen(MAP_EXIT_TO_MAINMENU);
		// game is restarted in HandleExitsFromMapScreen()
	}
	else if (iDisconnectedScreen == GAME_SCREEN)
	{
		// clean up all resources and exit from tactical to main menu
		LeaveTacticalScreen(MAINMENU_SCREEN);
	}
	else if (iDisconnectedScreen == OPTIONS_SCREEN)
	{
		// Re-initialise the game
		ReStartingGame();
		// clean up all resources and exit from options to main menu
		SetOptionsExitScreen( MAINMENU_SCREEN );
	}
	else if (iDisconnectedScreen == LAPTOP_SCREEN)
	{
		// Re-initialise the game
		ReStartingGame();
		// clean up all resources and exit from laptop to main menu
		SetPendingNewScreen(MAINMENU_SCREEN); // Laptop screen is always cleaned up on screen change in gameloop
	}
	else if (iDisconnectedScreen == MP_CONNECT_SCREEN)
	{
		// Re-initialise the game
		ReStartingGame();
		// else dont clean "everything" but still exit to main menu
		SetPendingNewScreen(MP_JOIN_SCREEN);
	}
	else
	{
		// Re-initialise the game
		ReStartingGame();
		// else dont clean "everything" but still exit to main menu
		SetPendingNewScreen(MAINMENU_SCREEN);
	}
}

// Gracefully handle self-disconnection of the client by Dropout
void HandleClientConnectionLost()
{
	if (GetCurrentScreen() != MP_SCORE_SCREEN)
	{
		// cleanup client
		client_disconnect();
		auto_retry = false;

		if (is_server)
			server_disconnect();

		// connection lost, let user know via popup then quit to main menu
		iDisconnectedScreen = GetCurrentScreen();
		SGPRect CenteringRect= {0 + xResOffset, 0 + yResOffset, SCREEN_WIDTH - xResOffset, SCREEN_HEIGHT - yResOffset };

		if (wcscmp(gszDisconnectReason,L"")==0)
		{
			UINT32 giMPHMessageBox = DoMessageBox(	MSG_BOX_BASIC_STYLE,	MPClientMessage[48],	GetCurrentScreen(), ( UINT16 ) ( MSG_BOX_FLAG_OK | MSG_BOX_FLAG_USE_CENTERING_RECT ),disconnected_callback,	&CenteringRect );
		}
		else
		{
			UINT32 giMPHMessageBox = DoMessageBox(	MSG_BOX_BASIC_STYLE,	gszDisconnectReason,	GetCurrentScreen(), ( UINT16 ) ( MSG_BOX_FLAG_OK | MSG_BOX_FLAG_USE_CENTERING_RECT ),disconnected_callback,	&CenteringRect );
		}

	}
	else
	{
		// Tell the score screen it can continue
		gfMPSScoreScreenCanContinue = TRUE;
	}
}

void sendRT(void)
{
	if(!requested)
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[32] );
		requested=true;
		real_struct rData;
		rData.bteam=netbTeam;

		client->SendMessage("sendREAL", (const char*)&rData, sizeof(real_struct), AnyConnection, true);
	}
}

void gotoRT(SdlNetMessage *rpcParameters)
{
	if (gMpSerializedInterruptActive) ClearIntList();
	ClearSerializedInterruptClientState();
	getReal=true;//MAY NOT BE NEEDED ANY MORE

	gTacticalStatus.bConsNumTurnsNotSeen = 0;
	SetJa2TacticalCurrentTeam( OUR_TEAM );
	guiPendingOverrideEvent = LA_ENDUIOUTURNLOCK;
	ExitCombatMode();
	fInterfacePanelDirty = DIRTYLEVEL2;

	if ( IsJa2TacticalTurnBasedCombat() )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[34] );
	}
	else
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[33] );
	}
	
	getReal=false;
}

void startCombat(UINT8 ubStartingTeam)
{
	sc_struct data;
	
	if(ubStartingTeam==0)
		ubStartingTeam=netbTeam;

	data.ubStartingTeam=ubStartingTeam;

	client->SendMessage("startCOMBAT", (const char*)&data, sizeof(sc_struct), AnyConnection, true);
}

void teamwiped ( void )
{
	extern BOOLEAN gfDedicatedServer;
	// Coordinator host is not a participant -- it has no team to be wiped, and must
	// not broadcast a spurious wipe (which would corrupt scoring / end the game).
	if ( gfDedicatedServer )
		return;

	isOwnTeamWipedOut = true;

	sc_struct data;
	data.ubStartingTeam=netbTeam;

	client->SendMessage("sendWIPE", (const char*)&data, sizeof(sc_struct), AnyConnection, true);

	// The authenticated server echoes recieve_wipe to every participant,
	// including the embedded loopback host. Score/turn effects are applied only
	// from that authored notification, never optimistically here.
}

void recieve_wipe (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, sc_struct);	// short-frame guard (M5/H13)
	sc_struct* data = (sc_struct*)rpcParameters->data;
	// M5: wire team indexes TeamNameStrings[] and drives EndTurn() -- bound it.
	if ( data->ubStartingTeam >= MAXTEAMS )
		return;
	ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, MPClientMessage[75], TeamNameStrings[data->ubStartingTeam] );
	if(is_server)
	{
		if(GetJa2TacticalCurrentTeam()==data->ubStartingTeam)EndTurn( data->ubStartingTeam+1 );

		// end the co-op game if all player teams have wiped
		if (cGameType==MP_TYPE_COOP)
		{
			iTeamsWiped++;
			if (iTeamsWiped >= cMaxClients)
				game_over();
		}
	}
}

void send_heal (TacticalActor *pSoldier )
{
	heal data{};
	data.ubID=MPEncodeSoldierID(pSoldier->identity().id());
	data.bLife=pSoldier->vitals().health();
	data.bBleeding=pSoldier->vitals().bleeding();

	client->SendMessage("sendHEAL", (const char*)&data, sizeof(heal), AnyConnection, true);
}

void recieve_heal (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, heal);	// short-frame guard (H4/H13)
	heal* data = (heal*)rpcParameters->data;

	// H4: decode via the shared helper (+7, matches the rest of the codebase; the
	// old hand-rolled +6 mis-decoded the 7th merc) and guard the resolved pointer.
	SoldierID healed = MPDecodeSoldierID( data->ubID );

	TacticalActor *pSoldier = SafeMerc( healed.i );
	if ( pSoldier == NULL )
		return;
	(void)TryDispatchNetworkActorVitalsCommand(
		GetJa2TacticalEntityId(*pSoldier),
		data->bLife, data->bBleeding );

#ifdef BETAVERSION
	ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, L"healing..." );
#endif
}

void requestAIint(TacticalActor *pSoldier )
{
	AIint data;
	data.ubID=pSoldier->identity().id();
	data.bteam=netbTeam;

#ifdef BETAVERSION
	ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, L"interrupt requested" );
#endif
		
	client->SendMessage("rINT", (const char*)&data, sizeof(AIint), AnyConnection, true);
}

void awardINT (SdlNetMessage *rpcParameters)
{
	RPC_REQUIRE_BYTES(rpcParameters, AIint);
	AIint* data= (AIint*)rpcParameters->data;

	TacticalActor *pSoldier = SafeMerc(data->ubID.i);

	StartInterrupt();

#ifdef BETAVERSION
	ScreenMsg( FONT_LTGREEN, MSG_INTERFACE, L"interrupt awarded" );
#endif

}

void game_over()
{
	// wait 3 seconds then notify all clients
	// reset
	isOwnTeamWipedOut = false;
	
	is_game_over = true;
	iScoreScreenTime = guiBaseJA2NoPauseClock + 5000;
}

// OJW - note: i dont use the internal timer callback for this because
// death notices use it and i want all those to go through normally
// so all clients have time to receive death notice of the last merc
// which creates victory condition

void send_gameover()
{
	// handle the user calling the wrong function first
	if (!is_game_over)
	{
		game_over(); // start the event
		return;
	}

	// stop the event from firing again
	is_game_over = false;
	iScoreScreenTime = 0;

	// notify all the clients that the game is over
	client->SendMessage("sendGAMEOVER", (const char*)&CLIENT_NUM, sizeof(CLIENT_NUM), AnyConnection, true);
}

void recieveGAMEOVER(SdlNetMessage *rpcParameters)
{
	if ( (INT32)(rpcParameters->size) < (INT32)(sizeof(player_stats) * 5) )   // short-frame over-read guard
		return;
	player_stats* data= (player_stats*)rpcParameters->data;
	memcpy(gMPPlayerStats,data,sizeof(player_stats)*5);
	if (gMpSerializedInterruptActive) ClearIntList();
	ClearSerializedInterruptClientState();

	// fire the score screen
	StartScoreScreen();
}

//***************************
//*** client connection*****
//*************************

void connect_client ( void )
{
	if(!is_client)
	{
		ClearIntList();
		ClearSerializedInterruptClientState();
		ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, MPClientMessage[0] );
			
		client = CreateSdlNetPeer();
		SdlNetEndpoint sd;
		bool b = client->Start(1, sd);

		//RPC's
		REGISTER_SDLNET_MESSAGE(client, recievePATH);
		REGISTER_SDLNET_MESSAGE(client, recieveADMIN);
		REGISTER_SDLNET_MESSAGE(client, recieveSTANCE);
		REGISTER_SDLNET_MESSAGE(client, recieveDIR);
		REGISTER_SDLNET_MESSAGE(client, recieveFIRE);
		REGISTER_SDLNET_MESSAGE(client, recieveHIT);
		REGISTER_SDLNET_MESSAGE(client, recieveHIRE);
		REGISTER_SDLNET_MESSAGE(client, recieveDISMISS);
		REGISTER_SDLNET_MESSAGE(client, recieveguiPOS);
		REGISTER_SDLNET_MESSAGE(client, recieveguiDIR);
		REGISTER_SDLNET_MESSAGE(client, recieveEndTurn);
		REGISTER_SDLNET_MESSAGE(client, recieveAI);
		REGISTER_SDLNET_MESSAGE(client, recieveSTOP);
		REGISTER_SDLNET_MESSAGE(client, recieveINTERRUPT);
		REGISTER_SDLNET_MESSAGE(client, recieveREADY);
		REGISTER_SDLNET_MESSAGE(client, recieveGUI);
		REGISTER_SDLNET_MESSAGE(client, recieveSETTINGS);
		REGISTER_SDLNET_MESSAGE(client, recieveDOWNLOADSTATUS);
		REGISTER_SDLNET_MESSAGE(client, recieveFILE_TRANSFER_SETTINGS);
		REGISTER_SDLNET_MESSAGE(client, recieveTEAMCHANGE);
		REGISTER_SDLNET_MESSAGE(client, recieveEDGECHANGE);
		REGISTER_SDLNET_MESSAGE(client, recieveMAPCHANGE);
		REGISTER_SDLNET_MESSAGE(client, recieveBULLET);
		REGISTER_SDLNET_MESSAGE(client, recieveGRENADE);
		REGISTER_SDLNET_MESSAGE(client, recieveGRENADERESULT);
		REGISTER_SDLNET_MESSAGE(client, recievePLANTEXPLOSIVE);
		REGISTER_SDLNET_MESSAGE(client, recieveDETONATEEXPLOSIVE);
		REGISTER_SDLNET_MESSAGE(client, recieveDISARMEXPLOSIVE);
		REGISTER_SDLNET_MESSAGE(client, recieveSPREADEFFECT);
		REGISTER_SDLNET_MESSAGE(client, recieveNEWSMOKEEFFECT);
		REGISTER_SDLNET_MESSAGE(client, recieveEXPLOSIONDAMAGE);
		REGISTER_SDLNET_MESSAGE(client, recieveSTATE);
		REGISTER_SDLNET_MESSAGE(client, recieveDEATH);
		REGISTER_SDLNET_MESSAGE(client, recievehitSTRUCT);
		REGISTER_SDLNET_MESSAGE(client, recievehitWINDOW);
		REGISTER_SDLNET_MESSAGE(client, recieveMISS);
		REGISTER_SDLNET_MESSAGE(client, resume_turn);
		REGISTER_SDLNET_MESSAGE(client, UpdateSoldierFromNetwork);
		REGISTER_SDLNET_MESSAGE(client, recieve_fireweapon);
		REGISTER_SDLNET_MESSAGE(client, recieve_door);
		REGISTER_SDLNET_MESSAGE(client, null_team);
		REGISTER_SDLNET_MESSAGE(client, gotoRT);
		REGISTER_SDLNET_MESSAGE(client, recieve_wipe);
		REGISTER_SDLNET_MESSAGE(client, recieve_heal);
		REGISTER_SDLNET_MESSAGE(client, awardINT);
		REGISTER_SDLNET_MESSAGE(client, recieveGAMEOVER);
		REGISTER_SDLNET_MESSAGE(client, recieveDISCONNECT);
		REGISTER_SDLNET_MESSAGE(client, recieveCHATMSG);
		REGISTER_SDLNET_MESSAGE(client, requestSETID);
		REGISTER_SDLNET_MESSAGE(client, recieveDISCONNECTREASON);
		//***
		
		if (b)
		{
			is_client=true;
		}
		else
		{ 
			ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[76]);
		}
			
		is_connected=false;
	}	
	
	//reconnect/connect
	if( !is_connected && !is_connecting)
	{
		ResetLegacyGrenadeSequenceState();
		gTacticalStatus.uiFlags&= (~SHOW_ALL_MERCS );

		memset( &readyteamreg , 0 , sizeof (int) * 10);
		//OJW - 20081204
		memset( client_names, 0, sizeof(client_names) );
		memset( client_ready, 0, sizeof(client_ready) );
		memset( client_teams, 0, sizeof(client_teams) );

		if (!gRandomStartingEdge)
			memset ( &client_edges,0,sizeof(int)*5);

		if (gRandomMercs)
			memset (random_mercs,0,sizeof(int)*7);

		memset( gMPPlayerStats,0,sizeof(player_stats)*5);
		memset ( &client_downloading,0,sizeof(int)*4);
		memset ( &client_progress,0,sizeof(int)*4);
		memset( &gszDisconnectReason,0,sizeof(CHAR16)*255);

		// ----------------------------
		// Read from ja2_mp.ini
		// ----------------------------
		char serverIP[30];

		CIniReader iniReader(JA2MP_INI_FILENAME);
		strncpy(serverIP, iniReader.ReadString(JA2MP_INI_INITIAL_SECTION,JA2MP_SERVER_IP, ""), 30);
		strncpy(cClientName, iniReader.ReadString(JA2MP_INI_INITIAL_SECTION,JA2MP_CLIENT_NAME, ""), 30);
		strncpy(cGameDataSyncDirectory, iniReader.ReadString(JA2MP_INI_INITIAL_SECTION,JA2MP_FILE_TRANSFER_DIRECTORY, "MULTIPLAYER/Servers/My Server"), 100);

		vfs::PropertyContainer props;
		props.initFromIniFile(JA2MP_INI_FILENAME);
		UINT16 serverPort = (UINT16)props.getIntProperty(JA2MP_INI_INITIAL_SECTION, JA2MP_SERVER_PORT, 60005);
			
		// ----------------------------
		// Save to global values
		// ----------------------------
		recieved_settings=0;
		recieved_transfer_settings=0;
		goahead = 0;
		numready = 0;
		readystage = 0;
		status = 0;
		is_game_started = false;
		TEAM = 0;
		isOwnTeamWipedOut = false;
		wiped=0;
		//disable cheating
		gubCheatLevel = 0;
		cMaxClients = 0;	//reset server only set settings.			
		cDamageMultiplier=0;
		cSameMercAllowed=0;
		cDisableSpectatorMode=0;

		if(is_server)
			strcpy(serverIP, "127.0.0.1" );

		//**********************
		//here some nifty little tweaks

		LaptopSaveInfo.guiNumberOfMercPaymentsInDays += 20;
		LaptopSaveInfo.gubLastMercIndex = LAST_MERC_ID;
		LaptopSaveInfo.ubLastMercAvailableId = 7;
		gGameExternalOptions.fEnableSlayForever	= 1;
		LaptopSaveInfo.gubPlayersMercAccountStatus = 4;
				
		// WANNE: This should fix the bug playing a "tilt" sound and showing the mini laptop graphic on the screen, when opening the laptop / option screen from map screen from map screen
		gfDontStartTransitionFromLaptop = TRUE;
										
		//**********************

		// WANNE: FILE TRANSFER: Build the absolut file transfer directory path for the client
		GetExecutableDirectory(client_executableDir);

		strcpy(client_fileTransferDirectoryPath, client_executableDir);
		strcat(client_fileTransferDirectoryPath, "\\");
		strcat(client_fileTransferDirectoryPath, cGameDataSyncDirectory);

		// WANNE: FILE TRANSFER
		client->AttachFileTransfer(fltClient);
		
		CHAR16 tmpMessage[512];
		swprintf( tmpMessage, MPClientMessage[1],serverIP );
		ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"%ls", tmpMessage); // we are connecting
		SetConnectScreenSubMessageW( tmpMessage );

		client->Connect(serverIP, serverPort);
		is_connecting = true;	
	}
	else if (is_connecting)
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[4] );
	}
	else if (is_connected)
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[3] );
	}
}

void client_packet ( void )
{	
	SdlNetEvent* p;

	if (is_client)
	{
		p = client->Poll();

		while(p)
		{
			// We got a packet, get the identifier with our handy function
			packetIdentifier = GetPacketIdentifier(p);
			
			// Check if this is a network message packet
			switch (packetIdentifier)
			{
				case SDLNET_DISCONNECTION_NOTIFICATION:
					  // Connection lost normally
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_DISCONNECTION_NOTIFICATION");
					is_connected=false;
					//OJW - 20081223
					//Gracefully notify and disconnect the client
					client->Release(p); // HandleClientConnectionLost shuts down the client
					HandleClientConnectionLost();
					//OJW - 2009
					return;
					break;
				case SDLNET_CONNECTION_ATTEMPT_FAILED:
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_CONNECTION_ATTEMPT_FAILED");
					is_connected=false;
					is_connecting=false;

					//OJW - 20081224
					CHAR16 msgString[512];
					// handle auto retry
					if (auto_retry && giNumTries > 0)
					{
						swprintf( msgString, MPClientMessage[49],giNumTries );
						ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"%ls", msgString); // we already tried once, let the user know we are retrying
						SetConnectScreenSubMessageW( msgString );
					}
					else
					{
						swprintf( msgString, MPClientMessage[50],giNumTries );
						ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, L"%ls", msgString); // we already tried once, let the user know we are retrying
						SetConnectScreenSubMessageW( msgString );
					}
					giNextRetryTime = guiBaseJA2NoPauseClock + 5000; // 5 seconds?
					break;
				case SDLNET_NO_FREE_INCOMING_CONNECTIONS:
					// Let the finite auto-retry policy advance instead of leaving
					// the full-engine host permanently stuck in is_connecting.
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_NO_FREE_INCOMING_CONNECTIONS");
					is_connected=false;
					is_connecting=false;
					giNextRetryTime = guiBaseJA2NoPauseClock + 5000;
					break;
				case SDLNET_CONNECTION_LOST:
					// Couldn't deliver a reliable packet - i.e. the other system was abnormally
					// terminated
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_CONNECTION_LOST");
					
					is_connected=false;
					//OJW - 20081223
					//Gracefully notify and disconnect the client
					client->Release(p); // HandleClientConnectionLost shuts down the client
					HandleClientConnectionLost();
					return;
					break;
				case SDLNET_CONNECTION_ACCEPTED:
					// This tells the client they have connected
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_CONNECTION_ACCEPTED");
					is_connected=true;
					is_connecting=false;

					if (is_server)
					{
						std::array<std::uint8_t,
							LegacyEmbeddedHostClaimBytes> hostClaim{};
						if (!CopyLegacyEmbeddedHostClaim(
								hostClaim.data(), hostClaim.size()) ||
							!client->SendMessage("claimEmbeddedHost",
								hostClaim.data(), hostClaim.size(),
								p->connection, false))
						{
							ScreenMsg(FONT_BEIGE, MSG_MPSYSTEM,
								L"Could not authenticate the embedded host loopback");
							client->CloseConnection(p->connection, true);
							is_connected = false;
							break;
						}
					}

					// WANNE: FILE TRANSFER: Send all the data that is needed for the file transfer to the client,
					// before the actual file transfer begins
					requestFILE_TRANSFER_SETTINGS();

					requestSETTINGS();
					break;
				case SDLNET_NEW_INCOMING_CONNECTION:
					//tells server client has connected
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"SDLNET_NEW_INCOMING_CONNECTION");
					break;
				default:
					ScreenMsg( FONT_BEIGE, MSG_MPSYSTEM, L"** a packet has been recieved for which i dont know what to do... **");
					break;
			}

			// We're done with the packet, get more :)
			client->Release(p);
			p = client->Poll();
		}

		// OJW - 20081223
		if (is_game_over)
		{
			if (guiBaseJA2NoPauseClock >= iScoreScreenTime)
			{
				send_gameover();
			}
		}

		// OJW - 20090203
		// Using the built in callback functions didnt work, so doing manually here
		if (bClosingChatBoxToStartGame)
		{
			if (guiBaseJA2NoPauseClock >= iCCStartGameTime)
			{
				bClosingChatBoxToStartGame = false;
				StartBattleChatBoxClosedCallback();
			}
		}
	}
}

unsigned char GetPacketIdentifier(SdlNetEvent *p)
{
	return !p || p->size == 0 ? 255 : p->data[0];
}


void client_disconnect (void)
{
	if (gMpSerializedInterruptActive) ClearIntList();
	ClearSerializedInterruptClientState();
	if(is_client)
	{
		ResetLegacyGrenadeSequenceState();
		client->DetachFileTransfer(fltClient);

		client->Shutdown(300);
		is_client = false;
		is_connected=false;
		is_connecting=false;
		
		fileTransferProgress = 0;
		allowlaptop=false;

		TEAM=0;	
		
		// clear local client cache
		memset(client_names,0,sizeof(char)*4*30);
		memset(client_edges,0,sizeof(int)*5);
		memset(client_ready,0,sizeof(int)*4);
		memset(client_teams,0,sizeof(int)*4);
		memset(gMPPlayerStats,0,sizeof(player_stats)*5);
		memset(random_mercs,0,sizeof(int)*7);
		memset ( &client_downloading,0,sizeof(int)*4);
		memset ( &client_progress,0,sizeof(int)*4);	

		// We're done with the network
		DestroySdlNetPeer(client);
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[77]);

		#ifdef JA2BETAVERSION
			MPDebugMsg( "client_disconnect()\n" );
		#endif
	}
	else
	{
		ScreenMsg( FONT_LTGREEN, MSG_MPSYSTEM, MPClientMessage[78]);
	}
}

//OJW - 20081204 - send a starting edge change to all the clients
void send_edgechange(int newedge)
{
	// <TODO> remove this godawful hack with a proper game status check
	if (can_edgechange())
	{
		edgechange_struct lan;

		lan.client_num = CLIENT_NUM;
		lan.newedge = newedge;

		client->SendMessage("sendEDGECHANGE", (const char*)&lan, sizeof(edgechange_struct), AnyConnection, true);

		// redraw the character list on the map screen
		fDrawCharacterList = true;
		fTeamPanelDirty = true;
		client_edges[CLIENT_NUM-1] =newedge;
		cStartingSectorEdge = newedge;
	}
	else
	{
		ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, gszMPMapscreenText[3]);
	}
}

bool can_edgechange()
{
	return (is_game_started != 1 && client_ready[CLIENT_NUM-1] == 0 && !allowlaptop && !gRandomStartingEdge);
}

//OJW - 20081204 - send a starting team change to all the clients
void send_teamchange(int newteam)
{
	// <TODO> remove this godawful hack with a proper game status check
	if (can_teamchange())
	{
		teamchange_struct lan;

		lan.client_num = CLIENT_NUM;
		lan.newteam = newteam;

		client->SendMessage("sendTEAMCHANGE", (const char*)&lan, sizeof(teamchange_struct), AnyConnection, true);

		// redraw the character list on the map screen
		fDrawCharacterList = true;
		fTeamPanelDirty = true;
		client_teams[lan.client_num-1] = lan.newteam;
		TEAM = newteam;
	}
	else
	{
		ScreenMsg( FONT_LTBLUE, MSG_MPSYSTEM, gszMPMapscreenText[4]);
	}
}

bool can_teamchange()
{
	bool isGeneralTeamchangeValid = (is_game_started != 1 && client_ready[CLIENT_NUM-1] == 0 && !allowlaptop);
	
	if (isGeneralTeamchangeValid && cGameType == MP_TYPE_TEAMDEATMATCH)
		return TRUE;
	else
		return FALSE;
}

// 20081222 - OJW
void StartScoreScreen( void )
{
	// pause game
	
	// set main screen as score screen
	LeaveTacticalScreen( MP_SCORE_SCREEN );
}

void ChatCallback( UINT8 ubResult )
{
	if (ubResult == MSG_BOX_RETURN_OK && wcscmp(gszChatBoxInputString,L"") > 0)
	{
		chat_msg cmsg;
		memset(&cmsg, 0, sizeof(cmsg));
		wchar_t szPlayerName[30];
		memset(szPlayerName,0,30*sizeof(wchar_t));
		mbstowcs( szPlayerName,cClientName,30);

		cmsg.bToAll = gbChatSendToAll;
		// PORTABLE WIRE FORMAT (H15): format into a wchar_t buffer, then narrow to fixed-width
		// UTF-16LE for the wire so the byte layout is identical on every platform.
		wchar_t szChat[512];
		szChat[0] = L'\0';
		if (cGameType==MP_TYPE_TEAMDEATMATCH && !cmsg.bToAll)
			swprintf(szChat,MPClientMessage[56], szPlayerName, gszChatBoxInputString);
		else
			swprintf(szChat,MPClientMessage[52], szPlayerName, gszChatBoxInputString);
		MPTextToWire(cmsg.msg, 512, szChat);
		cmsg.client_num = CLIENT_NUM;

		// notify all of the chat message
		client->SendMessage("sendCHATMSG", (const char*)&cmsg, sizeof(chat_msg), AnyConnection, true);
	}

	memset(gszMsgBoxInputString,0,sizeof(gszMsgBoxInputString));
}

void OpenChatMsgBox( void )
{
	DoChatBox((GetCurrentScreen() == GAME_SCREEN? true : false),gzMPChatboxText[1],GetCurrentScreen(),ChatCallback,NULL);
}
