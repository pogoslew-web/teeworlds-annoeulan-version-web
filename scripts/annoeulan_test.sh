#!/bin/sh
# Runs the automatic test of the class mode in every game type.
# Usage: scripts/annoeulan_test.sh [build directory]
cd "$(dirname "$0")/.." || exit 1
ROOT=$PWD
BUILD=${1:-build-test}
cmake -G Ninja -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCLIENT=OFF -DAE_SELFTEST=ON -DCMAKE_CXX_FLAGS="$AE_FLAGS" -DCMAKE_C_FLAGS="$AE_FLAGS" > /dev/null 2>&1 || exit 1
ninja -C "$BUILD" teeworlds_srv > "$BUILD/build.log" 2>&1 || { tail -40 "$BUILD/build.log"; exit 1; }
cd "$BUILD" || exit 1
printf 'add_path %s\nadd_path $DATADIR\n' "$PWD/user" > storage.cfg
mkdir -p user
rm -f test_*.log
PORT=8400
run() # game type, map, sv_ae_classes, part of the test
{
	PORT=$((PORT+1))
	LOG=test_$1_$2_$3_$4.log
	(AE_SELFTEST=$4 timeout 200 ./teeworlds_srv "sv_gametype $1" "sv_map $2" "sv_ae_classes $3" "sv_port $PORT" "sv_register 0" "sv_warmup 0" "sv_timelimit 0" "sv_scorelimit 0" "sv_inactivekick 0" "sv_countdown -1" > "$LOG" 2>&1; echo "exit code $?" >> "$LOG") &
}
for PART in 1 2 3; do
	run dm dm7 1 $PART
	run tdm ctf5 1 $PART
	run ctf ctf5 1 $PART
done
for MODE in "dm dm7" "tdm ctf5" "ctf ctf5" "zone Lianapolis" "zone dm7"; do
	run $MODE 1 4
done
run zone ctf5 1 1
run dm dm7 0 1
run tdm ctf5 0 1
run ctf ctf5 0 1
run lms lms1 1 1
run lts lms1 1 1
wait
grep "SELFTEST FAIL\|SELFTEST RESULT\|runtime error\|AddressSanitizer" test_*.log
[ "$(grep -l 'exit code 0$' test_*.log | wc -l)" = 20 ] && echo "ALL OK" || { echo "FAILED"; exit 1; }
