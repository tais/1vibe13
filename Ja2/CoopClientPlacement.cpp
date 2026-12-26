#include "CoopClientPlacement.h"

#include "types.h"
#include "CoopClientBook.h"
#include "CoopPlacementMap.h"
#include "Cursors.h"
#include "Font Control.h"
#include "FullEngineCoopClientPresentationStaticGeometry.h"
#include "FullEngineCoopClientRuntime.h"
#include "GameSettings.h"
#include "himage.h"
#include "input.h"
#include "Isometric Utils.h"
#include "mousesystem.h"
#include "line.h"
#include "local.h"
#include "overhead map.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "strategicmap.h"
#include "TacticalDeployment.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"
#include "worlddef.h"
#include "english.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

// The overhead map's own state (overhead map.cpp), as MapUtility.cpp uses it to draw a map
// that nobody plays.
extern BOOLEAN gfOverheadMapDirty, gfSmTileLoaded;
extern UINT8 gubSmTileNum;
extern UINT16 iOffsetHorizontal, iOffsetVertical;
extern INT32 giXA, giYA, giXB, giYB, giXC, giYC;

using namespace CoopSession;
using namespace CoopPlacementWindow;

namespace
{
using Word = NativePlacementWord;

constexpr std::uint64_t MapRetryMilliseconds = 500;
constexpr std::int32_t PanelHeight = 160, SliderWidth = 11, SliderHeight = 11;

struct Picture
{
	UINT32 index = 0;
	bool loaded = false;

