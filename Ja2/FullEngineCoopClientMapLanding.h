#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_LANDING_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_LANDING_H

#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopCampaignKnowledge.h>

#include <cstdint>

// Stock's two clicks that move the landing zone of hired mercs
// (StartChangeSectorArrivalMode, MAP_EVENT_CLICK_SECTOR,
// CancelChangeArrivalSectorMode): on the airspace map a click on the bullseye
// takes it on the cursor, the next click puts it down. The server checks the
// order and moves the zone, so stock's words for a finished move come when the
// record shows the new place, to every player. Pure, so the rules are
// unit-tested without the renderer.
class FullEngineCoopClientMapLanding
{
public:
	using Sector = FullEngineCoopClientMapPlot::Sector;
	using Record = CoopSession::CoopCampaignKnowledge;

	// Stock's words in the map's note, each its place in pBullseyeStrings.
	enum class Note : std::uint8_t
	{
		None,
		Choose,         // [0]: click where the mercs shall land instead
		Moved,          // [1]: they will be dropped off in `to`
		EnemyAirspace,  // [2]: they cannot be flown there
		Unchanged,      // [3]: cancelled, or the order could not be sent
		MovedAway       // [4]: `from` lost its airspace, `to` takes its place
	};
	struct Answer
	{
		Note note = Note::None;
		Sector from, to;
		bool taken = false;   // the click was for the landing zone
		bool send = false;    // ask the server to move it from `from` to `to`
	};

	bool choosing() const noexcept { return choosing_; }
	// The bullseye lies here and may be taken (CanMoveBullseyeAndClickedOnIt).
	static bool movable(const Record* record, Sector at) noexcept
	{
		return record != nullptr && record->available && !record->justStarted && at.valid() &&
			at == Sector{record->landingX, record->landingY};
	}

	// A left click on the map. `airspace`: the map shows airspace and no route
	// is being plotted (CanMoveBullseyeAndClickedOnIt). `open`: a sector mercs
	// can stand in; stock takes no other, without a word.
	Answer click(const Record* record, Sector at, bool airspace, bool open) noexcept
	{
		Answer answer;
		if (record == nullptr || !record->available || !airspace || !at.valid())
		{
			choosing_ = false;
			return answer;
		}
		const Sector zone{record->landingX, record->landingY};
		if (!choosing_)
		{
			if (!movable(record, at)) return answer;
			choosing_ = answer.taken = true;
			answer.note = Note::Choose;
			return answer;
		}
		answer.taken = true;
		if (!open) return answer;
		if (record->sectors[CoopSession::CoopCampaignMapSector(at.x, at.y)].airTheirs)
		{
			answer.note = Note::EnemyAirspace;
			return answer;
		}
		choosing_ = false;
		answer.from = zone;
		answer.to = at;
		// Put down where it was: nothing to ask, and stock says the same words.
		if (at == zone) answer.note = Note::Moved;
		else answer.send = true;
		return answer;
	}

	// The right click or Esc that puts the bullseye back.
	Note cancel() noexcept
	{
		const bool was = choosing_;
		choosing_ = false;
		return was ? Note::Unchanged : Note::None;
	}
	// The map closes, airspace goes off or a route is plotted: stock ends it without a word.
	void drop() noexcept { choosing_ = false; }

	// The answer to the order. Only the enemy's airspace has words of its own in
	// the map's note; an applied order speaks through the record, and the shared
	// book says everything else (CoopClientBookAnswerText).
	static Note answered(const CoopSession::CoopBookAnswer& answer) noexcept
	{
		return answer.kind == CoopSession::CoopCampaignLandingOrder && answer.outcome == CoopSession::CoopBookOutcome::Refused &&
			answer.detail == static_cast<std::uint32_t>(CoopSession::CoopCampaignLandingRefusal::EnemyAirspace)
			? Note::EnemyAirspace : Note::None;
	}

	// The record while the map shows. The zone moved since the player last saw
	// it: by an order, or by stock itself once the enemy took its airspace
	// (UpdateAirspaceControl).
	Answer observe(const Record* record) noexcept
	{
		Answer answer;
		if (record == nullptr || !record->available)
		{
			choosing_ = false;
			return answer;
		}
		const Sector zone{record->landingX, record->landingY};
		if (record->justStarted) choosing_ = false;
		if (seenEpoch_ == record->sessionEpoch && seen_.valid() && seen_ != zone)
		{
			answer.from = seen_;
			answer.to = zone;
			answer.note = record->sectors[CoopSession::CoopCampaignMapSector(seen_.x, seen_.y)].airTheirs ? Note::MovedAway
				: Note::Moved;
			// The zone on the cursor is no longer where it was.
			choosing_ = false;
		}
		seenEpoch_ = record->sessionEpoch;
		seen_ = zone;
		return answer;
	}

private:
	bool choosing_ = false;
	Sector seen_;
	std::uint64_t seenEpoch_ = 0;
};

#endif
