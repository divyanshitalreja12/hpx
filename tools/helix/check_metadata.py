# Copyright (c) 2026 Divyanshi Talreja
#
# SPDX-License-Identifier: BSL-1.0
# Distributed under the Boost Software License, Version 1.0. (See accompanying
# file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

"""Run the plugin on real HPX calls using the example's build flags."""

import json
import shlex
import subprocess
import sys
from pathlib import Path


def collect(build, plugin, source):
    database = Path(build) / "compile_commands.json"
    entry = next(row for row in json.loads(database.read_text())
                 if Path(row["file"]).name == source)
    args = shlex.split(entry["command"])
    output = args.index("-o")
    del args[output:output + 2]
    args.remove("-c")
    args.extend(["-fsyntax-only", "-fplugin=" + plugin])
    result = subprocess.run(args, cwd=entry["directory"], check=True,
                            stdout=subprocess.PIPE, text=True)
    return result.stdout


if __name__ == "__main__":
    output = collect(sys.argv[1], sys.argv[2], "call_sites.cpp")
    records = [json.loads(line) for line in output.splitlines()]
    expected = [("for_each", 1), ("transform", 2), ("transform", None)]
    observed = [(r["algorithm"], r["arithmetic_ops"]) for r in records]
    if observed != expected:
        raise AssertionError((observed, expected))
    for record in records:
        if (record["schema"] != 1 or Path(record["file"]).name != "call_sites.cpp"
                or min(record["line"], record["column"]) < 1):
            raise AssertionError(record)
    print(output, end="")