	bool load(const char* file) noexcept
	{
		VOBJECT_DESC description{};
		description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		std::snprintf(description.ImageFile, sizeof(description.ImageFile), "%s", file);
		drop();
		loaded = AddVideoObject(&description, &index) != FALSE;
		return loaded;
	}
	void drop() noexcept
	{
		if (loaded) DeleteVideoObjectFromIndex(index);
		loaded = false;
	}
	HVOBJECT object() const noexcept
	{
		HVOBJECT found = nullptr;
		return loaded && GetVideoObject(&found, index) ? found : nullptr;
	}
	void draw(std::uint16_t frame, std::int32_t x, std::int32_t y) const noexcept
	{
		HVOBJECT const picture = object();
		if (picture && frame < picture->usNumberOfObjects)
			BltVideoObject(FRAME_BUFFER, picture, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
};

struct Screen
{
	bool open = false;
	std::uint64_t pages = 0;
	CoopPlacementSquad squad;
	CoopPlacementPlaces places;
	CoopPlacementWorld world;
	View view;
	// The map of the sector: its file, the world it makes for the picture, the picture.
	std::unique_ptr<FullEngineCoopClientPresentationMapPlan> plan;
	std::unique_ptr<FullEngineCoopClientPresentationStaticGeometry> geometry;
	UINT32 map = 0;
	bool haveSurface = false, haveMap = false, triedMap = false;
	std::uint64_t retryMapAt = 0;
	Picture border, persons, panel, mercPanel, buttons, arrows, scrollArea;
	std::vector<Picture> faces;
	int firstFace = 0;
	std::size_t pressed = Buttons;
	int pressedArrow = 0; // -1 back, 1 on
	bool pressedMap = false, slider = false;
	std::size_t helpButton = Buttons;
	std::uint64_t helpSince = 0;
	// The order under way: the mercs that stand on this tile once it is carried out.
	std::vector<std::size_t> placing;
	bool wantSpread = false;
};
Screen screen;
Hand hand;
CoopClientOkBox box;
CoopClientPlacementDrawn drawn;

bool Overview() noexcept { return iResolution >= _1680x1050 && screen.world.columns == 360 && screen.world.rows == 360; }

void DropWorld() noexcept
{
	TrashOverheadMap();
	screen.geometry.reset();
}

void Close() noexcept
{
	if (!screen.open) return;
	if (screen.geometry) DropWorld();
	if (screen.haveSurface) DeleteVideoSurfaceFromIndex(screen.map);
	for (Picture* const picture : {&screen.border, &screen.persons, &screen.panel, &screen.mercPanel, &screen.buttons,
			&screen.arrows, &screen.scrollArea}) picture->drop();
	for (Picture& face : screen.faces) face.drop();
	gfUseBiggerOverview = FALSE;
	screen = {};
	hand.selected = hand.highlighted = -1;
	box.close();
	drawn = {};
}

// By how much the corner of the picture has been scrolled from the map's own corner.
void TakeView() noexcept
{
	screen.view.column = giXA;
	screen.view.row = giYA - WORLD_ROWS / 2;
}

// Stock scrolls a large map with the arrow keys. The screen opens where the first merc
// comes in: the middle of that edge.
void ScrollToSide(CoopPlacementSide side) noexcept
{
	const auto move = [](std::int32_t x, std::int32_t y, std::int32_t most) {
		std::int32_t moved = 0;
		for (; moved < most; ++moved)
		{
			// ScrollOverheadMap's four limits.
			if (x < 0 && y > 0 && giYA >= giXA + (3 * WORLD_ROWS - WORLD_COLS) / 4) break;
			if (x > 0 && y < 0 && giYC <= giXC + (WORLD_ROWS - 3 * WORLD_COLS) / 4) break;
			if (x < 0 && y < 0 && giYA <= -giXA + (WORLD_ROWS + WORLD_COLS) / 4) break;
			if (x > 0 && y > 0 && giYB >= -giXB + 3 * (WORLD_ROWS + WORLD_COLS) / 4) break;
			giXA += x; giXB += x; giXC += x;
			giYA += y; giYB += y; giYC += y;
		}
		return moved;
	};
	const std::int32_t most = WORLD_ROWS + WORLD_COLS;
	switch (side)
	{
		case CoopPlacementSide::North: move(-1, 1, move(1, -1, most) / 2); break;
		case CoopPlacementSide::South: move(1, 1, most); move(-1, 1, move(1, -1, most) / 2); break;
		case CoopPlacementSide::West: move(-1, -1, move(1, 1, most) / 2); break;
		case CoopPlacementSide::East: move(1, -1, most); move(-1, -1, move(1, 1, most) / 2); break;
		case CoopPlacementSide::Center: move(-1, 1, move(1, -1, most) / 2); move(-1, -1, move(1, 1, most) / 2); break;
	}
}

bool MapSurface() noexcept
{
	VSURFACE_DESC description{};
	UINT16 width = 0, height = 0;
	UINT8 depth = 0;
	GetCurrentVideoSettings(&width, &height, &depth);
	description.fCreateFlags = VSURFACE_CREATE_DEFAULT | VSURFACE_SYSTEM_MEM_USAGE;
	description.usWidth = SCREEN_WIDTH;
	description.usHeight = SCREEN_HEIGHT;
	description.ubBitDepth = depth;
	return AddVideoSurface(&description, &screen.map) != FALSE;
}

// Stock's overhead map of the sector, into a surface of our own: that way the drawing
// leaves the mouse, the panel and everybody in the sector alone.
void DrawMapPicture() noexcept
{
	iOffsetHorizontal = static_cast<UINT16>(screen.view.x);
	iOffsetVertical = static_cast<UINT16>(screen.view.y);
	gfUseBiggerOverview = screen.view.whole;
	if (!gfSmTileLoaded || gubSmTileNum != giCurrentTilesetID)
	{
		TrashOverheadMap();
		gubSmTileNum = static_cast<UINT8>(giCurrentTilesetID);
		InitNewOverheadDB(gubSmTileNum);
		gfSmTileLoaded = TRUE;
	}
	gfOverheadMapDirty = TRUE;
	RenderOverheadMap(static_cast<INT16>(giXA), static_cast<INT16>(giYA), static_cast<INT16>(iOffsetHorizontal), static_cast<INT16>(iOffsetVertical),
		static_cast<INT16>((screen.view.whole ? 1438 : 640) + iOffsetHorizontal), static_cast<INT16>((screen.view.whole ? 718 : 320) + iOffsetVertical), screen.map);
	gfOverheadMapDirty = FALSE;
	TakeView();
	screen.haveMap = true;
}

void LoadMap(std::uint64_t now)
{
	if (screen.haveMap || !screen.plan || !screen.haveSurface || (screen.triedMap && now < screen.retryMapAt)) return;
	screen.triedMap = true;
	screen.retryMapAt = now + MapRetryMilliseconds;
	auto geometry = std::make_unique<FullEngineCoopClientPresentationStaticGeometry>();
	using Result = FullEngineCoopClientPresentationStaticGeometryResult;
	const Result result = geometry->load(*screen.plan, {screen.squad.light});
	if (result == Result::WorldOwnershipConflict) return; // the last sector is just being put away
	if (result != Result::Success)
	{
		std::fprintf(stderr, "[co-op client] the map for the placement could not be drawn: %s\n",
			FullEngineCoopClientPresentationStaticGeometryResultName(result));
		screen.plan.reset();
		return;
	}
	screen.geometry = std::move(geometry);
	ResetScrollOverheadMap();
	if (!screen.view.whole && !(screen.world.columns == 160 && screen.world.rows == 160))
	{
		const int first = (std::max)(FirstOwn(screen.squad.mercs), 0);
		ScrollToSide(screen.squad.mercs[static_cast<std::size_t>(first)].side);
	}
	DrawMapPicture();
}

void LoadPictures()
{
	const bool smallest = iResolution >= _640x480 && iResolution < _800x600, middle = iResolution < _1024x768;
	const auto load = [](Picture& picture, const char* file) {
		if (!picture.load(file)) std::fprintf(stderr, "[co-op client] the placement screen's picture %s could not be loaded\n", file);
	};
	load(screen.border, screen.view.whole ? "INTERFACE\\MAP_BORD_1920x1080.sti" : smallest ? "INTERFACE\\MAP_BORD.sti" :
		middle ? "INTERFACE\\MAP_BORD_800x600.sti" : "INTERFACE\\MAP_BORD_1024x768.sti");
	load(screen.panel, smallest ? "Interface\\OverheadInterface.sti" : middle ? "Interface\\OverheadInterface_800x600.sti" :
		"Interface\\OverheadInterface_1024x768.sti");
	load(screen.persons, "INTERFACE\\PERSONS.sti");
	load(screen.mercPanel, "Interface\\panels.sti");
	load(screen.buttons, "Interface\\OverheadUIButtons.sti");
	load(screen.arrows, "INTERFACE\\map_screen_bottom_arrows.sti");
	load(screen.scrollArea, "INTERFACE\\OverheadInterface_scrollarea.sti");
	screen.faces.resize(screen.squad.mercs.size());
	for (std::size_t i = 0; i < screen.faces.size(); ++i)
	{
		const CoopPlacementMerc& merc = screen.squad.mercs[i];
		char file[64];
		std::snprintf(file, sizeof(file), "%s\\65Face\\%02u.sti", merc.imp ? "IMPFaces" : "Faces", unsigned(merc.face));
		if (!screen.faces[i].load(file)) (void)screen.faces[i].load("Faces\\65Face\\speck.sti");
	}
}

void OpenScreen(CoopPlacementSquad&& squad, const CoopPlacementPlaces& places)
{
	screen = {};
	screen.open = true;
	screen.squad = std::move(squad);
	screen.places = places;
	auto plan = std::make_unique<FullEngineCoopClientPresentationMapPlan>();
	if (ReadCoopPlacementMap(screen.squad.x, screen.squad.y, screen.squad.map, *plan))
	{
		screen.world = {plan->dimensions().columns, plan->dimensions().rows};
		screen.plan = std::move(plan);
	}
	// GoIntoOverheadMap's places.
	screen.view.whole = Overview();
	screen.view.x = screen.view.whole ? SCREEN_WIDTH / 2 - 720 : SCREEN_WIDTH / 2 - 320;
	screen.view.y = screen.view.whole ? 98 : (SCREEN_HEIGHT - PanelHeight) / 2 - 160;
	screen.view.width = screen.view.whole ? 1432 : 640;
	screen.view.height = screen.view.whole ? 716 : 320;
	screen.haveSurface = MapSurface();
	LoadPictures();
	screen.wantSpread = Open(hand, screen.squad.mercs, screen.places.tiles);
}

template <class Page>
bool ReadPage(std::uint8_t number, Page& page, bool (*read)(CoopBookReader&, Page&))
{
	const CoopBookPage* const from = CoopClientBookPage(CoopBookChapter::Placement, number);
	if (!from || from->bytes.empty()) return false;
	CoopBookReader reader(from->bytes);
	return read(reader, page);
}

bool Send(CoopPlacementOrder order, int merc = -1, std::int32_t tile = NoCoopPlacement) noexcept
{
	try
	{
		CoopPlacementRequest request;
		request.battle = screen.squad.battle;
		if (merc >= 0)
		{
			request.slot = screen.squad.mercs[static_cast<std::size_t>(merc)].slot;
			request.incarnation = screen.squad.mercs[static_cast<std::size_t>(merc)].incarnation;
			request.tile = tile;
		}
		CoopBookWriter bytes;
		WriteCoopPlacementRequest(bytes, order, request);
		if (!SendCoopClientBookOrder(CoopPlacementOrderKind(order), bytes)) return false;
		screen.placing.clear();
		return true;
	}
	catch (...) { return false; }
}

int FacesNow() noexcept { return FacesShown(iResolution < _800x600 ? 640 : iResolution < _1024x768 ? 800 : 1024); }

struct Place { std::int32_t x = 0, y = 0; };
Place FacePlace(int shown) noexcept
{
	return {xResOffset + 95 + shown / 2 * 54, SCREEN_HEIGHT - (shown % 2 ? 61 : 112)};
}
int FaceAt(std::int32_t x, std::int32_t y) noexcept
{
	const int count = (std::min)(static_cast<int>(screen.squad.mercs.size()) - screen.firstFace, FacesNow());
	for (int i = 0; i < count; ++i)
	{
		const Place at = FacePlace(i);
		if (CoopClientRect{at.x, at.y, 54, 51}.has(x, y)) return screen.firstFace + i;
	}
	return -1;
}

CoopClientRect ButtonRect(std::size_t button) noexcept
{
	constexpr std::array<std::int32_t, Buttons> Up = {148, 113, 78, 43};
	return CoopClientButtonRect(screen.buttons.object(), 0, 1, 11 + xResOffset, SCREEN_HEIGHT - Up[button]);
}
std::size_t ButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	for (std::size_t i = 0; i < Buttons; ++i)
		if (ButtonRect(i).has(x, y)) return i;
	return Buttons;
}
bool Enabled(std::size_t button) noexcept
{
	const Mercs& mercs = screen.squad.mercs;
	if (button >= Buttons || FirstOwn(mercs) < 0) return false;
	return static_cast<Button>(button) != Button::Done || (OwnPlaced(mercs, screen.places.tiles) && !screen.places.done);
}
Word HelpFor(std::size_t button) noexcept
{
	switch (static_cast<Button>(button))
	{
		case Button::Clear: return Word::ClearHelp;
		case Button::Spread: return Word::SpreadHelp;
		case Button::Group: return Word::GroupHelp;
		case Button::Done: break;
	}
	return OwnPlaced(screen.squad.mercs, screen.places.tiles) ? Word::DoneHelp : Word::DoneHelpWhileUnplaced;
}

bool Scrolls() noexcept { return static_cast<int>(screen.squad.mercs.size()) > FacesNow(); }
CoopClientRect ArrowRect(bool forward) noexcept
{
	return CoopClientButtonRect(screen.arrows.object(), forward ? 1 : 0, forward ? 3 : 2,
		forward ? SCREEN_WIDTH - 17 - xResOffset : 89 + xResOffset, SCREEN_HEIGHT - 19);
}
CoopClientRect SliderRect() noexcept
{
	return {104 + xResOffset, SCREEN_HEIGHT - 19, SCREEN_WIDTH - 18 - 104 - 2 * xResOffset, SliderHeight};
}
void Scroll(bool forward) noexcept
{
	if (Scrolls()) screen.firstFace = ScrollFaces(screen.firstFace, static_cast<int>(screen.squad.mercs.size()), FacesNow(), forward);
}
void Slide(std::int32_t x) noexcept
{
	const CoopClientRect bar = SliderRect();
	if (Scrolls()) screen.firstFace = FaceAtSlider(x - bar.x, bar.width, SliderWidth, static_cast<int>(screen.squad.mercs.size()), FacesNow());
}

// GetOverheadMouseGridNo: the tile whose ground is drawn under the mouse.
std::int32_t ClickTile(std::int32_t x, std::int32_t y) noexcept
{
	const std::int32_t flat = TileUnder(screen.world, screen.view, x - 5, y - 8);
	if (flat == NoCoopPlacement || !screen.geometry || TileIsOutOfBounds(flat)) return flat;
	return TileUnder(screen.world, screen.view, x - 5, y - 8, GetMapElement(flat).sHeight);
}
// Stock's gfValidCursor.
bool ValidAt(std::int32_t x, std::int32_t y) noexcept
{
	const int merc = hand.cursor();
	if (hand.selected < 0 || merc < 0 || !screen.view.over(x, y)) return false;
	const CoopPlacementSide side = screen.squad.mercs[static_cast<std::size_t>(merc)].side;
	return CoopPlacementAllowed(screen.world, screen.squad, side,
		side == CoopPlacementSide::Center ? ClickTile(x, y) : TileUnder(screen.world, screen.view, x, y));
}

void Press(Button button) noexcept
{
	const Mercs& mercs = screen.squad.mercs;
	switch (button)
	{
		case Button::Clear: if (Send(CoopPlacementOrder::Clear)) PressClear(hand, mercs); break;
		case Button::Spread: if (Send(CoopPlacementOrder::Spread)) PressSpread(hand); break;
		case Button::Group: PressGroup(hand, mercs); break;
		case Button::Done: if (Enabled(static_cast<std::size_t>(Button::Done))) (void)Send(CoopPlacementOrder::Done); break;
	}
}

// HandleTacticalPlacementClicksInOverheadMap.
void ClickMap(std::int32_t x, std::int32_t y)
{
	if (!ValidAt(x, y))
	{
		if (hand.cursor() >= 0) box.text = TacticalPlacementWord(Word::InvalidPlace);
		return;
	}
	const std::int32_t tile = ClickTile(x, y);
	if (tile == NoCoopPlacement) return;
	const int merc = hand.selected;
	if (!Send(hand.group() ? CoopPlacementOrder::PlaceGroup : CoopPlacementOrder::Place, merc, tile)) return;
	for (std::size_t i = 0; i < screen.squad.mercs.size(); ++i)
		if (GoesWith(hand, screen.squad.mercs, static_cast<int>(i), merc)) screen.placing.push_back(i);
}

void DrawHatch() noexcept
{
	// By night the black of stock's hatch cannot be told from the map.
	const PIXEL colour = screen.squad.night ? Get16BPPColor(FROMRGB(63, 31, 31)) : 0;
	std::array<SGPRect, 4> areas{};
	std::size_t count = 0;
	const View& view = screen.view;
	const auto add = [&](std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom) {
		SGPRect& area = areas[count];
		area.iLeft = (std::max)(left, view.x);
		area.iTop = (std::max)(top, view.y);
		area.iRight = (std::min)(right, view.x + view.width);
		area.iBottom = (std::min)(bottom, view.y + view.height);
		if (area.iLeft < area.iRight && area.iTop < area.iBottom) ++count;
	};
	CoopPlacementPoint middle;
	if (screen.squad.center != NoCoopPlacement && PointOfTile(screen.world, view, screen.squad.center, middle))
	{
		const std::int32_t right = view.x + view.width - 6, across = 5 * screen.squad.radius, down = 3 * screen.squad.radius;
		add(view.x, view.y + 3, middle.x - across, view.y + view.height);
		add(view.x, view.y + 3, right, middle.y - down);
		add(middle.x + across, view.y + 3, right, view.y + view.height);
		add(view.x, middle.y + down, right, view.y + view.height);
	}
	else
	{
		const int merc = hand.cursor();
		const CoopPlacementSide side = merc < 0 ? CoopPlacementSide::Center : screen.squad.mercs[static_cast<std::size_t>(merc)].side;
		const Hatch hatch = HatchFor(screen.world, view, side,
			side == CoopPlacementSide::Center ? 0 : screen.squad.deeper[static_cast<std::size_t>(side)]);
		add(hatch.left, hatch.top, hatch.right, hatch.bottom);
	}
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	for (std::size_t i = 0; i < count; ++i)
		Blt16BPPBufferLooseHatchRectWithColor(reinterpret_cast<PIXEL*>(buffer), pitch, &areas[i], colour);
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	for (std::size_t i = 0; i < count; ++i)
		RectangleDraw(TRUE, areas[i].iLeft, areas[i].iTop, areas[i].iRight, areas[i].iBottom, colour, buffer);
	UnLockVideoSurface(FRAME_BUFFER);
}

// RenderOverheadOverlays' dolls: yellow for the merc in hand, white for the one whose face
// is under the mouse, and the team's own for the rest.
void DrawDolls() noexcept
{
	for (std::size_t i = 0; i < screen.places.tiles.size(); ++i)
	{
		CoopPlacementPoint at;
		const std::int32_t tile = screen.places.tiles[i];
		if (tile == NoCoopPlacement || !PointOfTile(screen.world, screen.view, tile, at)) continue;
		const std::int32_t height = screen.geometry && !TileIsOutOfBounds(tile) ? GetMapElement(tile).sHeight : 0;
		const int merc = static_cast<int>(i);
		screen.persons.draw(merc == hand.selected ? 7 : merc == hand.highlighted ? 8 : 0,
			at.x + 2, at.y - 5 - height / 5 + gsRenderHeight / 5);
	}
}

void Bar(std::int32_t x, std::int32_t bottom, int value, UINT32 left, UINT32 right) noexcept
{
	const std::int32_t top = bottom - 27 * (std::clamp)(value, 0, 100) / 100;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x, top, x + 1, bottom, Get16BPPColor(left));
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 1, top, x + 2, bottom, Get16BPPColor(right));
}

