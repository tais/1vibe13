// SDL3-backed video manager. It owns native PIXEL frame/back/cursor buffers
// and presents the shipped 32-bit build through an ARGB8888 streaming texture.
// The legacy Lock*Buffer / InvalidateRegion* / RefreshScreen API remains as a
// compatibility layer; no DirectDraw surface or RGB565 framebuffer survives.

#include "types.h"
#include "video.h"
#include "vsurface.h"
#include "himage.h"
#include "input.h"   // gusMouseXPos / gusMouseYPos for cursor composite
#include "sysutil.h" // guiSAVEBUFFER
#include "FrameOverlay.h"
#include "DEBUG.H"

// RenderStaticWorldRect: tile-engine entry point we use to paint the
// new strip that scrolled into view (lives in TileEngine/renderworld.cpp).
// Declared here instead of including the header to keep the video <-
// tile-engine dependency loose.
extern void RenderStaticWorldRect(INT16 sLeft, INT16 sTop, INT16 sRight, INT16 sBottom, BOOLEAN fDynamicsToo);

// Scroll-shift integration: these globals live in TileEngine and let
// us know how far the camera moved between the previous frame and the
// upcoming render. JA2 1.13's ScrollBackground accumulates the scroll
// magnitude (always positive) into gsScrollX/YIncrement and records
// the direction(s) bitwise in guiScrollDirection (SCROLL_LEFT bit
// 0x08, SCROLL_RIGHT 0x04, SCROLL_UP 0x01, SCROLL_DOWN 0x02). We
// reconstruct the signed delta from those, then shift the previous
// frame's pixels accordingly so JA2's static-world render can paint
// over them cleanly with no trail at the old screen positions.
extern INT16 gsScrollXIncrement;
extern INT16 gsScrollYIncrement;
extern INT32 guiScrollDirection;
extern BOOLEAN gfRenderScroll;
extern INT16 gsVIEWPORT_START_X;
extern INT16 gsVIEWPORT_END_X;
extern INT16 gsVIEWPORT_WINDOW_START_Y;
extern INT16 gsVIEWPORT_WINDOW_END_Y;

// Pulled from renderworld.h's SCROLL_* defines (we don't include the
// header to keep video <- tile-engine dependencies one-way).
#define SCROLL_UP    0x00000001
#define SCROLL_DOWN  0x00000002
#define SCROLL_RIGHT 0x00000004
#define SCROLL_LEFT  0x00000008

#include <SDL3/SDL.h>

#include <Engine/Core/UniqueResourcePtr.h>
#include <Engine/Adapters/Legacy/PlatformVideoBackend.h>
#include <Engine/Adapters/Legacy/PlatformTime.h>

#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <memory>
#include <new>

extern UINT16 SCREEN_WIDTH;
extern UINT16 SCREEN_HEIGHT;

// Resolved from the Ja2.ini SCREEN_MODE_WINDOWED key (and /WINDOWED,
// /FULLSCREEN command-line overrides) in GetRuntimeSettings(), which
// runs before InitializeVideoManager(). 1 == windowed, 0 == fullscreen.
extern int iScreenMode;

// Opt-in cursor confinement. Set from Ja2.ini [Ja2 Settings] LOCK_MOUSE_TO_WINDOW
// in GetRuntimeSettings() (sgp.cpp). Default false -- if the key is absent or 0 the
// cursor is never grabbed, so windowed play feels exactly as it did before.
bool gfLockMouseToWindow = false;

// ---- State -----------------------------------------------------------------

// Real monotonic wall-clock in nanoseconds. The frame-rate cap below must NOT
// use SDL_GetTicksNS: this pinned SDL3 snapshot's Apple arm64 timer is broken
// (SDL_GetPerformanceCounter returns ns but SDL_GetPerformanceFrequency returns
// the mach-tick rate, 3/125), so SDL_GetTicks runs ~41.7x too fast -- the cap's
// deadline is always "in the past", it never throttles, and the loop spins the
// CPU uncapped. The shared platform facade uses a reliable steady clock and
// also lets deterministic hosts drive timing from one source.
static Uint64 RealTicksNS(void) { return PlatformNowNanoseconds(); }

struct WindowReleaser
{
	void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
};
struct RendererReleaser
{
	void operator()(SDL_Renderer* renderer) const { SDL_DestroyRenderer(renderer); }
};
struct TextureReleaser
{
	void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
};
struct SurfaceReleaser
{
	void operator()(SDL_Surface* surface) const { SDL_DestroySurface(surface); }
};
using WindowOwner = UniqueResourcePtr<SDL_Window, WindowReleaser>;
using RendererOwner = UniqueResourcePtr<SDL_Renderer, RendererReleaser>;
using TextureOwner = UniqueResourcePtr<SDL_Texture, TextureReleaser>;
using SurfaceOwner = UniqueResourcePtr<SDL_Surface, SurfaceReleaser>;

static WindowOwner gWindow;

// While the game window is focused, confine the cursor (edge pixels stay
// reachable -- the tactical screen scrolls by pushing the mouse to the edge)
// and drop the RESIZABLE flag so the OS never shows resize arrows over our
// hidden cursor. On focus loss both revert, so the window can be moved and
// resized normally from the desktop.
//
// Gated behind LOCK_MOUSE_TO_WINDOW (default off): when disabled we make sure the
// window is left ungrabbed and freely resizable and do nothing else.
void ApplyFocusMouseLock(SDL_Window* win, bool focused)
{
	if (!win) return;
	if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) return;
	if (!gfLockMouseToWindow)
	{
		SDL_SetWindowMouseGrab(win, false);
		SDL_SetWindowResizable(win, true);
		return;
	}
	SDL_SetWindowMouseGrab(win, focused);
	SDL_SetWindowResizable(win, !focused);
}
static RendererOwner gRenderer;
static TextureOwner gFrameTex;

// Owned native-pixel buffers, one per logical surface. The raw aliases preserve
// the legacy lock API, while the unique_ptrs make partial initialization and
// repeated shutdown safe. Pitch is SCREEN_WIDTH * sizeof(PIXEL) (no padding).
static std::unique_ptr<PIXEL[]> gFrameBufferStorage;
static std::unique_ptr<PIXEL[]> gBackBufferStorage;
static std::unique_ptr<PIXEL[]> gMouseBufferStorage;
static PIXEL* gFrameBuffer = nullptr;
static PIXEL* gBackBuffer  = nullptr;
static PIXEL* gMouseBuf    = nullptr;
static int     gMouseBufW   = MAX_CURSOR_WIDTH;
static int     gMouseBufH   = MAX_CURSOR_HEIGHT;
// Hotspot offset within gMouseBuf -- the "click point" of the cursor
// sprite relative to its top-left. Captured by SetMouseCursorProperties
// from the cursor database; composited at (mouseX - hotX, mouseY - hotY).
static INT16   gMouseCursorHotX = 0;
static INT16   gMouseCursorHotY = 0;
// Cursor pixels live outside the normal framebuffer invalidation funnel. Track
// changes explicitly so a stationary, unchanged cursor does not force a texture
// upload on every idle frame.
static bool    gCursorDirty = true;
static HVOBJECT gLegacyCursorStore = nullptr;
static bool    gScreenshotRequested = false;
static bool    gVideoSuspended = false;

// Magenta sentinel marking transparent pixels in gMouseBuf. ETRLE blits only
// write opaque pixels; surrounding pixels retain this key. It deliberately
// preserves black cursor outlines, which a zero-valued key used to erase.
#if SGP_PIXEL_DEPTH == 32
static constexpr PIXEL kCursorTransparent = 0xFFFF00FFu;  // ARGB8888 opaque magenta
#else
static constexpr PIXEL kCursorTransparent = 0xF81F;       // RGB565 magenta
#endif

