// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#pragma once

// Kraken carries none of Sony's keys. A player who owns a PlayStation 3 can
// put their own in keys.txt, in Kraken's data folder or next to the program:
//
//   # Comments start with '#' or ';'. Names are those in key_vault.h, in any case.
//   pkg_aes_key = 00112233445566778899AABBCCDDEEFF
//   self = app 0x0 0x0 0x0004 0x11 <erk 64 hex> <riv 32> <pub 80> <priv 42>
//
// A "self" line is one SELF key set: type (lv0, lv1, lv2, app, iso, ldr, unk7,
// npdrm), first and last firmware version, revision, curve, then the four keys.
// Decrypted games and the emulator's own system libraries need no keys.
// Key values are never written to the log.

#include "util/types.hpp"

#include <string>
#include <string_view>
#include <vector>

struct SELF_KEY;

namespace player_keys
{
	// Reads keys.txt once. Safe to call from any thread, any number of times.
	void load();

	// The SELF key sets of one type (KEY_LV0 ... KEY_NPDRM) that keys.txt gave.
	const std::vector<SELF_KEY>& self_keys(u32 type);

	// True if keys.txt gave the named key, for example "np_klic_key".
	bool has(std::string_view name);

	// The keys.txt Kraken read, or the one it looked for.
	const std::string& path();

	// Logs once that a key is needed and isn't in keys.txt.
	void report_missing(std::string_view what);

	// True if keys.txt gave the named key; otherwise logs once that it is missing.
	bool require(std::string_view name);
}