void DrawFaces() noexcept
{
	const Mercs& mercs = screen.squad.mercs;
	const int count = (std::min)(static_cast<int>(mercs.size()) - screen.firstFace, FacesNow());
	drawn.faces = count;
	for (int shown = 0; shown < count; ++shown)
	{
		const int index = screen.firstFace + shown;
		const CoopPlacementMerc& merc = mercs[static_cast<std::size_t>(index)];
		const Place at = FacePlace(shown);
		ColorFillVideoSurfaceArea(FRAME_BUFFER, at.x + 36, at.y + 2, at.x + 44, at.y + 30, 0);
		screen.mercPanel.draw(0, at.x, at.y);
		screen.faces[static_cast<std::size_t>(index)].draw(0, at.x + 2, at.y + 2);
		if (merc.life)
		{
			const std::int32_t bottom = at.y + 29;
			Bar(at.x + 36, bottom, merc.lifeMax, FROMRGB(107, 107, 57), FROMRGB(222, 181, 115));
			Bar(at.x + 36, bottom, merc.lifeMax - merc.bleeding, FROMRGB(156, 57, 57), FROMRGB(222, 132, 132));
			Bar(at.x + 36, bottom, merc.life, FROMRGB(107, 8, 8), FROMRGB(206, 0, 0));
			Bar(at.x + 39, bottom, merc.breathMax, FROMRGB(8, 8, 132), FROMRGB(8, 8, 107));
			Bar(at.x + 42, bottom, merc.morale, FROMRGB(8, 156, 8), FROMRGB(8, 107, 8));
		}
		const UINT8 colour = GoesWith(hand, mercs, index, hand.selected) ? FONT_YELLOW :
			GoesWith(hand, mercs, index, hand.highlighted) ? FONT_WHITE : FONT_GRAY3;
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontShadow(141);
		if (screen.places.tiles[static_cast<std::size_t>(index)] == NoCoopPlacement)
		{
			SetFont(FONT10ARIALBOLD);
			SetFontForeground(colour);
			mprintf(at.x + 16, at.y + 14, L"?");
		}
		SetFont(BLOCKFONT);
		SetFontForeground(colour);
		const STR16 name = merc.name.c_str();
		mprintf(at.x + (48 - StringPixLength(name, BLOCKFONT)) / 2, at.y + 33, L"%s", name);
	}
}

