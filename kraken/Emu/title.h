// Modified by Kraken contributors on 2026-12-20 for Kraken's name.
#pragma once

#include <string>

namespace kraken
{
	struct title_format_data
	{
		std::string format;
		std::string title;
		std::string title_id;
		std::string renderer;
		std::string vulkan_adapter;
		double fps = 0.0;
	};

	std::string get_formatted_title(const title_format_data& title_data);
}
