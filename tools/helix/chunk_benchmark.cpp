//  Copyright (c) 2026 Divyanshi Talreja
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#include "chunk_hint.hpp"

#include <hpx/init.hpp>
#include <hpx/modules/algorithms.hpp>
#include <hpx/modules/runtime_local.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace {
    using value = std::uint32_t;

    value opaque(value x)
    {
        return x - 3u;
    }

    int run()
    {
        auto const records = demo::read_metadata(std::cin, __FILE__);
        auto const& baseline = hpx::execution::par;
        auto const workers = hpx::get_num_worker_threads();
        for (std::size_t elements : {4096u, 262144u})
        {
            std::vector<value> input(elements), output(elements);
            std::vector<value> expected(elements);
            auto measure = [&](char const* kernel, demo::site const& site,
                               std::vector<value> const& result, auto reference,
                               auto execute) {
                demo::chunk_hint hint{
                    {}, site.first.c_str(), records.at(site), false};
                std::iota(input.begin(), input.end(), 0u);
                std::transform(
                    input.begin(), input.end(), expected.begin(), reference);
                for (int pair = -2; pair < 20; ++pair)
                {
                    for (int order = 0; order < 2; ++order)
                    {
                        bool const guided = (pair % 2 != 0) != (order != 0);
                        std::iota(input.begin(), input.end(), 0u);
                        std::fill(output.begin(), output.end(), 0u);
                        auto const start = std::chrono::steady_clock::now();
                        execute(guided, hint);
                        auto const stop = std::chrono::steady_clock::now();
                        if (result != expected)
                            throw std::runtime_error("incorrect kernel output");
                        if (pair >= 0)
                        {
                            auto ns = std::chrono::duration_cast<
                                std::chrono::nanoseconds>(stop - start)
                                          .count();
                            std::cout << workers << ',' << elements << ','
                                      << kernel << ',' << pair << ',' << guided
                                      << ',' << ns << '\n';
                        }
                    }
                }
            };

            // Use identical operands for the two policies and key the sidecar
            // lookup to the actual call site's source line.
#define RUN_KERNEL(line, kernel, result, reference, algorithm, ...)            \
    measure(kernel, {#algorithm, line}, result, reference,                     \
        [&](bool guided, demo::chunk_hint const& hint) {                       \
            if (guided)                                                        \
                hpx::algorithm(hpx::execution::par.with(hint), __VA_ARGS__);   \
            else                                                               \
                hpx::algorithm(baseline, __VA_ARGS__);                         \
        })
            // Keep each explicit line argument on the macro invocation line.
            // clang-format off
            RUN_KERNEL(__LINE__, "increment", input,
                [](value x) { return x + 1u; }, for_each,
                input.begin(), input.end(), [](value& x) { x += 1u; });
            RUN_KERNEL(__LINE__, "polynomial", output,
                [](value x) {
                    return x * x * x * x * x + 7u * x * x * x +
                        11u * x * x + 13u * x + 17u;
                }, transform, input.begin(), input.end(), output.begin(),
                [](value x) {
                    return (((x * x + 7u) * x + 11u) * x + 13u) * x + 17u;
                });
            RUN_KERNEL(__LINE__, "opaque", output,
                [](value x) { return x - 3u; }, transform,
                input.begin(), input.end(), output.begin(),
                [](value x) { return opaque(x); });
            // clang-format on
#undef RUN_KERNEL
        }
        return hpx::local::finalize();
    }
}    // namespace

int main(int argc, char* argv[])
{
    return hpx::local::init(run, argc, argv);
}
