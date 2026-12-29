// The ordinary single-player game, played without a window on installed data: the main
// menu, a new game, four hired mercs, the landing in Omerta, the battle there, a quick
// save and a quick load in its middle, and on to its end. It wraps the real game loop and
// uses the player's own keys and the calls behind the mouse; only the mercs are made tough
// enough to win. Run it with tests/installed_single_player.py.
// With JA2_SINGLE_PLAYER_PANELS=<soldier> it only loads the game in the quick-save slot and
// makes a screenshot of the team panel and one of that merc's panel, for
// tests/full_engine_coop_installed_stock_panels.py.
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "types.h"
#include "gameloop.h"
#include "screenids.h"
#include "GameSettings.h"
#include "Animation Control.h"
#include "Game Clock.h"
#include "Handle Items.h"
#include "Handle UI.h"
#include "TeamTurns.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "HelpScreen.h"
#include "LaptopSave.h"
#include "laptop.h"
#include "Merc Hiring.h"
#include "Overhead.h"
#include "SoldierRepository.h"
#include "Simulation Commands.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "strategicmap.h"
#include "strategic.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalActorEmploymentTypes.h"
#include "Weapons.h"
#include "opplist.h"
#include "Button System.h"
#include "Interface.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Radar Screen.h"
#include "renderworld.h"
#include "video.h"
#include "installed_gallery.h"

extern INT32 iSMPanelButtons[NUM_SM_BUTTONS];
extern INT32 iTEAMPanelButtons[NUM_TEAM_BUTTONS];

extern BOOLEAN gfProgramIsRunning;
extern BOOLEAN gfLoadGameUponEntry;
extern BOOLEAN gbSaveGameArray[], gfStartedFadingOut; // Ja2/SaveLoadScreen.cpp
extern BOOLEAN gfInMsgBox; // Ja2/MessageBoxScreen.cpp
extern INT32 gbSelectedSaveLocation;
extern SoldierID gubNewPanelParam;

extern BOOLEAN gfPauseDueToPlayerGamePause; // Strategic/Game Clock.cpp
extern INT32 giUIMessageOverlay; // Tactical/Interface.cpp: stock's box in the middle of the battle
extern BOOLEAN gfUIInterfaceSetBusy; // Tactical/Handle UI.cpp
extern UIKEYBOARD_HOOK gUIKeyboardHook;
BOOLEAN IsTheInterfaceFastHelpTextActive( void ); // Strategic/Map Screen Interface.cpp

namespace
{
using Clock = std::chrono::steady_clock;

void Say(const std::string& text)
{
	static const auto begin = Clock::now();
	std::printf("[single player] %4lld s  %s\n",
		static_cast<long long>(std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - begin).count()), text.c_str());
	std::fflush(stdout);
}

void Press(SDL_Keycode key, SDL_Scancode scancode, SDL_Keymod mod = SDL_KMOD_NONE)
{
	SDL_SetModState(mod);
	for (const bool down : {true, false})
	{
		SDL_Event event{};
		event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
		event.key.key = key;
		event.key.scancode = scancode;
		event.key.mod = mod;
		event.key.down = down;
		SDL_PushEvent(&event);
	}
}

template <class Visit> void EachOf(int team, Visit visit)
{
	for (SoldierID id = gTacticalStatus.Team[team].bFirstID; id <= gTacticalStatus.Team[team].bLastID; ++id)
		if (auto* const actor = GetJa2SoldierRepository().resolve(id); actor && actor->roster().active() &&
			actor->vitals().health() > 0 && !(actor->status().flags() & (SOLDIER_DEAD | SOLDIER_VEHICLE)))
			visit(*actor);
}

int Count(int team)
{
	int count = 0;
	EachOf(team, [&](TacticalActor& actor) { count += actor.roster().inSector() != FALSE; });
	return count;
}

// What a save has to bring back.
struct Picture
{
	std::uint32_t second = 0;
	int enemies = 0, balance = 0;
	std::array<std::array<int, 4>, 8> mercs{};
	bool operator==(const Picture&) const = default;
};

