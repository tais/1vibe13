#ifndef COOP_CLIENT_MAP_NOTES_H
#define COOP_CLIENT_MAP_NOTES_H

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// The lines the co-op client used to write beside the map stood there as long as they were
// true. With stock's character panel in that place they go to the message list instead, and
// there once is enough. This decides, frame by frame, which of them is news.
class CoopClientMapNotes
{
public:
	// A frame's lines come between begin and end. A new session tells everything anew. When the
	// map has only just opened, the answers that are there already were read somewhere else.
	void begin(std::uint64_t session, bool opened)
	{
		if (session != session_)
		{
			states_.clear();
			hints_.clear();
			answers_.clear();
			session_ = session;
		}
		opened_ = opened;
		for (State& state : states_) state.said = false;
	}
	// Something that is so now: news when it begins and when its words change.
	bool state(std::int32_t line, const wchar_t* text)
	{
		const auto known = std::find_if(states_.begin(), states_.end(), [line](const State& state) { return state.line == line; });
		if (known == states_.end())
		{
			states_.push_back({line, text, true});
			return true;
		}
		known->said = true;
		if (known->text == text) return false;
		known->text = text;
		return true;
	}
	// How something is done: once in a session.
	bool hint(const wchar_t* text)
	{
		if (std::find(hints_.begin(), hints_.end(), text) != hints_.end()) return false;
		hints_.push_back(text);
		return true;
	}
	// The server's answer to one request.
	bool answer(std::int32_t line, std::uint64_t request)
	{
		const auto known = std::find_if(answers_.begin(), answers_.end(), [line](const Answer& answer) { return answer.line == line; });
		if (known == answers_.end())
		{
			answers_.push_back({line, request});
			return !opened_;
		}
		if (known->request == request) return false;
		known->request = request;
		return !opened_;
	}
	// What was not so any more in this frame is news the next time.
	void end()
	{
		states_.erase(std::remove_if(states_.begin(), states_.end(), [](const State& state) { return !state.said; }), states_.end());
	}

private:
	struct State { std::int32_t line = 0; std::wstring text; bool said = false; };
	struct Answer { std::int32_t line = 0; std::uint64_t request = 0; };
	std::uint64_t session_ = 0;
	bool opened_ = false;
	std::vector<State> states_;
	std::vector<std::wstring> hints_;
	std::vector<Answer> answers_;
};

#endif
