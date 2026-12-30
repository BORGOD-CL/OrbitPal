#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
(cd firmware
 clang++ -std=c++17 test_ble_off.cpp src/ble_transport.cpp -o "$tmp/ble_off"
 "$tmp/ble_off"
 clang++ -std=c++17 test_usb_priority.cpp -o "$tmp/usb_priority"
 "$tmp/usb_priority"
 clang++ -std=c++17 test_preferences.cpp src/settings_store.cpp -o "$tmp/prefs"
 "$tmp/prefs"
 clang++ -std=c++17 test_holiday.cpp -o "$tmp/cn"
 "$tmp/cn"
 clang++ -std=c++17 test_offline.cpp src/settings_store.cpp -o "$tmp/offline"
 "$tmp/offline"
 for opt in -DWATCH_CODEX -DWATCH_QODER; do
   clang++ -std=c++17 "$opt" test_profiles.cpp src/frame_parse.cpp -o "$tmp/profile"
   "$tmp/profile"
 done
 clang++ -std=c++17 -Isrc src/{frame_parse,theme_store,settings_store,power_policy,newyear_window,meta_store,wifi_boot_policy}.cpp test_native/*/*.cpp -o "$tmp/native"
 "$tmp/native"
 clang++ -std=c++17 -Isrc test_week.cpp src/{frame_parse,meta_store}.cpp -o "$tmp/week"
 "$tmp/week")
(cd bridge && python3 -m pytest -q tests)
