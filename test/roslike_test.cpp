#include <roslike/registry.hpp>
#include <roslike/timer.hpp>

#include <boost/ut.hpp>

#include <chrono>
#include <ranges>

namespace ut = boost::ut;
namespace sr = std::ranges;
namespace sv = std::views;
namespace rl = roslike;

template <template <typename...> class Template, typename... Args>
concept InstantiableWith = requires { typename Template<Args...>; };

struct Message
{
    int value = 0;
};

struct Message1
{
    float value = 0.0;
};

struct Message2
{
    Message  msg  = {};
    Message1 msg1 = {};
};

struct Message3
{
};

struct NonMove
{
    NonMove(NonMove&&) = delete;
};

static_assert(rl::core::Msg<Message>);
static_assert(rl::core::Msg<Message1>);
static_assert(rl::core::Msg<Message2>);
static_assert(rl::core::Msg<Message3>);
static_assert(not rl::core::Msg<NonMove>);

template <>
struct std::formatter<Message> : std::formatter<std::string_view>
{
    auto format(const Message& msg, auto& ctx) const
    {
        return std::format_to(ctx.out(), "Message{{ {} }}", msg.value);
    }
};

class Watchdog
{
public:
    explicit Watchdog(std::chrono::milliseconds timeout)
        : m_thread{ [=, this](std::stop_token st) { wait(timeout, st); } }
    {
    }

    [[nodiscard]] std::stop_token token() const { return m_abort.get_token(); }

    [[nodiscard]] bool expired() const { return m_expired.load(); }

private:
    void wait(std::chrono::milliseconds timeout, std::stop_token stop_token)
    {
        auto timer = rl::Timer{};
        if (timer.sleep_for(timeout, stop_token)) {
            m_expired.store(true);
            m_abort.request_stop();
        }
    }

    std::stop_source  m_abort;
    std::atomic<bool> m_expired;
    std::jthread      m_thread;
};

static ut::suite<"roslike values semantics"> values_semantics = [] {
    using namespace ut;

    "registry will throw when constructed with 0 sized queue"_test = [] {
        expect(throws<std::runtime_error>([] { rl::Registry{ 0 }; }));
    };

    "Pub is instantiable for any type that conform to rl::Msg"_test = [] {
        static_assert(InstantiableWith<rl::Pub, Message>);
        static_assert(not InstantiableWith<rl::Pub, NonMove>);
    };

    "Pub is instantiable for multiple unique types that conform to rl::Msg"_test = [] {
        static_assert(InstantiableWith<rl::Pub, Message, Message1, Message2>);
        static_assert(not InstantiableWith<rl::Pub, Message, Message1, NonMove>);
        static_assert(not InstantiableWith<rl::Pub, Message, Message>);
        static_assert(not InstantiableWith<rl::Pub, NonMove>);
    };

    "Sub is instantiable for any type that conform to rl::Msg"_test = [] {
        static_assert(InstantiableWith<rl::Sub, Message>);
        static_assert(not InstantiableWith<rl::Sub, NonMove>);
    };

    "Sub is instantiable for multiple unique types that conform to rl::Msg"_test = [] {
        static_assert(InstantiableWith<rl::Sub, Message, Message1, Message2>);
        static_assert(not InstantiableWith<rl::Sub, Message, Message1, NonMove>);
        static_assert(not InstantiableWith<rl::Sub, Message, Message>);
        static_assert(not InstantiableWith<rl::Sub, NonMove>);
    };

    "Pub can be created for any type that conform to rl::Msg via registry"_test = [] {
        auto registry = rl::Registry{};
        auto pub      = registry.create_pub<Message>();

        expect(pub.active()) << fatal;

        auto open = pub.publish(Message{});
        expect(open);
    };

    "Pub can be created for multiple types that conform to rl::Msg via registry"_test = [] {
        auto registry = rl::Registry{};
        auto pub      = registry.create_pub<Message, Message1, Message2>();

        expect(pub.active()) << fatal;

        auto open = pub.publish(Message{});
        expect(open);

        using Values = std::tuple<Message, Message1>;
        auto pub2    = registry.create_pub_tuple<Values>();

        auto open2 = pub2.publish(Message{});
        expect(open2);
    };

    "Sub can be created for any type that conform to rl::Msg"_test = [] {
        auto registry = rl::Registry{};
        auto sub      = registry.create_sub<Message>();

        expect(sub.active()) << fatal;
        std::ignore = sub.try_receive();
    };

    "Sub can be created for multiple types that conform to rl::Msg via registry"_test = [] {
        auto registry = rl::Registry{};
        auto sub      = registry.create_sub<Message, Message1, Message2>();

        expect(sub.active()) << fatal;
        std::ignore = sub.try_receive();

        using Values = std::tuple<Message, Message1>;
        auto sub2    = registry.create_sub_tuple<Values>();

        std::ignore = sub2.try_receive();
    };

    "Pub is copyable, and movable, the copied-from is still valid"_test = [] {
        auto registry = rl::Registry{};
        auto pub      = registry.create_pub<Message>();

        expect(pub.active()) << fatal;
        expect(pub.publish(Message{})) << fatal;

        // copyable
        auto pub2 = pub;

        expect(pub2.active()) << fatal;
        expect(pub2.publish(Message{})) << fatal;

        // movable
        auto pub3 = std::move(pub);

        expect(pub3.active()) << fatal;
        expect(pub3.publish(Message{})) << fatal;

        // moved-from
        expect(not pub.active()) << fatal;
        expect(throws<std::runtime_error>([&] { std::ignore = pub.publish(Message{}); }));
    };

    "Sub is movable, the moved-from instance put into inactive state"_test = [] {
        auto registry = rl::Registry{};
        auto sub      = registry.create_sub<Message>();

        // movable
        auto sub2   = std::move(sub);
        std::ignore = sub2.try_receive();

        expect(not sub.active()) << fatal;

        // moved-from
        auto source = std::stop_source{};
        expect(throws<std::runtime_error>([&] { sub.wait(source.get_token()); }));

        expect(throws<std::runtime_error>([&] { std::ignore = sub.try_receive(); }));
    };
};

