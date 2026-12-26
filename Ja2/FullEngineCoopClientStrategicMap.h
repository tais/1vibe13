#ifndef JA2_FULL_ENGINE_COOP_CLIENT_STRATEGIC_MAP_H
#define JA2_FULL_ENGINE_COOP_CLIENT_STRATEGIC_MAP_H

#include "FullEngineCoopClientMapEta.h"
#include "FullEngineCoopClientMapKnowledgeLayers.h"
#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopCampaignTeam.h>
#include <Multiplayer/CoopCampaignMap.h>
#include <Multiplayer/CoopMapDetails.h>

#include <array>
#include <cstddef>
#include <cstdint>

// The stock strategic map for the co-op client's map phase (S1): stock's map
// image, frame, sector labels and sector highlight, the squads' boxes in their
// sectors and routes in stock's arrows, drawn from the replicated groups. The
// client never loads the campaign or runs the stock map screen
// (MapScreenHandle); it loads the stock images into the stock globals once and
// draws every frame into the frame buffer.
struct FullEngineCoopClientMapRoute
{
	std::array<std::uint32_t, 257> indices{};   // stock strategic indices (x + 18 * y)
	std::size_t count = 0;
};

// Loads the stock images once; false if they cannot be loaded (the map is not drawn).
bool FullEngineCoopClientStrategicMapReady() noexcept;
// The layers stock's map filters show (S6a). Teams: the squads' boxes, the
// arrows of squads between sectors and the routes of travelling squads.
// Towns: the town names and the grey lines around each shown town; the
// Screen gives stock's town names by town id (stock's pTownNames). The boxes
// come from the replicated team (F2), null while it is not known for the
// session. Militia (M1b): stock's militia boxes from the server's map record,
// null while it is not known for the session. `country`: what the team knows
// of the country (CoopCampaignKnowledge.h) and the filters that need it: the
// shading, the sites, the enemies, the item counts, the helicopter and the
// landing zone. With it a town shows once the team has found it, and its
// loyalty under its name.
struct FullEngineCoopClientMapLayers
{
	bool teams = true, towns = true;
	const wchar_t* const* townNames = nullptr;
	std::size_t townNameCount = 0;
	const CoopSession::CoopCampaignTeam* team = nullptr;
	bool militia = false;
	const CoopSession::CoopCampaignMap* campaignMap = nullptr;
	FullEngineCoopClientMapKnowledgeView country;
	// The travelling squads' whole ways from the server; without them (null) the client
	// draws the likely way to their destination.
	const CoopSession::CoopRoutesOnMap* routes = nullptr;
	// A sector whose squad boxes are left out, as stock does under its retreat arrows.
	FullEngineCoopClientMapPlot::Sector emptied;
	// The level shown, 0 for the surface, what the team knows below it (null: nothing) and
	// stock's word for the levels. Below the ground stock draws the level's own picture, the
	// mines' borders, the squads and items there, and nothing of the surface.
	std::uint8_t level = 0;
	const CoopSession::CoopMapDetails* below = nullptr;
	const wchar_t* levelName = nullptr;
};
// `selected` is the team list's selected sector (S2a), drawn as stock's yellow
// box with its labels lit, none while a route is plotted; `selectedYellow`
// false draws it white (it flashes under the mouse). `eta` (map E1), while a
// route is plotted: stock's ETA box with its minutes, and the server's route
// once it has answered (the client's estimate until then, to the ETA's end).
void RenderFullEngineCoopClientStrategicMap(const CoopSession::CoopCampaignGroups* groups,
	const FullEngineCoopClientMapPlot& plot, FullEngineCoopClientMapPlot::Sector hovered,
	FullEngineCoopClientMapPlot::Sector selected, bool selectedYellow, const FullEngineCoopClientMapLayers& layers,
	const FullEngineCoopClientMapEta* eta) noexcept;
