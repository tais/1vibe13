#ifndef JA2_FULL_ENGINE_COOP_CLIENT_WALK_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_WALK_POLICY_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Where the co-op client draws people between two snapshots of the server. In stock a
// walking merc moves a little with every frame; a snapshot comes only some times a second,
// so each step of it is spread over the time until the next one. Somebody who is suddenly
// far away (a jump off a helicopter, another map edge) is simply there. The tile somebody
// stands on, and everything that is decided with it, is the snapshot's at once.
// Pure, so it is unit-tested without the renderer.
class FullEngineCoopClientWalkPolicy final
{
public:
	static constexpr std::uint64_t ShortestStepMs = 30;
	static constexpr std::uint64_t LongestStepMs = 250;
	// The first step after a rest: nothing tells how long it takes.
	static constexpr std::uint64_t UsualStepMs = 100;
	// Two and a half tiles in a map's own units: more is no walk.
	static constexpr float FarthestStep = 2.5f * static_cast<float>(TacticalWorldCellSize);
	static constexpr float HighestStep = 60.0f;

	struct Place
	{
		float x = 0;
		float y = 0;
		float height = 0;
		bool operator==(const Place& other) const noexcept { return x == other.x && y == other.y && height == other.height; }
	};

	void clear() noexcept { count_ = 0; worldGeneration_ = 0; observedAt_ = 0; }

	void observe(const TacticalWorldSnapshot& snapshot, std::uint64_t worldGeneration, std::uint64_t now) noexcept
	{
		if (worldGeneration != worldGeneration_) clear();
		const std::uint64_t since = count_ != 0 && now > observedAt_ ? now - observedAt_ : UsualStepMs;
		const std::uint64_t lasts = since > LongestStepMs ? UsualStepMs : since < ShortestStepMs ? ShortestStepMs : since;
		next_ = {};
		std::size_t nextCount = 0;
		for (const TacticalActorSnapshot& actor : snapshot.actors())
		{
			if (nextCount == next_.size()) break;
			const Place to{static_cast<float>(actor.presentation.worldXQ8) / TacticalWorldCoordinateScale,
				static_cast<float>(actor.presentation.worldYQ8) / TacticalWorldCoordinateScale,
				static_cast<float>(actor.presentation.heightAdjustment)};
			Walker walker{actor.id, to, to, now, 0};
			if (const Walker* const before = find(actor.id, nextCount))
			{
				if (before->to == to) walker = *before;
				else
				{
					const Place shown = place(*before, now);
					if (within(shown.x - to.x, FarthestStep) && within(shown.y - to.y, FarthestStep) &&
						within(shown.height - to.height, HighestStep))
						walker = {actor.id, shown, to, now, lasts};
				}
			}
			next_[nextCount++] = walker;
		}
		walkers_ = next_;
		count_ = nextCount;
		worldGeneration_ = worldGeneration;
		observedAt_ = now;
	}

	std::uint64_t worldGeneration() const noexcept { return worldGeneration_; }

	// Everybody's place at `now`, by show(actor, place).
	template<typename Show>
	void show(std::uint64_t now, Show show) const
	{
		for (std::size_t index = 0; index < count_; ++index) show(walkers_[index].actor, place(walkers_[index], now));
	}

private:
	struct Walker
	{
		TacticalEntityId actor;
		Place from;
		Place to;
		std::uint64_t since = 0;
		std::uint64_t lasts = 0;
	};

	static bool within(float distance, float most) noexcept { return distance <= most && distance >= -most; }

	static Place place(const Walker& walker, std::uint64_t now) noexcept
	{
		if (now >= walker.since + walker.lasts) return walker.to;
		const float part = now > walker.since ? static_cast<float>(now - walker.since) / static_cast<float>(walker.lasts) : 0.0f;
		return {walker.from.x + (walker.to.x - walker.from.x) * part, walker.from.y + (walker.to.y - walker.from.y) * part,
			walker.from.height + (walker.to.height - walker.from.height) * part};
	}

	// Snapshots keep their order, so the same index is nearly always right.
	const Walker* find(TacticalEntityId actor, std::size_t index) const noexcept
	{
		if (index < count_ && walkers_[index].actor == actor) return &walkers_[index];
		for (std::size_t other = 0; other < count_; ++other)
			if (walkers_[other].actor == actor) return &walkers_[other];
		return nullptr;
	}

	// 256: the co-op wire's actor ceiling.
	std::array<Walker, 256> walkers_{};
	std::array<Walker, 256> next_{};
	std::size_t count_ = 0;
	std::uint64_t worldGeneration_ = 0;
	std::uint64_t observedAt_ = 0;
};

#endif
