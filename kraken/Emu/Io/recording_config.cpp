// Modified by Kraken contributors on 2026-12-20 for Arcadia.
#include "stdafx.h"
#include "recording_config.h"

LOG_CHANNEL(cfg_log, "CFG");

cfg_recording g_cfg_recording;

// Resolve this after Arcadia has supplied its data directory.
std::string cfg_recording::config_path()
{
	return fs::get_config_dir(true) + "recording.yml";
}

bool cfg_recording::load()
{
	const auto path = config_path();
	cfg_log.notice("Loading recording config from '%s'", path);

	if (fs::file cfg_file{path, fs::read})
	{
		return from_string(cfg_file.to_string());
	}

	cfg_log.notice("Recording config missing. Using default settings. Path: %s", path);
	from_default();
	save();
	return false;
}

void cfg_recording::save() const
{
	const auto path = config_path();
	cfg_log.notice("Saving recording config to '%s'", path);

	if (!cfg::node::save(path))
	{
		cfg_log.error("Failed to save recording config to '%s' (error=%s)", path, fs::g_tls_error);
	}
}
