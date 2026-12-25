#ifndef JA2_FULL_ENGINE_COOP_CLIENT_DAMAGE_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_DAMAGE_POLICY_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>

// The damage numbers the co-op client's tactical view floats over hurt actors
// (10.6b), as stock does (TacticalActorDamageFeedback.cpp, Interface
// Control.cpp): "-N" beside the soldier for eight steps of 250 ms
// (DAMAGE_DISPLAY_DELAY), drifting one pixel right and up per step; a hit
// while it shows adds to it and restarts it. The client learns of damage only
// as a lower life in the replicated snapshot, so it compares each actor's life
// with the previous snapshot of the same world (a bleeding tick shows, as in
// stock). The actor's last pose is kept so a killing hit still shows where the
// soldier fell. Where the server tells every number itself (the battle events), it
// is added as told: "+N" for life won back, "?" where the game's settings keep an
// enemy's damage secret. Pure, so it is unit-tested without the renderer.
inline constexpr std::size_t FullEngineCoopClientDamageActors = 256; // the co-op wire's actor ceiling
inline constexpr std::size_t FullEngineCoopClientDamageNumbers = 16;
inline constexpr std::uint64_t FullEngineCoopClientDamageStepMs = 250;
inline constexpr std::uint64_t FullEngineCoopClientDamageSteps = 8;
inline constexpr std::uint64_t FullEngineCoopClientDamageLifetimeMs =
	FullEngineCoopClientDamageStepMs * FullEngineCoopClientDamageSteps;

struct FullEngineCoopClientDamageNumber
{
	// The actor as last seen; pose.id names it.
	TacticalActorSnapshot pose;
	// Below zero: life won back.
	std::int32_t damage = 0;
	// The first hit of this showing (the drift) and the latest (the timer).
	std::uint64_t firstAt = 0;
	std::uint64_t latestAt = 0;
	// Somebody was hit, but not how hard.
	bool hidden = false;

	// Whole drift steps since the first hit, as stock advances its offsets.
	std::int32_t drift(std::uint64_t now) const noexcept
	{
		const std::uint64_t steps = now > firstAt ? (now - firstAt) / FullEngineCoopClientDamageStepMs : 0;
		return static_cast<std::int32_t>(steps < 24 ? steps : 24);
	}
};

class FullEngineCoopClientDamageTracker
{
public:
	void clear() noexcept { *this = FullEngineCoopClientDamageTracker{}; }

	// A lower life than in the previous snapshot of the same world starts that
	// actor's number or, while it shows, adds to it and restarts it. A new
	// world forgets every life and number. `told`: the numbers come by add().
	void observe(const TacticalWorldSnapshot& snapshot, std::uint64_t worldGeneration,
		std::uint64_t now, bool told = false) noexcept
	{
		if (worldGeneration != generation_)
		{
			clear();
			generation_ = worldGeneration;
		}
		expire(now);
		std::array<Life, FullEngineCoopClientDamageActors> next{};
		std::size_t nextCount = 0;
		for (const TacticalActorSnapshot& actor : snapshot.actors())
		{
			if (nextCount == next.size()) break;
			next[nextCount++] = {actor.id, actor.life};
			const Life* previous = told ? nullptr : findLife(actor.id);
			if (previous && actor.life < previous->life)
				hit(actor, previous->life - actor.life, now);
			else if (FullEngineCoopClientDamageNumber* number = findNumber(actor.id))
				number->pose = actor;
		}
		lives_ = next;
		lifeCount_ = nextCount;
	}

	// A number of the server's own.
	void add(const TacticalActorSnapshot& actor, std::int32_t damage, bool hidden, std::uint64_t now) noexcept
	{
		expire(now);
		hit(actor, damage, now);
		if (FullEngineCoopClientDamageNumber* number = findNumber(actor.id)) number->hidden = number->hidden || hidden;
	}

	// The numbers shown at `now`, in the order their actors were first hit. Life lost and won
	// back to nothing shows no number.
	std::size_t shown(std::uint64_t now,
		std::array<FullEngineCoopClientDamageNumber, FullEngineCoopClientDamageNumbers>& output) const noexcept
	{
		std::size_t count = 0;
		for (std::size_t index = 0; index < numberCount_; ++index)
			if (live(numbers_[index], now) && (numbers_[index].damage != 0 || numbers_[index].hidden)) output[count++] = numbers_[index];
		return count;
	}

private:
	struct Life
	{
		TacticalEntityId actor;
		std::int16_t life = 0;
	};

	static bool live(const FullEngineCoopClientDamageNumber& number, std::uint64_t now) noexcept
	{
		return now < number.latestAt || now - number.latestAt < FullEngineCoopClientDamageLifetimeMs;
	}

	const Life* findLife(TacticalEntityId actor) const noexcept
	{
		for (std::size_t index = 0; index < lifeCount_; ++index)
			if (lives_[index].actor == actor) return &lives_[index];
		return nullptr;
	}

	FullEngineCoopClientDamageNumber* findNumber(TacticalEntityId actor) noexcept
	{
		for (std::size_t index = 0; index < numberCount_; ++index)
			if (numbers_[index].pose.id == actor) return &numbers_[index];
		return nullptr;
	}

	void expire(std::uint64_t now) noexcept
	{
		std::size_t kept = 0;
		for (std::size_t index = 0; index < numberCount_; ++index)
			if (live(numbers_[index], now)) numbers_[kept++] = numbers_[index];
		numberCount_ = kept;
	}

	void hit(const TacticalActorSnapshot& actor, std::int32_t damage, std::uint64_t now) noexcept
	{
		if (FullEngineCoopClientDamageNumber* number = findNumber(actor.id))
		{
			number->pose = actor;
			number->damage += damage;
			number->latestAt = now;
			return;
		}
		if (numberCount_ == numbers_.size())
		{
			// The oldest number gives way, as a new one matters more.
			for (std::size_t index = 1; index < numberCount_; ++index) numbers_[index - 1] = numbers_[index];
			--numberCount_;
		}
		numbers_[numberCount_++] = {actor, damage, now, now, false};
	}

	std::uint64_t generation_ = 0;
	std::array<Life, FullEngineCoopClientDamageActors> lives_{};
	std::size_t lifeCount_ = 0;
	std::array<FullEngineCoopClientDamageNumber, FullEngineCoopClientDamageNumbers> numbers_{};
	std::size_t numberCount_ = 0;
};

#endif
