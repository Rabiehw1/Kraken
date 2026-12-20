// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#include "player_keys.h"
#include "key_vault.h"
#include "utils.h"

#include "Utilities/File.h"
#include "util/logs.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>

LOG_CHANNEL(keys_log, "KEYS");

namespace
{
	struct named_key
	{
		std::string_view name;
		u8* data;
		usz size;
	};

#define NAMED_KEY(n) named_key{#n, n, sizeof(n)}

	// Every key Kraken can use, by its name in key_vault.h.
	const std::array s_named_keys{
		NAMED_KEY(SC_ISO_SERIES_KEY_1),
		NAMED_KEY(SC_ISO_SERIES_KEY_2),
		NAMED_KEY(SC_KEY_FOR_MASTER_1),
		NAMED_KEY(SC_KEY_FOR_MASTER_2),
		NAMED_KEY(SC_ISO_SERIES_INTERNAL_KEY_1),
		NAMED_KEY(SC_ISO_SERIES_INTERNAL_KEY_2),
		NAMED_KEY(SC_ISO_SERIES_INTERNAL_KEY_3),
		NAMED_KEY(PKG_AES_KEY_IDU),
		NAMED_KEY(PKG_AES_KEY),
		NAMED_KEY(PKG_AES_KEY2),
		NAMED_KEY(PKG_AES_KEY_VITA_1),
		NAMED_KEY(PKG_AES_KEY_VITA_2),
		NAMED_KEY(PKG_AES_KEY_VITA_3),
		NAMED_KEY(NP_IDPS),
		NAMED_KEY(NP_KLIC_FREE),
		NAMED_KEY(NP_OMAC_KEY_2),
		NAMED_KEY(NP_OMAC_KEY_3),
		NAMED_KEY(NP_KLIC_KEY),
		NAMED_KEY(NP_RIF_KEY),
		NAMED_KEY(NP_PSP_KEY_1),
		NAMED_KEY(NP_PSP_KEY_2),
		NAMED_KEY(NP_PSX_KEY),
		NAMED_KEY(RAP_KEY),
		NAMED_KEY(RAP_PBOX),
		NAMED_KEY(RAP_E1),
		NAMED_KEY(RAP_E2),
		NAMED_KEY(SDAT_KEY),
		NAMED_KEY(EDAT_KEY_0),
		NAMED_KEY(EDAT_HASH_0),
		NAMED_KEY(EDAT_KEY_1),
		NAMED_KEY(EDAT_HASH_1),
		NAMED_KEY(EDAT_IV),
		NAMED_KEY(SCEPKG_RIV),
		NAMED_KEY(SCEPKG_ERK),
		NAMED_KEY(PUP_KEY),
	};

#undef NAMED_KEY

	struct state
	{
		std::once_flag once;
		std::string path;
		std::set<std::string, std::less<>> given;
		std::map<u32, std::vector<SELF_KEY>> self;
		std::mutex reported_mutex;
		std::set<std::string, std::less<>> reported;
	};

	state& get_state()
	{
		static state s;
		return s;
	}

	std::string lower(std::string_view s)
	{
		std::string out(s);
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return out;
	}

	std::string trim(std::string_view s)
	{
		const auto first = s.find_first_not_of(" \t\r\n");
		if (first == std::string_view::npos)
			return {};
		const auto last = s.find_last_not_of(" \t\r\n");
		return std::string(s.substr(first, last - first + 1));
	}

	bool is_hex(std::string_view s)
	{
		return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
	}

	// "0x1234" or "1234", in hex.
	bool parse_number(std::string_view s, u64& out)
	{
		if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
			s.remove_prefix(2);
		if (!is_hex(s) || s.size() > 16)
			return false;
		out = std::stoull(std::string(s), nullptr, 16);
		return true;
	}

	std::optional<u32> self_type(std::string_view name)
	{
		static const std::map<std::string, u32, std::less<>> types{
			{"lv0", KEY_LV0}, {"lv1", KEY_LV1}, {"lv2", KEY_LV2}, {"app", KEY_APP},
			{"iso", KEY_ISO}, {"ldr", KEY_LDR}, {"unk7", KEY_UNK7}, {"npdrm", KEY_NPDRM},
		};
		const auto it = types.find(lower(name));
		if (it == types.end())
			return std::nullopt;
		return it->second;
	}

