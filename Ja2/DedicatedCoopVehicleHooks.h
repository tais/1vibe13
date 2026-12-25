#ifndef DEDICATED_COOP_VEHICLE_HOOKS_H
#define DEDICATED_COOP_VEHICLE_HOOKS_H

// The three places where stock's helicopter code asks or tells the one player in front of
// the screen. On a dedicated co-op server the players get it through the shared book
// (Ja2/DedicatedCoopVehicles.cpp); anywhere else these do nothing.

// Stock's boxes about the passengers and Waldo's repair: true when the players are asked,
// so stock opens no box. Its own callback runs with their answer.
bool AskDedicatedCoopAboutPassengers() noexcept;
bool AskDedicatedCoopAboutHelicopterRepair() noexcept;
// Somebody outside the team says a line on the map: Skyrider, Waldo, a mine's foreman.
void NoteDedicatedCoopExternalSpeech(unsigned profile, unsigned quote) noexcept;

#endif
