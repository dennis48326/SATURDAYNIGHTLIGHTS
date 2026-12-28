#!/bin/bash
cd "$(dirname "$0")/../ncaa06"; [ -d build ] || cmake -B build -G "Visual Studio 18 2026" -A x64 > ../analysis/cmake.log 2>&1 || { tail -20 ../analysis/cmake.log; exit 1; }
grep -q NCAA_TEST_DIR build/CMakeCache.txt || cmake -B build -DNCAA_TEST_DIR=1 >> ../analysis/cmake.log 2>&1
cmake --build build --config RelWithDebInfo --parallel --target ncaa06 > ../analysis/build.log 2>&1; r=$?; grep -E " error |error C|LNK[0-9]+|ncaa06.exe$" ../analysis/build.log | sort -u | head -30
[ $r = 0 ] || exit $r
cp build/test/{ncaa06.exe,ncaa06.pdb,SDL3.dll} build/RelWithDebInfo/ 2>/dev/null && echo installed || echo 'NOT installed: the game is running (build/test has the new one)'
