#ifndef JA2_FULL_ENGINE_COOP_CLIENT_END_NOTICE_H
#define JA2_FULL_ENGINE_COOP_CLIENT_END_NOTICE_H

#include "FullEngineCoopClientRuntime.h"

#include <string>

// Every notice ends with where to read more: a box shows no terminal.
inline std::string FullEngineCoopClientNoticeText(const std::string& text)
{
	return text + "\n\nTo read more, put  > client.log 2>&1  at the end of the command"
		" that starts the game, and look in the file client.log.";
}

// Why the client ended, in sentences for a player. The terminal gets the exact
// stage and reason, but on Windows there is no terminal to read it in. Empty
// when nothing failed or the player stopped the game themselves.
inline std::string FullEngineCoopClientEndNotice(
	FullEngineCoopClientRuntimeError error,
	const CoopRuntimeFailureDiagnostic& diagnostic,
	const std::string& serverHost, unsigned serverPort)
{
	using Error = FullEngineCoopClientRuntimeError;
	const std::string server = serverHost + ":" + std::to_string(serverPort);
	// A full server or an unknown player stands in the detail, not in the reason.
	const std::string detail = diagnostic.detail();
	const std::string reason = std::string(" (") + diagnostic.reason() +
		(detail == "none" || detail == diagnostic.reason() ? "" : ": " + detail) + ").";
	std::string text;
	switch (error)
	{
		case Error::None:
		case Error::BootstrapCancelled:
			return {};
		case Error::BootstrapConnectFailed:
		case Error::BootstrapFailed:
		case Error::TransportConnectFailed:
			text = "The co-op server at " + server + " could not be joined" + reason +
				" Is it running, are the address and the port right, and does it run"
				" the same release of the game?";
			break;
		case Error::LiveServerDescriptorMismatch:
		case Error::ReconnectLimitReached:
			text = "The connection to the co-op server at " + server +
				" was lost for good" + reason + " Start the game again to rejoin.";
			break;
		case Error::CompatibilityMismatch:
			text = "This game does not fit the co-op server" + reason +
				" Everybody needs the same release and the same game files.";
			break;
		case Error::StateDirectoryInvalid:
		case Error::ScratchPrepareFailed:
		case Error::ReconnectCredentialLoadFailed:
		case Error::ReconnectCredentialRestoreFailed:
		case Error::ReconnectCredentialStorageFailed:
			text = "The folder given with --coop-state-dir could not be used" + reason +
				" It has to be there, and no other copy of the game may be using it.";
			break;
		default:
			text = std::string("The co-op game had to end") + reason;
			break;
	}
	return FullEngineCoopClientNoticeText(text);
}

#endif
