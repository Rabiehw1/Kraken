#!/bin/sh -e
# Data files the Windows package carries next to kraken.exe (Kraken release workflow).
# They come from RPCS3's servers and the SDL controller database at build time; a failed
# download leaves that file out rather than stopping the release. The player's copy of
# Kraken downloads nothing by itself (services are off by default).

mkdir -p ./bin/config/input_configs ./bin/GuiConfigs ./bin/qt6/translations

fetch()
{
    # fetch URL FILE [convert-to-utf8]
    if curl -fsSL --retry 3 --retry-delay 30 "$1" -o "$2.tmp"; then
        if [ -n "$3" ]; then iconv -t UTF-8 < "$2.tmp" > "$2"; rm -f "$2.tmp"; else mv "$2.tmp" "$2"; fi
        echo "fetched $2"
    else
        rm -f "$2.tmp"
        echo "::warning::could not download $1; the package goes without $2"
    fi
}

fetch 'https://raw.githubusercontent.com/gabomdq/SDL_GameControllerDB/master/gamecontrollerdb.txt' ./bin/config/input_configs/gamecontrollerdb.txt
fetch 'https://rpcs3.net/compatibility?api=v1&export' ./bin/GuiConfigs/compat_database.dat utf8
fetch 'https://api.rpcs3.net/config/?api=v1' ./bin/GuiConfigs/config_database.dat utf8

# RPCS3's translations (rpcs3_<lang>.qm, which Kraken reads)
ZIP_URL=$(curl -fsSL --retry 3 --retry-delay 30 "https://api.github.com/repos/RPCS3/rpcs3_translations/releases/latest" \
  | grep "browser_download_url" | grep "RPCS3-languages.zip" | cut -d '"' -f 4 || true)
if [ -n "$ZIP_URL" ] && curl -fsSL --retry 3 --retry-delay 30 -o translations.zip "$ZIP_URL"; then
    unzip -o translations.zip -d ./bin/qt6/translations > /dev/null && echo "fetched translations"
    rm -f translations.zip
else
    echo "::warning::could not download RPCS3's translations; the package goes without them"
fi
