// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#pragma once

// Kraken in Arcadia (https://github.com/Rabiehw1/Arcadia): the command line,
// folders and session record every emulator in the family shares.
//
//   -config_path <dir>   where Kraken keeps its settings, firmware, saves and caches
//   -logs_path <dir>     where it writes kraken.log (the previous run's is kraken.prev.log)
//                        and last-session.json
//
// Arcadia starts a game as: kraken -config_path {data} -logs_path {logs} --no-gui {game}

#include <string>
#include <string_view>

namespace arcadia
{
	// Handles --version (prints "Kraken <version>") and --list-settings (prints Arcadia's
	// settings catalogue). Returns an exit code, or -1 to go on.
	// Call first thing in main().
	int early_commands(int argc, char** argv);

	// Reads and removes -config_path and -logs_path, and points Kraken's folders at them.
	// Call before anything asks for a folder.
	void apply_paths(int& argc, char** argv);

	// True when Arcadia's arguments were given and a game was named.
	bool started_by_arcadia();

	// The game named on the command line, if any.
	const std::string& game_path();

	// last-session.json: "running" now, then "exited" or "failed". A record still saying
	// "running" after the process is gone means it crashed.
	void session_begin(int argc, char** argv);
	void session_end(int exit_code);
	void session_failed(std::string_view detail);

	// Prints a line on the console or redirected output, even from a windowed program.
	void print_out(std::string_view text);
}
