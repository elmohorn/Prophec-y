#!/usr/bin/env bash
set -euo pipefail
root=$1
dest=$2
mkdir -p "$root/repeat"
echo 'run,key,name,arp,drive,invalid,pre_peak,cpu50,cpu95,cpu99,late' >"$dest/serial.csv"
for n in 1 2 3; do
    for id in factory_206 factory_179 factory_171 factory_370 factory_398 omom_127 omom_108; do
        "$root/render" "$root/repeat" 0 "$id" 2 | sed "s/^/$n,/" >>"$dest/serial.csv"
        for g in 0 1; do cmp "$root/repeat/${id}_$g.raw" "$root/${id}_$g.raw"; done
    done
done
