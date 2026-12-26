export QT_FORCE_STDERR_LOGGING=1
set -eu
cd build
c++ -std=c++23 -fPIC -I../src $(pkg-config --cflags Qt6Test Qt6Widgets Qt6Concurrent) flip-audit.cpp -o flip-audit $(sed 's/.*-o omasnap_tests //' CMakeFiles/omasnap_tests.dir/link.txt)
export QT_QPA_PLATFORM=offscreen
./flip-audit
