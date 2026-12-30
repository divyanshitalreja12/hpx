//  Copyright (c) 2026 Divyanshi Talreja
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#include <hpx/modules/algorithms.hpp>
#include <hpx/modules/executors.hpp>

#include <algorithm>

int external_cost(int);

void call_sites(int* first, int* last, int* dest)
{
    using hpx::for_each;
    for_each(hpx::execution::par, first, last, [](int& x) { x += 1; });
    hpx::transform(hpx::execution::par, first, last, dest,
        [](int x) { return x * 2 + 1; });
    hpx::transform(hpx::execution::par, first, last, dest,
        [](int x) { return external_cost(x); });
    std::for_each(first, last, [](int& x) { x += 1; });
    hpx::transform(hpx::execution::par, first, last, first, dest,
        [](int x, int y) { return x + y; });
}
