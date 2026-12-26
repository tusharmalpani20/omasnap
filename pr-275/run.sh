#!/usr/bin/env bash
# Run from either checkout root with GCC, glibc and Unix Makefiles.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
cmake -G "Unix Makefiles" -S . -B build -DCMAKE_BUILD_TYPE=Release >&2
cmake --build build --target omasnap_core omasnap_core_resources_1 -j3 >&2
(
  cd build
  for source in probe barriers; do
    g++ -std=c++23 -O3 -DNDEBUG -fPIC -fno-access-control -I../src \
      $(pkg-config --cflags Qt6Widgets Qt6Concurrent) "$here/$source.cpp" \
      CMakeFiles/omasnap_core_resources_1.dir/build/.qt/rcc/qrc_capture-fonts_init.cpp.o \
      libomasnap_core.a $(sed 's/.* libomasnap_core.a //' CMakeFiles/omasnap_tests.dir/link.txt) \
      -o "$here/$source"
  done
)
"$here/barriers" >&2
echo "run,mode,edits,base_replay_ops,log_bytes,glibc_bytes,cpu_median_us,cpu_p95_us"
for sample in 1 2 3; do
  for n in 100 200 500 1000 2000; do
    for mode in move mask outside through layers; do
      echo -n "$sample,"
      "$here/probe" "$mode" "$n"
    done
  done
done
