#!/bin/bash
# The zip people get. Build first.
set -e
cd "$(dirname "$0")"
V=${1:-1.0}
rm -rf dist/zip
mkdir -p dist/zip/plugins dist/zip/mods/stream/mandom dist/zip/mods/textures/mandom dist/zip/licenses
cp build/Release/Mandom.asi dist/zip/plugins/
cp assets/watch/*.zdd dist/zip/mods/stream/mandom/
cp assets/watch/*.dgtex dist/zip/mods/textures/mandom/
cp README.md CHANGELOG.md LICENSE dist/zip/
cp licenses/*.txt dist/zip/licenses/
cp SDK/LICENSE-vicehook dist/zip/licenses/ViceHook-MIT.txt
cp SDK/LICENSE-nativedb dist/zip/licenses/NativeDB-CC-BY.txt
cd dist/zip
rm -f ../Mandom-$V.zip
python -c "import shutil; shutil.make_archive('../Mandom-$V', 'zip', '.')"
cd ..
rm -rf zip
ls -la Mandom-$V.zip