// The map frame's left and right edges and its bottom on the screen (stock's UI_MAP.BorderRegion).
bool FullEngineCoopClientMapFrame(std::int32_t& left, std::int32_t& right, std::int32_t& bottom) noexcept;
// How the last map note ended (M1b): an input (stock's CancelMapUIMessage),
// its time, or the map hiding.
enum class FullEngineCoopClientMapNoteEnd : std::uint8_t { None, Input, Timeout, Hidden };
// What the last frame drew: whether the map was drawn, and the plot's route
// (stock strategic indices) when one was drawn.
struct FullEngineCoopClientMapDrawn
{
	std::uint64_t frames = 0;   // frames the map was drawn
	std::uint8_t level = 0;     // the level it showed
	FullEngineCoopClientMapRoute plotRoute;
	// The plot's route came from the server's travel preview (map E1), not the client's estimate.
	bool plotRouteFromServer = false;
	// Stock's ETA box (map E1), when drawn: the minutes it read, its picture's
	// frame and the rectangle stock blits it to.
	bool etaShown = false;
	std::uint32_t etaMinutes = 0;
	std::uint16_t etaFrame = 0;
	std::int32_t etaX = 0, etaY = 0, etaWidth = 0, etaHeight = 0;
	// The last prompt box drawn (RenderFullEngineCoopClientMapPrompt): its
	// top-left corner, or shown = false.
	bool prompt = false;
	std::int32_t promptX = 0, promptY = 0;
	// The selected sector's box (S2a), when one was drawn, and its colour.
	bool selected = false, selectedYellow = false;
	std::uint8_t selectedX = 0, selectedY = 0;
	// Stock's "Game Paused" box (S5c), when drawn: its top-left corner, size and text.
	bool paused = false;
	std::int32_t pausedX = 0, pausedY = 0, pausedWidth = 0, pausedHeight = 0;
	std::array<wchar_t, 64> pausedText{};
	// The filters' layers as last drawn (S6a): squad boxes, arrows between
	// sectors, travelling squads' routes and town names.
	std::uint32_t boxes = 0, arrows = 0, routes = 0, townLabels = 0, loyaltyLabels = 0;
	// The boxes drawn by kind (F2): stock's yellow on-duty boxes, dull yellow
	// assigned ones and white vehicles, a 10x box counting as one.
	std::array<std::uint32_t, 3> boxKinds{};
	// Stock's militia boxes as last drawn (M1b): all of them, by rank in the
	// record's order (green, regular, elite; a 10x box counting as one), and
	// the places drawn per sector in CoopCampaignMapSector order.
	std::uint32_t militiaBoxes = 0;
	std::array<std::uint32_t, CoopSession::CoopCampaignMilitiaRanks> militiaKinds{};
	std::array<std::uint8_t, CoopSession::CoopCampaignMapSectors> militiaPlaces{};
	// The map note (M1b), when drawn: its top-left corner and text, and how
	// the last one ended.
	bool note = false;
	std::int32_t noteX = 0, noteY = 0;
	std::array<wchar_t, 128> noteText{};
	FullEngineCoopClientMapNoteEnd noteEnd = FullEngineCoopClientMapNoteEnd::None;
};
const FullEngineCoopClientMapDrawn& GetFullEngineCoopClientMapDrawn() noexcept;
// The surface sector under a screen point (stock's GetMapXY).
bool FullEngineCoopClientMapSectorAt(std::int32_t x, std::int32_t y, FullEngineCoopClientMapPlot::Sector& sector) noexcept;
// A sector's centre on the screen (stock's GetScreenXYFromMapXY).
bool FullEngineCoopClientMapSectorCentre(FullEngineCoopClientMapPlot::Sector sector, std::int32_t& x,
	std::int32_t& y) noexcept;
// A foot route between two surface sectors from stock's UI-free path search
// (QueryStrategicPathWithoutUi), for a squad without members: an estimate.
// The server plans with the real squad, whose encumbrance and traits scale
// the non-town edges, so its route can differ from this one.
bool FullEngineCoopClientMapRouteBetween(FullEngineCoopClientMapPlot::Sector from,
	FullEngineCoopClientMapPlot::Sector to, FullEngineCoopClientMapRoute& route) noexcept;
// Stock's map prompt (StartConfirmMapMoveMode, BeginMapUIMessage,
// RenderUIMessage, MonitorMapUIMessage): `text` in a merc popup box on a
// shaded backing, centred in the map, 100 px below the middle for a
// destination in rows A-G and 100 px above it otherwise. A new destination
// (stock's next BeginMapUIMessage) restarts it; it keeps the place it
// appeared at, and hides after stock's 1000 + 50 ms per character while the
// route still waits for its click. Call it every frame with a millisecond
// clock; null text (or no map) removes the box.
void RenderFullEngineCoopClientMapPrompt(const wchar_t* text, FullEngineCoopClientMapPlot::Sector destination,
	std::uint64_t nowMs) noexcept;
// Stock's map message in the middle position (M1b; the note
// ToggleShowMilitiaMode puts up through MapScreenMessage, BeginMapUIMessage
// with MSG_MAP_UI_POSITION_MIDDLE, RenderUIMessage, MonitorMapUIMessage and
// CancelMapUIMessage): `text` in a merc popup box on a shaded backing,
// centred in the map. A new note restarts the time and keeps the place of
// one still showing. It hides after stock's 1000 + 50 ms per character,
// counted while the player's pause does not stand (stock's GetJA2Clock
// stands still under PauseTime). Its own box, not the prompt's: stock's
// single shared overlay and this box differ only when two map messages
// overlap, which M1b cannot produce; a later map message must reuse this
// one slot with stock's rules (replace the text, restart the time, keep the
// place) instead of adding boxes.
void BeginFullEngineCoopClientMapNote(const wchar_t* text, std::uint64_t nowMs) noexcept;
// Ends the note now (stock's CancelMapUIMessage) and records why, if it showed.
void EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd why) noexcept;
// Whether the note shows: begun, not ended and its time not over.
bool FullEngineCoopClientMapNoteShown(std::uint64_t nowMs) noexcept;
// The note's bookkeeping, every frame where the prompt's call is: it ends
// Hidden while the map is not drawn and Timeout when its time is over;
// `paused` (the player's pause) stops its time.
void UpdateFullEngineCoopClientMapNote(bool mapShown, bool paused, std::uint64_t nowMs) noexcept;
// Draws the note where stock's overlay comes in the frame: over the map's
// panels and menus, under the message boxes.
void RenderFullEngineCoopClientMapNote() noexcept;
// Stock's "Game Paused" box while the player's pause stands (S5c;
// CreateDestroyScreenMaskForPauseGame, RenderPausedGameBox): stock's
// PausedGame text in a 300 px merc popup box centred on the screen. Call it
// every frame; false (or no map) removes the box.
void RenderFullEngineCoopClientMapPaused(bool shown) noexcept;

#endif
