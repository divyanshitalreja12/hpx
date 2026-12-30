//  Copyright (c) 2026 Divyanshi Talreja
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#include "chunk_hint.hpp"

#include <hpx/init.hpp>
#include <hpx/modules/algorithms.hpp>
#include <hpx/modules/testing.hpp>

#include <cstddef>
#include <iostream>
#include <numeric>
#include <optional>
#include <vector>

namespace demo {
    int external_work(int value)
    {
        return value - 3;
    }

    int run()
    {
        auto const records = read_metadata(std::cin, __FILE__);
        auto hint = [&](char const* name, int line) {
            auto it = records.find({name, line});
            return chunk_hint{
                {}, name, it == records.end() ? std::nullopt : it->second};
        };
        // Bind the runtime lookup to the source line seen by the plugin.
#define HELIX_POLICY(name) hpx::execution::par.with(hint(#name, __LINE__))
        std::vector<int> input(4096), known(input.size()), opaque(input.size());
        std::iota(input.begin(), input.end(), 0);
        hpx::for_each(HELIX_POLICY(for_each), input.begin(), input.end(),
            [](int& x) { x += 1; });
        hpx::transform(HELIX_POLICY(transform), input.begin(), input.end(),
            known.begin(), [](int x) { return x * 2 + 1; });
        hpx::transform(HELIX_POLICY(transform), input.begin(), input.end(),
            opaque.begin(), [](int x) { return external_work(x); });
#undef HELIX_POLICY
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            int const x = static_cast<int>(i) + 1;
            HPX_TEST_EQ(input[i], x);
            HPX_TEST_EQ(known[i], x * 2 + 1);
            HPX_TEST_EQ(opaque[i], x - 3);
        }
        return hpx::local::finalize();
    }
}    // namespace demo

int main(int argc, char* argv[])
{
    int const status = hpx::local::init(demo::run, argc, argv);
    return status == 0 ? hpx::util::report_errors() : status;
}
