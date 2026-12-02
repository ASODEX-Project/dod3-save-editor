#!/bin/sh
# dod3-save-editor -- MIT License.
# Builds the two release archives into packages/:
#   dod3-save-editor-win64.zip  the .exe, README.md, LICENSE, THIRD_PARTY_LICENSES.txt
#   dod3-save-editor-src.zip    the source tree (no build output, no personal saves)
set -eu
cd "$(dirname "$0")/.."
make -s all
mkdir -p packages
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT

# third-party licences that travel with the binary (Inter is embedded in it)
{
    echo "dod3-save-editor.exe contains the following third-party components."
    echo
    echo "=== Dear ImGui 1.92.9b (MIT) ==================================================="
    cat third_party/imgui/LICENSE.txt
    echo
    echo "=== Inter 4.1 typeface (SIL Open Font License 1.1) ============================="
    cat third_party/fonts/inter/LICENSE.txt
    echo
    echo "=== stb_image (public domain / MIT) ============================================"
    echo "stb_image.h by Sean Barrett, public domain (or MIT, at your option)."
    echo "https://github.com/nothings/stb"
} > "$stage/THIRD_PARTY_LICENSES.txt"

w="$stage/dod3-save-editor-win64"
mkdir -p "$w"
cp bin/dod3-save-editor.exe README.md LICENSE "$stage/THIRD_PARTY_LICENSES.txt" "$w/"
rm -f packages/dod3-save-editor-win64.zip
(cd "$stage" && zip -qr9 -X "$OLDPWD/packages/dod3-save-editor-win64.zip" dod3-save-editor-win64)

s="$stage/dod3-save-editor"
mkdir -p "$s/tests"
cp -r LICENSE README.md CMakeLists.txt Makefile .gitignore src assets tools third_party "$s/"
cp tests/test_save_format.cpp tests/ui_smoke.cpp tests/smoke_assert.h tests/test_lang.cpp "$s/tests/"
cp -r design "$s/"
find "$s" -name __pycache__ -prune -exec rm -rf {} +
rm -f packages/dod3-save-editor-src.zip
(cd "$stage" && zip -qr9 -X "$OLDPWD/packages/dod3-save-editor-src.zip" dod3-save-editor)
ls -la packages