void DrawPanel(std::uint64_t now) noexcept
{
	screen.panel.draw(0, xResOffset, SCREEN_HEIGHT - PanelHeight);
	DrawFaces();
	const std::int32_t x = gusMouseXPos, y = gusMouseYPos;
	const std::size_t over = box.open() ? Buttons : ButtonAt(x, y);
	constexpr std::array<Word, Buttons> Names = {Word::Clear, Word::Spread, Word::Group, Word::Done};
	for (std::size_t i = 0; i < Buttons; ++i)
	{
		const CoopClientRect rect = ButtonRect(i);
		drawn.buttons[i] = rect;
		drawn.enabled[i] = Enabled(i);
		if (rect.width <= 0) continue;
		const bool down = (drawn.enabled[i] && screen.pressed == i) || (i == static_cast<std::size_t>(Button::Group) && hand.group());
		screen.buttons.draw(down ? 1 : 0, rect.x, rect.y);
		const bool bright = over == i && drawn.enabled[i];
		DrawCoopClientButtonText(rect, TacticalPlacementWord(Names[i]), BLOCKFONT, bright ? FONT_WHITE : FONT_BEIGE, bright ? FONT_NEARBLACK : 141, down);
		if (!drawn.enabled[i]) DimCoopClientButton(rect, false);
	}
	const bool scrolls = Scrolls();
	if (scrolls)
	{
		const CoopClientRect bar = SliderRect();
		screen.scrollArea.draw(iResolution < _800x600 ? 0 : iResolution < _1024x768 ? 1 : 2, bar.x, bar.y);
		screen.arrows.draw(8, bar.x + (bar.width - SliderWidth) * screen.firstFace / (static_cast<int>(screen.squad.mercs.size()) - FacesNow()), bar.y + 1);
	}
	for (const bool forward : {false, true})
	{
		if (!scrolls) break;
		// Grey at the end of the list, as stock's disabled arrows.
		const bool works = (forward ? screen.firstFace < static_cast<int>(screen.squad.mercs.size()) - FacesNow() : screen.firstFace > 0);
		const bool down = works && screen.pressedArrow == (forward ? 1 : -1);
		const CoopClientRect rect = ArrowRect(forward);
		screen.arrows.draw(static_cast<std::uint16_t>(!works ? (forward ? 10 : 9) : (forward ? 1 : 0) + (down ? 2 : 0)), rect.x, rect.y);
	}
	SetFont(BLOCKFONT);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_BEIGE);
	SetFontShadow(141);
	CHAR16 sector[128] = {};
	GetSectorIDString(screen.squad.x, screen.squad.y, 0, sector, TRUE);
	std::wstring line = std::wstring(TacticalPlacementWord(Word::Sector)) + L" " + sector + L" -- ";
	// In stock's own line: whom the battle waits for.
	if (FirstOwn(screen.squad.mercs) < 0) line += L"The other player places the squad...";
	else if (screen.places.done && screen.places.waiting) line += L"Waiting for the other player... " + std::to_wstring(screen.places.seconds);
	else if (screen.places.done) line += L"The battle begins...";
	else if (screen.places.seconds) line += L"The other player is ready. The battle begins in " + std::to_wstring(screen.places.seconds) + L"...";
	else line += std::wstring(TacticalPlacementWord(Word::ChooseEntryPositions)) + L"...";
	mprintf(120 + xResOffset, SCREEN_HEIGHT - 145, L"%s", line.c_str());

	if (over != screen.helpButton) { screen.helpButton = over; screen.helpSince = now; }
	if (over < Buttons && now - screen.helpSince >= CoopClientHelpDelayMilliseconds)
		DrawCoopClientHelp(ButtonRect(over), TacticalPlacementWord(HelpFor(over)));
}

