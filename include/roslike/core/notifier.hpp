#pragma once

#include "roslike/core/waiter.hpp"

#include <memory>

namespace roslike::core
{
    /**
     * @brief Convenience class for grouping a notify target with its slot.
     *
     * This class is created to prevent mixing between unrelated `Waiter`s and `Slot`s. This class store a
     * weakly owned pointer to `Waiter` as this class does not dictate the lifetime of `Waiter`.
     */
    class Notifier
    {
    public:
        Notifier(const std::shared_ptr<Waiter>& waiter, Slot slot)
            : m_waiter{ waiter }
            , m_slot{ slot }
        {
        }

        /**
         * @brief Send notification to waiter.
         *
         * @return True when waiter still exist, false otherwise.
         */
        bool try_notify() const
        {
            if (auto waiter = m_waiter.lock(); waiter) {
                waiter->notify(m_slot);
                return true;
            }
            return false;
        }

        /**
         * @brief Check whether current instance has the same waiter and slot.
         *
         * @param waiter Waiter reference to be checked for reference equality.
         * @param slot The slot of the waiter to be checked.
         *
         * @return True when the instance has the same waiter and slot.
         */
        bool is_same(const Waiter& waiter, Slot slot) const
        {
            auto locked = m_waiter.lock();
            return locked.get() == &waiter and m_slot == slot;
        }

    private:
        std::weak_ptr<Waiter> m_waiter;
        Slot                  m_slot;
    };

}
