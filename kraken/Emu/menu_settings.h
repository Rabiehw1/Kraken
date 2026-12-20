// Modified by Kraken contributors on 2026-12-20 for Arcadia.
// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "util/yaml.hpp"

#include <string>
#include <string_view>
#include <vector>

// The in-game menu edits scalar values. Apply only those changes to the active
// profile. In particular, never dump a running game's entire config over the
// global one: it includes game-specific fixups and generated console data.
namespace menu_settings
{
	using path = std::vector<std::string>;

	inline bool patch(std::string& text, const path& keys, const YAML::Node& value)
	{
		const auto docs = YAML::LoadAll(text);
		if (docs.size() != 1 || !docs.front().IsMap())
			return false;

		YAML::Node parent = docs.front();
		for (std::size_t i = 0; i < keys.size(); ++i)
		{
			if (!parent.IsMap() || parent.Style() == YAML::EmitterStyle::Flow || !parent.size())
				return false;

			const auto& key = keys[i];
			// Never patch a duplicate key, alias or anchored subtree. Its byte
			// position could be shared with another setting.
			bool found = false;
			for (const auto& entry : parent)
			{
				if (!entry.first.IsScalar() || entry.first.Scalar() != key)
					continue;
				const auto mark = entry.second.Mark();
				if (found || mark.pos < entry.first.Mark().pos || mark.pos < 0 ||
					static_cast<std::size_t>(mark.pos) >= text.size() || text[mark.pos] == '&')
					return false;
				found = true;
			}
			const YAML::Node item = static_cast<const YAML::Node&>(parent)[key];
			const std::string literal = YAML::Dump(value);
			if (!item.IsDefined())
			{
				// Insert before the first sibling at its existing indentation.
				const auto mark = parent.begin()->first.Mark();
				if (mark.pos < 0 || mark.column < 0 || static_cast<std::size_t>(mark.pos) > text.size())
					return false;
				const char* nl = text.find("\r\n") == text.npos ? "\n" : "\r\n";
				const std::string indent(mark.column, ' ');
				std::string prefix;
				for (std::size_t j = i; j < keys.size(); ++j)
				{
					if (j != i)
						prefix += nl + indent + std::string(2 * (j - i), ' ');
					prefix += YAML::Dump(YAML::Node(keys[j])) + ":";
				}
				text.insert(mark.pos, prefix + " " + literal + nl + indent);
				return true;
			}
			if (i + 1 < keys.size())
			{
				parent.reset(item);
				continue;
			}

			// Keep comments and line endings. Decline complex values, aliases and
			// multiline scalars to avoid overwriting unrelated data.
			if (!item.IsScalar() || item.Mark().pos < 0)
				return false;
			const std::size_t start = item.Mark().pos;
			if (start >= text.size() || std::string_view("|>&*!").find(text[start]) != text.npos)
				return false;
			auto end = text.find_first_of("\r\n", start);
			if (end == text.npos)
				end = text.size();
			if (text[start] == '"' || text[start] == '\'')
			{
				// Keep # characters inside quotes, even when preceded by spaces.
				for (auto j = start + 1; j < end; ++j)
				{
					if (text[j] == '\\' && text[start] == '"')
						++j;
					else if (text[j] == text[start])
					{
						if (text[j] == '\'' && j + 1 < end && text[j + 1] == '\'')
							++j;
						else
							end = j + 1;
					}
				}
			}
			else if (const auto comment = text.find_first_of("#", start); comment < end && comment > start &&
				(text[comment - 1] == ' ' || text[comment - 1] == '\t'))
			{
				end = comment;
			}
			while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t'))
				--end;
			const YAML::Node scalar = YAML::Load(text.substr(start, end - start));
			if (!scalar.IsScalar() || scalar.Scalar() != item.Scalar())
				return false;
			text.replace(start, end - start, literal);
			return true;
		}
		return false;
	}

	inline bool apply_changes(std::string& text, const YAML::Node& before, const YAML::Node& after, path& keys)
	{
		for (const auto& pair : after)
		{
			const auto key = pair.first.Scalar();
			const auto previous = before[key];
			const auto& next = pair.second;
			keys.push_back(key);
			if (next.IsMap() && previous.IsMap())
			{
				if (!apply_changes(text, previous, next, keys))
					return false;
			}
			else if (next.IsScalar() && previous.IsScalar() && next.Scalar() != previous.Scalar())
			{
				if (!patch(text, keys, next))
					return false;
				YAML::Node check = YAML::Load(text);
				for (const auto& part : keys)
					check.reset(static_cast<const YAML::Node&>(check)[part]);
				if (!check.IsScalar() || check.Scalar() != next.Scalar())
					return false;
			}
			keys.pop_back();
		}
		return true;
	}

	inline bool update(std::string& profile, const std::string& before, const std::string& after)
	{
		try
		{
			path keys;
			// yaml-cpp reports byte offsets after the optional UTF-8 BOM.
			const std::size_t bom = profile.starts_with("\xEF\xBB\xBF") ? 3 : 0;
			auto result = profile.substr(bom);
			if (!apply_changes(result, YAML::Load(before), YAML::Load(after), keys))
				return false;
			profile.replace(bom, profile.npos, result);
			return true;
		}
		catch (const YAML::Exception&)
		{
			return false;
		}
	}
}
