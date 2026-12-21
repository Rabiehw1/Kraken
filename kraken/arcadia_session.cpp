// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#include "stdafx.h"
#include "arcadia_session.h"
#include "kraken_release.h"
#include "Emu/settings_catalogue.h"

#include "Utilities/File.h"
#include "Utilities/StrUtil.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <set>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <process.h>
#else
#include <unistd.h>
#endif

// Emu/RSX/Overlays/GameMenu/overlay_game_menu.cpp: the game menu's caption and footer
extern bool g_kraken_started_by_arcadia;

namespace
{
	std::string s_game;
	std::string s_started;
	bool s_config_given = false;
	bool s_active = false;
	std::mutex s_mutex;
	std::atomic<bool> s_finished = false;

	std::string utc_now()
	{
		const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
		std::tm tm{};
#ifdef _WIN32
		gmtime_s(&tm, &t);
#else
		gmtime_r(&t, &tm);
#endif
		char buf[32]{};
		std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
		return buf;
	}

	std::string json_string(std::string_view s)
	{
		std::string out = "\"";
		for (const char c : s)
		{
			switch (c)
			{
			case '"': out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (static_cast<unsigned char>(c) < 0x20)
					out += fmt::format("\\u%04x", static_cast<unsigned char>(c));
				else
					out += c;
			}
		}
		return out + "\"";
	}

	unsigned long long pid()
	{
#ifdef _WIN32
		return GetCurrentProcessId();
#else
		return static_cast<unsigned long long>(getpid());
#endif
	}

	// Options that take a value, so their value isn't mistaken for the game.
	const std::set<std::string_view> s_value_options{
		"--config", "--input-config", "--installfw", "--installpkg", "--decrypt", "--user-id",
		"--savestate", "--last-savestate", "--rsx-capture", "--game-screen", "--hidpi",
		"--dpi-rounding", "--style", "--stylesheet", "--high-res-timer", "--error",
	};

	std::string normalise_dir(std::string dir)
	{
		std::replace(dir.begin(), dir.end(), '\\', '/');
		if (!dir.empty() && dir.back() != '/')
			dir += '/';
		return dir;
	}

	void write_record(std::string_view state, std::string_view detail, bool ended)
	{
		const std::string dir = fs::get_log_dir();
		const std::string path = dir + "last-session.json";
		fs::create_path(dir);

		std::string j = "{\n";
		j += "  \"schema\": 1,\n";
		j += "  \"version\": " + json_string(KRAKEN_RELEASE_VERSION) + ",\n";
		j += "  \"commit\": " + json_string(KRAKEN_RELEASE_COMMIT) + ",\n";
		j += "  \"pid\": " + std::to_string(pid()) + ",\n";
		j += "  \"started\": " + json_string(s_started) + ",\n";
		j += "  \"ended\": " + (ended ? json_string(utc_now()) : std::string("null")) + ",\n";
		j += "  \"state\": " + json_string(state) + ",\n";
		j += "  \"detail\": " + json_string(detail) + ",\n";
		j += "  \"game\": " + json_string(s_game) + ",\n";
		j += "  \"log\": " + json_string(dir + "kraken.log") + "\n";
		j += "}\n";

		// Write a whole file, then swap it in, so Arcadia never reads half a record.
		fs::pending_file temp(path);
		if (!temp.file || temp.file.write(j.data(), j.size()) != j.size() || !temp.commit())
			std::fputs("Kraken could not update last-session.json.\n", stderr);
	}
}

int arcadia::early_commands(int argc, char** argv)
{
	for (int i = 1; i < argc; i++)
	{
		const std::string_view arg = argv[i];
		if (arg == "--" || arg == "--error")
			break;
		if (is_path_option(arg) || s_value_options.contains(arg))
		{
			++i;
			continue;
		}
		if (arg == "--version")
		{
			print_out(fmt::format("Kraken %s", KRAKEN_RELEASE_VERSION));
			return 0;
		}

		// Arcadia's settings catalogue: every setting of config.yml, as JSON. No folders,
		// files or windows are touched.
		if (std::string_view(argv[i]) == "--list-settings")
		{
			std::string json = kraken_settings_catalogue_json();
			if (json.ends_with('\n'))
				json.pop_back();
			print_out(json);
			return 0;
		}
	}

	return -1;
}

std::vector<std::string> arcadia::utf8_arguments(int argc, char** argv)
{
#ifdef _WIN32
	// main()'s argv is in the ANSI code page; the wide command line holds every character.
	int count = 0;
	if (LPWSTR* list = CommandLineToArgvW(GetCommandLineW(), &count))
	{
		std::vector<std::string> out;
		for (int i = 0; i < count; i++)
			out.push_back(wchar_to_utf8(list[i]));
		LocalFree(list);
		return out;
	}
#endif
	return {argv, argv + argc};
}

bool arcadia::is_path_option(std::string_view arg)
{
	return arg == "-config_path" || arg == "--config_path" || arg == "-logs_path" || arg == "--logs_path";
}

std::string arcadia::game_from_listing(const std::string& path)
{
	// Arcadia lists a disc folder by its PS3_DISC.SFB; the game is the folder it is in.
	const usz slash = path.find_last_of("/\\");
	std::string name = path.substr(slash == umax ? 0 : slash + 1);
	std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
	if (name != "PS3_DISC.SFB")
		return path;
	if (slash == umax)
		return ".";
	// Keep the separator on filesystem roots, including a disc mounted as D:\.
	return path.substr(0, slash == 0 || (slash == 2 && path[1] == ':') ? slash + 1 : slash);
}

