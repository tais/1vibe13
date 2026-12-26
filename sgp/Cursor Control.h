#ifndef __CURSOR_DATABASE_
#define __CURSOR_DATABASE_

#include <cstddef>

#include "types.h"
#include "FileMan.h"
#include "vobject.h"
#include "vsurface.h"

#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif


extern void	 UnloadCursorData(UINT32 uiCursorIndex);
extern BOOLEAN	LoadCursorData(UINT32 uiCursorIndex);
extern void	 CursorDatabaseClear(void);
extern BOOLEAN	SetCurrentCursorFromDatabase( UINT32 uiCursorIndex	);
// Select a database cursor for inert presentation. Unlike the legacy selector,
// this never invokes tactical overlays, inherits a roof offset, or falls back
// to a separately loaded legacy cursor file. The caller must handle failure.
BOOLEAN SetPresentationCursorFromDatabase(UINT32 uiCursorIndex) noexcept;
// No picture at the mouse, for the moves where stock marks the tile instead. Only for a
// caller that has such a mark in view.
BOOLEAN HidePresentationCursor() noexcept;
// The held item's picture as the presentation cursor, as stock's item cursor
// (guiExternVo/gusExternVoSubIndex through EXTERN_CURSOR), without the legacy
// blit decorations. On failure the previous external picture is kept.
BOOLEAN SetPresentationItemCursor(UINT32 uiVideoObject, UINT16 usSubIndex) noexcept;
// No picture at the mouse, as the legacy selector's VIDEO_NO_CURSOR.
BOOLEAN HidePresentationCursor() noexcept;

#define ANIMATED_CURSOR							0x02
#define	USE_EXTERN_VO_CURSOR				0x04
#define USE_OUTLINE_BLITTER					0x08

#define	EXTERN_CURSOR				0xFFF0
#define	EXTERN2_CURSOR			0xFFE0
#define	MAX_COMPOSITES			5
#define	CENTER_SUBCURSOR		31000
#define	HIDE_SUBCURSOR			32000

#define	CENTER_CURSOR					32000
#define	RIGHT_CURSOR					32001
#define	LEFT_CURSOR						32002
#define	TOP_CURSOR						32003
#define	BOTTOM_CURSOR					32004

#define CURSOR_TO_FLASH								0x01
#define CURSOR_TO_FLASH2							0x02
#define CURSOR_TO_SUB_CONDITIONALLY		0x04
#define	DELAY_START_CURSOR						0x08
#define CURSOR_TO_PLAY_SOUND			0x10


///////////////////////////////////////////////////////////////////////////////////////////////////
//
// Cursor Database
//
///////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct
{
	UINT8			ubFilename[MAX_FILENAME_LEN];
	BOOLEAN		fLoaded;
	UINT32		uiIndex;
	UINT8			ubFlags;
	UINT8			ubNumberOfFrames;
	HVOBJECT	hVObject;

} CursorFileData;

typedef struct
{
	UINT32 uiFileIndex;
	UINT16 uiSubIndex;
	UINT32 uiCurrentFrame;
	INT16 usPosX;
	INT16 usPosY;

} CursorImage;

typedef struct
{
	CursorImage	Composites[ MAX_COMPOSITES ];
	UINT16			usNumComposites;
	INT16			sOffsetX;
	INT16			sOffsetY;
	UINT16			usHeight;
	UINT16			usWidth;
	UINT8				bFlags;
	UINT8				bFlashIndex;

} CursorData;

extern INT16					gsGlobalCursorYOffset;

// Globals for cursor database offset values
extern INT16					gsCurMouseOffsetX;
extern INT16 				gsCurMouseOffsetY;
extern UINT16				gsCurMouseHeight;
extern UINT16				gsCurMouseWidth;

extern UINT32				guiExternVo;
extern UINT16				gusExternVoSubIndex;
extern UINT32 				guiExtern2Vo;
extern UINT16				gusExtern2VoSubIndex;
extern BOOLEAN				gfExternUse2nd;