Picture Take()
{
	Picture picture;
	picture.second = GetWorldTotalSeconds();
	picture.enemies = Count(ENEMY_TEAM);
	picture.balance = LaptopSaveInfo.iCurrentBalance;
	std::size_t at = 0;
	EachOf(OUR_TEAM, [&](TacticalActor& merc) {
		if (at < picture.mercs.size())
			picture.mercs[at++] = {int(merc.identity().profile()), int(merc.position().gridNo()), int(merc.vitals().health()),
				int(merc.actionPoints().current())};
	});
	return picture;
}

class Player
{
public:
	void Poll()
	{
		const auto now = Clock::now();
		if (!gfProgramIsRunning || now < next_) return;
		if (now - told_ > std::chrono::seconds(20))
		{
			told_ = now;
			Say("at screen " + std::to_string(GetCurrentScreen()) + " team " + std::to_string(GetJa2TacticalCurrentTeam()) +
				" pending " + std::to_string(GetJa2PendingTacticalCombatActions()) + " turn based " +
				std::to_string(IsJa2TacticalTurnBasedCombat()) + " shots " + std::to_string(shots_) + " enemies " + std::to_string(Count(ENEMY_TEAM)) +
				// What stock's D (end turn) needs: nothing held, panel buttons on, the Done button enabled.
				" held " + std::to_string(gpItemPointer != nullptr) + " buttons off " + std::to_string(gfDisableTacticalPanelButtons != FALSE) +
				" done " + std::to_string(DoneEnabled()) + " acted " + std::to_string(lastActed_) +
				// What else can take the key or undo the end of the turn.
				" mode " + std::to_string(gCurrentUIMode) + " event " + std::to_string(guiCurrentEvent) + " override " +
				std::to_string(guiPendingOverrideEvent) + " locked " + std::to_string(gfUIInterfaceSetBusy != FALSE) + " speech key " +
				std::to_string(gfUIWaitingForUserSpeechAdvance != FALSE) + " help " + std::to_string(IsTheInterfaceFastHelpTextActive() != FALSE) +
				" message " + std::to_string(giUIMessageOverlay) + " hook " + std::to_string(gUIKeyboardHook != nullptr) + " paused " +
				std::to_string(gfPauseDueToPlayerGamePause != FALSE) + " bandage " + std::to_string(gTacticalStatus.fAutoBandageMode != FALSE) +
				" out of turn " + std::to_string(gubOutOfTurnPersons) + " interrupt " + std::to_string(gTacticalStatus.fInterruptOccurred != FALSE));
			EachOf(OUR_TEAM, [](TacticalActor& merc) {
				Say("  merc " + std::to_string(merc.identity().id().i) + " tile " + std::to_string(merc.position().gridNo()) + " life " +
					std::to_string(merc.vitals().health()) + " breath " + std::to_string(merc.vitals().breath()) + " points " +
					std::to_string(merc.actionPoints().current()) + " animation " + std::to_string(merc.animationPlayback().state()) +
					" busy " + std::to_string(merc.animationActivity().nonInterruptible()));
			});
		}
		next_ = now + std::chrono::milliseconds(250);
		const UINT32 screen = GetCurrentScreen();
		if (screen != screen_)
		{
			screen_ = screen;
			Say("screen " + std::to_string(screen));
		}
		switch (screen)
		{
			case MAINMENU_SCREEN:
				if (!begun_ && panels_)
				{
					// The menu forgets the wish below when it makes its buttons, in its first frame.
					if (!std::exchange(menuSeen_, true)) { Wait(1500); break; }
					// The menu's "continue", straight into the quick save.
					begun_ = true;
					gGameSettings.bLastSavedGameSlot = 0;
					SaveGameSettings(); // The menu reads the settings file again on the way.
					gfLoadGameUponEntry = TRUE;
					Press(SDLK_C, SDL_SCANCODE_C);
					Wait(2000);
				}
				if (!begun_) { begun_ = true; Press(SDLK_N, SDL_SCANCODE_N); Wait(2000); }
				break;
			case GAME_INIT_OPTIONS_SCREEN: case MSG_BOX_SCREEN:
				Press(SDLK_RETURN, SDL_SCANCODE_RETURN); Wait(1000);
				break;
			case INTRO_SCREEN:
				Press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE); Wait(1000);
				break;
			case SAVE_LOAD_SCREEN:
				if (!panels_ || loadTries_++ < 40) break;
				Say("the quick save was not loaded: wish " + std::to_string(gfLoadGameUponEntry) + " file " +
					std::to_string(gbSaveGameArray[0]) + " picked " + std::to_string(gbSelectedSaveLocation) + " fading " +
					std::to_string(gfStartedFadingOut) + " box " + std::to_string(gfInMsgBox));
				gfProgramIsRunning = FALSE;
				break;
			case LAPTOP_SCREEN: Laptop(); break;
			case MAP_SCREEN:
				if (!panels_) { Map(); break; }
				// The server's save opens on the map: stock's Esc goes to the sector.
				Press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
				Wait(2000);
				break;
			case GAME_SCREEN:
				if (panels_) Panels(); else Tactical();
				break;
			default: break;
		}
	}

