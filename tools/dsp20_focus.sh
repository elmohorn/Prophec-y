#!/usr/bin/env bash
set -euo pipefail
root=$1
for id in omom_267 factory_252 omom_84 factory_465 factory_93 factory_154; do
    for mode in no_filter no_fx no_arp x4; do
        echo "$mode $id"
    done
done >"$root/jobs"
for id in factory_88 factory_215 factory_348 factory_354 omom_98; do
    echo "center $id"
    echo "no_fx $id"
done >>"$root/jobs"
for id in omom_31 factory_25 factory_47 omom_9 omom_214; do echo "held $id"; done >>"$root/jobs"
xargs -P6 -n2 sh -c 'factor=2; if [ "$2" = x4 ]; then factor=4; fi
    "$1/render" "$1/$2" 0 "$3" "$factor" "$2" >/dev/null' _ "$root" <"$root/jobs"
