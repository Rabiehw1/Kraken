// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#include "stdafx.h"
#include "settings_catalogue.h"
#include "system_config.h"

#include <string_view>

// Arcadia's settings catalogue (docs/game-menu-and-settings.md in Arcadia), written from
// the config tree itself so it never drifts from the code. Every entry of config.yml that
// a player can set from a value appears: switches, numbers, lists and text. Sets, maps and
// device lists (libraries, patches, USB devices) are left to Kraken's own windows.

namespace
{
	std::string json_string(std::string_view s)
	{
		std::string out = "\"";
		for (const char c : s)
		{
			switch (c)
			{
			case '"': out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (static_cast<unsigned char>(c) < 0x20)
					out += fmt::format("\\u%04x", static_cast<unsigned char>(c));
				else
					out += c;
			}
		}
		return out + "\"";
	}

	bool is_number(std::string_view s)
	{
		if (s.empty())
			return false;
		usz i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
		bool digits = false, dot = false;
		for (; i < s.size(); i++)
		{
			if (s[i] >= '0' && s[i] <= '9')
				digits = true;
			else if (s[i] == '.' && !dot)
				dot = true;
			else
				return false;
		}
		return digits;
	}

	// "1.000000" -> "1", "0.500000" -> "0.5"
	std::string trim_float(std::string s)
	{
		if (s.find('.') != umax)
		{
			while (!s.empty() && s.back() == '0')
				s.pop_back();
			if (!s.empty() && s.back() == '.')
				s.pop_back();
		}
		return s;
	}

	struct walker
	{
		std::string out;
		usz count = 0;

		void entry(const cfg::_base& e, const std::vector<std::string_view>& path)
		{
			std::string kind, def, choices = "[]", hint;
			const std::string d = e.def_to_string();

			switch (e.get_type())
			{
			case cfg::type::_bool:
				kind = "bool";
				def = d == "true" ? "true" : "false";
				break;
			case cfg::type::_int:
			case cfg::type::uint:
			{
				const std::vector<std::string> range = e.to_list();
				const bool floating = d.find('.') != umax || (range.size() == 2 && range[0].find('.') != umax);
				kind = floating ? "number" : "integer";
				def = floating ? trim_float(d) : d;
				if (!is_number(def))
					return;
				if (range.size() == 2)
					hint = fmt::format("From %s to %s.", floating ? trim_float(range[0]) : range[0], floating ? trim_float(range[1]) : range[1]);
				break;
			}
			case cfg::type::_enum:
			{
				kind = "enum";
				def = json_string(d);
				choices = "[";
				bool first = true;
				for (const std::string& c : e.to_list())
				{
					choices += (first ? "" : ", ") + json_string(c);
					first = false;
				}
				choices += "]";
				break;
			}
			case cfg::type::string:
				kind = "string";
				def = json_string(d);
				break;
			default:
				return;
			}

			// Section: the nodes above the entry, joined with " / " (node names such as
			// "Input/Output" hold a plain slash). Page: the top node. Group: the rest.
			std::string section, group;
			for (usz i = 0; i < path.size(); i++)
			{
				if (i)
					section += " / ";
				section += path[i];
				if (i > 0)
				{
					if (i > 1)
						group += " / ";
					group += path[i];
				}
			}

			const std::string when = e.get_is_dynamic() ? "Changes apply straight away." : "Changes apply from the next game.";
			hint = hint.empty() ? when : hint + " " + when;

			out += count++ ? ",\n" : "[\n";
			out += fmt::format("{\"section\": %s, \"key\": %s, \"kind\": \"%s\", \"default\": %s, \"choices\": %s, "
				"\"title\": %s, \"page\": %s, \"group\": %s, \"hint\": %s}",
				json_string(section), json_string(e.get_name()), kind, def, choices,
				json_string(e.get_name()), json_string(path.empty() ? std::string_view{} : path[0]), json_string(group), json_string(hint));
		}

		void walk(const cfg::node& n, std::vector<std::string_view>& path)
		{
			for (const cfg::_base* child : n.get_nodes())
			{
				if (child->get_type() == cfg::type::node)
				{
					path.push_back(child->get_name());
					walk(static_cast<const cfg::node&>(*child), path);
					path.pop_back();
				}
				else
				{
					entry(*child, path);
				}
			}
		}
	};
}

std::string kraken_settings_catalogue_json(usz* count)
{
	// A fresh tree holds the defaults, whatever config.yml says.
	const auto defaults = std::make_unique<cfg_root>();
	walker w;
	std::vector<std::string_view> path;
	w.walk(*defaults, path);
	w.out += w.count ? "\n]\n" : "[]\n";
	if (count)
		*count = w.count;
	return std::move(w.out);
}
