#ifndef JA2_BUSY_FILE_RETRY_H
#define JA2_BUSY_FILE_RETRY_H

#ifdef _WIN32
#include <windows.h>
#endif

// Windows refuses to rename, replace or delete a file or a folder while another
// program has it (or a file in that folder) open: a virus scanner, the search
// index, a cloud drive. That is over in a moment, so one refusal must not end a
// player's start or cost the server a save. No other system does this.
inline constexpr unsigned BusyFileAttempts = 20;
inline constexpr unsigned BusyFilePauseMilliseconds = 50;

// The numbers are Windows' own: access denied, sharing violation, lock
// violation, and ReplaceFileW's "could not remove the file to be replaced" and
// "could not move the replacement". After the last one the old file is gone
// already, so the next attempt says that it is missing.
constexpr bool IsBusyFileError(unsigned long error) noexcept
{
	return error == 5 || error == 32 || error == 33 || error == 1175 ||
		error == 1176;
}

// `attempt` returns 0 once it is done, else the system's error; `pause` waits
// that many milliseconds. Returns the last error, or 0.
template <typename Attempt, typename Pause>
unsigned long RetryWhileFileIsBusy(Attempt&& attempt, Pause&& pause)
{
	for (unsigned made = 1;; ++made)
	{
		const unsigned long error = attempt();
		if (!IsBusyFileError(error) || made == BusyFileAttempts) return error;
		pause(BusyFilePauseMilliseconds);
	}
}

#ifdef _WIN32
// `call` makes one Windows file call and returns its result. Afterwards
// GetLastError() is that of the last attempt.
template <typename Call>
bool CallWhileFileIsBusy(Call&& call) noexcept
{
	const DWORD error = RetryWhileFileIsBusy(
		[&call]() noexcept -> unsigned long
		{
			if (call() != FALSE) return ERROR_SUCCESS;
			const DWORD failed = GetLastError();
			return failed != ERROR_SUCCESS ? failed : ERROR_GEN_FAILURE;
		},
		[](unsigned milliseconds) noexcept { Sleep(milliseconds); });
	SetLastError(error);
	return error == ERROR_SUCCESS;
}
#endif

#endif