void arcadia::apply_paths(int argc, char** argv)
{
	// The command line itself is left as it is: Kraken's own option parser skips these
	// options (kraken.cpp), and on Windows Qt then reads the real, Unicode command line.
	const std::vector<std::string> args = utf8_arguments(argc, argv);

	std::string data_dir, log_dir;
	s_game.clear();

	for (usz i = 1; i < args.size(); i++)
	{
		const std::string_view arg = args[i];
		if (arg == "--error")
			return;
		if (arg == "--")
		{
			if (s_game.empty() && i + 1 < args.size())
				s_game = game_from_listing(args[i + 1]);
			break;
		}
		if (arg == "--arcadia-startup-v1")
		{
			// The MP4 and the cover handle must never become the session's game.
			i += 2;
			continue;
		}
		if (is_path_option(arg))
		{
			if (i + 1 >= args.size() || args[i + 1].empty() || args[i + 1] == "--" ||
				is_path_option(args[i + 1]) || args[i + 1].starts_with("--"))
			{
				std::fprintf(stderr, "Kraken: %s needs a folder.\n", args[i].c_str());
				std::exit(EXIT_FAILURE);
			}
			(arg.find("config") != umax ? data_dir : log_dir) = args[++i];
			continue;
		}
		if (s_value_options.contains(arg))
		{
			++i;
			continue;
		}
		if (!arg.starts_with("-") && s_game.empty())
			s_game = game_from_listing(args[i]);
	}

	s_config_given = !data_dir.empty();

	if (!data_dir.empty())
	{
		data_dir = normalise_dir(data_dir);
		if (!fs::create_path(data_dir) && !fs::is_dir(data_dir))
		{
			std::fputs("Kraken: cannot create the data folder.\n", stderr);
			std::exit(EXIT_FAILURE);
		}
	}

	if (!log_dir.empty())
	{
		log_dir = normalise_dir(log_dir);
	}
	else if (!data_dir.empty())
	{
		log_dir = data_dir + "log/";
	}

	if (!log_dir.empty())
	{
		if (!fs::create_path(log_dir) && !fs::is_dir(log_dir))
		{
			std::fputs("Kraken: cannot create the log folder.\n", stderr);
			std::exit(EXIT_FAILURE);
		}
	}

	fs::set_folder_overrides(data_dir, log_dir);

	g_kraken_started_by_arcadia = started_by_arcadia();
}

bool arcadia::started_by_arcadia()
{
	return s_config_given && !s_game.empty();
}

const std::string& arcadia::game_path()
{
	return s_game;
}

void arcadia::session_begin(int argc, char** argv)
{
	for (int i = 1; i < argc; i++)
	{
		const std::string_view arg = argv[i];
		if (arg == "--")
			break;
		if (is_path_option(arg) || (arg != "--error" && s_value_options.contains(arg)))
		{
			++i;
			continue;
		}
		// The --error child only shows a dialog for the process that failed.
		if (arg == "--error" || arg == "--help" || arg == "-h" || arg == "--styles" || arg == "--codecs")
			return;
	}

	std::lock_guard lock(s_mutex);
	s_started = utc_now();
	s_active = true;
	write_record("running", "", false);

	std::atexit([]
	{
		// A parser error may call exit() directly. Only session_end knows a clean exit.
		if (!s_finished.exchange(true))
		{
			std::lock_guard lock(s_mutex);
			if (s_active)
				write_record("failed", "Kraken stopped before startup or shutdown completed.", true);
		}
	});
}

void arcadia::session_end(int exit_code)
{
	if (s_finished.exchange(true))
		return;

	std::lock_guard lock(s_mutex);
	if (!s_active)
		return;

	if (exit_code == 0)
		write_record("exited", "", true);
	else
		write_record("failed", fmt::format("exit code %d", exit_code), true);
}

void arcadia::session_failed(std::string_view detail)
{
	if (s_finished.exchange(true))
		return;

	std::lock_guard lock(s_mutex);
	if (!s_active)
		return;

	// The first line is the error; the rest is diagnostics already in the log.
	usz end = std::min(detail.find_first_of("\r\n"), std::min(detail.size(), usz{512}));
	// A truncated UTF-8 code point would make the entire JSON record unreadable.
	while (end > 0 && end < detail.size() && (static_cast<unsigned char>(detail[end]) & 0xc0) == 0x80)
		--end;
	write_record("failed", detail.substr(0, end), true);
}

void arcadia::print_out(std::string_view text)
{
	const std::string line = std::string(text) + "\n";
#ifdef _WIN32
	// Redirected output (a pipe or file) works as is. Otherwise borrow the parent's console.
	HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
	if (!handle || handle == INVALID_HANDLE_VALUE || GetFileType(handle) == FILE_TYPE_UNKNOWN)
	{
		if (AttachConsole(ATTACH_PARENT_PROCESS))
		{
			handle = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
		}
	}

	if (handle && handle != INVALID_HANDLE_VALUE)
	{
		DWORD written = 0;
		WriteFile(handle, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
		FlushFileBuffers(handle);
	}
#else
	std::fwrite(line.data(), 1, line.size(), stdout);
	std::fflush(stdout);
#endif
}
