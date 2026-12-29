#ifndef SGP_FRAME_OVERLAY_H
#define SGP_FRAME_OVERLAY_H

#include "pixfmt.h"

#include <cstddef>
#include <vector>

// A picture that lies over the whole frame while it is shown (stock's rain and snow).
// Stock blended it into the back buffer when it showed the frame, over the pointer, and
// never into the frame buffer, which the next frame is drawn upon. The same here: it is
// put in just before the frame goes out, and what was under it comes back right after.
class FrameOverlay
{
public:
	struct Area
	{
		int left = 0, top = 0, right = 0, bottom = 0;
		bool empty() const noexcept { return left >= right || top >= bottom; }
		void add(const Area& other) noexcept
		{
			if (other.empty()) return;
			if (empty()) { *this = other; return; }
			if (other.left < left) left = other.left;
			if (other.top < top) top = other.top;
			if (other.right > right) right = other.right;
			if (other.bottom > bottom) bottom = other.bottom;
		}
	};

	// `pixels` is as wide as the frame; those of the colour `transparent` let it through.
	// It stays until the next call. No pixels = none.
	void set(const PIXEL* pixels, PIXEL transparent, const Area& area) noexcept
	{
		pixels_ = pixels;
		transparent_ = transparent;
		area_ = area;
	}

	// Returns what has to be sent again: where it lies now, and where it lay before.
	Area put(PIXEL* frame, int width, int height, bool wanted)
	{
		under_.clear();
		Area now;
		if (wanted && pixels_ != nullptr && frame != nullptr)
		{
			now = area_;
			if (now.left < 0) now.left = 0;
			if (now.top < 0) now.top = 0;
			if (now.right > width) now.right = width;
			if (now.bottom > height) now.bottom = height;
			if (now.empty()) now = {};
		}
		for (int y = now.top; y < now.bottom; ++y)
		{
			const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
			for (int x = now.left; x < now.right; ++x)
			{
				const std::size_t place = row + static_cast<std::size_t>(x);
				if (pixels_[place] == transparent_) continue;
				under_.push_back({place, frame[place]});
				frame[place] = pixels_[place];
			}
		}
		Area sent = now;
		sent.add(before_);
		before_ = now;
		return sent;
	}

	void takeOut(PIXEL* frame) noexcept
	{
		for (const Pixel& pixel : under_) frame[pixel.place] = pixel.under;
		under_.clear();
	}

private:
	struct Pixel { std::size_t place; PIXEL under; };
	const PIXEL* pixels_ = nullptr;
	PIXEL transparent_ = 0;
	Area area_, before_;
	std::vector<Pixel> under_;
};

#endif
