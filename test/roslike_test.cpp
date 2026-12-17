#include <boost/ut.hpp>
#include <roslike/registry.hpp>

#include <ranges>

namespace ut = boost::ut;
namespace sr = std::ranges;
namespace sv = std::views;
namespace rl = roslike;

struct Message
{
    int value = 0;
};

template <>
struct std::formatter<Message> : std::formatter<std::string_view>
{
    auto format(const Message& msg, auto& ctx) const
    {
        return std::format_to(ctx.out(), "Message{{ {} }}", msg.value);
    }
};

static_assert(rl::Msg<Message>);

int main()
{
    using namespace ut;
    using namespace ut::literals;

    "registry will throw when constructed with 0 sized queue"_test = [] {
        expect(throws<std::runtime_error>([] { rl::Registry{ 0 }; }));
    };

    "Pub can be created for any type that conform to rl::Msg, copyable, and movable"_test = [] {
        auto registry = rl::Registry{};
        auto pub      = registry.create_pub<Message>();
        pub.publish(Message{});

        // copyable
        auto pub2 = pub;
        pub2.publish(Message{});

        // movable
        auto pub3 = std::move(pub);
        pub3.publish(Message{});
    };

    "Sub can be create for any type that conform to rl::Msg, and movable"_test = [] {
        auto registry = rl::Registry{};
        auto sub      = registry.create_sub<Message>();

        // movable
        auto sub2   = std::move(sub);
        std::ignore = sub2.try_receive();
    };

    "message published will be queued on its topic before being consumed by subscribers"_test = [] {
        auto registry = rl::Registry{};

        auto pub = registry.create_pub<Message>();

        auto sub1 = registry.create_sub<Message>();
        auto sub2 = registry.create_sub<Message>();

        pub.publish(Message{ .value = 1 });
        pub.publish(Message{ .value = 2 });
        pub.publish(Message{ .value = 3 });

        auto msg11 = sub1.try_receive()->to_msg()->message;
        auto msg12 = sub1.try_receive()->to_msg()->message;
        auto msg13 = sub1.try_receive()->to_msg()->message;

        expect(msg11->value == 1_i);
        expect(msg12->value == 2_i);
        expect(msg13->value == 3_i);

        auto msg21 = sub2.try_receive()->to_msg()->message;
        auto msg22 = sub2.try_receive()->to_msg()->message;
        auto msg23 = sub2.try_receive()->to_msg()->message;

        expect(msg21->value == 1_i);
        expect(msg22->value == 2_i);
        expect(msg23->value == 3_i);
    };

    "when queue is full, old published messages will dropped"_test = [] {
        auto registry = rl::Registry{ 10 };

        auto pub = registry.create_pub<Message>();
        auto sub = registry.create_sub<Message>();

        for (auto i : sv::iota(0, 20)) {
            pub.publish(Message{ .value = i });
        }
        pub.publish(Message{ .value = 20 });

        auto expected = sv::iota(11, 21)                                              //
                      | sv::transform([](int i) { return Message{ .value = i }; })    //
                      | sr::to<std::vector>();

        auto actual = std::vector<Message>{};

        auto first = true;
        while (auto recv = sub.try_receive()) {
            auto msg = recv->to_msg().value();

            auto miss    = msg.missed_count;
            auto content = msg.message;

            if (std::exchange(first, false)) {
                expect(miss == 11_ul);
            }

            actual.push_back(*content);
        }

        expect(sr::equal(expected, actual, {}, &Message::value, &Message::value))
            << [&] { return std::format("expect: {} \n actual: {}", expected, actual); };
    };

    "subscribers only receive messages that got published after they subscribed"_test = [] {
        auto registry = rl::Registry{};

        auto pub = registry.create_pub<Message>();

        auto sub1 = registry.create_sub<Message>();
        pub.publish(Message{ .value = 1 });

        auto sub2 = registry.create_sub<Message>();
        pub.publish(Message{ .value = 2 });

        auto msg11 = sub1.try_receive()->to_msg()->message;
        auto msg12 = sub1.try_receive()->to_msg()->message;

        expect(msg11->value == 1_i);
        expect(msg12->value == 2_i);

        auto msg21 = sub2.try_receive()->to_msg()->message;
        auto msg22 = sub2.try_receive();

        expect(not msg22.has_value() >> fatal);
        expect(msg21->value == 2_i);
    };
}
