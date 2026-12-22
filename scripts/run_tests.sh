#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -m) == aarch64 && $(hostname) == ldd-arm64 ]] || {
    echo "Run in ldd-arm64 guest" >&2
    exit 1
}
[[ ! -d /sys/module/sbpipe ]] || { echo "Already loaded: sbpipe"; exit 1; }
mode=${1:-normal}
case "$mode" in
    normal|fault) ;;
    *) echo "Usage: bash scripts/run_tests.sh [normal|fault]" >&2; exit 2 ;;
esac
mkdir -p tests/bin results
log=$(mktemp -d results/$mode-XXXXXXXX)
echo "Logs: $log"
echo "$mode" > "$log/mode"
driver=driver
if [[ $mode == fault ]]; then
    driver="$log/experiment"
    mkdir "$driver"
    cp driver/{Makefile,sbpipe.c} "$driver/"
    patch --batch --forward "$driver/sbpipe.c" < experiments/wait-locked.patch
fi
loaded=0
finish() {
    rc=$?
    trap - EXIT
    set +e
    if ((loaded)); then sudo rmmod sbpipe || rc=1; fi
    sudo dmesg > "$log/after.log" || rc=1
    cat /proc/sys/kernel/tainted > "$log/taint-after"
    if ! cmp -n "$(stat -c%s "$log/before.log")" "$log/before.log" "$log/after.log"; then
        echo "FAIL: kernel log changed or wrapped" >&2
        rc=1
    fi
    tail -c +$(( $(stat -c%s "$log/before.log") + 1 )) "$log/after.log" > "$log/new.log"
    if grep -Ei 'oops:|BUG:|WARNING:|kernel panic|KCSAN:|KASAN:|UBSAN:|soft lockup|possible circular locking' "$log/new.log"; then
        rc=1
    fi
    if (( $(cat "$log/taint-after") & ~$(cat "$log/taint-before") & (128|512|16384) )); then rc=1; fi
    if [[ $mode == fault && $rc == 0 ]]; then
        echo "ERROR: no test detected the injected fault" >&2
        rc=2
    fi
    echo "Suite exit=$rc | $log" | tee "$log/status.log"
    exit "$rc"
}
sudo dmesg > "$log/before.log"
cat /proc/sys/kernel/tainted > "$log/taint-before"
trap finish EXIT
{
    echo "Mode=$mode"
    uname -a
    nproc
    make -C "$driver" clean
    make -C "$driver"
    for test in smoke blocking stress; do
        gcc -std=c11 -O2 -Wall -Wextra -Werror -pthread "tests/$test.c" -o "tests/bin/$test"
    done
} 2>&1 | tee "$log/build.log"
if grep -Ei 'warning:|skipping BTF' "$log/build.log"; then exit 1; fi
sudo insmod "$driver/sbpipe.ko" capacity=128
loaded=1
sudo udevadm settle
[[ $(cat /sys/module/sbpipe/parameters/capacity) == 128 ]]
for test in smoke blocking stress; do
    limit=40
    if [[ $test == stress ]]; then limit=150; fi
    sudo timeout -k 5s "${limit}s" "tests/bin/$test" 2>&1 | tee "$log/$test.log"
done
