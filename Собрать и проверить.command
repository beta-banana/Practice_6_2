#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
p6_qt="${QT_PREFIX:-$HOME/Qt/6.11.2/macos}"
p6_cmake="$(command -v cmake || true)"
if [[ -z "$p6_cmake" ]]; then p6_cmake="$HOME/Qt/Tools/CMake/CMake.app/Contents/bin/cmake"; fi
p6_ctest="${p6_cmake:h}/ctest"
mkdir -p verification
"$p6_cmake" -S . -B build -DCMAKE_PREFIX_PATH="$p6_qt"
"$p6_cmake" --build build --parallel 4
"$p6_ctest" --test-dir build --output-on-failure | tee verification/ctest.txt
cp -R build/verification/. verification/
rm -rf 'Практика 6.app'
cp -R build/GroundStation.app 'Практика 6.app'
"$p6_qt/bin/macdeployqt" 'Практика 6.app' -always-overwrite -codesign=-
print 'Готово: Практика 6.app'
