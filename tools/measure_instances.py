"""Linux: run the Release p6_perf_benchmark in a fresh process for each case."""
import itertools
import subprocess
import sys


def main(binary):
    cases = list(itertools.product((48000, 96000), (2, 4, 8), (1, 2, 4)))
    print("run,hz,frames,oversampling,instances,cpu_one_core_pct,rss_kib,"
          "budget_us,p50_us,p99_us,late_of_500,checksum_per_engine")
    checksums = {}
    for run, order in enumerate((cases, cases[::-1], cases[9:] + cases[:9]), 1):
        for case in order:
            row = subprocess.check_output([binary, "--multi", *map(str, case)], text=True).strip()
            fields = row.split(",")
            if len(fields) != 11 or tuple(int(fields[i]) for i in (0, 2, 3)) != case:
                raise ValueError(f"Unexpected benchmark output for {case}: {row}")
            if checksums.setdefault(case[:2], fields[-1]) != fields[-1]:
                raise ValueError(f"Output changed across instances or runs for {case}")
            print(f"{run},{row}", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
