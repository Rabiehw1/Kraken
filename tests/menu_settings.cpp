// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// SPDX-License-Identifier: GPL-2.0-only
#include "Emu/menu_settings.h"

#include <iostream>

int main()
{
	const std::string before = "Audio:\n  Master Volume: 100\nVideo:\n  Renderer: Vulkan\n  Resolution Scale: 100\n  Overlay:\n    Enabled: false\n";
	const std::string after = "Audio:\n  Master Volume: 85\nVideo:\n  Renderer: Vulkan\n  Resolution Scale: 150\n  Overlay:\n    Enabled: true\n";
	std::string profile = "# user profile\r\nVideo: # graphics\r\n  Renderer: OpenGL  # untouched\r\n  Resolution Scale: 100 # percent\r\nOther:\r\n  Unknown: [a, b]\r\n";
	if (!menu_settings::update(profile, before, after))
		return 1;
	auto doc = YAML::Load(profile);
	if (doc["Audio"]["Master Volume"].as<int>() != 85 ||
		doc["Video"]["Resolution Scale"].as<int>() != 150 || !doc["Video"]["Overlay"]["Enabled"].as<bool>() ||
		profile.find("  Renderer: OpenGL  # untouched\r\n  Resolution Scale: 150 # percent\r\n") == profile.npos ||
		profile.find("Other:\r\n  Unknown: [a, b]\r\n") == profile.npos)
		return 2;

	const auto saved = profile;
	if (!menu_settings::update(profile, after, after) || profile != saved)
		return 3;
	std::string invalid = "Video:\n  Resolution Scale: [bad, value]\n";
	const auto original = invalid;
	if (menu_settings::update(invalid, before, after) || invalid != original)
		return 4;
	// Save explicitly, then restore the opening values before closing the menu.
	if (!menu_settings::update(profile, after, before) || YAML::Load(profile)["Audio"]["Master Volume"].as<int>() != 100)
		return 5;
	for (std::string ambiguous : {"Audio:\n  Master Volume: 100\n  Master Volume: 80\n",
		"Other: &a\n  Master Volume: 100\nAudio: *a\n", "Audio: &a\n  Master Volume: 100\nOther: *a\n"})
	{
		const auto copy = ambiguous;
		if (menu_settings::update(ambiguous, before, after) || ambiguous != copy)
			return 6;
	}
	std::string quoted = "\xEF\xBB\xBFVideo:\n  Name: \"A # B\" # display\n";
	if (!menu_settings::update(quoted, "Video:\n  Name: A\n", "Video:\n  Name: B\n") ||
		quoted != "\xEF\xBB\xBFVideo:\n  Name: B # display\n")
		return 7;
	std::cout << "Menu profile checks passed.\n";
}
