#ifndef COOP_CLIENT_FACE_MOVES_H
#define COOP_CLIENT_FACE_MOVES_H

#include <cstdint>

// How a face moves (Tactical/Faces.cpp: BlinkAutoFace, NewEye, MouthAutoFace, NewMouth),
// pure, for the faces the co-op client draws itself. A face picture has eight frames: the
// face, four of the eyes and three of the mouth.
class CoopClientFaceMoves
{
public:
	static constexpr std::uint32_t PictureFrames = 8;
	static constexpr std::uint32_t MouthDelay = 120;

	struct Frames
	{
		// The picture's frame to draw over the face; 0 = nothing.
		std::uint8_t eyes = 0, mouth = 0;
	};

	bool started() const noexcept { return started_; }
	// `roll(n)` gives a number from 0 to n - 1. The times are the person's own; stock shifts
	// the blinking by up to two seconds so that no two faces blink together.
	template <class Roll>
	void start(std::uint64_t now, std::uint32_t blinkEvery, std::uint32_t expressionEvery, Roll&& roll)
	{
		*this = {};
		started_ = true;
		const std::uint32_t shift = roll(2000u);
		blinkEvery_ = roll(2u) ? blinkEvery + shift : blinkEvery > shift ? blinkEvery - shift : blinkEvery;
		expressionEvery_ = expressionEvery;
		eyeDelay_ = 50 + roll(30u);
		blinked_ = expressed_ = eyesMoved_ = mouthMoved_ = now;
	}
	// `talking`: the voice (or, without one, the text) still runs. `pause`: the voice holds
	// its breath, so the mouth is shut.
	template <class Roll>
	Frames step(std::uint64_t now, bool talking, bool pause, Roll&& roll)
	{
		if (!started_) return {};
		if (look_ == Look::None)
		{
			if (now - blinked_ > blinkEvery_)
			{
				blinked_ = eyesMoved_ = now;
				look_ = Look::Blink;
			}
			if (talking && now - expressed_ > expressionEvery_)
			{
				expressed_ = now;
				look_ = roll(2u) == 0 ? Look::Angry : Look::Surprised;
			}
		}
		if (look_ != Look::None && now - eyesMoved_ > eyeDelay_)
		{
			eyesMoved_ = now;
			moveEyes();
			if (!eyes_) look_ = Look::None;
		}
		if (!talking || pause) mouth_ = 0;
		else if (now - mouthMoved_ > MouthDelay)
		{
			mouthMoved_ = now;
			const std::uint8_t before = mouth_;
			do
			{
				const std::uint32_t next = roll(6u);
				mouth_ = static_cast<std::uint8_t>(next > 3 ? 0 : next);
			}
			while (mouth_ == before);
		}
		return {eyes_, static_cast<std::uint8_t>(mouth_ ? mouth_ + 4 : 0)};
	}

private:
	enum class Look : std::uint8_t { None, Blink, Angry, Surprised };

	void moveEyes() noexcept
	{
		switch (eyes_)
		{
			case 0:
				held_ = 0;
				eyes_ = look_ == Look::Angry ? 3 : look_ == Look::Surprised ? 4 : 1;
				break;
			case 1: eyes_ = 2; break;
			case 3:
			case 4:
				if (++held_ > 6) eyes_ = 0;
				break;
			default: eyes_ = 0; break;
		}
	}

	bool started_ = false;
	Look look_ = Look::None;
	std::uint8_t eyes_ = 0, mouth_ = 0, held_ = 0;
	std::uint32_t blinkEvery_ = 0, expressionEvery_ = 0, eyeDelay_ = 0;
	std::uint64_t blinked_ = 0, expressed_ = 0, eyesMoved_ = 0, mouthMoved_ = 0;
};

#endif
