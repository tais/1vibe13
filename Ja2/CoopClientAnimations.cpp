#include "CoopClientAnimations.h"

#include "SoldierRepository.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Isometric Utils.h"
#include "Overhead.h"

#include <algorithm>

// Stock's pictures for people with empty hands or a pistol (Animation Control.cpp).
extern UINT16 gusNothingBreath[];
extern UINT16 gubAnimSurfaceItemSubIndex[ TOTALBODYTYPES ][ NUMANIMATIONSTATES ];

namespace
{
// gusAnimInst: below this the numbers are pictures from 1, from here on orders.
constexpr UINT16 FirstCode = 399;
constexpr UINT16 Again = 999, Ends = 499, LiesThere = 440;
// The usage table counts by actor. The last slot belongs to no merc and to nobody
// in a scene; whoever else has it never uses the same pictures for himself alone.
constexpr UINT16 Holder = TOTAL_SOLDIERS - 1;
}

CoopClientAnimationScript ReadCoopClientAnimation(std::uint16_t state, std::uint16_t code, bool ends)
{
	CoopClientAnimationScript script;
	if (state >= NUMANIMATIONSTATES) return script;
	for (std::size_t i = 0; i < MAX_FRAMES_PER_ANIM; ++i)
	{
		const UINT16 step = gusAnimInst[state][i];
		if (step == Again || step == Ends || step == LiesThere) break;
		if (step == code && !script.found)
		{
			script.found = true;
			script.before = script.pictures.size();
			if (ends) break;
		}
		if (step != 0 && step < FirstCode) script.pictures.push_back(static_cast<std::uint16_t>(step - 1));
	}
	return script;
}

std::uint16_t CoopClientAnimationSurface(std::uint8_t body, std::uint16_t state) noexcept
{
	if (body >= TOTALBODYTYPES || state >= NUMANIMATIONSTATES) return INVALID_ANIMATION_SURFACE;
	UINT16 surface = gubAnimSurfaceIndex[body][state];
	if (body <= REGFEMALE)
	{
		const UINT16 empty = state == STANDING ? gusNothingBreath[body] : gubAnimSurfaceItemSubIndex[body][state];
		if (empty < NUMANIMATIONSURFACETYPES) surface = empty;
	}
	return surface < NUMANIMATIONSURFACETYPES ? surface : static_cast<std::uint16_t>(INVALID_ANIMATION_SURFACE);
}

// Stock's TacticalActorAnimationFrames for people who only know eight directions.
std::uint16_t CoopClientAnimationPicture(std::uint16_t surface, std::uint16_t picture, std::uint8_t direction) noexcept
{
	if (surface >= NUMANIMATIONSURFACETYPES) return 0;
	const AnimationSurfaceType& pictures = gAnimSurfaceDatabase[surface];
	const UINT32 most = pictures.uiNumFramesPerDir;
	if (!most) return 0;
	if (pictures.ubFlags & ANIM_DATA_FLAG_NOFRAMES) picture = 0;
	UINT32 side = gOneCDirection[direction & 7u];
	if (pictures.uiNumDirections == 4) side /= 2;
	else if (pictures.uiNumDirections < 8) side = 0;
	return static_cast<std::uint16_t>((std::min<UINT32>)(picture, most - 1) + most * side);
}

bool CoopClientAnimationLoan::hold(std::uint16_t surface, std::uint16_t state)
{
	if (surface >= NUMANIMATIONSURFACETYPES) return false;
	if (std::find(held_.begin(), held_.end(), surface) != held_.end()) return true;
	if (std::find(missing_.begin(), missing_.end(), surface) != missing_.end()) return false;
	held_.reserve(held_.size() + 1);
	missing_.reserve(missing_.size() + 1);
	// Stock looks the body's structure up through the slot.
	const SoldierID holder{Holder};
	if (!GetJa2SoldierRepository().resolve(Holder) || !LoadAnimationSurface(holder, surface, state))
	{
		missing_.push_back(surface);
		return false;
	}
	held_.push_back(surface);
	return gAnimSurfaceDatabase[surface].uiNumFramesPerDir != 0;
}

void CoopClientAnimationLoan::release() noexcept
{
	for (const std::uint16_t surface : held_) (void)UnLoadAnimationSurface(SoldierID{Holder}, surface);
	held_.clear();
	missing_.clear();
}
