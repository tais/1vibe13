#include "CoopWaitingWindow.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstring>

namespace
{
constexpr Uint64 QuickAnswer = 700;
constexpr int Width = 640, Height = 200;

struct Waiting
{
	Uint64 since = 0;
	Uint64 drawn = 0;
	bool unusable = false;
	bool givenUp = false;
	SDL_Window* window = nullptr;
	SDL_Renderer* renderer = nullptr;
};
Waiting& State() noexcept
{
	static Waiting state;
	return state;
}

void Line(SDL_Renderer* renderer, float y, const char* text, float scale)
{
	(void)SDL_SetRenderScale(renderer, scale, scale);
	const float width = static_cast<float>(std::strlen(text)) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
	(void)SDL_RenderDebugText(renderer, (Width / scale - width) / 2.0f, y / scale, text);
	(void)SDL_SetRenderScale(renderer, 1.0f, 1.0f);
}

void Open(Waiting& state)
{
	const char* const driver = SDL_GetCurrentVideoDriver();
	// Nobody looks at the tests and at a game without a screen.
	if (!driver || !std::strcmp(driver, "dummy") || !std::strcmp(driver, "offscreen") ||
		!SDL_CreateWindowAndRenderer("Jagged Alliance 2 - co-op", Width, Height, SDL_WINDOW_HIGH_PIXEL_DENSITY,
			&state.window, &state.renderer))
	{
		state.unusable = true;
		return;
	}
	(void)SDL_SetRenderLogicalPresentation(state.renderer, Width, Height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

void Draw(Waiting& state, Uint64 now)
{
	(void)SDL_SetRenderDrawColor(state.renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
	(void)SDL_RenderClear(state.renderer);
	(void)SDL_SetRenderDrawColor(state.renderer, 190, 160, 80, SDL_ALPHA_OPAQUE);
	Line(state.renderer, 36, "JAGGED ALLIANCE 2", 3);
	(void)SDL_SetRenderDrawColor(state.renderer, 220, 220, 220, SDL_ALPHA_OPAQUE);
	static const char* const waiting[] = {"Waiting for the co-op server   ", "Waiting for the co-op server.  ",
		"Waiting for the co-op server.. ", "Waiting for the co-op server..."};
	Line(state.renderer, 96, waiting[(now / 500) % 4], 2);
	Line(state.renderer, 150, "Esc: stop waiting", 1);
	(void)SDL_RenderPresent(state.renderer);
	state.drawn = now;
}
}

bool ServeCoopWaitingWindow() noexcept
{
	Waiting& state = State();
	// Not SDL's clock: it runs far too fast on this SDL's Apple computers (sdl_video.cpp).
	const Uint64 now = static_cast<Uint64>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
	if (!state.since) state.since = now ? now : 1;
	if (!state.window && !state.unusable && now - state.since >= QuickAnswer) Open(state);
	if (!state.window) return !state.givenUp;
	SDL_Event event;
	while (SDL_PollEvent(&event))
		if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
			(event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) state.givenUp = true;
	if (now - state.drawn >= 100) Draw(state, now);
	return !state.givenUp;
}

void CloseCoopWaitingWindow() noexcept
{
	Waiting& state = State();
	if (state.renderer) SDL_DestroyRenderer(state.renderer);
	if (state.window)
	{
		SDL_DestroyWindow(state.window);
		// Nothing typed or clicked here is meant for the game.
		SDL_PumpEvents();
		SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
	}
	state = {};
}
