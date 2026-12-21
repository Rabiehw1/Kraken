#include "stdafx.h"
#include <cstdlib>
#include "GSFrameBase.h"
#include "Emu/system_config.h"

atomic_t<bool> g_game_window_focused = false;

bool is_input_allowed()
{
	return std::getenv("ARCADIA_PRIVATE_TV") || g_game_window_focused || g_cfg.io.background_input_enabled;
}
