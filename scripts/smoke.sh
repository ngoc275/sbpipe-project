#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -m) == aarch64 && $(hostname) == ldd-arm64 ]] || {
    echo "Run inside the ldd-arm64 guest" >&2
    exit 1
}
mkdir -p tests/bin results
log=$(mktemp -d results/smoke-XXXXXXXX)
echo "Logs: $log"
make -C driver clean
make -C driver 2>&1 | tee "$log/build.log"
gcc -std=c11 -Wall -Wextra -Werror tests/smoke.c -o tests/bin/smoke
sudo dmesg > "$log/before.log"
sudo insmod driver/sbpipe.ko capacity=128
cleanup() {
    sudo rmmod sbpipe
    sudo dmesg > "$log/after.log"
}
trap cleanup EXIT
sudo udevadm settle
ls -l /dev/sbpipe{0,1}
sudo timeout 15s tests/bin/smoke 2>&1 | tee "$log/test.log"