typedef void (*MOUSEBLT_HOOK)( void );

void InitCursorDatabase(
	CursorFileData *pCursorFileData,
	CursorData *pCursorData,
	std::size_t dataFileCount,
	std::size_t cursorCount );
void SetMouseBltHook( MOUSEBLT_HOOK pMouseBltOverride );

BOOLEAN SetExternVOData( UINT32 uiCursorIndex, HVOBJECT hVObject, UINT16 usSubIndex );
void RemoveExternVOData( UINT32 uiCursorIndex );


#ifdef __cplusplus
}
#endif

// Stock's cursor decorations (the AP number, the chance-to-hit bar) for a
// presentation cursor: SetPresentationCursorFromDatabase draws the picture,
// then these write into the same 64 x 64 mouse buffer, inside the cursor's
// box, as stock's DrawMouseText and DrawChanceToHitBars do. They never call
// the legacy blit hook or read a tactical global.
struct PresentationCursorBox
{
	INT16 hotX = 0;     // the hotspot in the box (the cursor's sOffsetX/Y)
	INT16 hotY = 0;
	UINT16 width = 0;   // the largest composite, hidden ones included
	UINT16 height = 0;
};
// The box of the database cursor the last SetPresentationCursorFromDatabase
// drew. FALSE after any other selection: a held item, no cursor, the legacy
// selector, or the wait cursor's blank delay.
BOOLEAN GetPresentationCursorBox(PresentationCursorBox& box) noexcept;

struct PresentationCursorText
{
	INT32 font = -1;            // a loaded font; anything else draws no text
	CHAR16 text[24] = {};       // NUL-terminated
	UINT8 foreground = 0;       // palette indices of the font, as SetFont*
	UINT8 background = 0;
	UINT8 shadow = 0;
	BOOLEAN centred = FALSE;    // centred in the box, else centred on (x, y)
	INT16 x = 0;
	INT16 y = 0;
	INT16 shiftY = 0;           // then so much lower (stock's body part, its count)
	INT16 column = -1;          // then on this column instead of the centred one
};
// One of stock's chance-to-hit bars, already laid out (the cursor model's
// ComputeChanceBarGeometry and ChanceBarFillPixels); colours are FROMRGB.
struct PresentationCursorBar
{
	INT16 left = 0;
	INT16 right = 0;
	INT16 top = 0;
	UINT16 interior = 0;        // 0 draws no bar
	UINT16 fill = 0;
	UINT32 borderTop = 0;
	UINT32 borderBottom = 0;
	UINT32 bar = 0;
	UINT32 background = 0;
	UINT32 lowerBar = 0;
	UINT32 lowerBackground = 0;
};
struct PresentationCursorDecoration
{
	PresentationCursorText text;
	// Stock's other lines around the number: the aimed body part, the rounds of
	// full auto and the rounds in the gun. An empty one draws nothing.
	PresentationCursorText notes[3];
	UINT8 barCount = 0;
	PresentationCursorBar bars[10];
};
struct PresentationCursorDecorated
{
	BOOLEAN text = FALSE;       // the text was printed...
	INT16 textX = 0;            // ...at the point FindFontCenterCoordinates gave
	INT16 textY = 0;
	UINT8 bars = 0;
	UINT8 notes = 0;            // one bit for each note printed
};
// Draws the decoration over the presentation cursor and dirties the cursor.
// FALSE with nothing drawn when no presentation cursor is selected or the
// decoration is malformed, FALSE when drawing failed part-way; text in an
// unloaded font is skipped, not an error. Every pixel is clipped to the
// cursor's box, and the font settings are restored.
BOOLEAN DecoratePresentationCursor(
	const PresentationCursorDecoration& decoration,
	PresentationCursorDecorated* drawn) noexcept;

#endif

