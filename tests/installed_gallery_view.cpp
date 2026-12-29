// The picture gallery's eyes and hands, the same in the single-player game and in the co-op client: the
// mouse and the keys go in as SDL events, as a player's do, and the picture is the game's own screenshot.
// Places on the screen come from stock's own layout, never from what the co-op client keeps for itself, so
// both sides are pressed at the same points. See installed_gallery.h.
#include "installed_gallery.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <functional>

#include "types.h"
#include "AimWebsiteLayout.h"
#include "BobbyRayLayout.h"
#include "Button System.h"
#include "Dialogue Control.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Interface.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "LaptopSave.h"
#include "Map Screen Interface Border.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Bottom.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface Map Inventory.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "TacticalWorldAdapter.h"
#include "aim.h"
#include "gameloop.h"
#include "input.h"
#include "interface Dialogue.h"
#include "laptop.h"
#include "local.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "overhead map.h"
#include "renderworld.h"
#include "screenids.h"
#include "video.h"
#include "vsurface.h"

extern BOOLEAN gfInOpenDoorMenu;		// Tactical/Interface.cpp
extern BOOLEAN gfInItemPickupMenu;		// Tactical/Interface Items.cpp
extern BOOLEAN fShowInventoryFlag;		// Strategic/Map Screen Interface.cpp
extern INV_REGION_DESC gSMInvPocketXY[NUM_INV_SLOTS];	// Tactical/Interface Panels.cpp
extern INV_REGIONS gSMInvData[NUM_INV_SLOTS];			// Tactical/Interface Items.cpp
extern INT16 sTEAMFacesXY[];
extern int SM_SELMERC_FACE_X, SM_SELMERC_FACE_Y, SM_SELMERC_FACE_WIDTH, SM_SELMERC_FACE_HEIGHT;
BOOLEAN InitializeSMPanelCoordsNew();
BOOLEAN InitializeSMPanelCoordsOld();
BOOLEAN InitializeTEAMPanelCoords();
extern UILayout_Map UI_MAP;				// Strategic/mapscreen.cpp
extern UILayout_CharList UI_CHARLIST;
extern int UI_CHARINV_REGION_X, UI_CHARINV_REGION_Y;
extern BOOLEAN fNewMailFlag, fDeleteMailFlag;	// Laptop/email.cpp
extern BOOLEAN fErrorFlag;				// Laptop/laptop.cpp

