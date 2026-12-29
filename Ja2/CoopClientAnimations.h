#ifndef COOP_CLIENT_ANIMATIONS_H
#define COOP_CLIENT_ANIMATIONS_H

#include <cstdint>
#include <vector>

// Stock's animation tables (Animation Control.cpp, ja2bin.dat) for pictures that a
// client plays by itself: somebody in a scene, a merc on the helicopter's rope.

struct CoopClientAnimationScript
{
	// From 0, as the surfaces count them.
	std::vector<std::uint16_t> pictures;
	// How many pictures come before the code asked for; false when it never comes.
	bool found = false;
	std::size_t before = 0;
};
// The state's pictures until it ends or begins again; also until the code when
// `ends` says that nothing after it is of use.
CoopClientAnimationScript ReadCoopClientAnimation(std::uint16_t state, std::uint16_t code, bool ends);

// The surface for a body with empty hands (or the pistol, as the state wants it).
std::uint16_t CoopClientAnimationSurface(std::uint8_t body, std::uint16_t state) noexcept;
// Its picture for somebody looking this way, one of eight.
std::uint16_t CoopClientAnimationPicture(std::uint16_t surface, std::uint16_t picture, std::uint8_t direction) noexcept;

// Surfaces are only in memory, and only know how many pictures they have, while
// somebody uses them. This keeps those a show needs until it is over.
class CoopClientAnimationLoan final
{
public:
	CoopClientAnimationLoan() = default;
	~CoopClientAnimationLoan() { release(); }
	CoopClientAnimationLoan(const CoopClientAnimationLoan&) = delete;
	CoopClientAnimationLoan& operator=(const CoopClientAnimationLoan&) = delete;

	bool hold(std::uint16_t surface, std::uint16_t state);
	void release() noexcept;

private:
	std::vector<std::uint16_t> held_, missing_;
};

#endif
