#ifndef MULTIPLAYER_COOP_SCENE_SCRIPT_H
#define MULTIPLAYER_COOP_SCENE_SCRIPT_H

#include "CoopScenes.h"

#include <cstdint>
#include <deque>
#include <set>
#include <vector>

// Reads what happens in one of stock's scenes out of the people's own script files,
// without a sector, a screen or an effect on the campaign: the order of Converse,
// NPCReachedDestination and NPCDoAction. What a record asks of the campaign (quests,
// facts, days) the host answers with stock's own rule.
namespace CoopSession
{
// One line of somebody's script: stock's NPCQuoteInfo without its conditions.
struct CoopSceneRecord
{
	std::uint8_t quote = 255, quotes = 0;       // 255: says nothing
	std::uint8_t triggers = 255, triggerRecord = 0; // 255: nobody; 1: the same person
	std::uint16_t setsFact = 0xFFFF;            // 0xFFFF: none
	std::int32_t neededGrid = -1, walksTo = -1; // -1: none
	std::int16_t action = 0;
	bool once = false;
};

// What a record's action number comes down to.
enum class CoopSceneAction : std::uint8_t
{
	None = 0, ClosePanel, Slap, Shoot, Turn, Pace, Punch, PunchFirst, Ask, Trigger, QueenAndJoeLeave, ElliotLeavesAndEnds, End
};
struct CoopSceneDecision
{
	CoopSceneAction action = CoopSceneAction::None;
	// Turn: the direction. Pace: 1 = they run from here on, 0 = they walk. Punch: which prisoner.
	std::uint8_t value = 0;
	// Trigger: whose record.
	std::uint8_t profile = 0, record = 0;
};

class CoopSceneHost
{
public:
	virtual ~CoopSceneHost() = default;
	// Null: no such person, or their file ends before it.
	virtual const CoopSceneRecord* record(std::uint8_t profile, std::uint8_t index) = 0;
	// Whether the record may be used now; `facts` are those the scene itself set.
	virtual bool allows(std::uint8_t profile, std::uint8_t index, std::uint8_t approach, const std::set<std::uint16_t>& facts) = 0;
	virtual CoopSceneDecision decide(std::uint8_t profile, std::uint16_t action) = 0;
};

struct CoopSceneRoles
{
	std::uint8_t queen = 0, elliot = 0, joe = 0;
	// The prisoners by their places; CoopSceneNobody where nobody stands.
	std::array<std::uint8_t, 3> prisoners{CoopSceneNobody, CoopSceneNobody, CoopSceneNobody};
	// Whether the one at this place is on their feet: Elliot hits nobody who is not.
	std::array<bool, 3> awake{true, true, true};
};

class CoopSceneScript
{
public:
	static constexpr std::uint8_t Records = 50;
	// Stock's approaches: a trigger, a slap (or shot) that is done, the three punches.
	static constexpr std::uint8_t Triggered = 10, Slapped = 20, FirstPunch = 21;
	// Stock's NPC_ACTION_TURN_TO_FACE_NEAREST_MERC: from here on a negative action comes
	// before the words.
	static constexpr std::int16_t ActsBeforeWords = 500;

	// `people`: who is in the room, with the places they start from.
	CoopSceneScript(CoopSceneHost& host, const std::vector<CoopScenePerson>& people, const CoopSceneRoles& roles,
		std::int16_t actsBeforeWords = ActsBeforeWords)
		: host_(host), people_(people), roles_(roles), beforeWords_(actsBeforeWords)
	{
		for (const CoopScenePerson& person : people_) grids_.push_back(person.grid);
		runs_.resize(people_.size(), false);
	}

	// False when nobody has anything to say, or the script never comes to an end.
	bool run(std::uint8_t profile, std::uint8_t record)
	{
		trigger(profile, record);
		return proceed();
	}
	// The answer to the question the beats end with; the rest follows.
	bool answer(CoopSceneChoice choice, bool believed)
	{
		if (!asking_) return false;
		asking_ = false;
		const unsigned next = asker_.record + (choice == CoopSceneChoice::Yes ? 1u : choice == CoopSceneChoice::No ? 2u :
			believed ? 4u : 3u);
		if (next < Records) trigger(asker_.profile, static_cast<std::uint8_t>(next));
		return proceed();
	}
	bool asking() const noexcept { return asking_; }
	const std::vector<CoopSceneBeat>& beats() const noexcept { return beats_; }

private:
	struct Line { std::uint8_t profile = 0, record = 0; };
	enum class Step : std::uint8_t { Trigger, Arrive, Approach };
	struct Task { Step step = Step::Trigger; std::uint8_t profile = 0, value = 0; };

