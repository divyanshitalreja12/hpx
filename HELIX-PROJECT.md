<!-- Copyright (c) 2026 Divyanshi Talreja -->
<!-- SPDX-License-Identifier: BSL-1.0 -->
<!-- Distributed under the Boost Software License, Version 1.0. (See accompanying -->
<!-- file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt) -->

# Divyanshi Talreja’s HPX project for GSoC 2027

Divyanshi Talreja (GitHub `divyanshitalreja12`, Discord `divyanshiii750`) is preparing a proposal for **A Clang plugin that makes HPX calls visible to the compiler**. HPX lists it as a 350-hour project under HeliX T1, its first-year compiler-metadata milestone. The listed mentor is TBD. [Official project description](https://github.com/TheHPXProject/hpx/wiki/Google-Summer-of-Code-%28GSoC%29-2027#a-clang-plugin-that-makes-hpx-calls-visible-to-the-compiler)

## What the proposal should demonstrate

A Clang plugin recognizes at least two HPX parallel algorithms and analyzes the callable passed at each call site. It emits a documented, compiler-independent record of what it can infer, such as arithmetic operations or a known memory stride. A small runtime reader exposes those facts to an executor. The end-to-end example shows whether they change the executor’s choice between two chunking strategies. The wiki allows a sidecar file or an ELF section. [HPX roadmap](https://github.com/TheHPXProject/hpx/wiki/HPX-Roadmap)

## Prior work and coordination

Divyanshi opened the discussion about execution metadata and runtime variants. She also fixed the scheduler counter that records executed threads. Both are relevant background for measuring whether the plugin’s output changes runtime decisions. [HeliX discussion #8252](https://github.com/TheHPXProject/hpx/issues/8252) · [Merged counter fix #8493](https://github.com/TheHPXProject/hpx/pull/8493)

In the Discord exchange supplied on December 30, Rohan described VerteX’s T2 and T3 experiments, and Izpiz explicitly encouraged Divyanshi to take up the plugin because it falls outside their scope. Hartmut subsequently replied “Sounds good” to Divyanshi’s proposal to demonstrate an executor selecting a chunk size for these two algorithms. The project’s mentor and formal GSoC selection are still open.

## First demonstration to discuss

Start with `hpx::for_each` and unary `hpx::transform` as candidates. Show one sidecar record for a simple arithmetic lambda and one for a callable whose cost cannot be inferred. For the latter, demonstrate that HPX retains its default chunking. Record the selected chunk size and verify that the algorithm produces the same output in both cases.

One candidate consumer already in this checkout is [task_size_chunk_size](libs/core/execution/include/hpx/execution/executors/task_size_chunk_size.hpp). It can use an estimate of time per iteration. An operation count alone supplies no duration, so the proposal should explain how the consumer interprets the metadata, or use a strategy that consumes counts directly. The first runtime experiment uses operation counts directly. A time-based interface would require a separate calibration experiment.

## First compiler result, December 30

The [prototype](tools/helix/metadata.cpp) uses the declaration that Clang
resolved for the algorithm and the explicit parallel policy. The
[test input](tools/helix/call_sites.cpp) uses real HPX headers. The compiler experiment accepts calls in the main source file that use
`hpx::execution::par` directly or with explicit executor parameters. It emits one JSON record per matched call,
with a schema version, algorithm name, source position and arithmetic count.

| Input | Observed metadata |
| --- | --- |
| `for_each` with `x += 1` | 1 built-in arithmetic operation |
| Unary `transform` with `return x * 2 + 1` | 2 built-in arithmetic operations |
| Unary `transform` calling an external function | Unknown (`null`) |
| `std::for_each` or binary `hpx::transform` | No record |

Counts describe a restricted straight-line source expression. Optimization
can combine operations, and machine timings depend on data and hardware.
For the runtime experiment, preserve unknown costs through the reader and
compare the executor’s decision with default chunking on the same data.
Report wrong or unhelpful predictions alongside improvements.

### Reproduce the compiler experiment

Use a header-based HPX build and matching Clang and LLVM development packages.
Configure with Ninja so CMake emits the compilation database used by the test.

```sh
cmake -S tools/helix -B build-helix -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$LLVM_PREFIX/bin/clang" \
    -DCMAKE_CXX_COMPILER="$LLVM_PREFIX/bin/clang++" \
    -DCMAKE_PREFIX_PATH="$LLVM_PREFIX;$HPX_BUILD"
cmake --build build-helix
ctest --test-dir build-helix --output-on-failure -V
```

The compiler test runs Clang in syntax-only mode. The executor test pipes its
JSON-lines output into the [chunk-size demo](tools/helix/chunk_demo.cpp) and
runs the same binary again with no metadata. Both runs check every output
element. Run just this experiment with
`ctest --test-dir build-helix -R helix_chunk_demo -V`.

The demo’s executor parameter uses an illustrative budget of 64 arithmetic
operations per chunk. It delegates missing and unknown costs to HPX’s
`default_parameters`. The lookup uses the exact source file, line, and
algorithm name, with one call per line in this example. Regenerate metadata
when rebuilding from changed source. The benchmark below measures the effect of those decisions.

### First compile-time measurement

On macOS arm64 with Homebrew Clang 22.1.8 and HPX at
`d698d200a69e`, I timed syntax-only compilation of the test input with the
same flags, alternately enabling and disabling the plugin. After one warm-up
pair, three paired runs took 3.514, 3.449 and 3.571 seconds without the
plugin and 3.682, 3.639 and 3.687 seconds with it. The median difference was
0.168 seconds (4.8%). This measures one header-heavy translation unit.
The compile-time experiment excludes application execution.

### Runtime benchmark

A matched comparison of ordinary parallel HPX and the hint ran at two input
sizes and two worker counts. The budget of 64 source operations per chunk
made the increment kernel 1.25–1.40× slower and the polynomial 2.85–7.66×
slower by median paired time. The opaque control’s ratios were 0.92–1.03.
All 480 timed results matched the reference values.

The next executor experiment should use the default partition size as a
reference when deciding how far to subdivide. The 350-hour evaluation should
also include unseen workloads and another machine. The benchmark target
records fresh timings with `cmake --build build-helix --target helix_benchmark`.
[Results, variability and reproduction](tools/helix/BENCHMARK.md)

### Proposed 350-hour breakdown for mentor feedback

| Work | Hours | Deliverable |
| --- | ---: | --- |
| Define supported calls and fallback semantics | 40 | Reviewed examples and acceptance tests |
| Analyze two algorithms and their callables | 85 | Compiler plugin with positive and negative tests |
| Define the metadata format and build the runtime reader | 65 | Versioned schema and round-trip tests |
| Integrate one executor decision | 80 | Two chunking strategies, result equivalence, default on unknown costs |
| Evaluate overhead, document results and revise | 80 | Reproducible compile-time and runtime benchmarks and a worked example |

Divyanshi shared the tested outline with Hartmut and asked for his view on
priority, the consumer interface and a potential mentor.
[Coordination update on #8252](https://github.com/TheHPXProject/hpx/issues/8252#issuecomment-8196500575)
