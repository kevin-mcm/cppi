# Author: kevin-mcm
# Date:   2026-12-31
"""Compares the speed of two versions of cppi on the same machine.

    python3 bench/compare.py BEFORE AFTER

BEFORE and AFTER are the cppi_bench program of each version. They run in turns
and the fastest time of each benchmark is what counts, because anything else
that the machine does can only make it slower. Prints a Markdown table with the
times, and fails if a benchmark is more than LIMIT % slower than before.
"""

import json
import subprocess
import sys

ROUNDS = 5
LIMIT = 50
NANOSECONDS = {"ns": 1, "us": 1e3, "ms": 1e6, "s": 1e9}


def measure(program):
    """The CPU time of each benchmark of a program, in nanoseconds."""
    command = [program, "--benchmark_format=json", "--benchmark_min_time=0.1s"]
    output = subprocess.run(command, check=True, stdout=subprocess.PIPE).stdout
    times = {}
    for benchmark in json.loads(output)["benchmarks"]:
        # Its time is 0, which would pass for a very fast one.
        if benchmark.get("error_occurred"):
            sys.exit(f"{program}: {benchmark['name']}: {benchmark['error_message']}")
        times[benchmark["name"]] = benchmark["cpu_time"] * NANOSECONDS[benchmark["time_unit"]]
    return times


def fastest(programs):
    """The fastest time of each benchmark of each program, which take turns."""
    best = [{} for _ in programs]
    for _ in range(ROUNDS):
        for times, program in zip(best, programs):
            for name, time in measure(program).items():
                times[name] = min(time, times.get(name, time))
    return best


def text(time):
    if time is None:
        return "–"
    for unit, size in (("ns", 1), ("µs", 1e3)):
        if time < 999.5 * size:
            return f"{time / size:.3g} {unit}"
    return f"{time / 1e6:.3g} ms"


def main(before, after):
    before, after = fastest([before, after])
    common = [name for name in after if name in before]
    if not common:
        sys.exit("The two versions have no benchmark in common.")
    slower = [name for name in common if after[name] > before[name] * (1 + LIMIT / 100)]

    if slower:
        print(f"Benchmarks that are more than {LIMIT}% slower: {', '.join(f'`{name}`' for name in slower)}.")
    else:
        print(f"No benchmark is more than {LIMIT}% slower than before the change.")
    print("\n| Benchmark | Before | After | Change |\n|---|---:|---:|---:|")
    for name in [*after, *(name for name in before if name not in after)]:
        change = "–"
        if name in common:
            change = f"{round((after[name] / before[name] - 1) * 100):+d}%"
        if name in slower:
            change = f"**{change}**"
        print(f"| `{name}` | {text(before.get(name))} | {text(after.get(name))} | {change} |")
    print(f"\nFastest of {ROUNDS} rounds in turns, on the same machine.")
    return 1 if slower else 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