// Accumulated dirty rect (in framebuffer pixels). Empty when L>=R.
static INT32 gDirtyL = 0, gDirtyT = 0, gDirtyR = 0, gDirtyB = 0;

// Idle-frame instrumentation (perf v3 #7). Semantic "something changed since the
// last present" flag, set by the engine's invalidation funnel (ExpandDirtyRect /
// DirtyFullScreen) and read+reset once per present in RefreshScreenInternal. This
// is MEASUREMENT-ONLY plumbing: a follow-up may gate the present on it, but for now
// it only feeds the would-be-skippable counter. Single-threaded (render + game
// logic both run on the main thread), so a plain bool is sufficient.
static bool gFrameDirty = true;
static void MarkFrameDirtyInternal() { gFrameDirty = true; }

// Optional frame-end callback the game uses for overlays.
static void (*gRefreshOverride)() = nullptr;

// ---- Globals declared in video.h ------------------------------------------
SGPPaletteEntry gSgpPalette[256] = {};
UINT32 guiFrameBufferState = BUFFER_READY;
UINT32 guiMouseBufferState = BUFFER_DISABLED;

// ---- Helpers --------------------------------------------------------------

// msvc_compat.h defines `min` and `max` as preprocessor macros for
// Win32-API parity; using std::min / std::max would get eaten. Parens
// suppress the macro at the call site.
static void ExpandDirtyRect(INT32 L, INT32 T, INT32 R, INT32 B)
{
	if (L < 0) L = 0;
	if (T < 0) T = 0;
	if (R > (INT32)SCREEN_WIDTH)  R = SCREEN_WIDTH;
	if (B > (INT32)SCREEN_HEIGHT) B = SCREEN_HEIGHT;
	if (L >= R || T >= B) return;
	MarkFrameDirtyInternal(); // a non-empty invalidation == a real visual change this frame
	if (gDirtyL >= gDirtyR || gDirtyT >= gDirtyB) {
		gDirtyL = L; gDirtyT = T; gDirtyR = R; gDirtyB = B;
	} else {
		if (L < gDirtyL) gDirtyL = L;
		if (T < gDirtyT) gDirtyT = T;
		if (R > gDirtyR) gDirtyR = R;
		if (B > gDirtyB) gDirtyB = B;
	}
}

static void DirtyFullScreen()
{
	MarkFrameDirtyInternal();
	gDirtyL = 0; gDirtyT = 0;
	gDirtyR = SCREEN_WIDTH; gDirtyB = SCREEN_HEIGHT;
}

static void ConfigureCompatibilityRgbDistribution()
{
	// Live storage is native PIXEL/ARGB8888, but STCI, old mod fields, and
	// APIs with "16BPP" in their names still exchange RGB565 tokens.
	gusRedMask = 0xF800;
	gusGreenMask = 0x07E0;
	gusBlueMask = 0x001F;
	gusRedShift = 8;
	gusGreenShift = 3;
	gusBlueShift = -3;
}

// Raw damage accumulation remains private to the SDL adapter. Public
// Invalidate* compatibility symbols live in LegacyFrameInvalidationGateway and
// cross the engine-owned FrameInvalidator contract before reaching these.
void PlatformVideoInvalidateRegion(
	std::int32_t left, std::int32_t top,
	std::int32_t right, std::int32_t bottom)
{
	ExpandDirtyRect(left, top, right, bottom);
}

void PlatformVideoInvalidateAll()
{
	DirtyFullScreen();
}

void PlatformVideoMarkFrameChanged()
{
	MarkFrameDirtyInternal();
}

// ---- Public API -----------------------------------------------------------

static bool CreateFrameRenderer()
{
	gRenderer.reset(SDL_CreateRenderer(gWindow.get(), nullptr));
	if (!gRenderer) {
		std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
		return false;
	}

	// Cap presentation to the display's refresh (vsync) by default. JA2 is a 2D
	// game whose logic runs off its own clock; without this the render loop
	// presents as fast as it can spin -- thousands of frames/second of a single
	// textured quad -- which pegs the GPU and tears. Opt out with JA2_VSYNC=0.
	{
		const char* v = std::getenv("JA2_VSYNC");
		if (!(v && v[0] == '0')) SDL_SetRenderVSync(gRenderer.get(), 1);
	}

	// Establish a fixed 640x480 (logical) coordinate space. Default mode
	// is LETTERBOX: aspect-correct, scales smoothly as the window
	// resizes, crisp at the native integer multiples (e.g. exact 2x on a
	// 2x Retina panel). JA2_PIXEL_PERFECT=1 switches to INTEGER_SCALE for
	// pixel-perfect output at the cost of stepwise resizing + black bars.
	// Either way the texture's NEAREST scale mode (set below) means no
	// colour blending -- pixel values reach the screen unchanged.
	// Mouse coordinates are mapped back into this logical space in the
	// event pump via SDL_ConvertEventToRenderCoordinates.
	const bool pixelPerfect = (SDL_getenv("JA2_PIXEL_PERFECT") != nullptr);
	const SDL_RendererLogicalPresentation presMode =
		pixelPerfect ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
		             : SDL_LOGICAL_PRESENTATION_LETTERBOX;
	if (!SDL_SetRenderLogicalPresentation(gRenderer.get(), SCREEN_WIDTH, SCREEN_HEIGHT,
	                                      presMode)) {
		std::fprintf(stderr, "[video] SDL_SetRenderLogicalPresentation failed: %s\n",
		             SDL_GetError());
	}
	return true;
}

// The one picture that goes to the screen each frame.
static bool CreateFrameTexture()
{
	gFrameTex.reset(SDL_CreateTexture(gRenderer.get(),
#if SGP_PIXEL_DEPTH == 32
		SDL_PIXELFORMAT_ARGB8888,
#else
		SDL_PIXELFORMAT_RGB565,
#endif
		SDL_TEXTUREACCESS_STREAMING,
		SCREEN_WIDTH, SCREEN_HEIGHT));
	if (!gFrameTex) {
		std::fprintf(stderr, "SDL_CreateTexture failed: %s\n",
		             SDL_GetError());
		return false;
	}
	SDL_SetTextureScaleMode(gFrameTex.get(), SDL_SCALEMODE_NEAREST);
	return true;
}