private:
	void Wait(int milliseconds) { next_ = Clock::now() + std::chrono::milliseconds(milliseconds); }

	void Laptop()
	{
		if (!hired_)
		{
			hired_ = true;
			int count = 0;
			for (unsigned profile = 0; profile < 40 && count < 4; ++profile)
			{
				const auto& merc = gMercProfiles[profile];
				if (merc.Type != PROFILETYPE_AIM || merc.bMercStatus != MERC_OK || merc.ubBodyType > REGFEMALE ||
					!IsMercHireable(static_cast<UINT8>(profile))) continue;
				MERC_HIRE_STRUCT hire{};
				hire.ubProfileID = static_cast<UINT8>(profile);
				hire.iTotalContractLength = 7;
				hire.sSectorX = gsMercArriveSectorX; hire.sSectorY = gsMercArriveSectorY;
				hire.fUseLandingZoneForArrival = TRUE;
				hire.ubInsertionCode = INSERTION_CODE_ARRIVING_GAME;
				hire.uiTimeTillMercArrives = GetMercArrivalTimeOfDay();
				count += HireMerc(&hire) == MERC_HIRE_OK;
			}
			Say("hired " + std::to_string(count));
			Wait(1500);
			return;
		}
		HandleLapTopESCKey();
		Wait(1500);
	}

	void Map()
	{
		if (!hired_ || fought_) return;
		// The player's plus key: time runs faster, until the helicopter lands.
		if (!IsJa2TacticalWorldLoaded() && !IsTimeBeingCompressed())
		{
			Press(SDLK_EQUALS, SDL_SCANCODE_EQUALS, SDL_KMOD_SHIFT);
			StartTimeCompression();
			Wait(1500);
		}
	}

	// Each panel gets three seconds to open its faces before its picture is taken.
	void Panels()
	{
		// Stock's help lies over the sector at the first visit.
		if (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE)
		{
			Press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
			Wait(1500);
			return;
		}
		const SoldierID merc{static_cast<UINT16>(std::atoi(panels_))};
		const auto show = [&](UINT8 panel) {
			gfSwitchPanel = TRUE;
			gbNewPanel = panel;
			gubNewPanelParam = merc;
			Wait(3000);
		};
		const auto take = [](const char* panel, INT16 radarX, INT16 radarY) {
			PrintScreen();
			Say(std::string("picture ") + panel + ": top " + std::to_string(gsVIEWPORT_WINDOW_END_Y) + " size " +
				std::to_string(SCREEN_WIDTH) + "x" + std::to_string(SCREEN_HEIGHT) + " radar " + std::to_string(radarX) + "," +
				std::to_string(radarY) + "," + std::to_string(RADAR_WINDOW_WIDTH) + "," + std::to_string(RADAR_WINDOW_HEIGHT));
		};
		switch (picture_++)
		{
			case 0: Wait(4000); break;
			case 1: SelectSoldier(merc, FALSE, TRUE); show(TEAM_PANEL); break;
			case 2: take("team", RADAR_WINDOW_TM_X, RADAR_WINDOW_TM_Y); Wait(1500); break;
			case 3: show(SM_PANEL); break;
			case 4: take("merc", RADAR_WINDOW_SM_X, RADAR_WINDOW_SM_Y); Wait(1500); break;
			default: gfProgramIsRunning = FALSE; break;
		}
	}

	void Tactical()
	{
		if (!landed_)
		{
			if (Count(OUR_TEAM) < 4 || Count(ENEMY_TEAM) == 0) return;
			landed_ = true;
			Say("landed: mercs " + std::to_string(Count(OUR_TEAM)) + " enemies " + std::to_string(Count(ENEMY_TEAM)));
		}
		if (loading_)
		{
			const Picture now = Take();
			loading_ = false;
			loaded_ = true;
			Say(std::string("loaded: ") + (now == saved_ ? "as it was saved" : "DIFFERENT"));
			if (!(now == saved_))
				for (std::size_t i = 0; i < now.mercs.size(); ++i)
					Say("  merc " + std::to_string(saved_.mercs[i][0]) + " tile " + std::to_string(saved_.mercs[i][1]) + "/" +
						std::to_string(now.mercs[i][1]) + " life " + std::to_string(saved_.mercs[i][2]) + "/" + std::to_string(now.mercs[i][2]) +
						" points " + std::to_string(saved_.mercs[i][3]) + "/" + std::to_string(now.mercs[i][3]));
			Wait(1500);
			return;
		}
		const int enemies = Count(ENEMY_TEAM);
		if (enemies == 0 && !fought_)
		{
			fought_ = true;
			Say("won: turns " + std::to_string(turns_) + " shots " + std::to_string(shots_) + " mercs " + std::to_string(Count(OUR_TEAM)));
			gfProgramIsRunning = FALSE;
			return;
		}
		if (GetJa2PendingTacticalCombatActions() != 0) return;
		const bool turnBased = IsJa2TacticalTurnBasedCombat();
		if (turnBased && GetJa2TacticalCurrentTeam() != gbPlayerNum) { myTurn_ = false; return; }
		// The turn of a last enemy can be over between two looks.
		const std::uint64_t serial = GetJa2TacticalWorldAdapter().liveTurnIdentity().serial;
		if (turnBased && (!myTurn_ || serial != turnSerial_))
		{
			myTurn_ = true; turnSerial_ = serial; ++turns_;
			triedAt_.fill(-1); walkedAt_.fill(-1);
			Fit();
			Say("turn " + std::to_string(turns_) + ": mercs " + std::to_string(Count(OUR_TEAM)) + " enemies " + std::to_string(enemies));
			if (turns_ == 3 && !loaded_)
			{
				saved_ = Take();
				Say("quick save");
				Press(SDLK_S, SDL_SCANCODE_S, SDL_KMOD_ALT);
				saving_ = true;
				Wait(4000);
				return;
			}
		}
		if (saving_)
		{
			saving_ = false;
			// Something has to change, or a load that does nothing would pass.
			EachOf(OUR_TEAM, [](TacticalActor& merc) { merc.vitals().health() = merc.vitals().health() - 1; });
			Say("quick load");
			Press(SDLK_L, SDL_SCANCODE_L, SDL_KMOD_ALT);
			loading_ = true;
			Wait(6000);
			return;
		}
		lastActed_ = Act();
		if (!lastActed_ && turnBased)
		{
			Press(SDLK_D, SDL_SCANCODE_D);
			Wait(1000);
		}
	}

	static int DoneEnabled()
	{
		const auto enabled = [](INT32 index) {
			const GUI_BUTTON* button = GetButtonPtr(index);
			return button && (button->uiFlags & BUTTON_ENABLED);
		};
		if (gsCurInterfacePanel == SM_PANEL) return enabled(iSMPanelButtons[SM_DONE_BUTTON]) ? 1 : 0;
		if (gsCurInterfacePanel == TEAM_PANEL) return enabled(iTEAMPanelButtons[TEAM_DONE_BUTTON]) ? 1 : 0;
		return -1;
	}

	// The mercs get a good rifle and a veteran's skills, and are fit at the start of a turn.
	void Fit()
	{
		EachOf(OUR_TEAM, [](TacticalActor& merc) {
			auto& gun = merc.inventory()[HANDPOS];
			if (OBJECTTYPE rifle; gun.usItem != FNFAL && CreateItem(FNFAL, 100, &rifle))
			{
				DeleteObj(&merc.inventory()[SECONDHANDPOS]);
				gun = rifle;
				merc.statistics().marksmanship() = merc.statistics().agility() = merc.statistics().dexterity() = 95;
				merc.statistics().experienceLevel() = 8;
			}
			if (gun.usItem == FNFAL) gun[0]->data.gun.ubGunShotsLeft = GetMagSize(&gun);
			merc.vitals().health() = merc.vitals().maximumHealth();
			merc.vitals().bleeding() = 0;
			merc.vitals().breath() = merc.vitals().maximumBreath();
			merc.vitals().breathReduction() = 0; // as stock's full restore: deductions recompute breath from it
		});
	}

	// One order, as the mouse gives it: a shot at somebody seen, or a walk towards the nearest.
	bool Act()
	{
		bool acted = false;
		EachOf(OUR_TEAM, [&](TacticalActor& merc) {
			if (acted || !merc.roster().inSector() || merc.vitals().health() < OKLIFE || merc.vitals().breath() < OKBREATH ||
				(gAnimControl[merc.animationPlayback().state()].uiFlags & (ANIM_MOVING | ANIM_FIRE | ANIM_NONINTERRUPT))) return;
			if (merc.animationActivity().nonInterruptible()) { acted = true; return; }
			TacticalActor* nearest = nullptr; bool seen = false; int best = 1 << 30;
			EachOf(ENEMY_TEAM, [&](TacticalActor& enemy) {
				if (!enemy.roster().inSector()) return;
				const bool sees = merc.awareness().opponentKnowledge()[enemy.identity().id()] == SEEN_CURRENTLY;
				const int range = PythSpacesAway(merc.position().gridNo(), enemy.position().gridNo());
				if ((sees && !seen) || (sees == seen && range < best)) { nearest = &enemy; seen = sees; best = range; }
			});
			if (!nearest) return;
			const auto who = merc.identity().id().i;
			const bool turnBased = IsJa2TacticalTurnBasedCombat();
			if (seen && merc.actionPoints().current() != triedAt_[who % 8])
			{
				triedAt_[who % 8] = merc.actionPoints().current();
				if (HandleItem(&merc, nearest->position().gridNo(), nearest->position().level(), merc.inventory()[HANDPOS].usItem, TRUE) == ITEM_HANDLE_OK)
				{ ++shots_; acted = true; Wait(1500); return; }
			}
			if (!seen && (!turnBased || merc.actionPoints().current() != walkedAt_[who % 8]))
			{
				walkedAt_[who % 8] = merc.actionPoints().current();
				INT32 goal = merc.position().gridNo();
				const INT32 there = nearest->position().gridNo();
				// A part of the way, so that nobody runs into the middle of them.
				const int steps = (std::min)(best, turnBased ? 4 : 10);
				const int dx = there % WORLD_COLS - goal % WORLD_COLS, dy = there / WORLD_COLS - goal / WORLD_COLS;
				const int longest = (std::max)(1, (std::max)(std::abs(dx), std::abs(dy)));
				goal += dx * steps / longest + dy * steps / longest * WORLD_COLS;
				// Another tile near it every turn: the straight one may be a wall.
				if (turnBased) goal += (turns_ + who) % 5 - 2 + ((turns_ + who) / 5 % 5 - 2) * WORLD_COLS;
				if (TryDispatchMoveToGridCommandNow(GetJa2TacticalEntityId(merc), goal, WALKING, false, false))
				{ acted = true; Wait(700); }
			}
		});
		return acted;
	}

	const char* const panels_ = std::getenv("JA2_SINGLE_PLAYER_PANELS");
	int picture_ = 0;
	Clock::time_point next_{}, told_{};
	UINT32 screen_ = 0xffffffff;
	int loadTries_ = 0;
	bool menuSeen_ = false;
	bool begun_ = false, hired_ = false, landed_ = false, fought_ = false, myTurn_ = false, lastActed_ = false;
	bool saving_ = false, loading_ = false, loaded_ = false;
	int turns_ = 0, shots_ = 0;
	std::array<int, 8> triedAt_{}, walkedAt_{};
	std::uint64_t turnSerial_ = 0;
	Picture saved_;
};
}

// sgp.cpp is compiled for the installed-data tests with GameLoop=FullEngineCoopInstalledTestGameLoop.
void FullEngineCoopInstalledTestGameLoop()
{
	GameLoop();
	// The picture gallery plays by itself, line by line (tests/full_engine_coop_installed_gallery.py).
	if (static const bool gallery = std::getenv("JA2_INSTALLED_GALLERY") != nullptr; gallery)
	{
		InstalledGallery::StageFrame(true);
		InstalledGallery::ViewFrame();
		return;
	}
	static Player player;
	player.Poll();
}