void DrawMap() noexcept
{
	const View& view = screen.view;
	if (screen.haveMap)
		BlitBufferToBuffer(screen.map, FRAME_BUFFER, static_cast<UINT16>(view.x), static_cast<UINT16>(view.y),
			static_cast<UINT16>(view.whole ? 1438 : view.width), static_cast<UINT16>(view.whole ? 718 : view.height));
	if (view.whole) screen.border.draw(0, SCREEN_WIDTH / 2 - 1432 / 2 - 40, 60);
	else screen.border.draw(0, xResOffset, yResOffset);
	DrawHatch();
	DrawDolls();
}
}

void BeginCoopPlacement(std::uint64_t battle) noexcept
{
	try
	{
		CoopPlacementRequest request;
		request.battle = battle;
		CoopBookWriter bytes;
		WriteCoopPlacementRequest(bytes, CoopPlacementOrder::Begin, request);
		(void)SendCoopClientBookOrder(CoopPlacementOrderKind(CoopPlacementOrder::Begin), bytes);
	}
	catch (...) {}
}

bool ServeCoopClientPlacement() noexcept
{
	try
	{
		const std::uint64_t pages = CoopClientBookChanges(CoopBookChapter::Placement);
		if (screen.open && pages == screen.pages) return true;
		if (!CoopClientBookPage(CoopBookChapter::Placement, CoopPlacementSquadPage))
		{
			Close();
			return false;
		}
		CoopPlacementSquad squad;
		CoopPlacementPlaces places;
		if (!ReadPage(CoopPlacementSquadPage, squad, ReadCoopPlacementSquad) ||
			!ReadPage(CoopPlacementPlacesPage, places, ReadCoopPlacementPlaces) || !CoopPlacementPlacesFit(squad, places))
			return screen.open; // the pages of one moment come one after the other
		if (!screen.open || screen.squad.battle != squad.battle || screen.squad.mercs.size() != squad.mercs.size())
		{
			Close();
			OpenScreen(std::move(squad), places);
		}
		else
		{
			// A merc may have changed hands.
			screen.squad = std::move(squad);
			screen.places = std::move(places);
			if (hand.selected >= 0 && !Mine(screen.squad.mercs, hand.selected))
				hand.selected = NextUnplaced(screen.squad.mercs, screen.places.tiles, 0);
		}
		screen.pages = pages;
		return true;
	}
	catch (...)
	{
		Close();
		return false;
	}
}