BOOLEAN InitializeVideoManager(void)
{
	if (SCREEN_WIDTH == 0)  SCREEN_WIDTH  = 640;
	if (SCREEN_HEIGHT == 0) SCREEN_HEIGHT = 480;

	if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_Init(SDL_INIT_VIDEO)) {
		std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
		return FALSE;
	}

	// HIGH_PIXEL_DENSITY: on a Retina/HiDPI display, ask SDL for a
	// window whose renderer targets the full *physical* pixel backing
	// (e.g. 1280x960 behind a 640x480 logical window at 2x) instead of
	// letting the OS compositor blur a 640x480 image up to the panel.
	// Combined with the logical presentation set below, this is what
	// makes the bitmap glyphs land on real pixels and read crisp.
	//
	// Honour the Ja2.ini windowed/fullscreen setting (iScreenMode 0 ==
	// fullscreen). SDL_WINDOW_FULLSCREEN in SDL3 is borderless desktop
	// fullscreen by default (no exclusive video-mode switch), which is
	// what we want: the logical presentation + letterbox below scales the
	// 640x480 content to the display and the OS keeps its resolution.
	SDL_WindowFlags winFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
	if (iScreenMode == 0) winFlags |= SDL_WINDOW_FULLSCREEN;
	gWindow.reset(SDL_CreateWindow(
		"Jagged Alliance 2 1.13 (SDL3 port)",
		SCREEN_WIDTH, SCREEN_HEIGHT,
		winFlags));
	if (!gWindow) {
		std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
		ShutdownVideoManager();
		return FALSE;
	}
	// The whole UI is laid out for 640x480; never let the window shrink
	// below that. Besides being sensible, it stops the integer/letterbox
	// scaler from hitting a degenerate (<1x) state mid-resize, which left
	// SDL's render-command queue half-built and tripped an assertion.
	SDL_SetWindowMinimumSize(gWindow.get(), SCREEN_WIDTH, SCREEN_HEIGHT);

	// In windowed mode, lock the window to the game's aspect ratio so a
	// user resize keeps proportions instead of producing a stretched window
	// with uneven letterbox bars. Passing the same value as both the min and
	// max aspect pins it exactly. Ignored in fullscreen (iScreenMode 0).
	if (iScreenMode != 0) {
		const float aspect = (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT;
		SDL_SetWindowAspectRatio(gWindow.get(), aspect, aspect);

		// Confine the cursor to the window while it has focus, like the
		// original fullscreen game felt: no accidental clicks onto the
		// desktop mid-firefight. Focus loss (Cmd/Alt-Tab) releases the
		// grab in sdl_input.cpp, so getting out is always possible.
		ApplyFocusMouseLock(gWindow.get(), true);
	}

	if (!CreateFrameRenderer() || !CreateFrameTexture()) {
		ShutdownVideoManager();
		return FALSE;
	}

	// JA2 renders its own cursor (crosshairs, walk, look, etc.) into
	// gMouseBuf and we composite it onto the framebuffer below; hide
	// the OS arrow so it doesn't double up on top.
	if (!SDL_HideCursor()) {
		std::fprintf(stderr, "[video] SDL_HideCursor() failed: %s\n", SDL_GetError());
	}

	const size_t framePixels = (size_t)SCREEN_WIDTH * SCREEN_HEIGHT;
	// The lock API always exposes a MAX_CURSOR_WIDTH stride. Allocate that
	// fixed capacity on every initialization too; using the dimensions of the
	// last cursor made a video-manager restart allocate a smaller buffer while
	// retaining the larger pitch, so the next multi-row cursor wrote past it.
	const size_t mousePixels =
		(size_t)MAX_CURSOR_WIDTH * MAX_CURSOR_HEIGHT;
	auto frameBuffer = std::unique_ptr<PIXEL[]>(new (std::nothrow) PIXEL[framePixels]());
	auto backBuffer  = std::unique_ptr<PIXEL[]>(new (std::nothrow) PIXEL[framePixels]());
	auto mouseBuffer = std::unique_ptr<PIXEL[]>(new (std::nothrow) PIXEL[mousePixels]());
	if (!frameBuffer || !backBuffer || !mouseBuffer) {
		std::fprintf(stderr, "video: heap buffer alloc failed\n");
		ShutdownVideoManager();
		return FALSE;
	}
	std::fill_n(mouseBuffer.get(), mousePixels, kCursorTransparent);
	gFrameBufferStorage = std::move(frameBuffer);
	gBackBufferStorage  = std::move(backBuffer);
	gMouseBufferStorage = std::move(mouseBuffer);
	gFrameBuffer = gFrameBufferStorage.get();
	gBackBuffer  = gBackBufferStorage.get();
	gMouseBuf    = gMouseBufferStorage.get();
	gMouseBufW = MAX_CURSOR_WIDTH;
	gMouseBufH = MAX_CURSOR_HEIGHT;
	gMouseCursorHotX = 0;
	gMouseCursorHotY = 0;
	gCursorDirty = true;
	gScreenshotRequested = false;
	gVideoSuspended = false;

	// Initialize the historical RGB565 token masks from himage.cpp. Live
	// framebuffer colours are ARGB8888, but asset and mod-compatibility APIs
	// still use these masks when explicitly packing a 16-bit token:
	//     r16 = (r << gusRedShift)   & gusRedMask
	//     g16 = (g << gusGreenShift) & gusGreenMask
	//     b16 = (b << gusBlueShift)  & gusBlueMask
	// For RGB565 (R in bits 15-11, G in 10-5, B in 4-0), an 8-bit r
	// becomes 5-bit r by shifting left 8 (then masking with 0xF800);
	// 8-bit g becomes 6-bit g shifted left 3 (masked 0x07E0); 8-bit
	// b becomes 5-bit b shifted right 3 (masked 0x001F).
	// Keeping them initialized also makes the optional 16-bit compatibility
	// build and old token-producing mod code deterministic.
	ConfigureCompatibilityRgbDistribution();

	DirtyFullScreen();
	guiFrameBufferState = BUFFER_READY;
	guiMouseBufferState = BUFFER_DISABLED;
	return TRUE;
}

void ShutdownVideoManager(void)
{
	if (gLegacyCursorStore)
	{
		DeleteVideoObject(gLegacyCursorStore);
		gLegacyCursorStore = nullptr;
	}
	gScreenshotRequested = false;
	gVideoSuspended = false;
	gFrameBuffer = nullptr;
	gBackBuffer  = nullptr;
	gMouseBuf    = nullptr;
	gFrameBufferStorage.reset();
	gBackBufferStorage.reset();
	gMouseBufferStorage.reset();
	// SDL resources are hierarchical: texture before renderer, renderer before
	// window. reset() keeps partial initialization and repeated shutdown safe.
	gFrameTex.reset();
	gRenderer.reset();
	gWindow.reset();
}

// Exposed so the event pump (sgp.cpp) can map window-space mouse
// coordinates into the renderer's logical 640x480 space.
SDL_Renderer* SGP_GetSDLRenderer(void) { return gRenderer.get(); }

// Windows takes the graphics device away now and then (a driver update, a remote
// desktop, a sleeping laptop). Its textures are gone then, and after a lost device the
// renderer too; the frame itself lives in our own memory and only has to be sent again.
void SGP_RecoverRenderer(bool rendererLost)
{
	if (!gWindow || !gRenderer) return;
	gFrameTex.reset();
	if (rendererLost)
	{
		gRenderer.reset();
		if (!CreateFrameRenderer()) return;
	}
	if (!CreateFrameTexture()) return;
	InvalidateScreen();
}

void SuspendVideoManager(void)
{
	// SDL retains the renderer resources across ordinary focus/minimize
	// transitions, but preserve the legacy lifecycle state so callers can
	// distinguish a real resume from a spurious restore request.
	gVideoSuspended =
		gFrameBuffer && gBackBuffer && gMouseBuf &&
		gRenderer && gFrameTex;
}

BOOLEAN RestoreVideoManager(void)
{
	if (!gVideoSuspended) return FALSE;
	if (!gFrameBuffer || !gBackBuffer || !gMouseBuf ||
		!gRenderer || !gFrameTex)
		return FALSE;

	gVideoSuspended = false;
	guiFrameBufferState = BUFFER_DIRTY;
	if (guiMouseBufferState != BUFFER_DISABLED)
		guiMouseBufferState = BUFFER_DIRTY;
	gCursorDirty = true;
	DirtyFullScreen();
	return TRUE;
}

void GetCurrentVideoSettings(UINT16* w, UINT16* h, UINT8* depth)
{
	if (w)     *w     = SCREEN_WIDTH;
	if (h)     *h     = SCREEN_HEIGHT;
	if (depth) *depth = 16;
}

BOOLEAN CanBlitToFrameBuffer(void)
{
	return gFrameBuffer && guiFrameBufferState == BUFFER_READY;
}

