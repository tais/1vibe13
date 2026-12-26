#ifndef UTILS_VOICE_FILE_LENGTH_H
#define UTILS_VOICE_FILE_LENGTH_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Nobody talks for longer: a broken file that says so must not hold the game.
inline constexpr std::uint32_t LongestVoiceMilliseconds = 60000;

// How long a voice file (.wav, .ogg or .mp3) plays, read from the bytes of the file
// itself, for a server that has no sound card to play it. 0 when the file does not say.
namespace VoiceFileDetail
{
inline std::uint64_t Little(const std::uint8_t* at, unsigned count) noexcept
{
	std::uint64_t value = 0;
	for (unsigned i = 0; i < count; ++i) value |= static_cast<std::uint64_t>(at[i]) << (8u * i);
	return value;
}
inline std::uint32_t Milliseconds(std::uint64_t units, std::uint64_t perSecond) noexcept
{
	if (!perSecond) return 0;
	const std::uint64_t seconds = units / perSecond;
	return seconds >= LongestVoiceMilliseconds / 1000u ? 0u :
		static_cast<std::uint32_t>(seconds * 1000u + units % perSecond * 1000u / perSecond);
}

inline std::uint32_t Wave(const std::uint8_t* bytes, std::size_t size) noexcept
{
	std::uint64_t perSecond = 0;
	for (std::size_t at = 12; size - at >= 8;)
	{
		const std::uint8_t* const chunk = bytes + at;
		const std::size_t left = size - at - 8;
		const std::uint64_t length = Little(chunk + 4, 4);
		if (!std::memcmp(chunk, "fmt ", 4) && left >= 16) perSecond = Little(chunk + 16, 4);
		// Many of the game's files give a length that does not fit; the bytes count.
		if (!std::memcmp(chunk, "data", 4))
			return Milliseconds((std::min<std::uint64_t>)(length, left), perSecond);
		if (length >= left) return 0;
		at += 8 + static_cast<std::size_t>(length) + static_cast<std::size_t>(length & 1u);
		if (at > size) return 0;
	}
	return 0;
}

inline std::uint32_t Ogg(const std::uint8_t* bytes, std::size_t size) noexcept
{
	std::uint64_t perSecond = 0;
	const std::size_t start = (std::min<std::size_t>)(size, 512);
	for (std::size_t at = 27; at + 16 <= start && !perSecond; ++at)
	{
		if (!std::memcmp(bytes + at, "\x01vorbis", 7)) perSecond = Little(bytes + at + 12, 4);
		else if (!std::memcmp(bytes + at, "OpusHead", 8)) perSecond = 48000;
	}
	// The last page says how many samples there are up to its end.
	for (std::size_t at = size - 14;; --at)
	{
		if (!std::memcmp(bytes + at, "OggS", 4))
		{
			const std::uint64_t samples = Little(bytes + at + 6, 8);
			if (samples != ~std::uint64_t{0}) return Milliseconds(samples, perSecond);
		}
		if (!at) return 0;
	}
}

inline std::uint32_t Mpeg(const std::uint8_t* bytes, std::size_t size) noexcept
{
	std::size_t at = 0;
	if (size > 10 && !std::memcmp(bytes, "ID3", 3))
		at = 10u + ((bytes[6] & 0x7Fu) << 21) + ((bytes[7] & 0x7Fu) << 14) + ((bytes[8] & 0x7Fu) << 7) + (bytes[9] & 0x7Fu);
	for (; at < size && size - at >= 4; ++at)
	{
		const std::uint8_t* const frame = bytes + at;
		const unsigned version = (frame[1] >> 3) & 3u, rate = (frame[2] >> 2) & 3u, step = frame[2] >> 4;
		if (frame[0] != 0xFFu || (frame[1] & 0xE0u) != 0xE0u || version == 1 || ((frame[1] >> 1) & 3u) != 1 ||
			rate == 3 || step == 0 || step == 15) continue;
		static constexpr std::uint16_t Full[16] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
		static constexpr std::uint16_t Half[16] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
		static constexpr std::uint16_t Rates[3] = {44100, 48000, 32000};
		const bool full = version == 3;
		const std::uint32_t perSecond = Rates[rate] / (full ? 1u : version == 2 ? 2u : 4u);
		const bool mono = (frame[3] >> 6) == 3;
		// A file of changing quality counts its frames in the first one.
		const std::size_t info = at + 4 + (full ? (mono ? 17u : 32u) : (mono ? 9u : 17u));
		if (info + 12 <= size && (!std::memcmp(bytes + info, "Xing", 4) || !std::memcmp(bytes + info, "Info", 4)) &&
			(bytes[info + 7] & 1u))
		{
			std::uint64_t frames = 0;
			for (unsigned i = 0; i < 4; ++i) frames = frames << 8 | bytes[info + 8 + i];
			return Milliseconds(frames * (full ? 1152u : 576u), perSecond);
		}
		return Milliseconds(static_cast<std::uint64_t>(size - at) * 8u, (full ? Full : Half)[step] * 1000u);
	}
	return 0;
}
}

inline std::uint32_t VoiceFileMilliseconds(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (!bytes || size < 44) return 0;
	if (!std::memcmp(bytes, "RIFF", 4) && !std::memcmp(bytes + 8, "WAVE", 4)) return VoiceFileDetail::Wave(bytes, size);
	if (!std::memcmp(bytes, "OggS", 4)) return VoiceFileDetail::Ogg(bytes, size);
	return VoiceFileDetail::Mpeg(bytes, size);
}

#endif
