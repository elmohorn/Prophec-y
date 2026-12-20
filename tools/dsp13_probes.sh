#!/usr/bin/env bash
set -euo pipefail
lib=$1
root=$2
# Preserve full-scale signals before the example renderer clips them to PCM16.
sed '/^    if (!writeWav(argv\[3\]/,$d' tools/render_events.cpp >"$root/events.cpp"
cat >>"$root/events.cpp" <<'CPP'
    std::ofstream f(argv[3],std::ios::binary);
    f.write(reinterpret_cast<const char*>(audio.data()),audio.size()*sizeof(float));
    f.close();
    std::cout<<p6::mapPatchToDSP(stream.entries[messageIndex].patch,calibration).voice.highPass.cutoffControl<<'\n';
    return !f;
}
CPP
for curve in "${@:3}"; do
    dir=$root/$curve
    extra=()
    if [[ $curve != stock ]]; then extra+=("$dir/voice.cpp"); fi
    for program in events sweep; do
        source=$root/events.cpp
        if [[ $program == sweep ]]; then source=tools/dsp13_sweep.cpp; fi
        g++ -O3 -std=c++20 -Iinclude "$source" "${extra[@]}" "$lib" -o "$dir/$program"
    done
    "$dir/sweep" >"$dir/sweep.csv"
    [[ -d reference_private/online ]] || continue
    for number in 000 024 067 099 266; do
        "$dir/events" reference_private/online/"$number".syx calibration/recovered_events/RA"${number}"_events.csv "$dir/RA$number.raw" >"$dir/RA$number.hp"
    done
done