BOOLEAN CanBlitToMouseBuffer(void)
{
	return gMouseBuf && guiMouseBufferState == BUFFER_READY;
}

void SetFrameBufferRefreshOverride(PTR cb)
{
	gRefreshOverride = (void(*)())cb;
}

// All four "surface" locks return their corresponding heap buffer +
// the width-in-bytes pitch. JA2 doesn't actually exercise the
// primary/back distinction on the SDL3 path because the renderer
// owns presentation; the buffers are kept separate to preserve the
// game's expectations and to leave room for a later split if needed.
PTR  LockPrimarySurface(UINT32* pitch) { if (pitch) *pitch = SCREEN_WIDTH * sizeof(PIXEL); return gFrameBuffer; }
void UnlockPrimarySurface(void)        {}

PTR  LockBackBuffer(UINT32* pitch)     { if (pitch) *pitch = SCREEN_WIDTH * sizeof(PIXEL); return gBackBuffer; }
void UnlockBackBuffer(void)            {}

PTR  LockFrameBuffer(UINT32* pitch)    { if (pitch) *pitch = SCREEN_WIDTH * sizeof(PIXEL); return gFrameBuffer; }
void UnlockFrameBuffer(void)           {}

// Fixed pitch -- gMouseBuf is always allocated at MAX_CURSOR_WIDTH so
// every cursor (regardless of its declared width via
// SetMouseCursorProperties) lives in the same backing layout. Returning
// a pitch that tracks gMouseBufW would have ETRLE write small-stride
// data into a 64-wide allocation, causing the next row to overlap the
// previous row's tail and producing sheared/"mirrored"-looking cursors.
PTR  LockMouseBuffer(UINT32* pitch)    { if (pitch) *pitch = MAX_CURSOR_WIDTH * sizeof(PIXEL); return gMouseBuf; }
void UnlockMouseBuffer(void)           {}

BOOLEAN GetRGBDistribution(void)
{
	ConfigureCompatibilityRgbDistribution();
	return TRUE;
}

BOOLEAN GetPrimaryRGBDistributionMasks(UINT32* r, UINT32* g, UINT32* b)
{
	if (!r || !g || !b) return FALSE;
	ConfigureCompatibilityRgbDistribution();
	*r = gusRedMask;
	*g = gusGreenMask;
	*b = gusBlueMask;
	return TRUE;
}

BOOLEAN Set8BPPPalette(SGPPaletteEntry* pal)
{
	if (!pal) return FALSE;
	std::memcpy(gSgpPalette, pal, sizeof(gSgpPalette));
	return TRUE;
}

// "Scroll happened" hook. When the camera is moving (scroll inertia)
// we promote that into a RENDER_FLAG_FULL on the engine's render-flag
// bitmask so RenderWorld this frame does a full repaint -- the
// streaming-texture pipeline has no persistent back-buffer for the
// engine's incremental render to rely on across camera shifts.
//
// We check ALL three scroll-active conditions because they fire on
// different frames within a single user-held-arrow-key:
//   - gfRenderScroll: set by ScrollBackground on the frames where
//     NEXTSCROLL counter actually commits a scroll step (1 per N
//     frames -- the camera advances in discrete steps).
//   - gfScrollInertia: TRUE throughout the entire scroll, including
//     the in-between frames where the camera hasn't advanced yet
//     (we still need FULL on those frames because the engine's
//     RenderDynamicWorld will compute merc screen positions from the
//     CURRENT camera, and if RenderStaticWorld isn't keeping pace the
//     merc visibly drifts over a stale background -- exactly the
//     "merc warps with a trail" symptom).
//   - gfScrollPending: TRUE on the very first scroll-input frame
//     before inertia kicks in.
//
// We deliberately do NOT memmove the framebuffer pixels in lockstep
// with the camera the way stracciatella's ScrollJA2Background does --
// screen-fixed overlays drawn into FRAME_BUFFER outside of the world
// render (ScrollString status messages, merc dialogue face + text,
// etc.) get shifted along with everything else and leave ghosts. A
// full re-render every scroll frame is heavier but visually clean.
//
// All scroll-delta globals get reset here so they don't accumulate
// between frames.
extern BOOLEAN gfScrollInertia;
extern BOOLEAN gfScrollPending;

// --- Scroll-cost instrumentation (perf v3 #6, instrumentation only) --------
// Opt-in via env JA2_SCROLL_PROFILE=1. Quantifies the suspected per-scroll-frame
// cost (full RenderWorld re-render + ~1.2MB framebuffer upload) versus idle
// frames, so the incremental world-texture rewrite (a separate future PR) can be
// gated on real numbers. Disabled => the only overhead is one bool store per
// frame; enabled => a few RealTicksNS() reads + a stderr summary every N frames.
static bool gScrollFrameActive = false;
bool Sgp_IsScrollFrameActive(void) { return gScrollFrameActive; }

static bool ScrollProfileEnabled(void)
{
	static const bool on = []{
		const char* s = std::getenv("JA2_SCROLL_PROFILE");
		return s && std::atoi(s) != 0;
	}();
	return on;
}

namespace {
struct ScrollProfBucket {
	Uint64 frames      = 0;   // frames seen in this bucket
	double renderMs    = 0.0; // summed RenderWorld() time
	double uploadMs    = 0.0; // summed SDL_UpdateTexture time
	Uint64 uploadBytes = 0;   // summed bytes pushed to the texture
};
} // namespace
static ScrollProfBucket gProfScroll; // scroll-active frames
static ScrollProfBucket gProfIdle;   // idle (non-scroll) frames

// Emit a rolling summary every kReportEvery presents and reset the buckets, so
// the log stays readable instead of one line per frame.
static void ScrollProfileMaybeReport(void)
{
	static const Uint64 kReportEvery = 240;
	const Uint64 total = gProfScroll.frames + gProfIdle.frames;
	if (total < kReportEvery) return;

	auto avg = [](double sum, Uint64 n) { return n ? sum / (double)n : 0.0; };
	std::fprintf(stderr,
		"[scrollprof] scroll: %llu fr  render %.3f ms/fr  upload %.3f ms/fr  %.1f KB/fr"
		"  |  idle: %llu fr  render %.3f ms/fr  upload %.3f ms/fr  %.1f KB/fr\n",
		(unsigned long long)gProfScroll.frames,
		avg(gProfScroll.renderMs, gProfScroll.frames),
		avg(gProfScroll.uploadMs, gProfScroll.frames),
		avg((double)gProfScroll.uploadBytes, gProfScroll.frames) / 1024.0,
		(unsigned long long)gProfIdle.frames,
		avg(gProfIdle.renderMs, gProfIdle.frames),
		avg(gProfIdle.uploadMs, gProfIdle.frames),
		avg((double)gProfIdle.uploadBytes, gProfIdle.frames) / 1024.0);

	gProfScroll = ScrollProfBucket();
	gProfIdle   = ScrollProfBucket();
}

// Record this present's upload cost into the scroll/idle bucket. Increments the
// frame count (one present == one frame for bucketing purposes), then reports.
static void ScrollProfileRecordUpload(double ms, Uint64 bytes)
{
	ScrollProfBucket& b = gScrollFrameActive ? gProfScroll : gProfIdle;
	b.frames++;
	b.uploadMs    += ms;
	b.uploadBytes += bytes;
	ScrollProfileMaybeReport();
}

// Game-loop hook: fold the measured RenderWorld() time into the current frame's
// bucket. Runs before the present (which increments the frame count), so the
// render time lands in the same bucket the upload will.
void Sgp_ScrollProfileRecordRender(double dMilliseconds)
{
	if (!ScrollProfileEnabled()) return;
	(gScrollFrameActive ? gProfScroll : gProfIdle).renderMs += dMilliseconds;
}

