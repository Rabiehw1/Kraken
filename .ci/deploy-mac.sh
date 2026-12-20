#!/bin/sh -ex
# Modified by Kraken contributors on 2026-12-20 for Kraken's name.

# shellcheck disable=SC2086
cd build || exit 1

cd bin
mkdir -p "kraken.app/Contents/Resources/vulkan/icd.d" || true

# Install the MoltenVK ICD
wget https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos-privateapi.tar
tar -xvf MoltenVK-macos-privateapi.tar
cp "MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib" "kraken.app/Contents/Frameworks/libMoltenVK.dylib"
cp "MoltenVK/MoltenVK/dynamic/dylib/macOS/MoltenVK_icd.json" "kraken.app/Contents/Resources/vulkan/icd.d/MoltenVK_icd.json"
sed -i '' "s/.\//..\/..\/..\/Frameworks\//g" "kraken.app/Contents/Resources/vulkan/icd.d/MoltenVK_icd.json"
# And now let's install the KosmicKrisp ICD on aarch64
if [ "$(arch)" = "arm64" ]; then
  cp "$WORKDIR/kosmickrisp/build/src/kosmickrisp/vulkan/libvulkan_kosmickrisp.dylib" "kraken.app/Contents/Frameworks/libvulkan_kosmickrisp.dylib"
  cp "$WORKDIR/kosmickrisp/build/src/kosmickrisp/vulkan/kosmickrisp_mesa_icd.aarch64.json" "kraken.app/Contents/Resources/vulkan/icd.d/kosmickrisp_mesa_icd.aarch64.json"
  cp "$(realpath /opt/homebrew/lib/libSPIRV-Tools.dylib)" "kraken.app/Contents/Frameworks/libSPIRV-Tools.dylib"
  install_name_tool -change "/opt/homebrew/opt/spirv-tools/lib/libSPIRV-Tools.dylib" "@rpath/libSPIRV-Tools.dylib" "kraken.app/Contents/Frameworks/libvulkan_kosmickrisp.dylib"
  sed -i '' "s/\/opt\/homebrew\/lib\//..\/..\/..\/Frameworks\//g" "kraken.app/Contents/Resources/vulkan/icd.d/kosmickrisp_mesa_icd.aarch64.json"
fi

rm -rf "kraken.app/Contents/Frameworks/QtPdf.framework" \
"kraken.app/Contents/Frameworks/QtQml.framework" \
"kraken.app/Contents/Frameworks/QtQmlModels.framework" \
"kraken.app/Contents/Frameworks/QtQuick.framework" \
"kraken.app/Contents/Frameworks/QtVirtualKeyboard.framework" \
"kraken.app/Contents/Plugins/platforminputcontexts" \
"kraken.app/Contents/Plugins/virtualkeyboard" \
"kraken.app/Contents/Resources/git" || true

../../.ci/optimize-mac.sh kraken.app

# Download translations
mkdir -p "kraken.app/Contents/Resources/translations"
ZIP_URL="https://github.com/RPCS3/rpcs3_translations/releases/latest/download/RPCS3-languages.zip"
echo "Downloading translations from: $ZIP_URL"
if curl -fsSL --retry 3 --retry-delay 60 "$ZIP_URL" -o "translations.zip"; then
  echo "Successfully downloaded translations."
  if unzip -o translations.zip -d "kraken.app/Contents/Resources/translations" >/dev/null 2>&1; then
    rm -f translations.zip
  else
    echo "Failed to extract translations.zip. Continuing without translations."
    rm -f translations.zip
  fi
else
  echo "Warning: Failed to download translations. Skipping..."
fi

# Copy Qt translations manually
QT_TRANS="$WORKDIR/qt-downloader/$QT_VER/clang_64/translations"
cp $QT_TRANS/qt_*.qm kraken.app/Contents/Resources/translations
cp $QT_TRANS/qtbase_*.qm kraken.app/Contents/Resources/translations
cp $QT_TRANS/qtmultimedia_*.qm kraken.app/Contents/Resources/translations
rm -f kraken.app/Contents/Resources/translations/qt_help_*.qm || true

# Need to do this rename hack due to case insensitive filesystem
mv kraken.app KRAKEN_.app
mv KRAKEN_.app Kraken.app

# NOTE: "--deep" is deprecated
codesign --deep -fs - Kraken.app

echo "[InternetShortcut]" > Quickstart.url
echo "URL=https://rpcs3.net/quickstart" >> Quickstart.url
echo "IconIndex=0" >> Quickstart.url

if [ "$(arch)" = "arm64" ]; then
  ARCHIVE_FILEPATH="$BUILD_ARTIFACTSTAGINGDIRECTORY/kraken-v${LVER}_macos_aarch64.7z"
else
  ARCHIVE_FILEPATH="$BUILD_ARTIFACTSTAGINGDIRECTORY/kraken-v${LVER}_macos.7z"
fi
7z a -mx9 "$ARCHIVE_FILEPATH" Kraken.app Quickstart.url
FILESIZE=$(stat -f %z "$ARCHIVE_FILEPATH")
SHA256SUM=$(shasum -a 256 "$ARCHIVE_FILEPATH" | awk '{ print $1 }')

cd ..
echo "${SHA256SUM};${FILESIZE}B" > "$RELEASE_MESSAGE"
cd bin
