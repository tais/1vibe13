#ifndef JA2_FULL_ENGINE_COOP_CLIENT_FIRST_AID_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_FIRST_AID_POLICY_H

#include <cstdint>

// Stock's first-aid click on the co-op client (slice 10): the refusal the
// click meets first, in stock's order (UIMouseOnValidAttackLocation's medkit
// branch, then HandleItem), taken from the authority's preview for exactly
// this medic and patient or, before it answers, from what the snapshot shows.
// Pure: the Screen shows stock's own line for it and sends nothing.

// The co-op wire's refusals, number for number (CoopTacticalFirstAidRefusal;
// the Screen checks them).
enum class FullEngineCoopClientFirstAidRefusal : std::uint8_t
{
	None = 0,
	CannotTreat = 1,    // a vehicle or the robot: TacticalStr[CANNOT_DO_FIRST_AID_STR], the patient
	NoMedicalSkill = 2, // pMessageStrings[MSG_MERC_HAS_NO_MEDSKILL], the medic
	NeedsRest = 3,      // not bleeding, below full life: gzLateLocalizedString[19], the patient
	NoNeed = 4,         // not bleeding, at full life: TacticalStr[CANNOT_NO_NEED_FIRST_AID_STR], the patient
	NoWay = 5,          // no tile beside the patient: TacticalStr[NO_PATH] (stock is silent here)
	TooFewPoints = 6    // turn-based: TacticalStr[NOT_ENOUGH_APS_STR], no name
};

// Stock's OKLIFE (Soldier Control.h; the Screen checks it).
inline constexpr std::int16_t FullEngineCoopClientFirstAidOkLife = 15;

struct FullEngineCoopClientFirstAidClick
{
	// The authority's answer for exactly this medic, patient and their state.
	bool answered = false;
	std::uint8_t answeredRefusal = 0;
	// What the snapshot shows of the patient.
	bool vehicleOrRobot = false;
	std::int16_t life = 0;
	std::int16_t maximumLife = 0;
	std::int16_t bleeding = 0;
};

// Before the authority answers only what the snapshot shows refuses: the
// medic's skill is not in it, and the tile and the points are the
// authority's, which checks the click again anyway.
inline FullEngineCoopClientFirstAidRefusal ChooseFullEngineCoopClientFirstAidRefusal(
	const FullEngineCoopClientFirstAidClick& click) noexcept
{
	using Refusal = FullEngineCoopClientFirstAidRefusal;
	if (click.answered && click.answeredRefusal <= static_cast<std::uint8_t>(Refusal::TooFewPoints))
		return static_cast<Refusal>(click.answeredRefusal);
	if (click.vehicleOrRobot) return Refusal::CannotTreat;
	if (click.bleeding == 0 && click.life != click.maximumLife) return Refusal::NeedsRest;
	if (click.bleeding == 0 && click.life >= FullEngineCoopClientFirstAidOkLife) return Refusal::NoNeed;
	return Refusal::None;
}

// Whose name stock's line carries.
enum class FullEngineCoopClientFirstAidLineName : std::uint8_t { None, Patient, Medic };

inline FullEngineCoopClientFirstAidLineName FullEngineCoopClientFirstAidRefusalName(
	FullEngineCoopClientFirstAidRefusal refusal) noexcept
{
	using Refusal = FullEngineCoopClientFirstAidRefusal;
	switch (refusal)
	{
		case Refusal::CannotTreat:
		case Refusal::NeedsRest:
		case Refusal::NoNeed:
			return FullEngineCoopClientFirstAidLineName::Patient;
		case Refusal::NoMedicalSkill:
			return FullEngineCoopClientFirstAidLineName::Medic;
		default:
			return FullEngineCoopClientFirstAidLineName::None;
	}
}

// Stock's click rule for whom first aid is for (G5): a patient who bleeds,
// or a merc at full life below OKLIFE, which stock's two lines both let
// through. The client's filter and its walk-up use it.
inline bool FullEngineCoopClientFirstAidPatientInNeed(std::int16_t life, std::int16_t maximumLife,
	std::int16_t bleeding) noexcept
{
	return bleeding > 0 || (life == maximumLife && life < FullEngineCoopClientFirstAidOkLife);
}

#endif