	// One "self" line: type, first version, last version, revision, curve, erk, riv, pub, priv.
	bool parse_self(state& st, std::string_view value, usz line)
	{
		std::string text(value);
		std::replace(text.begin(), text.end(), ',', ' ');
		std::istringstream in(text);
		std::vector<std::string> f;
		for (std::string t; in >> t;)
			f.push_back(t);

		if (f.size() != 9)
		{
			keys_log.error("keys.txt line %d: a self line needs 9 values (type, first version, last version, revision, curve, erk, riv, pub, priv)", line);
			return false;
		}

		const auto type = self_type(f[0]);
		u64 ver_start = 0, ver_end = 0, rev = 0, curve = 0;
		if (!type || !parse_number(f[1], ver_start) || !parse_number(f[2], ver_end) || !parse_number(f[3], rev) || !parse_number(f[4], curve) || rev > 0xffff || curve > 0xffffffff)
		{
			keys_log.error("keys.txt line %d: the self line's type, versions, revision or curve can't be read", line);
			return false;
		}

		static constexpr usz sizes[] = {sizeof(SELF_KEY::erk), sizeof(SELF_KEY::riv), sizeof(SELF_KEY::pub), sizeof(SELF_KEY::priv)};
		for (usz i = 0; i < 4; i++)
		{
			if (!is_hex(f[5 + i]) || f[5 + i].size() != sizes[i] * 2)
			{
				keys_log.error("keys.txt line %d: self key %d must be %d bytes of hex", line, i + 1, sizes[i]);
				return false;
			}
		}

		st.self[*type].emplace_back(ver_start, ver_end, static_cast<u16>(rev), *type, f[5], f[6], f[7], f[8], static_cast<u32>(curve));
		return true;
	}

	void read_file(state& st)
	{
		const std::string candidates[] = {fs::get_config_dir() + "keys.txt", fs::get_executable_dir() + "/keys.txt"};

		st.path = candidates[0];
		fs::file file;
		for (const std::string& c : candidates)
		{
			if (file.open(c))
			{
				st.path = c;
				break;
			}
		}

		if (!file)
		{
			keys_log.notice("No keys.txt (looked in %s). Decrypted games need no keys.", candidates[0]);
			return;
		}

		std::istringstream in(file.to_string());
		usz line_no = 0;
		usz named = 0, self_sets = 0;

		for (std::string line; std::getline(in, line);)
		{
			line_no++;
			const std::string text = trim(line);
			if (text.empty() || text[0] == '#' || text[0] == ';')
				continue;

			const auto eq = text.find('=');
			if (eq == std::string::npos)
			{
				keys_log.error("keys.txt line %d: expected name = value", line_no);
				continue;
			}

			const std::string name = lower(trim(std::string_view(text).substr(0, eq)));
			std::string value = trim(std::string_view(text).substr(eq + 1));

			if (name == "self")
			{
				self_sets += parse_self(st, value, line_no);
				continue;
			}

			const auto key = std::find_if(s_named_keys.begin(), s_named_keys.end(), [&](const named_key& k) { return lower(k.name) == name; });
			if (key == s_named_keys.end())
			{
				keys_log.error("keys.txt line %d: unknown key name '%s'", line_no, name);
				continue;
			}

			value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) { return std::isspace(c); }), value.end());
			if (!is_hex(value) || value.size() != key->size * 2)
			{
				keys_log.error("keys.txt line %d: %s must be %d bytes of hex", line_no, name, key->size);
				continue;
			}

			hex_to_bytes(key->data, value, 0);
			st.given.emplace(name);
			named++;
		}

		keys_log.notice("Read %s: %d named keys, %d SELF key sets", st.path, named, self_sets);
	}
}

void player_keys::load()
{
	state& st = get_state();
	std::call_once(st.once, [&] { read_file(st); });
}

const std::vector<SELF_KEY>& player_keys::self_keys(u32 type)
{
	load();
	static const std::vector<SELF_KEY> none;
	const state& st = get_state();
	const auto it = st.self.find(type);
	return it == st.self.end() ? none : it->second;
}

bool player_keys::has(std::string_view name)
{
	load();
	return get_state().given.contains(lower(name));
}

const std::string& player_keys::path()
{
	load();
	return get_state().path;
}

bool player_keys::require(std::string_view name)
{
	if (has(name))
		return true;

	report_missing(name);
	return false;
}

void player_keys::report_missing(std::string_view what)
{
	state& st = get_state();
	std::lock_guard lock(st.reported_mutex);
	if (st.reported.emplace(what).second)
	{
		keys_log.error("Kraken has no Sony keys, and %s isn't in %s. Decrypted games run without keys; "
			"for encrypted ones, add keys from your own PlayStation 3.", what, path());
	}
}
