#include "roslike/overload.hpp"
#include "roslike/registry.hpp"
#include "roslike/timer.hpp"

#include <csignal>
#include <print>
#include <thread>

using namespace std::chrono_literals;

namespace rl = roslike;

namespace msg
{
    struct A
    {
        int value;
    };

    struct B
    {
        float value;
    };

    struct C
    {
        std::string string;
    };
}

class Foo
{
public:
    Foo(rl::Registry& registry)
        : m_pub{ registry.create_pub<msg::A, msg::B>() }
        , m_sub{ registry.create_sub<msg::C>() }
    {
    }

    void loop(std::stop_token token)
    {
        auto timer    = rl::Timer{};
        auto counter  = 0;
        auto deadline = std::chrono::steady_clock::now();

        while (not token.stop_requested()) {
            if (not m_pub.publish(msg::A{ .value = counter })) {
                break;
            }

            if (counter % 3 == 0) {
                if (not m_pub.publish(msg::B{ .value = static_cast<float>(counter) / 23.0f })) {
                    break;
                }
            }
            ++counter;

            deadline    += 250ms;
            std::ignore  = timer.sleep_until(deadline, token);
        }
    }

    void handle(std::stop_token token)
    {
        while (auto msg = m_sub.wait(token)) {
            if (auto data = msg->to_msg(); data) {
                handle(*data->content);
            } else {
                std::println("C topic stopped");
                break;
            }
        }
    }

private:
    void handle(const msg::C& c)
    {
        std::println("Foo C: {}", c.string);    //
    }

    rl::Pub<msg::A, msg::B> m_pub;
    rl::Sub<msg::C>         m_sub;
};

class Bar
{
public:
    Bar(rl::Registry& registry)
        : m_pub{ registry.create_pub<msg::A>() }
        , m_sub{ registry.create_sub<msg::B, msg::C>() }
    {
    }

    void loop(std::stop_token token)
    {
        auto timer    = rl::Timer{};
        auto counter  = 3'483'948;
        auto deadline = std::chrono::steady_clock::now();

        while (not token.stop_requested()) {
            while (auto msg = m_sub.try_receive()) {
                handle(*msg);
            }

            if (not m_pub.publish(msg::A{ .value = counter })) {
                break;
            }

            ++counter;

            deadline    += 1000ms;
            std::ignore  = timer.sleep_until(deadline, token);
        }
    }

private:
    void handle(const rl::core::MultiRecv<msg::B, msg::C>& msg)
    {
        msg.visit(rl::Overload{
            [&](const rl::core::Recv<msg::B>& recv_b) {
                if (auto b = recv_b.to_msg()) {
                    std::println("Bar B: {}", b->content->value);
                } else {
                    std::println("msg::B is closed");
                }
            },
            [&](const rl::core::Recv<msg::C>& recv_c) {
                if (auto c = recv_c.to_msg()) {
                    std::println("Bar C: {}", c->content->string);
                } else {
                    std::println("msg::C is closed");
                }
            },
        });
    }

    rl::Pub<msg::A>         m_pub;
    rl::Sub<msg::B, msg::C> m_sub;
};

class Baz
{
public:
    Baz(rl::Registry& registry)
        : m_sub{ registry.create_sub<msg::A, msg::B, msg::C>() }
    {
    }

    void handle(std::stop_token token)
    {
        while (auto msg = m_sub.wait(token)) {
            msg->visit(rl::Overload{
                [&](rl::core::Recv<msg::A>& recv_a) {
                    if (auto a = recv_a.to_msg()) {
                        handle(*a->content);
                    }
                },
                [&](rl::core::Recv<msg::B>& recv_b) {
                    if (auto b = recv_b.to_msg()) {
                        handle(*b->content);
                    }
                },
                [&](rl::core::Recv<msg::C>& recv_c) {
                    if (auto c = recv_c.to_msg()) {
                        handle(*c->content);
                    }
                },
            });
        }
    }

private:
    void handle(const msg::A& a)
    {
        std::println("Baz A: {}", a.value);    //
    }

    void handle(const msg::B& b)
    {
        std::println("Baz B: {}", b.value);    //
    }

    void handle(const msg::C& c)
    {
        std::println("Baz C: {}", c.string);    //
    }

    rl::Sub<msg::A, msg::B, msg::C> m_sub;
};

static std::stop_source stop_source{};

void handle_interrupt(int)
{
    stop_source.request_stop();
}

int main()
{
    std::signal(SIGINT, handle_interrupt);

    auto registry = rl::Registry{};

    auto foo = Foo{ registry };
    auto bar = Bar{ registry };
    auto baz = Baz{ registry };

    auto threads = std::vector<std::jthread>{};

    threads.emplace_back(std::jthread{ [&](std::stop_token st) { foo.loop(st); } });
    threads.emplace_back(std::jthread{ [&](std::stop_token st) { foo.handle(st); } });

    threads.emplace_back(std::jthread{ [&](std::stop_token st) { bar.loop(st); } });

    threads.emplace_back(std::jthread{ [&](std::stop_token st) { baz.handle(st); } });

    auto st       = stop_source.get_token();
    auto pub      = registry.create_pub<msg::C>();
    auto timer    = rl::Timer{};
    auto deadline = std::chrono::steady_clock::now();

    while (not st.stop_requested()) {
        if (not pub.publish(msg::C{ .string = "hello from main thread" })) {
            break;
        };

        deadline    += 5000ms;
        std::ignore  = timer.sleep_until(deadline, st);
    }
}