static void ShiftFrameBufferForScroll()
{
	const bool scrolled = (gfRenderScroll
		|| gfScrollInertia
		|| gfScrollPending
		|| gsScrollXIncrement != 0
		|| gsScrollYIncrement != 0);
	// Latch the per-frame scroll-active flag for the instrumentation. This hook
	// runs once per frame between ScrollWorld() and RenderWorld(), so the flag is
	// valid for the whole frame (RenderWorld + the present that follows).
	gScrollFrameActive = scrolled;
	gsScrollXIncrement = 0;
	gsScrollYIncrement = 0;
	gfRenderScroll = FALSE;
	guiScrollDirection = 0;
	if (scrolled) {
		// RENDER_FLAG_FULL = 0x1 (renderworld.h). NOTE: an earlier draft
		// of this hook hard-coded the value as 0x4, which is actually
		// RENDER_FLAG_MARKED -- the symptom was "merc warps with a trail,
		// map only updates when scroll stops" because RenderWorld took
		// the MARKED branch (RenderMarkedWorld renders nothing unless
		// MAPELEMENT_REDRAW is set on a tile) instead of the FULL branch.
		extern void SetRenderFlags(UINT32 uiFlags);
		SetRenderFlags(0x00000001 /*RENDER_FLAG_FULL*/);
	}
}

void StartFrameBufferRender(void) {}
void EndFrameBufferRender(void)
{
	// This pair historically bracketed direct framebuffer writes. There is no
	// lock to release on heap storage, but ending the bracket still promises
	// that new pixels will be presented. A state-only update would leave the
	// SDL partial-upload rectangle empty and retain stale texture pixels.
	guiFrameBufferState = BUFFER_DIRTY;
	DirtyFullScreen();
}

// Explicit hook called from gamescreen.cpp's HandleTacticalScreen
// between ScrollWorld() (which COMMITS the scroll and sets
// gsScrollX/YIncrement + guiScrollDirection) and RenderWorld() (which
// paints the new camera position into gFrameBuffer). Doing it here
// instead of StartFrameBufferRender ensures the shift matches the
// SAME frame's scroll delta -- not one frame stale.
void Sgp_ShiftFrameBufferForScroll(void) {
	ShiftFrameBufferForScroll();
}

// Cursor save buffer for the pixels we're about to overdraw, so we can
// restore them after the SDL upload and keep gFrameBuffer clean across
// frames. The main menu / laptop / map screens don't repaint their
// background every frame, so without save/restore the cursor would
// leave a trail wherever the mouse has been.
static PIXEL gCursorSavePixels[MAX_CURSOR_WIDTH * MAX_CURSOR_HEIGHT];
static INT32  gCursorSaveX0 = 0, gCursorSaveY0 = 0;
static INT32  gCursorSaveX1 = 0, gCursorSaveY1 = 0;
static INT32  gCursorStampDstX = 0, gCursorStampDstY = 0;

// On-screen bounding box of the cursor stamped LAST frame (framebuffer
// pixels; empty when L>=R). Retained so the partial-upload path can
// re-upload where the previous cursor used to be -- otherwise, on a
// static screen that doesn't invalidate that region, the old cursor
// pixels are restored in the framebuffer but never re-uploaded to the
// texture and the stale cursor lingers (a trail).
static INT32 gPrevCursorL = 0, gPrevCursorT = 0, gPrevCursorR = 0, gPrevCursorB = 0;

// On-screen box of the cursor stamped THIS frame, in framebuffer pixels.
// Empty (L>=R) when no cursor was stamped. Reads the region recorded by
// CompositeCursorOntoFramebuffer(); must be called after it.
static void CurrentCursorBox(INT32* L, INT32* T, INT32* R, INT32* B)
{
	if (gCursorSaveX0 >= gCursorSaveX1 || gCursorSaveY0 >= gCursorSaveY1) {
		*L = *T = *R = *B = 0;  // empty
		return;
	}
	*L = gCursorStampDstX + gCursorSaveX0;
	*T = gCursorStampDstY + gCursorSaveY0;
	*R = gCursorStampDstX + gCursorSaveX1;
	*B = gCursorStampDstY + gCursorSaveY1;
}

// Stamp gMouseBuf onto gFrameBuffer at the current mouse position using
// 0x0000 as the transparency key. Records the affected region so
// RestoreCursorPixels() can undo the write right after the SDL upload.
static void CompositeCursorOntoFramebuffer()
{
	gCursorSaveX0 = gCursorSaveX1 = 0;
	if (!gMouseBuf || !gFrameBuffer) return;
	if (guiMouseBufferState == BUFFER_DISABLED) return;
	if (gMouseBufW <= 0 || gMouseBufH <= 0) return;

	const INT32 dstX = (INT32)gusMouseXPos - (INT32)gMouseCursorHotX;
	const INT32 dstY = (INT32)gusMouseYPos - (INT32)gMouseCursorHotY;

	const INT32 srcX0 = (dstX < 0) ? -dstX : 0;
	const INT32 srcY0 = (dstY < 0) ? -dstY : 0;
	const INT32 srcX1 = (dstX + gMouseBufW > (INT32)SCREEN_WIDTH)
	                    ? ((INT32)SCREEN_WIDTH - dstX) : gMouseBufW;
	const INT32 srcY1 = (dstY + gMouseBufH > (INT32)SCREEN_HEIGHT)
	                    ? ((INT32)SCREEN_HEIGHT - dstY) : gMouseBufH;
	if (srcX0 >= srcX1 || srcY0 >= srcY1) return;

	// Save the framebuffer rect first so we can restore after upload.
	gCursorSaveX0 = srcX0; gCursorSaveY0 = srcY0;
	gCursorSaveX1 = srcX1; gCursorSaveY1 = srcY1;
	gCursorStampDstX = dstX; gCursorStampDstY = dstY;
	for (INT32 sy = srcY0; sy < srcY1; ++sy) {
		const PIXEL* fbRow = gFrameBuffer + (size_t)(dstY + sy) * SCREEN_WIDTH + dstX;
		PIXEL* saveRow = gCursorSavePixels + (size_t)sy * MAX_CURSOR_WIDTH;
		for (INT32 sx = srcX0; sx < srcX1; ++sx) saveRow[sx] = fbRow[sx];
	}

	// Stamp with color-key transparency. gMouseBuf is always laid out at
	// MAX_CURSOR_WIDTH stride (matches the LockMouseBuffer pitch ETRLE
	// blits use); the actual cursor sprite occupies only the top-left
	// gMouseBufW x gMouseBufH region.
	for (INT32 sy = srcY0; sy < srcY1; ++sy) {
		const PIXEL* srcRow = gMouseBuf + (size_t)sy * MAX_CURSOR_WIDTH;
		PIXEL* dstRow = gFrameBuffer + (size_t)(dstY + sy) * SCREEN_WIDTH + dstX;
		for (INT32 sx = srcX0; sx < srcX1; ++sx) {
			const PIXEL px = srcRow[sx];
			if (px != kCursorTransparent) dstRow[sx] = px;
		}
	}
}

// Reverse of CompositeCursorOntoFramebuffer: put the saved pixels back
// so gFrameBuffer matches whatever the game wrote, with no cursor
// artifact. Called right after SDL_UpdateTexture so the texture (and
// thus the on-screen frame) does include the cursor.
static void RestoreCursorPixels()
{
	if (gCursorSaveX0 >= gCursorSaveX1 || gCursorSaveY0 >= gCursorSaveY1) return;
	for (INT32 sy = gCursorSaveY0; sy < gCursorSaveY1; ++sy) {
		const PIXEL* saveRow = gCursorSavePixels + (size_t)sy * MAX_CURSOR_WIDTH;
		PIXEL* fbRow = gFrameBuffer + (size_t)(gCursorStampDstY + sy) * SCREEN_WIDTH + gCursorStampDstX;
		for (INT32 sx = gCursorSaveX0; sx < gCursorSaveX1; ++sx) fbRow[sx] = saveRow[sx];
	}
}