static ut::suite<"nonblocking mesaging semantics"> non_blocking_semantics = [] {
    using namespace ut;

    "message published will be queued on its topic before being consumed by subscribers"_test = [] {
        auto registry = rl::Registry{};

        auto pub = registry.create_pub<Message>();

        auto sub1 = registry.create_sub<Message>();
        auto sub2 = registry.create_sub<Message>();

        expect(pub.publish(Message{ .value = 1 })) << fatal;
        expect(pub.publish(Message{ .value = 2 })) << fatal;
        expect(pub.publish(Message{ .value = 3 })) << fatal;

        auto msg11 = sub1.try_receive()->unwrap_msg().content;
        auto msg12 = sub1.try_receive()->unwrap_msg().content;
        auto msg13 = sub1.try_receive()->unwrap_msg().content;

        expect(msg11->value == 1_i);
        expect(msg12->value == 2_i);
        expect(msg13->value == 3_i);

        auto msg21 = sub2.try_receive()->unwrap_msg().content;
        auto msg22 = sub2.try_receive()->unwrap_msg().content;
        auto msg23 = sub2.try_receive()->unwrap_msg().content;

        expect(msg21->value == 1_i);
        expect(msg22->value == 2_i);
        expect(msg23->value == 3_i);
    };

    "when queue is full, old published messages will dropped"_test = [] {
        auto registry = rl::Registry{ 10 };

        auto pub = registry.create_pub<Message>();
        auto sub = registry.create_sub<Message>();

        for (auto i : sv::iota(0, 20)) {
            expect(pub.publish(Message{ .value = i })) << fatal;
        }
        expect(pub.publish(Message{ .value = 20 })) << fatal;

        auto expected = sv::iota(11, 21)                                              //
                      | sv::transform([](int i) { return Message{ .value = i }; })    //
                      | sr::to<std::vector>();

        auto actual = std::vector<Message>{};

        auto first = true;
        while (auto recv = sub.try_receive()) {
            auto msg = recv->unwrap_msg();

            if (std::exchange(first, false)) {
                expect(msg.missed_count == 11_ul);
            }

            actual.push_back(*msg.content);
        }

        expect(sr::equal(expected, actual, {}, &Message::value, &Message::value))
            << [&] { return std::format("expect: {} \n actual: {}", expected, actual); };
    };

    "subscribers only receive messages that got published after they subscribed"_test = [] {
        auto registry = rl::Registry{};

        auto pub = registry.create_pub<Message>();

        auto sub1 = registry.create_sub<Message>();
        expect(pub.publish(Message{ .value = 1 })) << fatal;

        auto sub2 = registry.create_sub<Message>();
        expect(pub.publish(Message{ .value = 2 })) << fatal;

        auto msg11 = sub1.try_receive()->unwrap_msg().content;
        auto msg12 = sub1.try_receive()->unwrap_msg().content;

        expect(msg11->value == 1_i);
        expect(msg12->value == 2_i);

        auto msg21 = sub2.try_receive()->unwrap_msg().content;
        auto msg22 = sub2.try_receive();

        expect(not msg22.has_value()) << fatal;
        expect(msg21->value == 2_i);
    };
};

