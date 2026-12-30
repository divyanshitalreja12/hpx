# Copyright (c) 2026 Divyanshi Talreja
#
# SPDX-License-Identifier: BSL-1.0
# Distributed under the Boost Software License, Version 1.0. (See accompanying
# file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

"""Exercise the executor with compiler metadata and with no hints."""

import json
import subprocess
import sys

from check_metadata import collect

build, plugin, executable = sys.argv[1:]
sidecar = collect(build, plugin, "chunk_demo.cpp")
records = [json.loads(line) for line in sidecar.splitlines()]
if [(r["algorithm"], r["arithmetic_ops"]) for r in records] != [
        ("for_each", 1), ("transform", 2), ("transform", None)]:
    raise AssertionError(records)


def run(metadata):
    result = subprocess.run([executable, "--hpx:threads=2"], input=metadata,
                            check=True, capture_output=True, text=True)
    return [line.split() for line in result.stdout.splitlines()
            if line.startswith(("for_each ", "transform "))]


baseline = run("")
hinted = run(sidecar)
if [row[:2] for row in baseline] != [
        ["for_each", "default"], ["transform", "default"],
        ["transform", "default"]]:
    raise AssertionError(baseline)
if hinted != [["for_each", "hint", "64"], ["transform", "hint", "32"],
              baseline[2]]:
    raise AssertionError((hinted, baseline, sidecar))
print("Baseline:", baseline)
print("With metadata:", hinted)
