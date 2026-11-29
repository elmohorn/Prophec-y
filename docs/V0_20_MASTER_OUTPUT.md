# v0.20 — Master Output and stereo output metering

A new final attenuation stage follows the complete synth, distortion, standard FX, Character insert and route gain. It is independent of canonical Prophet Program Volume (NRPN 62), which is now labelled PROGRAM VOL in Module.

## Behavior and compatibility

- Master Output is an appended host parameter `wrapper_master_output_db`, -60.0 to 0.0 dB in 0.1 dB steps, saved per plugin instance/session outside SysEx. New instances start at -29 dB.
- Existing v1/v2 wrapper sessions load at **0 dB**, preserving historical gain. The v0.17–v0.20 historical encoder fixtures remain unchanged and are tested with unity migration. Live changes use a 20 ms gain ramp; prepare initializes directly at the saved gain.
- State codec v3 appends a signed 0.1 dB value after the unchanged v2 fields. Truncated/invalid gain fields are rejected without modifying the caller state. Existing host parameter IDs/order are retained; Master is appended.
- Importing a Prophet SysEx retains the current Master, as it is global instance configuration. Export SysEx contains no Master or meter fields.
- At 0 dB the stage is exactly unity. Master applies a linear gain to the final stereo signal, after synthesis and FX.

The factory-bank audit exercised 500 programs with one, three and six direct notes at 48 kHz and 2× oversampling. At the previous -18 dB setting, 38 programs reached 0 dBTP or higher. The highest estimated true peak was Alien Rainforest at +6.62 dBTP. The new default puts that case at -4.38 dBTP. A follow-up render at full MIDI velocity through the performance scheduler reached -2.53 dBTP at 2× and -2.54 dBTP at 4×. The measurement covers stock programs with their serial FX and leaves Character FX bypassed. Master attenuates the output of nonlinear effects after they have processed the signal.

## Meter contract

- L/R sample peaks retained between UI reads, plus 50 ms exponentially weighted RMS, measured **after** Master. Numbers show peak / RMS in dBFS; bars show RMS with a peak marker.
- Red CLIP flags latch independently at sample magnitude >= 1.0. RESET CLIP clears them.
- PRE warning latches if either channel reaches >= 1.0 **before Master**. The synth uses floating-point audio; this warning is a gain-staging diagnostic, not proof that internal hard clipping happened.
- Meter/clip data is transient and never saved. UI reads atomic telemetry; no UI access, allocation or locks are added to the audio path. UI refresh remains 30 Hz; stopped processing clears stale level displays after one second, while latched flags remain until reset.
- These are sample peaks, not oversampled true-peak or integrated loudness/LUFS measurements.

## Native editor

![Master Output and L/R meter in the compiled editor](images/v020-master-output.webp)

## Validation

The output-stage suite checks unity output, headroom at the new default using the measured factory peak, stereo clip flags, 20 ms ramp timing at 44.1/48/96/192 kHz, RMS amplitude and block partition invariance, saved Master values and legacy unity migration. Native smoke checks actual processor pre/post gain ratio, transient peak consumption, stored Master restoration, SysEx round trips, numeric entry rejection, existing controls, audio and editor bounds.

MIDI channel selection/monitor is the next block; it is not part of this output-stage delivery.
