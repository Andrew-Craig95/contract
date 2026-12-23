#!/bin/bash
# Every suite, those that do not share anything at the same time. Logs in $OUT, default /tmp/contract-tests.
#   tools/run_tests.sh            all of it
#   tools/run_tests.sh new|old|net   one part
# The older suites measure v22's movement on v23's maps, so they get --feel=v22 and their map by name.
# Runs with an empty settings folder of its own: your settings are neither read nor changed.
cd "$(dirname "$0")/.." || exit 1
OUT=${OUT:-/tmp/contract-tests}; mkdir -p "$OUT"; rm -f "$OUT"/*.log "$OUT"/exits
GODOT=${GODOT:-godot}
JOBS=${JOBS:-4}
part=${1:-all}
run() { # name, arguments
	local name=$1; shift
	while [ "$(jobs -rp | wc -l)" -ge "$JOBS" ]; do wait -n; done
	( home=$(mktemp -d); start=$(date +%s)
	  XDG_DATA_HOME=$home timeout 240 "$GODOT" --headless --path . "$@" > "$OUT/$name.log" 2>&1; code=$?
	  scripts=$(grep -c "SCRIPT ERROR" "$OUT/$name.log")
	  printf "%-22s exit %-3s script errors %-2s %3ss  %s\n" "$name" "$code" "$scripts" "$(( $(date +%s) - start ))" "$(grep -aE "passed|PASS|FAIL|SMOKE" "$OUT/$name.log" | grep -v ERROR | tail -1)" >> "$OUT/exits"
	  rm -rf "$home" ) &
}
D="-- --map=District"
if [ $part = all ] || [ $part = new ]; then
	run rounds_full --fixed-fps 128 --script tests/test_district_rounds.gd $D --full
	run rounds --fixed-fps 128 --script tests/test_district_rounds.gd $D
	run movement_presets --fixed-fps 128 --script tests/test_movement_presets.gd -- --map=Exchange
	run bots --fixed-fps 128 --script tests/test_district_bots.gd $D
	run grenades --fixed-fps 128 --script tests/test_district_grenades.gd $D
	run district_rules --script tests/test_district_rules.gd
	run match --fixed-fps 128 --script tests/test_district_match.gd $D
	run sound --script tests/test_sound.gd $D
	run settings --script tests/test_settings_v24.gd
	wait       # this one times single frames, so it gets the machine to itself
	run map --fixed-fps 128 --script tests/test_district_map.gd $D
	wait
fi
if [ $part = all ] || [ $part = old ]; then
	run old_rounds --fixed-fps 128 --script tests/test_economic_rounds.gd -- --map=Foundry --feel=v22
	run old_movement --fixed-fps 128 --script tests/test_movement.gd -- --map=Exchange --feel=v22
	run old_operation --script tests/test_operation.gd -- --map=Foundry --feel=v22
	run old_hit_geometry --script tests/test_hit_geometry.gd -- --map=Exchange --feel=v22
	run old_exchange --script tests/test_exchange.gd -- --map=Exchange --feel=v22
	run old_integration --script tests/test_economic_integration.gd -- --map=Exchange --feel=v22
	run old_visual_art --script tests/test_visual_art.gd -- --map=Exchange --feel=v22
	run old_rules --script tests/test_economic_rules.gd
	run old_briefing --script tests/test_briefing.gd -- --briefing-test
	run old_legacy --quit-after 250 -- --legacy
	run old_lanes --quit-after 250 -- --map=Lanes
	run old_houses --quit-after 250 -- --map=Houses
fi
wait
if [ $part = all ] || [ $part = net ]; then   # two processes each, over the real transport
	run net_host --script tests/test_network_peer.gd -- --host=7106
	run util_host --script tests/test_network_utility.gd -- --host=7116
	sleep 4
	run net_join --script tests/test_network_peer.gd -- --join=127.0.0.1:7106
	run util_join --script tests/test_network_utility.gd -- --join=127.0.0.1:7116
	wait
fi
sort "$OUT/exits"
! grep -qv "exit 0 .*script errors 0 " "$OUT/exits"
