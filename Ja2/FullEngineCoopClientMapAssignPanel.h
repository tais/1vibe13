#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_ASSIGN_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_ASSIGN_PANEL_H

#include "FullEngineCoopClientMapAssign.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's assignment menu and its OK boxes on the co-op client's map (S2c),
// in the shared map boxes (FullEngineCoopClientMapBoxes.h): each box is
// stock's popup box with the secondary yellow and centred lines
// (CreateAssignmentsBox, CreateEPCBox, CreateMercRemoveAssignBox,
// CreateTrainingBox, CreateAttributeBox, CreateRepairBox), the squad box's
// lines flush left (CreateSquadBox, S2d); the first opens at the anchor, the
// second beside it level with its parent line, the third beside the second
// (DetermineBoxPositions). The message is DoMapMessageBox's
// box with OK, or with YES and NO for the militia fee's question (S2e).
// Drawn into the frame buffer every frame from the view the Screen builds.
// A popup box's most lines, which also hold the main box and a squad box
// listing every squad and Cancel. The fourth column is the box of prisoners.
inline constexpr std::size_t FullEngineCoopClientMapAssignMostLines = 64;
static_assert(CoopSession::CoopCampaignSquads + 1 <= FullEngineCoopClientMapAssignMostLines &&
	FullEngineCoopClientMapAssign::LineCount <= FullEngineCoopClientMapAssignMostLines, "stock's longest boxes fit");
inline constexpr std::size_t FullEngineCoopClientMapAssignColumns = 4;

struct FullEngineCoopClientMapAssignBoxView
{
	FullEngineCoopClientMapAssign::Box kind = FullEngineCoopClientMapAssign::Box::None;  // None: no box
	std::array<const wchar_t*, FullEngineCoopClientMapAssignMostLines> lines{};          // stock's texts
	std::size_t lineCount = 0;
	std::uint64_t shaded = 0, secondary = 0;  // a bit per line: gray, yellow
	std::int32_t highlight = -1;
};

struct FullEngineCoopClientMapAssignView
{
	// The first box's place: beside the list (POP_UP_BOX_X), level with the merc's row (giBoxY).
	std::int32_t x = 0, y = 0;
	std::array<FullEngineCoopClientMapAssignBoxView, FullEngineCoopClientMapAssignColumns> boxes{};
	std::int32_t parentLine = 0;  // the first box's line the second box hangs from
};

struct FullEngineCoopClientMapAssignMessageView
{
	const wchar_t* text = nullptr;
	const wchar_t* ok = nullptr;   // OK, or YES with a NO
	const wchar_t* no = nullptr;   // null: an OK box
	std::int32_t pressed = -1;     // the button held down (0 OK or YES, 1 NO)
	bool wholeScreen = false;      // tactical's DoMessageBox: centred on the screen (11.24)
};

// The box and line under a screen point, as stock's line regions place them.
struct FullEngineCoopClientMapAssignHit
{
	FullEngineCoopClientMapAssign::Box box = FullEngineCoopClientMapAssign::Box::None;
	std::int32_t line = -1;
};

// What the last frame drew, for the test client.
struct FullEngineCoopClientMapAssignDrawnBox
{
	FullEngineCoopClientMapAssign::Box kind = FullEngineCoopClientMapAssign::Box::None;
	std::int32_t x = 0, y = 0, width = 0, height = 0, lineTop = 0, lineHeight = 0;
	std::size_t lineCount = 0;
	std::uint64_t shaded = 0, secondary = 0;
	std::int32_t highlight = -1;
	std::array<std::array<wchar_t, 32>, FullEngineCoopClientMapAssignMostLines> lines{};
};
struct FullEngineCoopClientMapAssignDrawn
{
	std::uint64_t frames = 0;
	std::array<FullEngineCoopClientMapAssignDrawnBox, FullEngineCoopClientMapAssignColumns> boxes{};
	bool message = false;
	std::int32_t messageX = 0, messageY = 0, messageWidth = 0, messageHeight = 0;
	std::size_t buttonCount = 0;
	std::array<std::int32_t, 2> buttonX{}, buttonY{};
	std::int32_t buttonWidth = 0, buttonHeight = 0, pressed = -1;
	// All of the longest box: an invasion, how it ended and what is lost with the sector.
	std::array<wchar_t, 640> text{};
	// The buttons' words, OK or YES first (S4c: Continue and Stop).
	std::array<std::array<wchar_t, 24>, 2> labels{};
};

// Loads stock's pictures once (the shared map boxes); false (logged) leaves the menu off.
bool FullEngineCoopClientMapAssignReady() noexcept;
// Draws the boxes (null: none, and their boxes are released). A box that
// could not be drawn reads as kind None in the drawn record.
void RenderFullEngineCoopClientMapAssign(const FullEngineCoopClientMapAssignView* view) noexcept;
FullEngineCoopClientMapAssignHit FullEngineCoopClientMapAssignAt(std::int32_t x, std::int32_t y) noexcept;
// Draws the OK box (null: none, and its box is released).
void RenderFullEngineCoopClientMapAssignMessage(const FullEngineCoopClientMapAssignMessageView* view) noexcept;
// The button under a point: 0 OK or YES, 1 NO, -1 none.
std::int32_t FullEngineCoopClientMapAssignMessageButtonAt(std::int32_t x, std::int32_t y) noexcept;
const FullEngineCoopClientMapAssignDrawn& GetFullEngineCoopClientMapAssignDrawn() noexcept;
// Stock's message box for the campaign's shared decisions (11.25): the
// Meanwhile scene, a battle's notice and the enemy's surrender offer. Its own
// box, apart from the one the map's menus and questions and the tactical
// confirmations share; the record fills only the message's fields.
void RenderFullEngineCoopClientCampaignMessage(const FullEngineCoopClientMapAssignMessageView* view) noexcept;
std::int32_t FullEngineCoopClientCampaignMessageButtonAt(std::int32_t x, std::int32_t y) noexcept;
const FullEngineCoopClientMapAssignDrawn& GetFullEngineCoopClientCampaignMessageDrawn() noexcept;

#endif
