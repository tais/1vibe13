#ifndef JA2_DEDICATED_COOP_QUESTIONS_H
#define JA2_DEDICATED_COOP_QUESTIONS_H

#include "DedicatedCoopQuestionSaveState.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstdint>
#include <optional>

// The questions of the map that a save has to carry (DedicatedCoopQuestionSaveState.h):
// a leaving merc's gear (DedicatedCoopMapBoxes), the prisoners and the next militia
// training (DedicatedCoopAssignments).

// For the save being written; without an open question nothing.
bool CaptureDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>& output) noexcept;
// What a loaded campaign carried, or nothing.
void StageDedicatedCoopQuestions(std::optional<DedicatedCoopQuestionSaveState>&& saved) noexcept;
// A new session: whatever was asked before is over, and what the save carried is asked again.
void BeginDedicatedCoopQuestions() noexcept;

// The merc on the players' team with this profile, or nobody; and the profile of one of them.
TacticalEntityId DedicatedCoopMercOfProfile(std::uint16_t profile) noexcept;
bool DedicatedCoopProfileOfMerc(TacticalEntityId merc, std::uint16_t& profile) noexcept;

#endif