// The rain and snow over the frame (FrameOverlay.h).
static FrameOverlay gFrameOverlay;

void SetFrameOverlay(const PIXEL* pixels, PIXEL transparent, INT32 left, INT32 top, INT32 right, INT32 bottom)
{
	gFrameOverlay.set(pixels, transparent, { left, top, right, bottom });
}

static bool SaveFrameBufferPng(const char* path)
{
	if (!path || !path[0] || !gFrameBuffer ||
		SCREEN_WIDTH == 0 || SCREEN_HEIGHT == 0)
		return false;
	SurfaceOwner surface(SDL_CreateSurfaceFrom(
		SCREEN_WIDTH, SCREEN_HEIGHT,
#if SGP_PIXEL_DEPTH == 32
		// The renderer ignores framebuffer alpha. Mark it unused here too so
		// cleared 0x00000000 pixels are saved as opaque black, matching what
		// the player saw instead of becoming transparent in the PNG.
		SDL_PIXELFORMAT_XRGB8888,
#else
		SDL_PIXELFORMAT_RGB565,
#endif
		gFrameBuffer, SCREEN_WIDTH * sizeof(PIXEL)));
	if (!surface)
	{
		std::fprintf(stderr,
			"[video] Could not create screenshot surface: %s\n",
			SDL_GetError());
		return false;
	}
	if (!SDL_SavePNG(surface.get(), path))
	{
		std::fprintf(stderr,
			"[video] Could not save screenshot %s: %s\n",
			path, SDL_GetError());
		return false;
	}
	return true;
}

static void SaveRequestedScreenshot()
{
	if (!gScreenshotRequested) return;
	gScreenshotRequested = false;
	if (!SDL_CreateDirectory("Screenshots"))
	{
		std::fprintf(stderr,
			"[video] Could not create Screenshots directory: %s\n",
			SDL_GetError());
		return;
	}

	char path[64] = {};
	bool available = false;
	for (unsigned index = 0; index < 100000; ++index)
	{
		const int length = std::snprintf(
			path, sizeof(path), "Screenshots/SCREEN%05u.png", index);
		if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(path))
			return;
		if (!SDL_GetPathInfo(path, nullptr))
		{
			available = true;
			break;
		}
	}
	if (!available)
	{
		std::fprintf(stderr,
			"[video] Screenshot sequence is full\n");
		return;
	}
	if (SaveFrameBufferPng(path))
		std::fprintf(stderr, "[video] Saved screenshot: %s\n", path);
}

// Push gFrameBuffer to the streaming texture and present. If the
// override callback is set (the game uses this for in-flight overlays
// / fades), call it first.
// Global fade-overlay alpha (0..255, 0 == no overlay). Driven by the screen
// fade in Ja2/Fade Screen.cpp; composited as a black quad in RefreshScreen.
Uint8 gFrameFadeAlpha = 0;
void SetFrameFadeAlpha(Uint8 a) { gFrameFadeAlpha = a; }

