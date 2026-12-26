#pragma once
// The way into the installed test programs for the picture gallery
// (tests/full_engine_coop_installed_gallery.py). It asks with lines "VERB request arguments" on the
// standard input, and every line gets one answer: [co-op test] {"request":...,"kind":...}.
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace InstalledGallery
{
// The words of a line, one after the other.
struct Words
{
	std::string_view rest;

	std::string_view next() noexcept
	{
		while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
		const auto end = rest.find(' ');
		const auto word = rest.substr(0, end);
		rest.remove_prefix(end == std::string_view::npos ? rest.size() : end);
		return word;
	}
	bool number(long long& value) noexcept
	{
		const auto word = next();
		const auto parsed = std::from_chars(word.data(), word.data() + word.size(), value);
		return !word.empty() && parsed.ec == std::errc{} && parsed.ptr == word.data() + word.size();
	}
	// A number that may be left out.
	long long numberOr(long long otherwise) noexcept
	{
		long long value = 0;
		return number(value) ? value : otherwise;
	}
};

// `body` is what follows the kind, as ,"name":value pairs.
inline void Answer(std::uint64_t request, const char* kind, const std::string& body = {})
{
	std::printf("[co-op test] {\"request\":%llu,\"kind\":\"%s\"%s}\n", static_cast<unsigned long long>(request), kind, body.c_str());
	std::fflush(stdout);
}

inline void Refuse(std::uint64_t request, const std::string& why)
{
	Answer(request, "error", ",\"error\":\"" + why + "\"");
}

// installed_gallery_view.cpp: what the screen shows (G_LOOK, G_CELLS, G_SPOT, G_TILE, G_REGIONS), the
// player's mouse and keys (G_PRESS, G_MOUSE, G_WHEEL, G_KEY) and the picture (G_SHOT). False for a line
// that is not about them.
bool View(std::string_view verb, std::uint64_t request, Words words);
// After every frame: the next movement of the player's hands.
void ViewFrame();

// installed_gallery_stage.cpp: the fixed state of a scene (S_...), set in the program that owns the world,
// which is the single-player game or the co-op server. The same code for both.
bool Stage(std::string_view verb, std::uint64_t request, Words words);
// The lines on the standard input, for a program that does not read it itself.
void StageFrame(bool withView);
}
