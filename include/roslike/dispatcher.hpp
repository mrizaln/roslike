#pragma once

#include "roslike/core/cursor.hpp"
#include "roslike/core/topic.hpp"
#include "roslike/core/waiter.hpp"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace roslike
{
    class Dispatcher;

    class [[nodiscard]] SubHandle
    {
    public:
        friend class Dispatcher;

        SubHandle(SubHandle&& other)      = default;
        SubHandle& operator=(SubHandle&&) = delete;

        SubHandle(const SubHandle&)            = delete;
        SubHandle& operator=(const SubHandle&) = delete;

        ~SubHandle();

        bool active() const noexcept { return not m_dispatcher.expired(); }

    private:
        SubHandle(const std::shared_ptr<Dispatcher>& dispatcher, core::Slot slot)
            : m_dispatcher{ dispatcher }
            , m_slot{ slot }
        {
        }

        std::weak_ptr<Dispatcher> m_dispatcher;
        core::Slot                m_slot;
    };

    class Dispatcher : std::enable_shared_from_this<Dispatcher>
    {
    public:
        friend SubHandle;

        static std::shared_ptr<Dispatcher> create()
        {
            return std::shared_ptr<Dispatcher>{ new Dispatcher() };
        }

        void run(std::stop_token st)
        {
            {
                auto lock   = std::scoped_lock{ m_mutex };
                m_thread_id = std::this_thread::get_id();
            }

            while (auto slot = m_waiter.wait(st)) {
                auto entry = std::shared_ptr<EntryBase>{};

                {
                    auto lock = std::scoped_lock{ m_mutex };
                    entry     = m_entries[slot->index()];
                    m_running = slot;
                }

                if (entry) {
                    entry->dispatch(m_waiter, *slot);
                }

                {
                    auto lock = std::scoped_lock{ m_mutex };
                    m_running.reset();
                }

                m_idle.notify_all();
            }
        }

        template <typename T, typename Fn>
            requires std::invocable<Fn&, core::Recv<T>>
        SubHandle subscribe(core::Topic<T>& topic, Fn&& fn)
        {
            auto lock = std::scoped_lock{ m_mutex };
            auto slot = acquire_slot();

            auto waiter = std::shared_ptr<core::Waiter>{ shared_from_this(), &m_waiter };
            auto cursor = topic.attach(std::move(waiter), slot);

            using FnEntry = Entry<T, std::decay_t<Fn>>;
            auto entry    = std::make_shared<FnEntry>(topic, std::move(cursor), std::forward<Fn>(fn));

            m_entries.at(slot.index()) = std::move(entry);

            return SubHandle{ shared_from_this(), slot };
        }

    private:
        struct EntryBase
        {
            virtual ~EntryBase()                                 = default;
            virtual void dispatch(core::Waiter&, core::Slot)     = 0;
            virtual void detach(const core::Waiter&, core::Slot) = 0;
        };

        template <core::Msg T, typename Fn>
        struct Entry final : EntryBase
        {
            void dispatch(core::Waiter& waiter, core::Slot slot) override
            {
                if (auto result = cursor.try_receive(waiter, slot); result) {
                    fn(std::move(*result));
                }
            }

            void detach(const core::Waiter& waiter, core::Slot slot) override
            {
                topic.detach(waiter, slot);    //
            }

            core::Topic<T>  topic;
            core::Cursor<T> cursor;
            Fn              fn;
        };

        Dispatcher() = default;

        core::Slot acquire_slot()
        {
            if (m_free_slots.empty()) {
                auto slot = m_waiter.add_slot();
                m_entries.resize(slot.index() + 1);
                return slot;
            }

            auto slot = m_free_slots.back();
            m_free_slots.pop_back();
            return slot;
        }

        /// Returns after the callback of `slot` is guaranteed not to be running or to start again. Called
        /// from inside a callback (dispatcher thread), it does not wait, since that would deadlock.
        void remove(core::Slot slot)
        {
            auto entry = std::shared_ptr<EntryBase>{};    // declared before lock, destroyed after unlock
            auto lock  = std::unique_lock{ m_mutex };

            if (slot.index() >= m_entries.size()) {
                return;
            }

            entry = std::move(m_entries.at(slot.index()));
            entry->detach(m_waiter, slot);

            if (std::this_thread::get_id() != m_thread_id) {
                m_idle.wait(lock, [&] { return m_running != slot; });
            }

            m_free_slots.push_back(slot);
        }

        // slot-indexed entries, the pointer can be null
        using Entries = std::vector<std::shared_ptr<EntryBase>>;

        std::mutex              m_mutex;
        std::condition_variable m_idle;

        core::Waiter m_waiter;
        Entries      m_entries;

        std::vector<core::Slot>   m_free_slots;
        std::optional<core::Slot> m_running;
        std::thread::id           m_thread_id;
    };
}

// impl
namespace roslike
{
    inline SubHandle::~SubHandle()
    {
        if (auto dispatcher = m_dispatcher.lock(); dispatcher) {
            dispatcher->remove(m_slot);
        }
    }
}
