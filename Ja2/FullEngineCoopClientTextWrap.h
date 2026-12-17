#ifndef JA2_FULL_ENGINE_COOP_CLIENT_TEXT_WRAP_H
#define JA2_FULL_ENGINE_COOP_CLIENT_TEXT_WRAP_H

#include <cstddef>

// Word wrap for the co-op client's status column: how many characters of
// `text` go on a line `width` pixels wide. `measure(text, count)` gives the
// pixel width of the first `count` characters and must grow with `count`.
// Breaks after the last space that fits; a word wider than the line breaks
// where it must (at least one character, so the caller always advances).
// Pure, so it is unit-tested without the fonts.
template <class Measure>
std::size_t FullEngineCoopClientWrapCount(const wchar_t* text, std::size_t length, int width, Measure measure)
{
	if (text == nullptr || length == 0) return 0;
	if (measure(text, length) <= width) return length;
	std::size_t best = 0;
	for (std::size_t index = 1; index < length; ++index)
	{
		if (text[index] != L' ') continue;
		if (measure(text, index) > width) break;
		best = index;
	}
	if (best != 0) return best;
	std::size_t count = 1;
	while (count < length && measure(text, count + 1) <= width) ++count;
	return count;
}

#endif
