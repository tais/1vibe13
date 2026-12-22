#ifndef JA2_FULL_ENGINE_COOP_CLIENT_SERVER_WAIT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_SERVER_WAIT_H

#include <Multiplayer/FullEngineCoopClientBootstrapTransport.h>

#include <chrono>

// A player may start before the server listens: it hashes the installed data
// first, which can take a minute. While nothing answers at its address the
// client tries again, for a bounded time. Anything that did answer (another
// protocol, a broken handshake, a lost connection) ends the start at once.
inline constexpr std::chrono::seconds FullEngineCoopClientServerWait{180};
inline constexpr std::chrono::seconds FullEngineCoopClientServerRetryInterval{1};

constexpr bool FullEngineCoopClientShouldWaitForServer(
	CoopSession::FullEngineCoopClientBootstrapTransportResult result,
	std::chrono::steady_clock::duration waited) noexcept
{
	return result == CoopSession::FullEngineCoopClientBootstrapTransportResult::
			ConnectionAttemptFailed &&
		waited < FullEngineCoopClientServerWait;
}

#endif
