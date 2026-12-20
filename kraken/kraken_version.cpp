// Modified by Kraken contributors on 2026-12-20 for Arcadia and for Kraken's name.
#include "stdafx.h"
#include "kraken_version.h"
#include "kraken_release.h"
#include "git-version.h"
#include "Utilities/StrUtil.h"

namespace kraken
{
	std::string_view get_branch()
	{
		return KRAKEN_GIT_BRANCH;
	}

	std::string_view get_full_branch()
	{
		return KRAKEN_GIT_FULL_BRANCH;
	}

	std::pair<std::string, std::string> get_commit_and_hash()
	{
		auto commit_and_hash = fmt::split(KRAKEN_GIT_VERSION, {"-"});
		if (commit_and_hash.size() != 2)
			return std::make_pair("0", "00000000");

		return std::make_pair(std::move(commit_and_hash[0]), std::move(commit_and_hash[1]));
	}

	const utils::version& get_version()
	{
		static constexpr utils::version version{ 0, 0, 44, utils::version_type::alpha, 1, KRAKEN_GIT_VERSION };
		return version;
	}

	std::string get_version_and_branch()
	{
		// Kraken's release number (v0.1.N), shown in window titles.
		return KRAKEN_RELEASE_VERSION;
	}

	std::string get_verbose_version()
	{
		// Kraken's release, then the RPCS3 code base it came from.
		std::string version = fmt::format("%s (RPCS3 %s | %s)", KRAKEN_RELEASE_VERSION, kraken::get_version().to_string(), get_branch());
		if (is_local_build())
		{
			fmt::append(version, " | local_build");
		}
		return version;
	}

	bool is_release_build()
	{
		static constexpr bool is_release_build = std::string_view(KRAKEN_GIT_FULL_BRANCH) == "Rabiehw1/Kraken/main"sv;
		return is_release_build;
	}

	bool is_local_build()
	{
		static constexpr bool is_local_build = std::string_view(KRAKEN_GIT_FULL_BRANCH) == "local_build"sv;
		return is_local_build;
	}
}
