#include "stdafx.h"
#include "kraken.h"

LOG_CHANNEL(sys_log, "SYS");

int main(int argc, char** argv)
{
	const int exit_code = run_kraken(argc, argv);
	sys_log.notice("Kraken terminated with exit code %d", exit_code);
	return exit_code;
}
