#ifndef JA2_ENGINE_ADAPTER_HAND_ITEM_QUESTION_H
#define JA2_ENGINE_ADAPTER_HAND_ITEM_QUESTION_H

#include <cstdint>

// The boxes stock puts up while a merc uses the item in hand (Handle Items.cpp,
// StartCorpseMessageBox and StartBombMessageBox). A co-op server may not wait
// for a box, so it names the question in its answer, the owner's client puts
// the box up, and the order comes back with the button. Kept apart from both
// sides so that they count the same buttons.
enum class HandItemQuestion : std::uint8_t
{
	None = 0,
	CorpseUse = 1,         // take the head, gut, take the clothes, take the body
	Timer = 2,             // the turns until it goes off
	RemoteFrequency = 3,   // the frequency that sets it off
	TriggerFrequency = 4,  // the detonator: 1-4 set off, A-D disarm
	TimerAndDefuse = 5,    // the turns, and the frequency that disarms it
	RemoteAndDefuse = 6,   // both frequencies
	TripwireNetwork = 7,   // the network and the place in it
	DisarmTripwire = 8     // cutters at a known wire: stock's yes; a no is no order
};

// Stock's buttons count from 1.
constexpr std::uint8_t HandItemQuestionButtons(HandItemQuestion question) noexcept
{
	switch (question)
	{
		case HandItemQuestion::CorpseUse:
		case HandItemQuestion::Timer:
		case HandItemQuestion::RemoteFrequency: return 4;
		case HandItemQuestion::TriggerFrequency: return 8;
		case HandItemQuestion::TimerAndDefuse:
		case HandItemQuestion::RemoteAndDefuse:
		case HandItemQuestion::TripwireNetwork: return 16;
		case HandItemQuestion::DisarmTripwire: return 1;
		case HandItemQuestion::None: break;
	}
	return 0;
}

// An order carries no answer at all (0, 0) or a button the box has.
constexpr bool IsHandItemAnswer(HandItemQuestion question, std::uint8_t button) noexcept
{
	return question == HandItemQuestion::None ? button == 0
		: button != 0 && button <= HandItemQuestionButtons(question);
}

#endif
