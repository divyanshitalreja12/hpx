# Copyright (c) 2026 Divyanshi Talreja
#
# SPDX-License-Identifier: BSL-1.0
# Distributed under the Boost Software License, Version 1.0. (See accompanying
# file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

"""Run the benchmark matrix and report median and interquartile range."""

import csv
import json
import statistics
import subprocess
import sys
from pathlib import Path

from check_metadata import collect

build, plugin, executable = sys.argv[1:]
sidecar = collect(build, plugin, "chunk_benchmark.cpp")
sites = [json.loads(line) for line in sidecar.splitlines()]
if [(r["algorithm"], r["arithmetic_ops"]) for r in sites] != [
        ("for_each", 1), ("transform", 8), ("transform", None)]:
    raise ValueError(f"unexpected metadata: {sites}")

fields = ["workers", "elements", "kernel", "pair", "guided", "ns"]
samples = {}
for workers in (2, 4):
    result = subprocess.run([executable, f"--hpx:threads={workers}"],
                            input=sidecar, text=True, stdout=subprocess.PIPE,
                            check=True)
    for row in csv.DictReader(result.stdout.splitlines(), fieldnames=fields):
        key = (int(row["workers"]), int(row["elements"]), row["kernel"],
               int(row["pair"]), int(row["guided"]))
        ns = int(row["ns"])
        if key[0] != workers or key in samples or ns <= 0:
            raise ValueError(f"invalid sample: {row}")
        samples[key] = ns

path = Path(build) / "helix-benchmark.csv"
with path.open("w", newline="") as file:
    writer = csv.writer(file)
    writer.writerow(fields)
    for key, ns in samples.items():
        writer.writerow((*key, ns))

print("Median microseconds [Q1, Q3]; ratio = median of paired guided/default")
for workers in (2, 4):
    for size in (4096, 262144):
        for kernel in ("increment", "polynomial", "opaque"):
            columns = []
            for mode in (0, 1):
                columns.append([samples[workers, size, kernel, pair, mode] / 1000
                                for pair in range(20)])
            cells = []
            for column in columns:
                q1, _, q3 = statistics.quantiles(column, method="inclusive")
                cells.append(f"{statistics.median(column):.2f} [{q1:.2f}, {q3:.2f}]")
            ratio = statistics.median(b / a for a, b in zip(*columns))
            print(f"| {workers} | {size} | {kernel} | {cells[0]} | {cells[1]} | {ratio:.2f} |")
print(f"Raw samples: {path}")
