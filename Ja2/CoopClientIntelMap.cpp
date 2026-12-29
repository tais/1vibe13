#include "CoopClientIntelMap.h"

#include "CoopClientBook.h"

#include <cstdint>

using CoopSession::CoopBookChapter;

namespace
{
CoopSession::CoopIntelMap Intel;
CoopSession::CoopWeatherMap Weather;
std::uint64_t Changes = 0;

// Each page is read once for every change of the chapter; one that cannot be read
// shows nothing.
void Read()
{
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Intel);
	const CoopSession::CoopBookPage* const intel = CoopClientBookPage(CoopBookChapter::Intel, CoopSession::CoopIntelPage);
	const CoopSession::CoopBookPage* const weather =
		CoopClientBookPage(CoopBookChapter::Intel, CoopSession::CoopWeatherPage);
	if (intel == nullptr) Intel = {};
	if (weather == nullptr) Weather = {};
	if (Changes == changes) return;
	Changes = changes;
	if (intel != nullptr) (void)CoopSession::ReadCoopIntelMap(intel->bytes, Intel);
	if (weather != nullptr) (void)CoopSession::ReadCoopWeatherMap(weather->bytes, Weather);
}
}

const CoopSession::CoopIntelMap* CoopClientIntelMap() noexcept
{
	try { Read(); }
	catch (...) { Intel = {}; }
	return Intel.available ? &Intel : nullptr;
}

const CoopSession::CoopWeatherMap* CoopClientWeatherMap() noexcept
{
	try { Read(); }
	catch (...) { Weather = {}; }
	return Weather.available ? &Weather : nullptr;
}
