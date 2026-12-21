// Modified by Kraken contributors on 2026-12-20 for Arcadia and for Kraken's name.
#include "stdafx.h"
#include "private_tv/session.h"
#include "kraken.h"
#include "arcadia_session.h"

LOG_CHANNEL(sys_log, "SYS");

int main(int argc, char** argv)
{
	// Kraken: --version, then Arcadia's folders and session record, before anything else runs.
	if (const int code = arcadia::early_commands(argc, argv); code >= 0)
		return code;

	if (!tv5::prepare()) return 2;
	arcadia::apply_paths(argc, argv);

	const int exit_code = run_kraken(argc, argv);
	sys_log.notice("Kraken terminated with exit code %d", exit_code);
	arcadia::session_end(exit_code);
	return exit_code;
}