namespace InstalledGallery
{
namespace
{
using Clock = std::chrono::steady_clock;

// The hands: one step after the other, each some frames after the one before, because stock looks at the
// buttons once a frame and asks how long they are held.
struct Step { int milliseconds; std::function<void()> act; };
std::deque<Step> steps;
Clock::time_point due{};

void Then(int milliseconds, std::function<void()> act)
{
	if (steps.empty()) due = Clock::now() + std::chrono::milliseconds(milliseconds);
	steps.push_back({milliseconds, std::move(act)});
}

void PushMotion(int x, int y)
{
	SDL_Event event{};
	event.type = SDL_EVENT_MOUSE_MOTION;
	event.motion.x = static_cast<float>(x);
	event.motion.y = static_cast<float>(y);
	SDL_PushEvent(&event);
}

void PushButton(bool right, bool down, int x, int y)
{
	SDL_Event event{};
	event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	event.button.button = right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
	event.button.down = down;
	event.button.clicks = 1;
	event.button.x = static_cast<float>(x);
	event.button.y = static_cast<float>(y);
	SDL_PushEvent(&event);
}

struct Key { SDL_Keycode key = 0; SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN; SDL_Keymod mod = SDL_KMOD_NONE; };

void PushKey(const Key& key, bool down)
{
	SDL_Event event{};
	event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	event.key.key = key.key;
	event.key.scancode = key.scancode;
	event.key.mod = key.mod;
	event.key.down = down;
	SDL_PushEvent(&event);
}

bool FindKey(std::string_view name, Key& key)
{
	struct Named { std::string_view name; SDL_Keycode key; SDL_Scancode scancode; };
	static constexpr std::array named{
		Named{"ESC", SDLK_ESCAPE, SDL_SCANCODE_ESCAPE}, Named{"ENTER", SDLK_RETURN, SDL_SCANCODE_RETURN},
		Named{"SPACE", SDLK_SPACE, SDL_SCANCODE_SPACE}, Named{"TAB", SDLK_TAB, SDL_SCANCODE_TAB},
		Named{"BACKSPACE", SDLK_BACKSPACE, SDL_SCANCODE_BACKSPACE}, Named{"INSERT", SDLK_INSERT, SDL_SCANCODE_INSERT},
		Named{"DELETE", SDLK_DELETE, SDL_SCANCODE_DELETE}, Named{"HOME", SDLK_HOME, SDL_SCANCODE_HOME},
		Named{"END", SDLK_END, SDL_SCANCODE_END}, Named{"PAGEUP", SDLK_PAGEUP, SDL_SCANCODE_PAGEUP},
		Named{"PAGEDOWN", SDLK_PAGEDOWN, SDL_SCANCODE_PAGEDOWN}, Named{"LEFT", SDLK_LEFT, SDL_SCANCODE_LEFT},
		Named{"RIGHT", SDLK_RIGHT, SDL_SCANCODE_RIGHT}, Named{"UP", SDLK_UP, SDL_SCANCODE_UP},
		Named{"DOWN", SDLK_DOWN, SDL_SCANCODE_DOWN}, Named{"F1", SDLK_F1, SDL_SCANCODE_F1},
		Named{"F2", SDLK_F2, SDL_SCANCODE_F2}, Named{"F3", SDLK_F3, SDL_SCANCODE_F3},
		Named{"F4", SDLK_F4, SDL_SCANCODE_F4}, Named{"F5", SDLK_F5, SDL_SCANCODE_F5},
		Named{"F6", SDLK_F6, SDL_SCANCODE_F6}};
	for (const Named& one : named)
		if (one.name == name) { key.key = one.key; key.scancode = one.scancode; return true; }
	if (name.size() != 1 || name[0] <= ' ' || name[0] > '~') return false;
	// sdl_input.cpp takes a printable key by its character; only letters have a case, from Shift.
	const char letter = name[0];
	key.key = static_cast<SDL_Keycode>(letter >= 'A' && letter <= 'Z' ? letter + ('a' - 'A') : letter);
	if (letter >= 'A' && letter <= 'Z') key.mod = SDL_KMOD_SHIFT;
	return true;
}

// Shift, Ctrl and Alt go down before the key and up after it: the event carries them, but the map screen asks
// _KeyDown, which only their own key sets.
void PushModifiers(SDL_Keymod mod, bool down)
{
	struct Held { SDL_Keymod mod; Key key; };
	static constexpr std::array held{Held{SDL_KMOD_LSHIFT, {SDLK_LSHIFT, SDL_SCANCODE_LSHIFT}},
		Held{SDL_KMOD_LCTRL, {SDLK_LCTRL, SDL_SCANCODE_LCTRL}}, Held{SDL_KMOD_LALT, {SDLK_LALT, SDL_SCANCODE_LALT}}};
	if (down) SDL_SetModState(mod);
	for (Held one : held)
		if (mod & one.mod) { one.key.mod = down ? mod : SDL_KMOD_NONE; PushKey(one.key, down); }
	if (!down) SDL_SetModState(SDL_KMOD_NONE);
}

// Shift, Ctrl and Alt by name.
SDL_Keymod Modifiers(Words& words, SDL_Keymod mod = SDL_KMOD_NONE)
{
	for (auto word = words.next(); !word.empty(); word = words.next())
		mod = static_cast<SDL_Keymod>(mod | (word == "SHIFT" ? SDL_KMOD_LSHIFT : word == "CTRL" ? SDL_KMOD_LCTRL :
			word == "ALT" ? SDL_KMOD_LALT : SDL_KMOD_NONE));
	return mod;
}

void Done(std::uint64_t request)
{
	Answer(request, "done", ",\"mouse\":[" + std::to_string(gusMouseXPos) + "," + std::to_string(gusMouseYPos) + "]");
}

std::string Ascii(const CHAR16* text)
{
	std::string plain;
	for (; text != nullptr && *text != 0 && plain.size() < 60; ++text)
		plain.push_back(*text == '"' || *text == '\\' || *text < ' ' ? ' ' : *text > '~' ? '?' : static_cast<char>(*text));
	return plain;
}

std::string Box(int left, int top, int right, int bottom)
{
	return "[" + std::to_string(left) + "," + std::to_string(top) + "," + std::to_string(right) + "," + std::to_string(bottom) + "]";
}

const char* ScreenName()
{
	switch (GetCurrentScreen())
	{
		case MAINMENU_SCREEN: return "menu";
		case GAME_INIT_OPTIONS_SCREEN: return "new_game";
		case INTRO_SCREEN: return "intro";
		case MSG_BOX_SCREEN: return "box";
		case LAPTOP_SCREEN: return "laptop";
		case INIT_SCREEN:	// the co-op client draws the strategic map there
		case MAP_SCREEN: return "map";
		case GAME_SCREEN: return "tactical";
		case OPTIONS_SCREEN: return "options";
		case SAVE_LOAD_SCREEN: return "save";
		case SHOPKEEPER_SCREEN: return "shop";
		case FADE_SCREEN: return "fade";
		case ERROR_SCREEN: return "error";
		default: return "other";
	}
}

const char* PageName()
{
	if (GetCurrentScreen() != LAPTOP_SCREEN) return "";
	switch (guiCurrentLaptopMode)
	{
		case LAPTOP_MODE_NONE: return "desktop";
		case LAPTOP_MODE_EMAIL: return "mail";
		case LAPTOP_MODE_FINANCES: return "finances";
		case LAPTOP_MODE_PERSONNEL: return "personnel";
		case LAPTOP_MODE_WWW: return "web";
		case LAPTOP_MODE_AIM: return "aim";
		case LAPTOP_MODE_AIM_MEMBERS_SORTED_FILES: return "aim_list";
		case LAPTOP_MODE_AIM_MEMBERS: return "aim_member";
		case LAPTOP_MODE_MERC: return "merc";
		case LAPTOP_MODE_BOBBY_R: return "bobby";
		case LAPTOP_MODE_BOBBY_R_GUNS: return "bobby_guns";
		default: return "other";
	}
}

// What is on the screen now, as far as stock itself knows it. The co-op client draws some panels from the
// server's state, and stock's flags then stay off: the picture decides there (G_CELLS).
void Look(std::uint64_t request)
{
	int regions = 0;
	for (const MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region != nullptr; region = region->next)
		regions += (region->uiFlags & MSYS_REGION_ENABLED) != 0;
	std::string body;
	const auto say = [&body](const char* name, long long value) { body += std::string(",\"") + name + "\":" + std::to_string(value); };
	const auto flag = [&body](const char* name, bool value) { body += std::string(",\"") + name + "\":" + (value ? "true" : "false"); };
	const bool loaded = IsJa2TacticalWorldLoaded();
	body += std::string(",\"screen\":\"") + ScreenName() + "\"";
	say("width", SCREEN_WIDTH);
	say("height", SCREEN_HEIGHT);
	say("regions", regions);
	flag("busy", !steps.empty());
	flag("loaded", loaded);
	flag("turn_based", loaded && IsJa2TacticalTurnBasedCombat());
	say("team", GetJa2TacticalCurrentTeam());
	say("pending", GetJa2PendingTacticalCombatActions());
	flag("talking", DialogueActive() || !DialogueQueueIsEmpty());
	body += std::string(",\"panel\":\"") + (gsCurInterfacePanel == TEAM_PANEL ? "team" : "merc") + "\"";
	say("selected", gusSelectedSoldier.i);
	flag("top_bar", gTacticalStatus.combatUI.fInTopMessage != FALSE);
	flag("item_box", InItemDescriptionBox() != FALSE);
	flag("pickup_menu", gfInItemPickupMenu != FALSE);
	flag("door_menu", gfInOpenDoorMenu != FALSE);
	flag("move_menu", gfInMovementMenu != FALSE);
	flag("talk_panel", gfInTalkPanel != FALSE);
	flag("overhead", InOverheadMap() != FALSE);
	flag("prebattle", gfPreBattleInterfaceActive != FALSE);
	say("map_merc", bSelectedInfoChar);
	flag("map_inventory", fShowInventoryFlag != FALSE);
	flag("sector_items", fShowMapInventoryPool != FALSE);
	flag("assign_menu", fShowAssignmentMenu != FALSE);
	flag("contract_menu", fShowContractMenu != FALSE);
	flag("plotting", GetSelectedDestChar() != -1);
	flag("map_towns", fShowTownFlag != FALSE);
	flag("map_teams", fShowTeamFlag != FALSE);
	flag("map_items", fShowItemsFlag != FALSE);
	body += std::string(",\"laptop\":\"") + PageName() + "\"";
	flag("bookmarks", gfShowBookmarks != FALSE);
	flag("laptop_box", fNewMailFlag || fDeleteMailFlag || fErrorFlag);
	say("minute", GetWorldTotalMin());
	body += ",\"mouse\":[" + std::to_string(gusMouseXPos) + "," + std::to_string(gusMouseYPos) + "]";
	Answer(request, "look", body);
}

// One byte for each of 32 by 24 parts of the picture, so that the gallery sees where it changed.
void Cells(std::uint64_t request)
{
	constexpr int Columns = 32, Rows = 24;
	UINT32 pitch = 0;
	const BYTE* const pixels = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (pixels == nullptr) { Refuse(request, "the frame buffer cannot be read"); return; }
	std::string digits;
	for (int row = 0; row < Rows; ++row)
		for (int column = 0; column < Columns; ++column)
		{
			std::uint32_t hash = 2166136261u;
			for (int y = row * SCREEN_HEIGHT / Rows; y < (row + 1) * SCREEN_HEIGHT / Rows; ++y)
			{
				const auto* const line = reinterpret_cast<const PIXEL*>(pixels + static_cast<std::size_t>(pitch) * static_cast<std::size_t>(y));
				for (int x = column * SCREEN_WIDTH / Columns; x < (column + 1) * SCREEN_WIDTH / Columns; ++x)
					hash = (hash ^ static_cast<std::uint32_t>(line[x])) * 16777619u;
			}
			digits += "0123456789abcdef"[(hash >> 12) & 15];
			digits += "0123456789abcdef"[(hash >> 24) & 15];
		}
	UnLockVideoSurface(FRAME_BUFFER);
	Answer(request, "cells", ",\"columns\":" + std::to_string(Columns) + ",\"rows\":" + std::to_string(Rows) + ",\"cells\":\"" + digits + "\"");
}

// Every mouse region and button of stock on the screen: for whoever repairs a scene.
void Regions(std::uint64_t request)
{
	std::string body = ",\"regions\":[";
	int listed = 0;
	for (const MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region != nullptr && listed < 300; region = region->next)
	{
		if (!(region->uiFlags & MSYS_REGION_ENABLED)) continue;
		body += std::string(listed++ ? "," : "") + "{\"box\":" + Box(region->RegionTopLeftX, region->RegionTopLeftY, region->RegionBottomRightX,
			region->RegionBottomRightY) + ",\"help\":\"" + Ascii(region->FastHelpText) + "\"}";
	}
	body += "],\"buttons\":[";
	listed = 0;
	for (INT32 index = 0; index < MAX_BUTTONS; ++index)
	{
		const GUI_BUTTON* const button = GetButtonPtr(index);
		if (button == nullptr) continue;
		body += std::string(listed++ ? "," : "") + "{\"box\":" + Box(button->Area.RegionTopLeftX, button->Area.RegionTopLeftY,
			button->Area.RegionBottomRightX, button->Area.RegionBottomRightY) + ",\"enabled\":" +
			((button->uiFlags & BUTTON_ENABLED) ? "true" : "false") + ",\"text\":\"" + Ascii(button->string) + "\"}";
	}
	Answer(request, "regions", body + "]");
}

struct Rect { int left = 0, top = 0, right = 0, bottom = 0; bool valid = false; };

Rect Sized(int x, int y, int width, int height) { return {x, y, x + width, y + height, width > 0 && height > 0}; }

// The panels' places are set when stock first makes the panel; the co-op client draws its own and may never.
void KnowTacticalPlaces()
{
	if (gSMInvPocketXY[HANDPOS].sX == 0 && gSMInvPocketXY[HANDPOS].sY == 0)
		UsingNewInventorySystem() ? InitializeSMPanelCoordsNew() : InitializeSMPanelCoordsOld();
	if (sTEAMFacesXY[0] == 0 && sTEAMFacesXY[1] == 0) InitializeTEAMPanelCoords();
}

// Where a player finds something: by name, with a number or two where there are more of them.
Rect FindSpot(std::string_view name, long long first, long long second)
{
	// The strategic map (mapscreen.cpp, InitializeInvPanelCoords and initMapViewAndBorderCoordinates).
	const int panelX = UI_MAP.BorderRegion.x - (iResolution >= _640x480 && iResolution < _800x600 ? 262 : 260), panelY = UI_MAP.BorderRegion.y;
	if (name == "sector" && first >= 1 && first <= 16 && second >= 1 && second <= 16)
		return Sized(UI_MAP.ViewRegion.x + static_cast<int>(first) * UI_MAP.GridSize.iX, UI_MAP.ViewRegion.y + static_cast<int>(second) * UI_MAP.GridSize.iY,
			UI_MAP.GridSize.iX, UI_MAP.GridSize.iY);
	if (name == "map_face") return Sized(panelX + 9, panelY + 20, 60, 63);
	if (name == "map_hand") return Sized(panelX + 4, panelY + 81, 59, 20);
	if (name == "map_hand_done") return Sized(UI_CHARINV_REGION_X + 226, UI_CHARINV_REGION_Y + 19, 20, 20);
	if (name == "map_contract") return Sized(panelX + 185 + 5, panelY + 50 - 1, 40, 10);
	if (name == "map_items") return Sized(UI_MAP.Button.Inventory.iX, UI_MAP.Button.Inventory.iY, 30, 20);
	if (name == "map_laptop") return Sized(UI_BOTTOM.Button.Laptop.iX, UI_BOTTOM.Button.Laptop.iY, 30, 30);
	if (name == "map_tactical") return Sized(UI_BOTTOM.Button.Tactical.iX, UI_BOTTOM.Button.Tactical.iY, 30, 30);
	if (name == "map_options") return Sized(UI_BOTTOM.Button.Options.iX, UI_BOTTOM.Button.Options.iY, 40, 20);
	if (first >= 0 && first < 40)
	{
		// A row of the team list; a row is as high as its letters and two more.
		const int height = GetFontHeight(MAP_SCREEN_FONT), row = UI_CHARLIST.y + static_cast<int>(first) * (height + UI_CHARLIST.yOffset);
		if (name == "row_name") return Sized(UI_CHARLIST.xName, row, UI_CHARLIST.widthName, height);
		if (name == "row_assignment") return Sized(UI_CHARLIST.xAssignment, row, UI_CHARLIST.widthAssignment, height);
		if (name == "row_destination") return Sized(UI_CHARLIST.xETA, row, UI_CHARLIST.widthETA, height);
		if (name == "row_contract") return Sized(UI_CHARLIST.xTimeRemaining, row, UI_CHARLIST.widthTimeRemaining, height);
	}
	// The tactical panels.
	if (name == "slot" && first >= 0 && first < NUM_INV_SLOTS)
	{
		KnowTacticalPlaces();
		const auto& pocket = gSMInvPocketXY[first];
		const auto& size = gSMInvData[first];
		return Sized(pocket.sX, pocket.sY, size.sWidth > 0 ? size.sWidth : 40, size.sHeight > 0 ? size.sHeight : 20);
	}
	if (name == "team_face" && first >= 0 && first < 6)
	{
		KnowTacticalPlaces();
		return Sized(sTEAMFacesXY[first * 2], sTEAMFacesXY[first * 2 + 1], 48, 43);
	}
	if (name == "merc_face")
	{
		KnowTacticalPlaces();
		return Sized(SM_SELMERC_FACE_X, SM_SELMERC_FACE_Y, SM_SELMERC_FACE_WIDTH, SM_SELMERC_FACE_HEIGHT);
	}
	if (name == "talk_row" && first >= 0 && first < 6 && gfInTalkPanel)
	{
		const auto& row = gTalkPanel.Regions[first];
		return {row.RegionTopLeftX, row.RegionTopLeftY, row.RegionBottomRightX, row.RegionBottomRightY, true};
	}
	// The laptop (laptop.cpp, CreateLaptopButtons and CreateBookMarkMouseRegions).
	if (name == "laptop_button" && first >= 0 && first < 7)
	{
		constexpr std::array<int, 7> offsets{66, 98, 130, 194, 162, 241, 378};	// mail, web, files, personnel, history, finances, off
		return Sized(iScreenWidthOffset + 29, iScreenHeightOffset + offsets[static_cast<std::size_t>(first)], 60, 20);
	}
	if (name == "bookmark")
	{
		// The list's own order when stock has it here; else as the gallery sets it: A.I.M., Bobby Ray, M.E.R.C.
		int row = first == AIM_BOOKMARK ? 0 : first == BOBBYR_BOOKMARK ? 1 : 2;
		for (int index = 0; index < 10; ++index)
			if (IsBookMarkSet(static_cast<INT32>(first)) && LaptopSaveInfo.iBookMarkList[index] == first) { row = index; break; }
		return Sized(iScreenWidthOffset + 111, iScreenHeightOffset + 79 + (row + 1) * 18 + 6, 100, 18);
	}
	if (name == "aim_members") return Sized(LAPTOP_SCREEN_UL_X + 118, LAPTOP_SCREEN_WEB_UL_Y + 190, 101, 76);
	if (name == "bobby_guns")
	{
		const auto home = BobbyRayLayoutModel::MakeHomeLayout({LAPTOP_SCREEN_UL_X, LAPTOP_SCREEN_WEB_UL_Y, LAPTOP_SCREEN_LR_X,
			LAPTOP_SCREEN_WEB_LR_Y, iScreenWidthOffset, iScreenHeightOffset, LAPTOP_SCREEN_WEB_DELTA_Y});
		const auto& sign = home.signs[2].bounds;	// gubBobbyRPages: used, misc, guns, ammo, armour
		return Sized(sign.x, sign.y, sign.width, sign.height);
	}
	return {};
}

void Spot(std::uint64_t request, Words words)
{
	const std::string name(words.next());
	const long long first = words.numberOr(0), second = words.numberOr(0);
	const Rect spot = FindSpot(name, first, second);
	const bool shown = spot.valid && spot.left >= 0 && spot.top >= 0 && spot.right <= SCREEN_WIDTH && spot.bottom <= SCREEN_HEIGHT;
	Answer(request, "spot", ",\"found\":" + std::string(shown ? "true" : "false") + ",\"box\":" + Box(spot.left, spot.top, spot.right, spot.bottom) +
		",\"point\":[" + std::to_string((spot.left + spot.right) / 2) + "," + std::to_string((spot.top + spot.bottom) / 2) + "]");
}

// A point on the screen that the mouse finds this tile at: the one nearest its middle. `up` looks higher, at
// the body of somebody who stands there.
void Tile(std::uint64_t request, Words words)
{
	long long grid = 0;
	// The co-op client draws the server's sector without a world of its own that counts as loaded.
	if (!words.number(grid) || TileIsOutOfBounds(static_cast<INT32>(grid)) || GetCurrentScreen() != GAME_SCREEN)
	{ Refuse(request, "no such tile"); return; }
	const long long up = words.numberOr(0);
	INT16 middleX = 0, middleY = 0;
	GetGridNoScreenXY(static_cast<INT32>(grid), &middleX, &middleY);
	int bestX = -1, bestY = -1, best = 1 << 30;
	for (int y = (std::max)(0, middleY - 24); y < (std::min)(static_cast<int>(gsVIEWPORT_WINDOW_END_Y), middleY + 24); ++y)
		for (int x = (std::max)(0, middleX - 40); x < (std::min)(static_cast<int>(SCREEN_WIDTH), middleX + 40); ++x)
		{
			INT32 found = NOWHERE;
			GetScreenXYGridNo(static_cast<INT16>(x), static_cast<INT16>(y), &found);
			const int away = (x - middleX) * (x - middleX) + 4 * (y - middleY) * (y - middleY);
			if (found == grid && away < best) { best = away; bestX = x; bestY = y; }
		}
	Answer(request, "tile", ",\"found\":" + std::string(bestX >= 0 && bestY >= up ? "true" : "false") + ",\"point\":[" + std::to_string(bestX) + "," +
		std::to_string(bestY - static_cast<int>(up)) + "]");
}
}

bool View(std::string_view verb, std::uint64_t request, Words words)
{
	if (verb == "G_LOOK") { Look(request); return true; }
	if (verb == "G_CELLS") { Cells(request); return true; }
	if (verb == "G_REGIONS") { Regions(request); return true; }
	if (verb == "G_SPOT") { Spot(request, words); return true; }
	if (verb == "G_TILE") { Tile(request, words); return true; }
	if (verb == "G_SHOT")
	{
		// The next frame shown goes to Screenshots/SCREENnnnnn.png under the program's own folder.
		Then(0, [] { PrintScreen(); });
		Then(200, [request] { Done(request); });
		return true;
	}
	if (verb == "G_CAMERA")
	{
		long long grid = 0;
		if (!words.number(grid) || TileIsOutOfBounds(static_cast<INT32>(grid)) || !IsJa2TacticalWorldLoaded()) Refuse(request, "no such tile");
		else
		{
			INT16 x = 0, y = 0;
			ConvertGridNoToCenterCellXY(static_cast<INT32>(grid), &x, &y);
			SetRenderCenter(x, y);
			Then(200, [request] { Done(request); });
		}
		return true;
	}
	if (verb == "G_QUIET")
	{
		// No help over the first map screen, laptop and battle.
		gGameSettings.fHideHelpInAllScreens = TRUE;
		Done(request);
		return true;
	}
	if (verb == "G_KEY")
	{
		Key key;
		const auto name = words.next();
		if (!FindKey(name, key)) { Refuse(request, "no such key"); return true; }
		key.mod = Modifiers(words, key.mod);
		Then(0, [key] { PushModifiers(key.mod, true); });
		Then(40, [key] { PushKey(key, true); });
		Then(80, [key] { PushKey(key, false); });
		Then(80, [key] { PushModifiers(key.mod, false); });
		Then(40, [request] { Done(request); });
		return true;
	}
	if (verb == "G_MOUSE" || verb == "G_PRESS" || verb == "G_WHEEL")
	{
		long long x = 0, y = 0;
		if (!words.number(x) || !words.number(y) || x < 0 || y < 0 || x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT)
		{ Refuse(request, "no such point"); return true; }
		const int px = static_cast<int>(x), py = static_cast<int>(y);
		// Beside the place first: some regions only wake up when the mouse comes in.
		Then(0, [px, py] { PushMotion(px > 0 ? px - 1 : px + 1, py); });
		Then(60, [px, py] { PushMotion(px, py); });
		if (verb == "G_PRESS")
		{
			const bool right = words.next() == "RIGHT";
			const int hold = static_cast<int>((std::min)(5000LL, (std::max)(40LL, words.numberOr(80))));
			const SDL_Keymod mod = Modifiers(words);
			Then(110, [mod] { PushModifiers(mod, true); });
			Then(40, [=] { PushButton(right, true, px, py); });
			Then(hold, [=] { PushButton(right, false, px, py); });
			Then(80, [mod] { PushModifiers(mod, false); });
		}
		if (verb == "G_WHEEL")
		{
			const bool up = words.next() == "UP";
			Then(150, [up] {
				SDL_Event event{};
				event.type = SDL_EVENT_MOUSE_WHEEL;
				event.wheel.y = up ? 1.0f : -1.0f;
				SDL_PushEvent(&event);
			});
		}
		Then(80, [request] { Done(request); });
		return true;
	}
	return false;
}

void ViewFrame()
{
	const auto now = Clock::now();
	while (!steps.empty() && now >= due)
	{
		const auto act = std::move(steps.front().act);
		steps.pop_front();
		act();
		if (!steps.empty()) due = now + std::chrono::milliseconds(steps.front().milliseconds);
	}
}
}