void HandleCoopClientPlacementInput(const InputAtom& event) noexcept
{
	if (!screen.open) return;
	try
	{
		const std::uint16_t kind = event.usEvent;
		const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
		if (box.open()) { box.handle(event); return; }
		if (kind == KEY_DOWN)
		{
			switch (event.usParam)
			{
				case ENTER: Press(Button::Done); break;
				case 'c': if (Enabled(static_cast<std::size_t>(Button::Clear))) Press(Button::Clear); break;
				case 'g': if (Enabled(static_cast<std::size_t>(Button::Group))) Press(Button::Group); break;
				case 's': if (Enabled(static_cast<std::size_t>(Button::Spread))) Press(Button::Spread); break;
				default: break;
			}
			return;
		}
		if (kind == RIGHT_BUTTON_DOWN) { hand.selected = -1; return; }
		if (kind == MOUSE_WHEEL_UP || kind == MOUSE_WHEEL_DOWN)
		{
			const CoopClientRect faces{xResOffset + 91, SCREEN_HEIGHT - 122, SCREEN_WIDTH - 2 * xResOffset - 91, 122};
			if (faces.has(gusMouseXPos, gusMouseYPos)) Scroll((kind == MOUSE_WHEEL_DOWN) != (gGameSettings.fOptions[TOPTION_INVERT_WHEEL] != FALSE));
			return;
		}
		if (kind == LEFT_BUTTON_REPEAT && screen.slider) { Slide(x); return; }
		if (kind == LEFT_BUTTON_DOWN)
		{
			screen.pressed = Buttons;
			screen.pressedArrow = 0;
			screen.pressedMap = screen.slider = false;
			if (const std::size_t button = ButtonAt(x, y); button < Buttons)
			{
				PlayCoopClientButtonSound(true, Enabled(button));
				if (Enabled(button)) screen.pressed = button;
			}
			else if (Scrolls() && ArrowRect(true).has(x, y)) screen.pressedArrow = 1;
			else if (Scrolls() && ArrowRect(false).has(x, y)) screen.pressedArrow = -1;
			else if (Scrolls() && SliderRect().has(x, y)) { screen.slider = true; Slide(x); }
			else if (const int face = FaceAt(x, y); face >= 0)
			{
				if (Mine(screen.squad.mercs, face)) hand.selected = face;
			}
			else screen.pressedMap = screen.view.over(x, y);
			return;
		}
		if (kind != LEFT_BUTTON_UP) return;
		const std::size_t pressed = screen.pressed;
		const int arrow = screen.pressedArrow;
		const bool map = screen.pressedMap;
		screen.pressed = Buttons;
		screen.pressedArrow = 0;
		screen.pressedMap = screen.slider = false;
		if (pressed < Buttons)
		{
			PlayCoopClientButtonSound(false);
			if (ButtonAt(x, y) == pressed) Press(static_cast<Button>(pressed));
		}
		else if (arrow && ArrowRect(arrow > 0).has(x, y)) Scroll(arrow > 0);
		else if (map && screen.view.over(x, y)) ClickMap(x, y);
	}
	catch (...) {}
}

