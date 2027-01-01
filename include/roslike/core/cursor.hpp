#pragma once

#include "roslike/core/msg.hpp"
#include "roslike/core/state.hpp"
#include "roslike/core/waiter.hpp"

#include <cstdint>
#include <optional>

namespace roslike::core
{
    /**
     * @brief A self-advancing view to the message queue of `Topic`.
     *
     * As the name suggest, this class is only a cursor to the underlying queue. This cursor doesn't know
     * anything about whether a message is newly published or not. It only knows what message to read then
     * advance itself. If the cursor were to fall behind the message queue it will readjust itself and report
     * the amount of readjustment as dropped messages.
     *
     * Like `Topic`, `Cursor` also points to one channel, each `Topic` and `Cursor` that points to the same
     * channel share the ownership. But, each cursor might point to different queue index in the shared
     * channel.
     */
    template <Msg T>
    class Cursor
    {
    public:
        /**
         * @brief Try to get a new pending message from the cursor and notify waiter if there are more.
         *
         * @param waiter The waiter to be notified when there are more than one message pending.
         * @param slot The slot to be notified in the waiter.
         *
         * @return A `Recv` object containing message from publisher or close notification, or `std::nullopt`
         * when there is nothing to read.
         *
         * `std::nullopt` is not an error. It means the hint that led here was stale: a hint announces "this
         * cursor may have something", not "this cursor has exactly one message". `Topic::send()` and
         * `Topic::close()` notify while holding the topic lock, so a hint is only queued while an unread
         * message or a pending close event exists, and a cursor has a single consumer. The one way a hint
         * can still be stale is slot reuse: when a `Waiter` hands a slot to a new cursor (as `Dispatcher`
         * does after unsubscribing), a hint queued for the previous owner can reach the new cursor, which
         * has nothing to read yet. Callers treat `std::nullopt` as "ignore this hint and wait again".
         *
         * A subscriber that falls behind does not produce `std::nullopt`. The cursor skips to the oldest
         * retained message and reports the skipped count in `recv::Message::missed_count`.
         */
        std::optional<Recv<T>> try_receive(Waiter& waiter, Slot slot)
        {
            auto result   = std::optional<Recv<T>>{};
            auto has_more = false;

            {
                auto lock = std::scoped_lock{ m_state->mutex };

                // even if closed, we need to drain the rest of the message, thus only consider close when
                // next_seq is equal to or greater than sent_count
                if (m_next_seq >= m_state->sent_count) {
                    if (m_state->closed && !m_closed_reported) {
                        m_closed_reported = true;
                        result.emplace(Recv<T>{ recv::Closed{} });
                    }
                    return result;
                }

                auto oldest_seq   = m_state->sent_count - m_state->buf.size();
                auto missed_count = std::uint64_t{ 0 };

                if (m_next_seq < oldest_seq) {
                    missed_count = oldest_seq - m_next_seq;
                    m_next_seq   = oldest_seq;
                }

                auto off = static_cast<std::size_t>(m_next_seq - oldest_seq);
                ++m_next_seq;

                result.emplace(Recv<T>{ recv::Message<T>{
                    .content      = m_state->buf.at(off),
                    .missed_count = missed_count,
                } });

                has_more = m_next_seq < m_state->sent_count or m_state->closed;
            }

            // Notification dedup may make the number of data queued in the channel more than the number of
            // notification. See: `Waiter::notify()`
            if (has_more) {
                waiter.notify(slot);
            }

            return result;
        }

    private:
        template <Msg>
        friend class Topic;

        Cursor(std::shared_ptr<State<T>> state, std::uint64_t next_msg)
            : m_state{ std::move(state) }
            , m_next_seq{ next_msg }
        {
        }

        std::shared_ptr<State<T>> m_state;
        std::uint64_t             m_next_seq;
        bool                      m_closed_reported = false;
    };
}