	std::uint8_t find(std::uint8_t profile) const noexcept
	{
		for (std::size_t i = 0; i < people_.size(); ++i)
			if (people_[i].profile == profile) return static_cast<std::uint8_t>(i);
		return CoopSceneNobody;
	}
	void trigger(std::uint8_t profile, std::uint8_t record) { tasks_.push_back({Step::Trigger, profile, record}); }

	bool proceed()
	{
		// A script that goes round in circles would never end.
		for (unsigned steps = 0; !tasks_.empty() && !ended_ && !asking_; ++steps)
		{
			if (steps > 1000 || beats_.size() > MaximumCoopSceneBeats) return false;
			const Task task = tasks_.front();
			tasks_.pop_front();
			switch (task.step)
			{
				case Step::Trigger:
					if (allowed(task.profile, task.value, Triggered)) perform(task.profile, task.value);
					break;
				case Step::Approach:
					for (std::uint8_t i = 0; i < Records; ++i)
						if (allowed(task.profile, i, task.value)) { perform(task.profile, i); break; }
					break;
				case Step::Arrive:
					arrive(task.profile, task.value);
					break;
			}
		}
		return !beats_.empty() && beats_.size() <= MaximumCoopSceneBeats;
	}

	bool allowed(std::uint8_t profile, std::uint8_t index, std::uint8_t approach)
	{
		return index < Records && host_.record(profile, index) && !said_.count({profile, index}) &&
			host_.allows(profile, index, approach, facts_);
	}

	// Stock's NPCReachedDestination.
	void arrive(std::uint8_t profile, std::uint8_t index)
	{
		const std::uint8_t person = find(profile);
		const CoopSceneRecord* const from = host_.record(profile, index);
		if (person == CoopSceneNobody || !from) return;
		if (grids_[person] == from->walksTo && from->action > 0)
			act(profile, index, static_cast<std::uint16_t>(from->action));
		for (std::uint8_t i = 0; i < Records && !ended_; ++i)
		{
			const CoopSceneRecord* const next = host_.record(profile, i);
			if (!next || next->neededGrid < 0 || next->neededGrid != grids_[person] || !allowed(profile, i, Triggered)) continue;
			tasks_.push_front({Step::Trigger, profile, i});
			return;
		}
	}

	// Stock's Converse for a record that is used.
	void perform(std::uint8_t profile, std::uint8_t index)
	{
		const CoopSceneRecord record = *host_.record(profile, index);
		const std::uint8_t person = find(profile);
		if (person == CoopSceneNobody) return;
		if (record.action <= -beforeWords_) act(profile, index, static_cast<std::uint16_t>(-record.action));
		if (record.quote != 255)
			for (unsigned i = 0; i < record.quotes; ++i)
				if (record.quote + i < 255)
				{
					CoopSceneBeat beat;
					beat.kind = CoopSceneBeatKind::Say;
					beat.person = person;
					beat.quote = static_cast<std::uint16_t>(record.quote + i);
					beats_.push_back(beat);
				}
		if (record.once) said_.insert({profile, index});
		if (record.setsFact != 0xFFFF) facts_.insert(record.setsFact);
		if (record.action < 0 && record.action > -beforeWords_)
			act(profile, index, static_cast<std::uint16_t>(-record.action));
		else if (record.walksTo < 0 && record.action > 0)
			act(profile, index, static_cast<std::uint16_t>(record.action));
		if (ended_) return;
		if (record.triggers != 255 && record.triggers != 0)
			trigger(record.triggers == 1 ? profile : record.triggers, record.triggerRecord);
		if (record.walksTo >= 0)
		{
			const bool there = grids_[person] == record.walksTo;
			if (!there && people_[person].grid >= 0)
			{
				CoopSceneBeat beat;
				beat.kind = runs_[person] ? CoopSceneBeatKind::Run : CoopSceneBeatKind::Walk;
				beat.person = person;
				beat.grid = record.walksTo;
				beats_.push_back(beat);
			}
			grids_[person] = record.walksTo;
			// Whoever is there already goes on at once, before the one they set off.
			const Task task{Step::Arrive, profile, index};
			if (there) tasks_.push_front(task);
			else tasks_.push_back(task);
		}
	}

