#pragma once

#include "roslike/waiter.hpp"

#include <circbuf/circbuf.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace roslike
{
    struct Listener
    {
        std::weak_ptr<Waiter> waiter;
        Slot                  slot;
    };

    struct Target
    {
        std::shared_ptr<Waiter> waiter;
        Slot                    slot;
    };

    template <typename Ts>
    struct State
    {
        using Msg = std::shared_ptr<const Ts>;

        State(std::size_t capacity)
            : buf{ capacity, circbuf::BufferPolicy::ReplaceOnFull }
        {
            if (capacity == 0) {
                throw std::runtime_error{ "State message buffer capacity must be non-zero" };
            }
        }

        std::mutex            mutex;
        circbuf::CircBuf<Msg> buf;
        std::uint64_t         sent_count = 0;
        bool                  closed     = false;
        std::vector<Listener> listeners;
    };
}
