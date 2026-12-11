#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/generate_controller_help.py --check
python3 tools/prepare_inventory_filter_art.py --check
python3 tests/controller_localization_test.py
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT
read -ra sdl_flags <<< "$(pkg-config --cflags sdl2)"
cxx=("${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-parameter
  -ffunction-sections -fdata-sections -Wl,--gc-sections -Isrc -I"$test_dir" "${sdl_flags[@]}")
check() {
  local name=$1
  shift
  "${cxx[@]}" "$@" -o "$test_dir/$name"
  "$test_dir/$name"
}
check controller-ui tests/controller_ui_test.cc src/controller_ui.cc src/draw.cc
check ui-gamepad tests/ui_gamepad_test.cc src/ui_gamepad.cc
check text-input tests/gamepad_text_input_test.cc src/gamepad_text_input.cc src/draw.cc tests/ui_settings_fixture.cc
check animation-speed tests/animation_speed_test.cc src/animation_speed.cc src/draw.cc
check skill-target tests/skill_target_test.cc src/skill_target.cc
check ground-loot tests/ground_loot_navigation_test.cc src/ground_loot_navigation.cc
check loot tests/loot_gamepad_test.cc src/loot_gamepad.cc
check skilldex tests/skilldex_gamepad_test.cc src/skilldex_gamepad.cc
check repeat tests/gamepad_repeat_test.cc
check filter-ui tests/inventory_filter_ui_test.cc src/inventory_filter_ui.cc src/draw.cc
check transfers tests/inventory_transfer_test.cc src/inventory_transfer.cc
python3 tests/dialog_label_test.py src/game_dialog.cc "$test_dir/dialog-label.cc"
check dialog-label "$test_dir/dialog-label.cc"
python3 tests/combat_target_test.py src/combat.cc "$test_dir/combat-opponent.inc"
check combat-target tests/combat_target_test.cc src/combat_target.cc src/draw.cc
python3 tests/animation_speed_native_test.py src/animation.cc "$test_dir/animation-native.cc"
check animation-native "$test_dir/animation-native.cc" src/animation_speed.cc
python3 tests/combat_end_test.py src/combat.cc "$test_dir/combat-end.cc"
check combat-end "$test_dir/combat-end.cc"
python3 tests/skill_tool_click_test.py src/game_mouse.cc "$test_dir/tool-click.cc"
check tool-click "$test_dir/tool-click.cc" src/skill_target.cc
python3 tests/interface_reload_test.py src/interface.cc "$test_dir/reload.cc"
check reload "$test_dir/reload.cc"
python3 tests/sneak_movement_test.py src/animation.cc "$test_dir/sneak.cc"
check sneak "$test_dir/sneak.cc"
