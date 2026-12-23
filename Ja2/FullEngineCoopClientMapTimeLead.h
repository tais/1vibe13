#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_TIME_LEAD_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_TIME_LEAD_H

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTime.h>
#include <cstdint>
#include <optional>

// Who holds stock's time controls under the map (S5d). Stock has one player,
// so a click on its time controls while time may not run only says why
// (the mask over them calls TellPlayerWhyHeCantCompressTime, which shows an
// OK box). In co-op one player, the time leader, holds them:
// - another player's click on them opens stock's OK box saying so or, while
//   the leader is offline or has done nothing for a minute, stock's YES/NO box
//   offering to take them over;
// - the leader's right click on the clock, a button stock leaves free, asks in
//   stock's YES/NO box whether to hand them to the other player;
// - when the server refuses the leader's own setting for one of stock's reasons
//   (nobody left who can lead a squad, mercs in an infested mine), stock's OK
//   box says which.
// YES sends the transfer; the server decides who may (transferTimeLead). The
// T key and its Enter and Esc are gone: T is stock's Teams key on the map.
// This is box state only: it never runs the clock or picks the new leader.
class FullEngineCoopClientMapTimeLead
{
public:
	enum class Box : std::uint8_t { None, Held, TakeOver, TakeOverIdle, HandOver, NoMercs, InfestedMine };

	// A left click on a time control by a player who does not lead time.
	bool clickControl(const CoopSession::CoopCampaignStatus& status, bool localLeader, bool usable) noexcept
	{
		if (localLeader || !eligible(status, usable)) return false;
		return open(expected(status, false), status);
	}
	// The leader's right click on stock's clock.
	bool clickClock(const CoopSession::CoopCampaignStatus& status, bool localLeader, bool usable) noexcept
	{
		if (!localLeader || !eligible(status, usable)) return false;
		return open(expected(status, true), status);
	}
	// The server's answer to the leader's last time setting: once for each
	// refused one, and never later when no box can open now.
	bool refused(const CoopSession::CoopCampaignTimeResult* result, const CoopSession::CoopCampaignStatus* status,
		bool localLeader, bool usable) noexcept
	{
		using Outcome = CoopSession::CoopCampaignTimeOutcome;
		if (!result || (result->request.sessionEpoch == answeredSession_ && result->request.requestId == answered_)) return false;
		answeredSession_ = result->request.sessionEpoch;
		answered_ = result->request.requestId;
		if (!status || status->sessionEpoch != answeredSession_ || !localLeader || !eligible(*status, usable)) return false;
		return open(result->outcome == Outcome::NoUsableMercs ? Box::NoMercs
			: result->outcome == Outcome::InfestedMine ? Box::InfestedMine : Box::None, *status);
	}
	// The box closes once what it asks about has changed: another session or
	// leadership, the leader back or gone, another player joined or left, the
	// map closed, an arrival's question or a request in flight.
	void synchronize(const CoopSession::CoopCampaignStatus* status, bool localLeader, bool usable) noexcept
	{
		if (box_ == Box::None) return;
		if (!status || !eligible(*status, usable) || status->sessionEpoch != session_ ||
			status->leadershipRevision != leadership_ || (told() ? !localLeader : expected(*status, localLeader) != box_))
			close();
	}
	// The box's answer: YES to a question asks the server for the transfer;
	// OK, NO or a stale box only closes it.
	std::optional<CoopSession::CoopCampaignActionRequest> answer(bool yes, const CoopSession::CoopCampaignStatus* status,
		bool localLeader, bool usable) noexcept
	{
		synchronize(status, localLeader, usable);
		const bool question = this->question();
		close();
		if (!yes || !question) return {};
		CoopSession::CoopCampaignActionRequest request;
		request.action = CoopSession::CoopCampaignAction::TransferTimeLead;
		return request;
	}
	Box box() const noexcept { return box_; }
	bool shown() const noexcept { return box_ != Box::None; }
	bool question() const noexcept { return box_ != Box::None && box_ != Box::Held && !told(); }
	void close() noexcept { box_ = Box::None; }

private:
	// Why time cannot run: a sentence, and nothing to ask.
	bool told() const noexcept { return box_ == Box::NoMercs || box_ == Box::InfestedMine; }
	static bool eligible(const CoopSession::CoopCampaignStatus& status, bool usable) noexcept
	{
		return usable && CoopSession::ValidCoopCampaignStatus(status) &&
			status.phase == CoopSession::CoopCampaignPhase::Strategic && !status.meanwhile.id &&
			!status.arrival.decision;
	}
	// The box a click asks for: the leader hands over only with another player
	// ready; another player sees who holds them, or takes them while the leader
	// is offline or, as the server sees it, idle.
	static Box expected(const CoopSession::CoopCampaignStatus& status, bool localLeader) noexcept
	{
		if (CoopSession::IsZero(status.timeLeader)) return Box::None;
		if (localLeader) return status.timeLeaderReady && status.readyPeers >= 2 ? Box::HandOver : Box::None;
		return !status.timeLeaderReady ? Box::TakeOver : status.timeLeaderIdle ? Box::TakeOverIdle : Box::Held;
	}
	bool open(Box box, const CoopSession::CoopCampaignStatus& status) noexcept
	{
		if (box == Box::None) return false;
		box_ = box;
		session_ = status.sessionEpoch;
		leadership_ = status.leadershipRevision;
		return true;
	}

	Box box_ = Box::None;
	std::uint64_t session_ = 0, leadership_ = 0, answeredSession_ = 0, answered_ = 0;
};

#endif