static ut::suite<"blocking wake up protocol semantics"> wakeup_protocol = [] {
    using namespace ut;
    using namespace std::chrono_literals;

    "no lost wakeup: unpaced burst is received completely"_test = [] {
        constexpr auto iteration = 100uz;
        constexpr auto burst     = 1000uz;
        constexpr auto timeout   = 1s;

        for (auto round : sv::iota(0uz, iteration)) {
            auto registry = rl::Registry{ burst };    // so no Sub left behind

            auto pub = registry.create_pub<Message>();
            auto sub = registry.create_sub<Message>();

            auto watchdog = Watchdog{ timeout };

            auto received = 0uz;
            auto consumer = std::jthread{ [&] {
                while (received < burst) {
                    if (auto recv = sub.wait(watchdog.token()); not recv) {
                        return;    // timed out
                    } else if (recv->is_msg()) {
                        ++received;
                    }
                }
            } };

            for (auto i : sv::iota(0uz, burst)) {
                expect(pub.publish(Message{ .value = static_cast<int>(i) })) << fatal;
            }

            consumer.join();

            expect(not watchdog.expired()) << "watchdog expired at round: " << round << fatal;
            expect(received == burst) << "received count not the same at round: " << round << fatal;
        }
    };

    "no lost wakeup: consumer blocks in wait() wakes for every message"_test = [] {
        constexpr auto iteration = 10000uz;
        constexpr auto timeout   = 10s;

        // clang-format off
        struct Ping { int value; };
        struct Pong { int value; };
        // clang-format on

        auto reg      = rl::Registry{ 4 };
        auto ping_pub = reg.create_pub<Ping>();
        auto pong_sub = reg.create_sub<Pong>();

        auto watchdog = Watchdog{ timeout };

        auto echo = std::jthread{ [&, sub = reg.create_sub<Ping>(), pub = reg.create_pub<Pong>()] mutable {
            for (auto _ : sv::iota(0uz, iteration)) {
                if (auto recv = sub.wait(watchdog.token()); not recv) {
                    return;    // timed out
                } else {
                    auto ping   = recv->unwrap_msg();
                    std::ignore = pub.publish(Pong{ .value = ping.content->value });
                }
            }
        } };

        for (auto round : sv::iota(0uz, iteration)) {
            expect(ping_pub.publish(Ping{ .value = static_cast<int>(round) })) << fatal;

            auto recv = pong_sub.wait(watchdog.token());
            expect(recv.has_value()) << "wake up test stuck at round: " << iteration << fatal;

            auto pong = recv->to_msg();
            expect(pong.has_value()) << fatal;
            expect(pong->content->value == static_cast<int>(round));
        }

        echo.join();

        expect(not watchdog.expired()) << "wake up test watchdog expires";
    };

    // The notify dedup on `Waiter::notify()` and notify requeue on `Cursor::try_receive()` powers this
    "every Topic in a Sub get one turn to be polled before a second regardless the backlog"_test = [] {
        constexpr auto iteration = 500uz;

        auto registry = rl::Registry{};

        auto pub1 = registry.create_pub<Message1>();
        auto pub2 = registry.create_pub<Message2>();

        auto sub = registry.create_sub<Message1, Message2>();

        for (auto i : sv::iota(0uz, iteration)) {
            expect(pub1.publish(Message1{ .value = static_cast<float>(i) })) << fatal;
        }

        expect(pub2.publish(Message2{
            .msg  = Message{ .value = 1 },
            .msg1 = Message1{ .value = 1.0f },
        }));

        auto position = 0;
        while (auto recv = sub.try_receive()) {
            if (std::holds_alternative<rl::core::Recv<Message2>>(recv->variant)) {
                break;
            }
            ++position;
        }

        expect(position <= 1_i);
    };
};

int main()
{
}