	void add(CoopSceneBeatKind kind, std::uint8_t person, std::uint8_t other = CoopSceneNobody, std::uint8_t direction = 0)
	{
		if (person == CoopSceneNobody) return;
		CoopSceneBeat beat;
		beat.kind = kind;
		beat.person = person;
		beat.other = other;
		beat.direction = direction;
		beats_.push_back(beat);
	}

	void act(std::uint8_t profile, std::uint8_t index, std::uint16_t action)
	{
		const CoopSceneDecision decision = host_.decide(profile, action);
		const std::uint8_t person = find(profile);
		switch (decision.action)
		{
			case CoopSceneAction::None: break;
			case CoopSceneAction::ClosePanel: add(CoopSceneBeatKind::ClosePanel, person); break;
			case CoopSceneAction::Turn: add(CoopSceneBeatKind::Turn, person, CoopSceneNobody, decision.value & 7u); break;
			case CoopSceneAction::Pace: if (person != CoopSceneNobody) runs_[person] = decision.value != 0; break;
			case CoopSceneAction::Trigger: trigger(decision.profile, decision.record); break;
			case CoopSceneAction::Slap:
				if (find(roles_.elliot) != CoopSceneNobody && find(roles_.queen) != CoopSceneNobody)
					add(CoopSceneBeatKind::Slap, find(roles_.queen), find(roles_.elliot));
				tasks_.push_back({Step::Approach, roles_.queen, Slapped});
				break;
			case CoopSceneAction::Shoot:
				if (find(roles_.elliot) != CoopSceneNobody && find(roles_.elliot) != person)
					add(CoopSceneBeatKind::Shoot, person, find(roles_.elliot));
				tasks_.push_back({Step::Approach, profile, Slapped});
				break;
			case CoopSceneAction::Punch:
				if (decision.value < roles_.prisoners.size() && roles_.prisoners[decision.value] != CoopSceneNobody)
					add(CoopSceneBeatKind::Punch, person, roles_.prisoners[decision.value]);
				tasks_.push_back({Step::Approach, profile, static_cast<std::uint8_t>(FirstPunch + decision.value % 3u)});
				break;
			case CoopSceneAction::PunchFirst:
				for (std::size_t place = 0; place < roles_.prisoners.size(); ++place)
					if (roles_.prisoners[place] != CoopSceneNobody && (profile != roles_.elliot || roles_.awake[place]))
					{
						add(CoopSceneBeatKind::Punch, person, roles_.prisoners[place]);
						break;
					}
				tasks_.push_back({Step::Approach, profile, FirstPunch + 1});
				break;
			case CoopSceneAction::Ask:
				add(CoopSceneBeatKind::Ask, person);
				asking_ = true;
				asker_ = {profile, index};
				break;
			case CoopSceneAction::QueenAndJoeLeave:
				add(CoopSceneBeatKind::Leave, find(roles_.queen));
				add(CoopSceneBeatKind::Leave, find(roles_.joe));
				break;
			case CoopSceneAction::ElliotLeavesAndEnds:
				add(CoopSceneBeatKind::Leave, find(roles_.elliot));
				ended_ = true;
				break;
			case CoopSceneAction::End: ended_ = true; break;
		}
	}

	CoopSceneHost& host_;
	std::vector<CoopScenePerson> people_;
	CoopSceneRoles roles_;
	std::int16_t beforeWords_;
	std::vector<std::int32_t> grids_;
	std::vector<bool> runs_;
	std::set<std::pair<std::uint8_t, std::uint8_t>> said_;
	std::set<std::uint16_t> facts_;
	std::deque<Task> tasks_;
	std::vector<CoopSceneBeat> beats_;
	Line asker_;
	bool asking_ = false, ended_ = false;
};
}

#endif
