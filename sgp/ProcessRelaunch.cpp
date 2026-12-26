#include "ProcessRelaunch.h"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <SDL3/SDL.h>
#else
#include <climits>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace
{
struct Start
{
	std::string program;
	std::vector<std::string> arguments;
};

Start& Remembered() noexcept
{
	static Start start;
	return start;
}

std::string OwnPath()
{
#ifdef _WIN32
	std::vector<wchar_t> path(32768);
	const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
	if (!length || length >= path.size()) return {};
	const int bytes = WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(length), nullptr, 0, nullptr, nullptr);
	std::string name(static_cast<std::size_t>(bytes > 0 ? bytes : 0), '\0');
	if (bytes > 0) (void)WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(length), &name[0], bytes, nullptr, nullptr);
	return name;
#else
	std::vector<char> path(PATH_MAX + 1u);
#ifdef __APPLE__
	std::uint32_t size = static_cast<std::uint32_t>(path.size());
	if (_NSGetExecutablePath(path.data(), &size) != 0)
	{
		path.resize(size + 1u);
		if (_NSGetExecutablePath(path.data(), &size) != 0) return {};
	}
#else
	const ssize_t length = ::readlink("/proc/self/exe", path.data(), path.size() - 1);
	if (length <= 0) return {};
	path[static_cast<std::size_t>(length)] = '\0';
#endif
	char* const real = ::realpath(path.data(), nullptr);
	if (!real) return {};
	const std::string name(real);
	std::free(real);
	return name;
#endif
}
}

namespace ProcessRelaunch
{
void Remember(int argc, char* const* argv) noexcept
{
	try
	{
		Start start;
		start.program = OwnPath();
		for (int i = 1; i < argc; ++i)
			if (argv && argv[i]) start.arguments.emplace_back(argv[i]);
		Remembered() = std::move(start);
	}
	catch (...) {}
}

bool Possible() noexcept { return !Remembered().program.empty(); }
const std::string& Program() noexcept { return Remembered().program; }
const std::vector<std::string>& Arguments() noexcept { return Remembered().arguments; }

bool Run(const std::vector<std::string>& arguments) noexcept
{
	if (!Possible()) return false;
	try
	{
		std::fflush(stdout);
		std::fflush(stderr);
#ifdef _WIN32
		std::vector<const char*> words{Program().c_str()};
		for (const std::string& argument : arguments) words.push_back(argument.c_str());
		words.push_back(nullptr);
		// With this program's own output, which may be a file; without one there is none.
		for (const SDL_ProcessIO output : {SDL_PROCESS_STDIO_INHERITED, SDL_PROCESS_STDIO_NULL})
		{
			const SDL_PropertiesID wanted = SDL_CreateProperties();
			SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, words.data());
			SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, output);
			SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, output);
			SDL_Process* const process = SDL_CreateProcessWithProperties(wanted);
			SDL_DestroyProperties(wanted);
			if (!process) continue;
			SDL_DestroyProcess(process);
			return true;
		}
		return false;
#else
		std::vector<std::string> words{Program()};
		words.insert(words.end(), arguments.begin(), arguments.end());
		std::vector<char*> pointers;
		for (std::string& word : words) pointers.push_back(&word[0]);
		pointers.push_back(nullptr);
		// Nothing this process still has open may go along: a lock or a port would keep
		// the next one out.
		for (int file = 3; file < 1024; ++file)
		{
			const int flags = ::fcntl(file, F_GETFD);
			if (flags != -1) (void)::fcntl(file, F_SETFD, flags | FD_CLOEXEC);
		}
		::execv(Program().c_str(), pointers.data());
		std::perror("the program could not be started again");
		return false;
#endif
	}
	catch (...)
	{
		return false;
	}
}
}
