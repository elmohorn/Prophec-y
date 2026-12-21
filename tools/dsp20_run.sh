#!/usr/bin/env bash
set -euo pipefail
mkdir "$2"
g++ -O3 -std=c++20 -Iinclude -Iplugin tools/dsp20.cpp "$1" -o "$2/render"
seq 0 7 | xargs -P8 -n1 sh -c '"$1/render" "$1" "$2" >"$1/$2.csv"' _ "$2"
mkdir "$2/dry"
seq 0 7 | xargs -P8 -n1 sh -c '"$1/render" "$1/dry" "$2" dry >"$1/dry/$2.csv"' _ "$2"
