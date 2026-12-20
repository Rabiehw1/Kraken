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

#ifdef _WIN32
#include <windows.h>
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
		const std::string temp = path + ".tmp";
		if (fs::write_file(temp, fs::rewrite, j))
		{
			fs::rename(temp, path, true);
		}
	}
}

int arcadia::early_commands(int argc, char** argv)
{
	for (int i = 1; i < argc; i++)
	{
		if (std::string_view(argv[i]) == "--version")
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

void arcadia::apply_paths(int& argc, char** argv)
{
	std::string data_dir, log_dir;
	int out = 1;

	for (int i = 1; i < argc; i++)
	{
		const std::string_view arg = argv[i];
		const bool is_config = arg == "-config_path" || arg == "--config_path";
		const bool is_logs = arg == "-logs_path" || arg == "--logs_path";

		if ((is_config || is_logs) && i + 1 < argc)
		{
			(is_config ? data_dir : log_dir) = argv[++i];
			continue;
		}

		argv[out++] = argv[i];
	}

	argc = out;
	argv[argc] = nullptr;

	s_config_given = !data_dir.empty();

	if (!data_dir.empty())
	{
		data_dir = normalise_dir(data_dir);
		fs::create_path(data_dir);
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
		fs::create_path(log_dir);
	}

	fs::set_folder_overrides(data_dir, log_dir);

	// The game is the last argument that is neither an option nor an option's value.
	for (int i = 1; i < argc; i++)
	{
		const std::string_view arg = argv[i];
		if (arg == "--")
			break;
		if (arg.starts_with("-"))
		{
			if (s_value_options.contains(arg))
				i++;
			continue;
		}
		s_game = arg;
	}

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
		// A normal exit that didn't pass through session_end (for example exit()).
		if (!s_finished.exchange(true))
		{
			std::lock_guard lock(s_mutex);
			if (s_active)
				write_record("exited", "", true);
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
	const std::string_view first = detail.substr(0, std::min(detail.find('\n'), usz{300}));
	write_record("failed", first, true);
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
