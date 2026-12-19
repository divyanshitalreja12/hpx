//  Copyright (c) 2026 The STE||AR-Group
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#include <hpx/config.hpp>

#if defined(HPX_HAVE_FORCE_DISCONNECT) && defined(HPX_HAVE_NETWORKING)
#include <hpx/assert.hpp>
#include <hpx/modules/async_local.hpp>
#include <hpx/modules/errors.hpp>
#include <hpx/modules/format.hpp>
#include <hpx/modules/synchronization.hpp>

#include <hpx/parcelset_base/detail/outstanding_call.hpp>

#include <atomic>
#include <cstdint>
#include <exception>
#include <limits>
#include <mutex>

namespace hpx::parcelset::detail {

    namespace {

        // The calls are spread over several lists, as every remote call is
        // added to and removed from one. The address of a call selects its
        // list, the data of an entry is the first call of the list.
        using call_lists = hpx::spinlock_pool<outstanding_call,
            HPX_HAVE_SPINLOCK_POOL_NUM, outstanding_call*>;

        std::atomic<std::uint64_t> current_fence_epoch{0};
    }    // namespace

    void outstanding_call::track(std::uint32_t const locality_id)
    {
        HPX_ASSERT(!tracked_);

        locality_id_ = locality_id;
        tracked_ = true;
        add_call_reference();

        auto& list = call_lists::entry_for(this);
        std::lock_guard<hpx::spinlock> l(list.mtx);
        fence_epoch_ = current_fence_epoch.load(std::memory_order_relaxed);
        next_ = list.data;
        if (next_ != nullptr)
        {
            next_->prev_ = this;
        }
        list.data = this;
        linked_ = true;
    }

    // first is the head of the call's list, whose lock has to be held
    void outstanding_call::unlink(outstanding_call*& first) noexcept
    {
        HPX_ASSERT(linked_);

        if (prev_ != nullptr)
        {
            prev_->next_ = next_;
        }
        else
        {
            first = next_;
        }
        if (next_ != nullptr)
        {
            next_->prev_ = prev_;
        }
        prev_ = next_ = nullptr;
        linked_ = false;
    }

    bool outstanding_call::claim_completion()
    {
        if (!tracked_)
        {
            return true;
        }

        {
            auto& list = call_lists::entry_for(this);
            std::lock_guard<hpx::spinlock> l(list.mtx);
            if (!linked_)
            {
                return false;
            }
            unlink(list.data);
        }

        // the caller holds a reference of its own
        release_call_reference();
        return true;
    }

    std::uint64_t begin_outstanding_call_fence()
    {
        std::uint64_t const old_epoch =
            current_fence_epoch.fetch_add(1, std::memory_order_relaxed);

        // A track that read old_epoch already holds its list lock. Wait for
        // those insertions before the fence publishes the failure.
        call_lists::for_each_entry(
            [](auto& list) { std::lock_guard<hpx::spinlock> l(list.mtx); });
        return old_epoch;
    }

    void abandon_outstanding_calls(std::uint32_t const locality_id)
    {
        abandon_outstanding_calls(
            locality_id, (std::numeric_limits<std::uint64_t>::max)());
    }

    void abandon_outstanding_calls(
        std::uint32_t const locality_id, std::uint64_t const fence_epoch)
    {
        // Move the calls to a list of their own (linked through next_), as
        // completing them may run arbitrary code. The references held by the
        // lists go with them.
        outstanding_call* abandoned = nullptr;
        call_lists::for_each_entry([&](auto& list) {
            std::lock_guard<hpx::spinlock> l(list.mtx);
            for (outstanding_call* call = list.data; call != nullptr; /**/)
            {
                outstanding_call* const next = call->next_;
                if (call->locality_id_ == locality_id &&
                    call->fence_epoch_ <= fence_epoch)
                {
                    call->unlink(list.data);
                    call->abandoned_ = true;
                    call->next_ = abandoned;
                    abandoned = call;
                }
                call = next;
            }
        });

        if (abandoned == nullptr)
        {
            return;
        }

        std::exception_ptr const e = HPX_GET_EXCEPTION(
            hpx::error::locality_was_disconnected, "abandon_outstanding_calls",
            hpx::util::format("locality {} was disconnected or stopped "
                              "responding before the result of a call to it "
                              "arrived",
                locality_id));

        while (abandoned != nullptr)
        {
            outstanding_call* const call = abandoned;
            abandoned = call->next_;
            call->next_ = nullptr;

            auto complete = [call, e]() {
                call->complete_abandoned(e);
                call->release_call_reference();
            };

            // Completing a call may run continuations inline, which may wait
            // for another one of these calls: none of them may hold up the
            // others, or the caller.
            try
            {
                hpx::post(complete);
            }
            catch (...)
            {
                // no thread could be created
                complete();
            }
        }
    }
}    // namespace hpx::parcelset::detail

#endif