void CoverCoopClientPlacement() noexcept
{
	screen.pressed = Buttons;
	screen.pressedArrow = 0;
	screen.pressedMap = screen.slider = false;
}

void RenderCoopClientPlacement() noexcept
{
	if (!ServeCoopClientPlacement()) return; // the pages went with the connection
	try
	{
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		// Stock's spreading again at the opening, once no other order is under way.
		if (screen.wantSpread && Send(CoopPlacementOrder::Spread)) screen.wantSpread = false;
		if (screen.geometry && screen.haveMap && !box.open())
		{
			ScrollOverheadMap(); // the arrow keys, on a large map
			if (gfOverheadMapDirty) DrawMapPicture();
		}
		LoadMap(now);
		hand.highlighted = box.open() ? -1 : FaceAt(gusMouseXPos, gusMouseYPos);
		drawn = {};
		drawn.shown = true;
		drawn.battle = screen.squad.battle;
		drawn.picture = screen.haveMap;
		drawn.selected = hand.selected;
		drawn.view = screen.view;
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
		DrawMap();
		DrawPanel(now);
		drawn.box = box.draw(TacticalPlacementWord(Word::Ok));
	}
	catch (...) { Close(); }
	SetFontShadow(FONT_MCOLOR_BLACK);
	SetFontBackground(FONT_MCOLOR_BLACK);
}

