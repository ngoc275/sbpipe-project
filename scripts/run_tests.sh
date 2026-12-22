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
    [[ $(nproc) -ge 2 ]]
    make -C "$driver" clean
    make -C "$driver"
    for test in edge smoke blocking stress; do
        gcc -std=c11 -O2 -Wall -Wextra -Werror -pthread "tests/$test.c" -o "tests/bin/$test"
    done
} 2>&1 | tee "$log/build.log"
if grep -Ei 'warning:|skipping BTF' "$log/build.log"; then exit 1; fi
absent() {
    sudo udevadm settle
    [[ ! -e /sys/module/sbpipe && ! -e /sys/class/sbpipe &&
       ! -e /dev/sbpipe0 && ! -e /dev/sbpipe1 ]]
    awk '$2=="sbpipe"{found=1} END{exit found+0}' /proc/devices
}
unload() {
    sudo rmmod sbpipe
    loaded=0
    absent
}
load_driver() {
    local expected=$1
    shift
    sudo insmod "$driver/sbpipe.ko" "$@"
    loaded=1
    sudo udevadm settle
    [[ $(cat /sys/module/sbpipe/parameters/capacity) == "$expected" ]]
    local major
    major=$(awk '$2=="sbpipe"{print $1}' /proc/devices)
    [[ $major =~ ^[0-9]+$ ]]
    for i in 0 1; do
        [[ -c /dev/sbpipe$i && $(cat /sys/class/sbpipe/sbpipe$i/dev) == "$major:$i" ]]
    done
}
report() {
    echo "PASS $*" | tee -a "$log/lifecycle.log"
}
# Keep module ownership in this shell so EXIT also cleans up on failures.
absent
if [[ $mode == normal ]]; then
    load_driver 4096
    sudo timeout 20s tests/bin/edge 4096 2>&1 | tee -a "$log/lifecycle.log"
    report L03 default capacity
    sudo timeout 15s bash -ec '
        export LC_ALL=C
        exec 3<>/dev/sbpipe0
        if msg=$(rmmod sbpipe 2>&1); then exit 1; fi
        echo "$msg"
        [[ $msg == *"in use"* && -d /sys/module/sbpipe ]]
        exec 3>&-
    ' 2>&1 | tee -a "$log/lifecycle.log"
    report L01 refused removal while open
    unload
    report L02 removed after close
    for size in 64 127; do
        load_driver "$size" capacity="$size"
        sudo timeout 20s tests/bin/edge "$size" 2>&1 | tee -a "$log/lifecycle.log"
        unload
        if [[ $size == 64 ]]; then report L04 minimum; else report L05 non-power-of-two; fi
    done
    if sudo env LC_ALL=C insmod "$driver/sbpipe.ko" capacity=63 > "$log/reject.log" 2>&1; then
        loaded=1
        echo "FAIL L06 accepted capacity=63" >&2
        exit 1
    fi
    cat "$log/reject.log" | tee -a "$log/lifecycle.log"
    grep -Eiq 'invalid (argument|parameter)' "$log/reject.log"
    absent
    report L06 rejected capacity=63
fi
load_driver 128 capacity=128
if [[ $mode == normal ]]; then
    sudo timeout -k 5s 30s tests/bin/edge 2>&1 | tee "$log/edge.log"
fi
for test in smoke blocking stress; do
    limit=40
    if [[ $test == stress ]]; then limit=150; fi
    sudo timeout -k 5s "${limit}s" "tests/bin/$test" 2>&1 | tee "$log/$test.log"
done
unload
report L02 final cleanup
