#!/usr/bin/env bash
set -euo pipefail
# Args: include directory and static lib from the same revision, new output folder.
mkdir "$3"
g++ -O3 -std=c++20 -I"$1" -Iplugin tools/dsp18_bank.cpp "$2" -o "$3/render"
seq 0 7 | xargs -P8 -n1 sh -c '"$1/render" "$1" "$2" >"$1/$2.csv"' _ "$3"
