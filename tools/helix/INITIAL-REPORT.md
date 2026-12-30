<!-- Copyright (c) 2026 Divyanshi Talreja -->
<!-- SPDX-License-Identifier: BSL-1.0 -->
<!-- Distributed under the Boost Software License, Version 1.0. (See accompanying -->
<!-- file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt) -->

## HeliX T1 Clang plugin — initial report, December 30, 2026

Hi @hkaiser, I have a first compile-time measurement and a proposed
executor experiment for feedback. Rohan asked for an idea of my own and
evidence about cost and correctness. After discussing the overlap with
Rohan and Izpiz, I focused on the compiler metadata that could feed an HPX
executor. HPX lists this as a 350-hour GSoC idea.
[HPX project description](https://github.com/TheHPXProject/hpx/wiki/Google-Summer-of-Code-%28GSoC%29-2027#a-clang-plugin-that-makes-hpx-calls-visible-to-the-compiler)

**What works today.** A local Clang plugin uses the declarations resolved
by the compiler to recognize calls in the main source file made with
`hpx::execution::par`. It emits a JSON line with a schema version,
algorithm, source file, line, column, and arithmetic-operation count.

| Test case | Observed result |
| --- | --- |
| `hpx::for_each` with `x += 1`, called through a using-declaration | 1 operation |
| Unary `hpx::transform` with `return x * 2 + 1` | 2 operations |
| Unary `hpx::transform` calling an external function | Unknown count (`null`) |
| `std::for_each` and binary `hpx::transform` | Both excluded |

The CTest checks the records, including their source locations, against real
HPX headers. It passed three consecutive runs. The counts describe operations
in a restricted set of straight-line source expressions. Compiler
optimization, memory traffic, and hardware affect their eventual cost.

**What it costs so far.** I timed syntax-only compilation of that same
translation unit on macOS arm64 with Clang 22.1.8. After one warm-up pair, I
alternated the order of the plugin and baseline measurements. The three
baseline runs took 3.514, 3.449, and 3.571 s. The plugin runs took 3.682,
3.639, and 3.687 s. The difference between the medians was **+0.168 s
(+4.8%)**. This measures one header-heavy file. Application speedup and
runtime overhead are still unmeasured.
[HPX revision tested](https://github.com/TheHPXProject/hpx/commit/d698d200a69e)

**The experiment I propose.** Preserve “unknown” all the way from Clang to
the executor. For recognized expressions, compare default chunking with
`task_size_chunk_size` using a separately calibrated per-iteration estimate.
For an opaque callable, verify that HPX chooses its default. A source count
by itself gives no duration. I would test cheap and expensive callables at
several input sizes, hold the worker count fixed within each comparison, and
record the chosen chunk size, elapsed time, and output equality. Including
cases where default chunking wins would tell us when the compiler hint is
worth using. The reader, calibration, and executor integration are proposed work.
[Existing HPX chunk-size interface](https://github.com/TheHPXProject/hpx/blob/d698d200a69e/libs/core/execution/include/hpx/execution/executors/task_size_chunk_size.hpp)

My proposed 350 hours are 40 for scope and acceptance tests, 85 for callable
analysis, 65 for the metadata format and reader, 80 for executor integration,
and 80 for benchmarking, documentation, and revisions.

**Is this T1 compiler-to-executor experiment a priority you would like me to
pursue for GSoC 2027?** If so, are these two algorithms and the task-size
interface the right first target, and who would you suggest review the
design with me?

## Follow-up experiment following Hartmut’s feedback

Hartmut replied “Sounds good” to the proposed executor demonstration.
The local prototype now feeds the compiler’s JSON records to an executor
parameter on the same three HPX calls. With 4,096 elements and two workers,
the executor reported these chunk sizes in iterations.

| Call | Without metadata | With metadata |
| --- | ---: | ---: |
| `for_each` with `x += 1` | 512 | 64 |
| Unary `transform` with `x * 2 + 1` | 512 | 32 |
| Unary `transform` calling an opaque function | 512 | 512 |

Both executions checked every output element. The demonstration uses a fixed
budget of 64 source operations per chunk to make the decision observable.
Whether those sizes improve elapsed time is still an open question.
[Demo source](chunk_demo.cpp) · [End-to-end test](check_chunk_demo.py)

The subsequent Release benchmark compared ordinary HPX with metadata-guided
execution across twelve configurations. The fixed budget slowed both
known-cost kernels. The full report includes the control, per-case spreads,
raw samples and reproduction commands. [Runtime benchmark](BENCHMARK.md)