static void RefreshScreenInternal(bool throttle)
{
	if (!gRenderer || !gFrameTex || !gFrameBuffer) return;

	// Frame-rate cap -- default 60 FPS, which is plenty for this 2D game (vanilla
	// JA2 effectively ran capped). Without it the loop presents uncapped: it pegs
	// the CPU (the loop spins) and the GPU (a present every spin), and on a
	// high-refresh panel vsync alone would still run well above 60. Override with
	// env JA2_MAX_FPS (e.g. 144 for a high-refresh panel, or 0 to uncap).
	//
	// The cap is SKIPPED when throttle==false: serial render flows that aren't an
	// animation (the loading/progress bar) call dozens-to-hundreds of presents back
	// to back; pacing each one to 16.6ms turns a save/load into a ~250ms artificial
	// stall for no visual benefit (a progress bar is an indicator, not animation).
	static const Uint64 sMinFrameNS = []{
		const char* s = std::getenv("JA2_MAX_FPS");
		const int fps = s ? std::atoi(s) : 60;
		return fps > 0 ? (Uint64)(1000000000ull / (unsigned)fps) : (Uint64)0;
	}();
	if (throttle && sMinFrameNS) {
		static Uint64 sNextPresentNS = 0;
		const Uint64 now = RealTicksNS();
		if (now < sNextPresentNS) SDL_DelayNS(sNextPresentNS - now);
		sNextPresentNS = RealTicksNS() + sMinFrameNS;
	}

	// Don't render while minimized or when the drawable has collapsed to
	// zero (can happen transiently mid-resize on macOS). A render pass
	// against a 0-sized target fails partway and leaves SDL's
	// render-command queue inconsistent, which asserts on the next frame.
	if (SDL_GetWindowFlags(gWindow.get()) & SDL_WINDOW_MINIMIZED) return;
	{
		int ow = 0, oh = 0;
		SDL_GetCurrentRenderOutputSize(gRenderer.get(), &ow, &oh);
		if (ow <= 0 || oh <= 0) return;
	}

	// macOS sometimes lets the OS arrow reappear (after window focus
	// changes, etc.). Re-hide each frame so it stays consistently off
	// over our SDL-rendered surface.
	if (SDL_CursorVisible()) SDL_HideCursor();

	if (gRefreshOverride) gRefreshOverride();

	// Stamp -> upload -> un-stamp. The texture sees the cursor; the
	// framebuffer ends up unchanged so non-tactical screens don't get
	// a cursor trail across frames. Rain falls in front of the pointer.
	CompositeCursorOntoFramebuffer();
	// Only the frames of the running game have it: a progress bar's own frames
	// (which are not paced) belong to a picture without weather.
	const FrameOverlay::Area overlaid = gFrameOverlay.put(gFrameBuffer, SCREEN_WIDTH, SCREEN_HEIGHT, throttle);
	if (!overlaid.empty()) ExpandDirtyRect(overlaid.left, overlaid.top, overlaid.right, overlaid.bottom);

	// The game-drawn dirty rect, and the overlay's. The cursor stamp writes
	// outside the engine's invalidated region and must be folded in explicitly
	// (below), not via the dirty rect (which is the engine's source of truth
	// for changed game pixels).
	INT32 upL = gDirtyL, upT = gDirtyT, upR = gDirtyR, upB = gDirtyB;

	SaveRequestedScreenshot();

	// ---- Idle-frame instrumentation (perf v3 #7) ------------------------------
	// MEASUREMENT ONLY -- does NOT change what is presented. Opt in with
	// JA2_IDLE_INSTRUMENT=1 (default off == zero overhead). Quantifies how many
	// presents are "would-be-skippable" before any gating lands, by comparing two
	// signals every present:
	//   * ground truth -- an FNV-1a checksum of the about-to-be-presented pixels
	//     (gFrameBuffer, cursor already stamped) mixed with the GPU fade alpha. An
	//     identical checksum two frames running means nothing visibly changed, so
	//     that present was pure waste.
	//   * predictor    -- gFrameDirty (set by the engine's invalidation funnel),
	//     OR the cursor box moved, OR a fade is in progress. This is the cheap flag
	//     a future gate would test; "flag-missed-idle" counts frames the ground
	//     truth says were idle but the flag still marked active -- i.e. how much a
	//     flag-only gate would leave on the table (and, if it were ever 0 the other
	//     way, where gating would drop a real frame).
	// gFrameDirty is reset here so it measures change since the previous present.
	{
		static const bool sInstrument = []{
			const char* s = std::getenv("JA2_IDLE_INSTRUMENT");
			return s && s[0] && s[0] != '0';
		}();
		if (sInstrument) {
			UINT64 hash = 1469598103934665603ull;          // FNV-1a offset basis
			const unsigned char* fb = (const unsigned char*)gFrameBuffer;
			const size_t nbytes = (size_t)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(PIXEL);
			for (size_t i = 0; i < nbytes; ++i) { hash ^= fb[i]; hash *= 1099511628211ull; }
			hash ^= (UINT64)gFrameFadeAlpha; hash *= 1099511628211ull;

			INT32 cL, cT, cR, cB;
			CurrentCursorBox(&cL, &cT, &cR, &cB);
			const bool cursorMoved =
				(cL != gPrevCursorL || cT != gPrevCursorT ||
				 cR != gPrevCursorR || cB != gPrevCursorB);
			const bool predictedActive = gFrameDirty || cursorMoved || (gFrameFadeAlpha > 0);

			static UINT64 sPrevHash = 0;
			static bool   sHavePrev = false;
			const bool contentSame = sHavePrev && (hash == sPrevHash);
			sPrevHash = hash; sHavePrev = true;

			static UINT64 sTotal = 0, sIdentical = 0, sFlagSkippable = 0, sFlagMissedIdle = 0;
			++sTotal;
			if (contentSame)                    ++sIdentical;        // ground-truth idle present
			if (!predictedActive)               ++sFlagSkippable;    // flag would skip
			if (contentSame && predictedActive) ++sFlagMissedIdle;   // flag too conservative

			if ((sTotal % 600) == 0) {
				std::fprintf(stderr,
					"[idle] presents=%llu identical=%llu (%.1f%%) flag-skippable=%llu flag-missed-idle=%llu\n",
					(unsigned long long)sTotal,
					(unsigned long long)sIdentical,
					100.0 * (double)sIdentical / (double)sTotal,
					(unsigned long long)sFlagSkippable,
					(unsigned long long)sFlagMissedIdle);
			}
		}
		gFrameDirty = false;   // next frame starts clean
	}

	// Upload only the changed sub-rect to the streaming texture instead of
	// the whole 640x480x4 framebuffer every present. SDL_RenderTexture
	// below still draws the entire texture, so on-screen output is
	// byte-identical -- the texture simply retains untouched pixels from
	// the previous upload.
	//
	// The uploaded rect is the UNION of:
	//   - the engine's accumulated dirty rect (game-drawn changes),
	//   - this frame's cursor box (newly stamped pixels), and
	//   - last frame's cursor box (where the cursor was -- those pixels
	//     get restored in the framebuffer after upload, but the texture
	//     still shows the old cursor unless we re-upload that region).
	// Fall back to a full upload when the union is empty/invalid or
	// already spans the whole screen (e.g. DirtyFullScreen /
	// InvalidateScreen fired, which set the dirty rect to the full frame).
	// When in doubt, upload more (full) rather than risk an artifact.
	{
		INT32 curL, curT, curR, curB;
		CurrentCursorBox(&curL, &curT, &curR, &curB);

		const bool cursorMoved =
			curL != gPrevCursorL || curT != gPrevCursorT ||
			curR != gPrevCursorR || curB != gPrevCursorB;
		const bool cursorChanged = gCursorDirty || cursorMoved;

		// A changed cursor needs both its new and previous boxes uploaded. A
		// stationary cursor is already present in the texture; ordinary dirty
		// framebuffer uploads still contain its freshly stamped pixels wherever
		// their rectangles overlap it.
		if (cursorChanged && curL < curR && curT < curB) {
			if (upL >= upR || upT >= upB) {
				upL = curL; upT = curT; upR = curR; upB = curB;
			} else {
				if (curL < upL) upL = curL;
				if (curT < upT) upT = curT;
				if (curR > upR) upR = curR;
				if (curB > upB) upB = curB;
			}
		}
		// Fold last frame's cursor box (re-upload where it used to be).
		if (cursorChanged && gPrevCursorL < gPrevCursorR && gPrevCursorT < gPrevCursorB) {
			if (upL >= upR || upT >= upB) {
				upL = gPrevCursorL; upT = gPrevCursorT;
				upR = gPrevCursorR; upB = gPrevCursorB;
			} else {
				if (gPrevCursorL < upL) upL = gPrevCursorL;
				if (gPrevCursorT < upT) upT = gPrevCursorT;
				if (gPrevCursorR > upR) upR = gPrevCursorR;
				if (gPrevCursorB > upB) upB = gPrevCursorB;
			}
		}

		// Clamp to the framebuffer bounds [0,W)x[0,H).
		if (upL < 0) upL = 0;
		if (upT < 0) upT = 0;
		if (upR > (INT32)SCREEN_WIDTH)  upR = SCREEN_WIDTH;
		if (upB > (INT32)SCREEN_HEIGHT) upB = SCREEN_HEIGHT;

		const bool empty = upL >= upR || upT >= upB;
		const bool full = !empty &&
			(upL <= 0 && upT <= 0 &&
			 upR >= (INT32)SCREEN_WIDTH && upB >= (INT32)SCREEN_HEIGHT);

		// Scroll-cost instrumentation (perf v3 #6): time the upload and record
		// the bytes pushed so we can compare scroll frames (which take the full
		// path via RENDER_FLAG_FULL -> DirtyFullScreen) against idle frames
		// (which usually take the partial path). No-op overhead when disabled.
		const bool   prof = ScrollProfileEnabled();
		const Uint64 t0   = prof ? RealTicksNS() : 0;
		Uint64       uploadBytes = 0;

		if (empty) {
			// The texture already contains the exact framebuffer + cursor image.
			// Rendering it again may still be required for fades/window exposure,
			// but no CPU-to-GPU pixel transfer is necessary.
		} else if (full) {
			SDL_UpdateTexture(gFrameTex.get(), nullptr, gFrameBuffer,
			                  SCREEN_WIDTH * sizeof(PIXEL));
			uploadBytes = (Uint64)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(PIXEL);
		} else {
			const SDL_Rect r = { upL, upT, upR - upL, upB - upT };
			// Offset the source pointer to the rect's top-left; pitch
			// stays the full framebuffer row stride so SDL walks each
			// uploaded row correctly.
			const PIXEL* src = gFrameBuffer + (size_t)upT * SCREEN_WIDTH + upL;
			SDL_UpdateTexture(gFrameTex.get(), &r, src, SCREEN_WIDTH * sizeof(PIXEL));
			uploadBytes = (Uint64)(upR - upL) * (upB - upT) * sizeof(PIXEL);
		}

		if (prof) {
			ScrollProfileRecordUpload((double)(RealTicksNS() - t0) / 1.0e6,
			                          uploadBytes);
		}
		gCursorDirty = false;
		if (guiMouseBufferState != BUFFER_DISABLED)
			guiMouseBufferState = BUFFER_READY;
	}
	gDirtyL = gDirtyT = gDirtyR = gDirtyB = 0;

	// Remember this frame's cursor box for next frame's partial upload.
	CurrentCursorBox(&gPrevCursorL, &gPrevCursorT, &gPrevCursorR, &gPrevCursorB);

	gFrameOverlay.takeOut(gFrameBuffer);
	RestoreCursorPixels();

	SDL_SetRenderDrawColor(gRenderer.get(), 0, 0, 0, 255);
	SDL_RenderClear(gRenderer.get());
	SDL_RenderTexture(gRenderer.get(), gFrameTex.get(), nullptr, nullptr);

	// Smooth GPU fade overlay: a black quad blended over the whole frame at
	// gFrameFadeAlpha (0 == off). Used by the screen fade (Ja2/Fade Screen.cpp)
	// instead of the legacy 16bpp stipple/dither fade, which showed as
	// "pixelated frames" once the frame cap stopped overwriting them instantly.
	if (gFrameFadeAlpha > 0) {
		SDL_SetRenderDrawBlendMode(gRenderer.get(), SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(gRenderer.get(), 0, 0, 0, gFrameFadeAlpha);
		SDL_RenderFillRect(gRenderer.get(), nullptr);
	}

	SDL_RenderPresent(gRenderer.get());

	guiFrameBufferState = BUFFER_READY;
}

// Raw presentation remains private to the engine's SDL adapter. The public
// RefreshScreen/PresentNow compatibility symbols live in LegacyFrameGateway
// and route through FramePresenter before reaching these functions.
void PlatformVideoPresentPaced() { RefreshScreenInternal(true); }

// Uncapped present for serial loading/progress flows -- no per-present pacing, so
// many back-to-back redraws (e.g. a save/load progress bar) don't accumulate the
// 16.6ms-per-frame stall. NOT for the game loop or fades/intro (those rely on the
// cap as their timing/anti-spin source).
void PlatformVideoPresentImmediate() { RefreshScreenInternal(false); }

// ---- Mouse cursor & misc --------------------------------------------------

BOOLEAN EraseMouseCursor(void) {
	if (!gMouseBuf) return TRUE;
	const size_t n = (size_t)MAX_CURSOR_WIDTH * MAX_CURSOR_HEIGHT;
	for (size_t i = 0; i < n; ++i) gMouseBuf[i] = kCursorTransparent;
	gCursorDirty = true;
	return TRUE;
}
BOOLEAN SetMouseCursorProperties(INT16 hotX, INT16 hotY, UINT16 usCursorHeight, UINT16 usCursorWidth) {
	// NB: the legacy header argument order is (hotX, hotY, HEIGHT, WIDTH)
	// -- height comes first. Earlier we had the last two reversed and
	// the resulting stride mismatch made ETRLE-decoded cursors wrap
	// every gMouseBufW pixels, producing fragmented/skewed sprites.
	if (usCursorWidth > MAX_CURSOR_WIDTH ||
		usCursorHeight > MAX_CURSOR_HEIGHT)
		return FALSE;
	gMouseCursorHotX = hotX;
	gMouseCursorHotY = hotY;
	gMouseBufW = usCursorWidth;
	gMouseBufH = usCursorHeight;
	gCursorDirty = true;
	return TRUE;
}

static bool GetCursorRegion(
	HVOBJECT object, UINT16 subIndex, ETRLEObject& region,
	UINT16& width, UINT16& height)
{
	if (!object ||
		!GetVideoObjectETRLEProperties(object, &region, subIndex))
		return false;
	const INT32 effectiveWidth =
		static_cast<INT32>(region.usWidth) + region.sOffsetX;
	const INT32 effectiveHeight =
		static_cast<INT32>(region.usHeight) + region.sOffsetY;
	if (effectiveWidth <= 0 || effectiveHeight <= 0 ||
		effectiveWidth > MAX_CURSOR_WIDTH ||
		effectiveHeight > MAX_CURSOR_HEIGHT)
		return false;
	width = static_cast<UINT16>(effectiveWidth);
	height = static_cast<UINT16>(effectiveHeight);
	return true;
}

BOOLEAN SetMouseCursorFromObject(
	UINT32 objectIndex, UINT16 subIndex, UINT16 offsetX, UINT16 offsetY)
{
	HVOBJECT object = nullptr;
	ETRLEObject region{};
	UINT16 width = 0;
	UINT16 height = 0;
	if (!GetVideoObject(&object, objectIndex) ||
		!GetCursorRegion(object, subIndex, region, width, height))
		return FALSE;
	if (!EraseMouseCursor() ||
		!BltVideoObjectFromIndex(
			MOUSE_BUFFER, objectIndex, subIndex, 0, 0,
			VO_BLT_SRCTRANSPARENCY, nullptr))
		return FALSE;
	SetMouseCursorProperties(
		static_cast<INT16>(offsetX), static_cast<INT16>(offsetY),
		height, width);
	DirtyCursor();
	return TRUE;
}
BOOLEAN HideMouseCursor(void) {
	guiMouseBufferState = BUFFER_DISABLED;
	gCursorDirty = true;
	return TRUE;
}
BOOLEAN LoadCursorFile(STR8 filename)
{
	if (!filename || !filename[0]) return FALSE;
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	const int length = std::snprintf(
		description.ImageFile, sizeof(description.ImageFile), "%s", filename);
	if (length < 0 ||
		static_cast<std::size_t>(length) >= sizeof(description.ImageFile))
		return FALSE;

	HVOBJECT replacement = CreateVideoObject(&description);
	if (!replacement) return FALSE;
	if (gLegacyCursorStore) DeleteVideoObject(gLegacyCursorStore);
	gLegacyCursorStore = replacement;
	return TRUE;
}
BOOLEAN SetCurrentCursor(
	UINT16 subIndex, UINT16 offsetX, UINT16 offsetY)
{
	ETRLEObject region{};
	UINT16 width = 0;
	UINT16 height = 0;
	if (!GetCursorRegion(
		gLegacyCursorStore, subIndex, region, width, height))
		return FALSE;
	if (!EraseMouseCursor() ||
		!BltVideoObject(
			MOUSE_BUFFER, gLegacyCursorStore, subIndex, 0, 0,
			VO_BLT_SRCTRANSPARENCY, nullptr))
		return FALSE;
	SetMouseCursorProperties(
		static_cast<INT16>(offsetX), static_cast<INT16>(offsetY),
		height, width);
	DirtyCursor();
	return TRUE;
}
BOOLEAN BltToMouseCursor(
	UINT32 objectIndex, UINT16 subIndex, UINT16 x, UINT16 y)
{
	const BOOLEAN result = BltVideoObjectFromIndex(
		MOUSE_BUFFER, objectIndex, subIndex, x, y,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	if (result) DirtyCursor();
	return result;
}
void DirtyCursor(void)
{
	guiMouseBufferState = BUFFER_DIRTY;
	gCursorDirty = true;
}
void EnableCursor(BOOLEAN enable)
{
	// Preserve the original API's counterintuitive polarity: TRUE disabled
	// cursor compositing and FALSE restored the ready state.
	guiMouseBufferState = enable ? BUFFER_DISABLED : BUFFER_READY;
	gCursorDirty = true;
}

// The old Ctrl+PrintScreen mode dumped every presented frame and could consume
// gigabytes in minutes. Keep that test-only capture mode retired; ordinary
// PrintScreen below is bounded to one image per keypress.
void VideoCaptureToggle(void) {}

void PrintScreen(void)
{
	if (gFrameBuffer) gScreenshotRequested = true;
}

// FatalError: route through DEBUG.cpp's logger and abort. JA2 uses
// this from a handful of asset-load failures; on non-Windows builds
// the game loop isn't even reached yet so this is largely belt-and-
// braces.
void FatalError(const STR8 fmt, ...)
{
	if (fmt) {
		va_list ap;
		va_start(ap, fmt);
		std::vfprintf(stderr, fmt, ap);
		va_end(ap);
		std::fputc('\n', stderr);
	}
	// std::exit instead of std::abort so the OS doesn't pop a crash
	// report dialog -- this path is the normal "we hit something we
	// can't recover from" route, not an unexpected segfault.
	std::exit(1);
}
