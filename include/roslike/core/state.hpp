#pragma once

#include "roslike/core/msg.hpp"
#include "roslike/core/notifier.hpp"

#include <circbuf/circbuf.hpp>

#include <cstdint>
#include <mutex>
#include <stdexcept>

namespace roslike::core
{
    /**
     * @brief Shared state shared between publishers and susbscribers.
     *
     * This instance store message queue, notifiers, and synchronization primitives for the communication
     * channel between publishers and subscribers. The message queue is implemented as a ring buffer with a
     * capacity specified one time at construction.
     */
    template <Msg T>
    struct State
    {
        using Buf = circbuf::CircBuf<SharedMsg<T>>;

        /**
         * @brief Create a new shared state.
         *
         * @param capacity Maximum number of backlog for messages being sent between pubslishers and
         * subscribers.
         *
         * @return Newly created State instance.
         */
        State(std::size_t capacity)
            : buf{ capacity, circbuf::BufferPolicy::ReplaceOnFull }
        {
            if (capacity == 0) {
                throw std::runtime_error{ "State message buffer capacity must be non-zero" };
            }
        }

        std::mutex            mutex;
        Buf                   buf;
        std::uint64_t         sent_count = 0;    // this count is used to syncrhonize cursor
        bool                  closed     = false;
        std::vector<Notifier> notifiers;
    };
}