std::int32_t CoopClientPlacementCursor() noexcept
{
	if (!screen.open) return -1;
	if (box.open() || hand.selected < 0 || !screen.view.over(gusMouseXPos, gusMouseYPos)) return CURSOR_NORMAL;
	const bool valid = ValidAt(gusMouseXPos, gusMouseYPos);
	return hand.group() ? (valid ? CURSOR_PLACEGROUP : CURSOR_DPLACEGROUP) : (valid ? CURSOR_PLACEMERC : CURSOR_DPLACEMERC);
}

bool TakeCoopClientPlacementAnswer(const CoopBookAnswer& answer)
{
	if (!screen.open) return false;
	const std::vector<std::size_t> placed = std::exchange(screen.placing, {});
	if (answer.outcome == CoopBookOutcome::Applied)
	{
		if (placed.empty()) return true;
		// The page that shows them there may still be on its way.
		Tiles tiles = screen.places.tiles;
		for (const std::size_t merc : placed)
			if (merc < tiles.size() && tiles[merc] == NoCoopPlacement) tiles[merc] = 0;
		Placed(hand, screen.squad.mercs, tiles);
		return true;
	}
	if (answer.outcome == CoopBookOutcome::Stale && answer.text.empty()) return true;
	if (answer.outcome == CoopBookOutcome::Refused && answer.detail)
		box.text = TacticalPlacementWord(answer.detail == 1 ? Word::InvalidPlace : Word::NoWayIn);
	else if (const wchar_t* const text = CoopClientBookAnswerText(answer)) box.text = text;
	return true;
}

void LeaveCoopClientPlacement() noexcept { Close(); }

const CoopClientPlacementDrawn& GetCoopClientPlacementDrawn() noexcept { return drawn; }
