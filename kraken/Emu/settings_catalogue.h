// Kraken contributors, 2026. GPL-2.0-only, like the rest of Kraken (LICENSE).
#pragma once

#include <string>

// Every setting of config.yml as Arcadia's settings catalogue: a JSON array of
// {section, key, kind, default, choices, title, page, group, hint}.
std::string kraken_settings_catalogue_json(usz* count = nullptr);
