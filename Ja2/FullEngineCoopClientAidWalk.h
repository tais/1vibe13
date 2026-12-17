#ifndef JA2_FULL_ENGINE_COOP_CLIENT_AID_WALK_H
#define JA2_FULL_ENGINE_COOP_CLIENT_AID_WALK_H

#include "Engine/Adapters/JA2/TacticalEntity.h"

#include <cstdint>

// Stock's first-aid click on a patient the medic does not stand beside
// (slice 10; HandleItem's medkit branch): stock walks the medic to its action
// tile beside the patient with a pending MERC_GIVEAID and begins the aid on
// arrival. Here the authority answers the click with an ordinary walk to that
// tile. Once that walk is applied and the medic who walked has stood still
// beside the patient for a moment, its walk finished and both settled, the
// Screen sends the click again, now as the aid itself, once. Another command,
// another selection, another world, a refused walk, a patient gone or no
// longer in need, or a stop away from the patient (given up after ten
// seconds) ends the wait. The same wait as the door's (11.9) and the hand's
// (11.23). Pure, so it is unit-tested without the Screen.
class FullEngineCoopClientAidWalk
{
public:
	static constexpr std::uint64_t StillMs = 500;
	static constexpr std::uint64_t GiveUpMs = 10000;
	static constexpr unsigned SendAttempts = 3;

	// The walk's answer, when it is this client's latest receipt.
	enum class Answer : std::uint8_t { None, Queued, Applied, Refused };
	struct Seen
	{
		std::uint64_t world = 0;
		TacticalEntityId selected;
		std::uint64_t outstanding = 0;  // this client's command awaiting its answer
		Answer walk = Answer::None;
		bool medicPresent = false;      // the medic who walked, active and alive in the sector
		std::int32_t medicGrid = -1;
		bool patientInNeed = false;     // the patient, alive in the sector on the medic's level, in need by stock's click rule
		bool treating = false;          // the medic treats someone: the aid began
		bool besidePatient = false;     // the medic stands where the aid begins at once
		// The medic and the patient stand settled (an idle or aim pose, or
		// stock's turn-based last stride kept at the tile's centre), as the
		// authority's begin requires: a merc's tile changes halfway into its
		// last step, before the walk ends.
		bool settled = false;
	};

	void arm(std::uint64_t world, TacticalEntityId medic, TacticalEntityId patient, std::uint64_t command) noexcept
	{
		*this = {};
		if (command == 0 || !medic.valid() || !patient.valid() || medic == patient) return;
		world_ = world;
		medic_ = medic;
		patient_ = patient;
		walk_ = command;
	}
	void disarm() noexcept { *this = {}; }
	bool armed() const noexcept { return walk_ != 0; }
	bool walking() const noexcept { return walking_; }
	TacticalEntityId medic() const noexcept { return medic_; }
	TacticalEntityId patient() const noexcept { return patient_; }
	// The walk's command, whose answer the Screen reads until it is applied.
	std::uint64_t command() const noexcept { return walk_; }

	// True when the aid is to be sent now.
	bool update(const Seen& seen, std::uint64_t now) noexcept
	{
		if (!armed()) return false;
		// Another world, selection or command the owner sends ends the wait,
		// and so does a patient gone, no longer in need or already treated.
		if (seen.world != world_ || seen.selected != medic_ || !seen.medicPresent || !seen.patientInNeed ||
			seen.treating || (seen.outstanding != 0 && seen.outstanding != walk_))
		{
			disarm();
			return false;
		}
		if (!walking_)
		{
			// Queued is not an answer yet: the walk is applied later.
			if (seen.walk == Answer::None || seen.walk == Answer::Queued) return false;
			if (seen.walk != Answer::Applied)
			{
				disarm();
				return false;
			}
			walking_ = true;
			lastGrid_ = -1;
			return false;
		}
		if (seen.medicGrid != lastGrid_)
		{
			lastGrid_ = seen.medicGrid;
			stillSince_ = now;
			return false;
		}
		if (now - stillSince_ < StillMs) return false;
		if (!seen.besidePatient || !seen.settled)
		{
			// The medic stopped short (no points left, a halt), the patient
			// moved, or the walk's end never settles: the wait ends after a
			// while.
			if (now - stillSince_ >= GiveUpMs) disarm();
			return false;
		}
		return true;
	}
	// The Screen's send: taken by the client core ends the walk; one refused
	// for a moment is tried again a little later, at most three times.
	void sent(bool accepted, std::uint64_t now) noexcept
	{
		if (accepted || ++failures_ >= SendAttempts)
		{
			disarm();
			return;
		}
		stillSince_ = now;
	}

private:
	std::uint64_t world_ = 0;
	TacticalEntityId medic_;
	TacticalEntityId patient_;
	std::uint64_t walk_ = 0;
	bool walking_ = false;
	std::int32_t lastGrid_ = -1;
	std::uint64_t stillSince_ = 0;
	unsigned failures_ = 0;
};

#endif
