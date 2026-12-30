<!-- Copyright (c) 2026 Divyanshi Talreja -->
<!-- SPDX-License-Identifier: BSL-1.0 -->
<!-- Distributed under the Boost Software License, Version 1.0. (See accompanying -->
<!-- file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt) -->

# Does the compiler hint improve HPX chunk size?

On an Apple M2, the fixed budget increased median paired execution time in
all eight comparisons where the compiler inferred a cost. The polynomial
was the clearest case. At 262,144 elements with two workers, its median time
rose from 21.54 to 164.96 microseconds. The opaque control used HPX’s default
chunk calculation and its paired ratios ranged from 0.92 to 1.03.

## Experiment

Both modes run in the same Release executable. The baseline calls the
algorithm with ordinary `hpx::execution::par`. The guided call uses
`par.with(chunk_hint)`. Both receive the same lambda expression and buffers.
Clang's JSON sidecar is parsed once before timing. Known costs use an
illustrative budget of 64 source operations per chunk. Unknown costs delegate
to HPX’s default executor parameters.

| Kernel | Algorithm | Compiler count | Guided chunk request |
| --- | --- | ---: | ---: |
| Increment each element | `for_each` | 1 | 64 |
| Evaluate a fifth-degree polynomial | Unary `transform` | 8 | 8 |
| Call a function that subtracts three | Unary `transform` | Unknown | HPX default |

The polynomial uses unsigned 32-bit arithmetic. The reference check evaluates
its expanded form independently. The opaque function is unknown to this
plugin’s analysis and can still be inlined by the optimizing compiler.

Each configuration had two warm-up pairs followed by 20 measured pairs.
The first mode alternated between pairs. Allocation, metadata lookup, buffer
reset, logging and element-by-element verification occur outside the timed
interval. The steady clock spans one synchronous HPX call, including its
chunking and completion. Every measured call passed the output check.

## Results

Times are median microseconds with the inclusive 25th and 75th percentiles
in brackets. The final column is the median of the 20 individual
guided/default time ratios. A value above one means the guided run took
longer. [Raw samples](benchmark-m2.csv)

| Workers | Elements | Kernel | Default µs [Q1, Q3] | Guided µs [Q1, Q3] | Paired ratio |
| ---: | ---: | --- | ---: | ---: | ---: |
| 2 | 4096 | increment | 0.83 [0.79, 0.83] | 1.12 [1.04, 1.17] | 1.40 |
| 2 | 4096 | polynomial | 0.75 [0.71, 0.75] | 3.56 [3.54, 3.58] | 4.78 |
| 2 | 4096 | opaque | 0.71 [0.70, 0.75] | 0.75 [0.71, 0.79] | 1.03 |
| 2 | 262144 | increment | 12.21 [11.99, 12.54] | 15.38 [14.95, 15.62] | 1.25 |
| 2 | 262144 | polynomial | 21.54 [20.88, 21.58] | 164.96 [162.89, 166.78] | 7.66 |
| 2 | 262144 | opaque | 11.75 [11.45, 11.84] | 11.75 [11.38, 11.84] | 1.00 |
| 4 | 4096 | increment | 0.92 [0.92, 0.96] | 1.25 [1.25, 1.29] | 1.38 |
| 4 | 4096 | polynomial | 0.94 [0.88, 0.97] | 2.73 [2.62, 2.76] | 2.85 |
| 4 | 4096 | opaque | 0.96 [0.96, 1.04] | 0.92 [0.88, 0.93] | 0.92 |
| 4 | 262144 | increment | 7.79 [7.67, 8.93] | 9.90 [9.71, 10.00] | 1.28 |
| 4 | 262144 | polynomial | 12.10 [12.07, 12.21] | 83.60 [83.53, 89.85] | 6.92 |
| 4 | 262144 | opaque | 7.12 [7.04, 7.95] | 7.08 [7.04, 7.19] | 1.00 |

The polynomial’s eight-iteration request divides 262,144 elements into
32,768 chunks before any executor-side adjustments. The results are consistent
with excessive partitioning. This experiment did not instrument scheduler
overhead or hardware counters. The smallest calls took around a microsecond,
so small differences in the control are especially sensitive to timing noise.

## Reproduce

The measured host ran macOS 26.6.2 on an eight-core Apple M2 with Homebrew
Clang 22.1.8. HPX and the benchmark were built in Release mode. The linked HPX
build used the system allocator, default task-size parameters and a
distributed-runtime build. All calls ran within one locality. The demo
branch starts at HPX `d698d200a6`. The measured HPX library came from
`29d903b00c`, which differs from that base in distributed outstanding-call
handling and its regression test.

Set `LLVM_PREFIX` to a matching LLVM/Clang development prefix and
`HPX_BUILD` to a configured and built header-based HPX package.

```sh
cmake -S tools/helix -B build-helix -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$LLVM_PREFIX/bin/clang" \
    -DCMAKE_CXX_COMPILER="$LLVM_PREFIX/bin/clang++" \
    -DCMAKE_PREFIX_PATH="$LLVM_PREFIX;$HPX_BUILD"
cmake --build build-helix
ctest --test-dir build-helix --output-on-failure
cmake --build build-helix --target helix_benchmark
```

The benchmark target collects fresh metadata for the compiled source, runs
the binary with two and four HPX workers, prints the table, and writes
`build-helix/helix-benchmark.csv`. Use a quiet machine for comparisons.
[Benchmark source](chunk_benchmark.cpp) · [Measurement script](benchmark.py)

## Implication for the 350-hour proposal

Keep HPX default chunking as the baseline and the fallback. Test a
worker- and range-size-aware minimum chunk size before calibrating a time
estimate per iteration. Evaluate the new rule on separate workloads and a
second machine before proposing an executor default. Accurate recognition
of source operations and accurate prediction of execution cost are distinct
acceptance criteria for this project.
