#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace roslike
{
    /**
     * @brief Cancellable timer.
     */
    class Timer
    {
    public:
        /**
         * @brief Sleep for period of time or until stop is requested.
         *
         * @param duration The duration of the sleep.
         * @param stop_token Cooperative cancellation token.
         *
         * @return True if the full duration elapsed, false if stop is requested.
         */
        template <typename Rep, typename Period>
        [[nodiscard]] bool sleep_for(std::chrono::duration<Rep, Period> duration, std::stop_token stop_token)
        {
            auto lock = std::unique_lock{ m_mutex };
            m_wakeup.wait_for(lock, stop_token, duration, [] { return false; });
            return not stop_token.stop_requested();
        }

        /**
         * @brief Sleep until the deadline is reached or until stop is requested.
         *
         * @param deadline The time at which the timer should end.
         * @param stop_token Cooperative cancellation token.
         *
         * @return True if the deadline was reached, false if stop is requested.
         */
        template <typename Clock, typename Duration>
        [[nodiscard]] bool sleep_until(
            std::chrono::time_point<Clock, Duration> deadline,
            std::stop_token                          stop_token
        )
        {
            auto lock = std::unique_lock{ m_mutex };
            m_wakeup.wait_until(lock, stop_token, deadline, [] { return false; });
            return not stop_token.stop_requested();
        }

    private:
        std::mutex                  m_mutex;
        std::condition_variable_any m_wakeup;
    };
}
