#!/usr/bin/env bash
set -eu
mkdir "$2"
g++ -O3 -std=c++20 -Iinclude -Iplugin tools/dsp24.cpp "$1" -o "$2/render"
printf '%s\n' factory_{0,25,27,88,93,112,154,215,235,252,271,280,289,296,323,440,465} omom_{14,31,79,110,115,117,267} |
    tr _ ' ' | xargs -P6 -n2 sh -c '"$1/render" "$1" "$3" "$4" "$2"' sh "$2" "${3:-2}"
