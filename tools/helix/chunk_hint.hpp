//  Copyright (c) 2026 Divyanshi Talreja
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#pragma once

#include <hpx/modules/executors.hpp>
#include <llvm/Support/JSON.h>

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace demo {
    namespace ex = hpx::execution::experimental;

    // This single-file demo places each algorithm call on its own source line.
    using site = std::pair<std::string, int>;
    using costs = std::map<site, std::optional<unsigned>>;

    inline costs read_metadata(std::istream& input, char const* file)
    {
        costs result;
        for (std::string line; std::getline(input, line);)
        {
            auto json = llvm::json::parse(line);
            if (!json)
                throw std::runtime_error(llvm::toString(json.takeError()));
            auto const* obj = json->getAsObject();
            if (!obj || obj->getInteger("schema") != 1)
                throw std::runtime_error("unsupported metadata schema");
            if (obj->getString("file") != file)
                continue;
            auto name = obj->getString("algorithm");
            auto number = obj->getInteger("line");
            auto value = obj->get("arithmetic_ops");
            if (!name || !number || !std::in_range<int>(*number) ||
                *number < 1 || !value)
                throw std::runtime_error("invalid call site");
            std::optional<unsigned> count;
            if (!value->getAsNull())
            {
                auto ops = value->getAsInteger();
                if (!ops || !std::in_range<unsigned>(*ops))
                    throw std::runtime_error("invalid operation count");
                count = static_cast<unsigned>(*ops);
            }
            if (!result
                    .emplace(
                        site{name->str(), static_cast<int>(*number)}, count)
                    .second)
                throw std::runtime_error("ambiguous call site");
        }
        return result;
    }

    struct chunk_hint : ex::default_parameters
    {
        char const* algorithm;
        std::optional<unsigned> ops;
        bool trace = true;

        template <typename Executor>
        std::size_t get_chunk_size(Executor&& exec,
            hpx::chrono::steady_duration const& duration, std::size_t cores,
            std::size_t iterations) const
        {
            // An illustrative work budget in source operations per chunk.
            constexpr unsigned budget = 64;
            auto size = ops ? std::min<std::size_t>(iterations,
                                  std::max(1u, budget / std::max(1u, *ops))) :
                              ex::default_parameters::get_chunk_size(
                                  exec, duration, cores, iterations);
            if (trace)
                std::cout << algorithm << ' ' << (ops ? "hint" : "default")
                          << ' ' << size << '\n';
            return size;
        }
    };
}    // namespace demo

template <>
struct hpx::execution::experimental::is_executor_parameters<demo::chunk_hint>
  : std::true_type
{
};
