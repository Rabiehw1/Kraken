// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "Utilities/File.h"

// The profile can live outside the application. User downloads and mappings
// take priority. The bundled databases are read-only fallbacks, never targets
// for downloads or settings writes.
namespace kraken::resources
{
	inline std::string controller_database()
	{
		const std::string profile = fs::get_config_dir(true) + "input_configs/gamecontrollerdb.txt";
		return fs::is_file(profile) ? profile : fs::get_executable_dir() + "config/input_configs/gamecontrollerdb.txt";
	}

	inline std::string gui_database(const std::string& name)
	{
		const std::string relative = "GuiConfigs/" + name;
		const std::string profile = fs::get_config_dir() + relative;
		return fs::is_file(profile) ? profile : fs::get_executable_dir() + relative;
	}
}
