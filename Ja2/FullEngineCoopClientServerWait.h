#ifndef JA2_FULL_ENGINE_COOP_CLIENT_SERVER_WAIT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_SERVER_WAIT_H

#include <Multiplayer/FullEngineCoopClientBootstrapTransport.h>

#include <chrono>

// A player may start before the server listens: it hashes the installed data
// first, which can take a minute. Or just when it hangs up on everybody to
// save or to change sectors. The client tries again, for a bounded time. A
// server that did answer, with another protocol or a broken handshake, ends the
// start at once.
inline constexpr std::chrono::seconds FullEngineCoopClientServerWait{180};
inline constexpr std::chrono::seconds FullEngineCoopClientServerRetryInterval{1};

constexpr bool FullEngineCoopClientShouldWaitForServer(
	CoopSession::FullEngineCoopClientBootstrapTransportResult result,
	std::chrono::steady_clock::duration waited) noexcept
{
	using Result = CoopSession::FullEngineCoopClientBootstrapTransportResult;
	return (result == Result::ConnectionAttemptFailed || result == Result::ConnectionLost) &&
		waited < FullEngineCoopClientServerWait;
}

#endif
