#include "../src/session.hpp"
#include <cassert>
#include <functional>
#include <memory>
int main(int argc, char **argv) {
    initialize();
    int port = argc > 1 ? std::stoi(argv[1]) : 42042;
    string prefix = "T" + to_string(randombytes_uniform(10000000));
    Session a, b, c, d, e;
    vector<Session *> users{&a, &b, &c, &d};
    auto connectTo = [&](Session &s, string cmd, string suffix, bool udp = true) {
        s.join("127.0.0.1", port, cmd + " " + prefix + suffix + " orbit-pass", udp);
    };
    auto expect = [&](string name, std::function<bool()> ok, int limit = 4000) {
        auto until = nowMs() + limit;
        while (!ok()) {
            for (auto s : users)
                s->poll((s == &b) ? 1 : (s == &a) ? 2 : 0);
            if (nowMs() > until) {
                std::cerr << "FAIL " << name << " " << a.error << " " << b.error << " " << c.error << " "
                          << d.error << std::endl;
                std::exit(1);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
        std::cout << "PASS " << name << std::endl;
    };
    if (argc > 2) {
        users = {&b};
        b.join("127.0.0.1", port, string("LOGIN ") + argv[2] + " wrong-pass");
        expect("wrong password rejected", [&] { return !b.error.empty() && !b.logged; });
        users.push_back(&a);
        a.join("127.0.0.1", port, string("LOGIN ") + argv[2] + " orbit-pass");
        expect("profile survives restart", [&] { return a.logged && a.me.games >= 1 && a.me.badges; });
        return 0;
    }
    connectTo(a, "REG", "A");
    connectTo(b, "REG", "B", false);
    connectTo(c, "REG", "C");
    connectTo(d, "REG", "D");
    expect("four encrypted registrations + UDP probe",
           [&] { return a.logged && b.logged && c.logged && d.logged && a.viaUdp() && !b.viaUdp(); });
    a.sendText("SAY Всем привет");
    expect("UTF-8 lobby chat", [&] { return b.chat.size() == 1 && b.chat[0].second == "Всем привет"; });
    a.sendText("CREATE");
    d.sendText("BOT");
    expect("two rooms", [&] { return c.rooms.size() >= 2 && a.room && d.playing; });
    b.sendText("JOIN " + to_string(a.room));
    c.sendText("WATCH " + to_string(a.room));
    expect("PvP + spectator + bot in parallel",
           [&] { return a.playing && b.playing && c.playing && c.role == 2 && d.playing; });
    b.sendText("SAY Комната");
    expect("room chat isolated",
           [&] { return !c.chat.empty() && c.chat.back().second == "Комната" && d.chat.empty(); });
    expect(
        "server moves pilots over UDP and TCP-only fallback",
        [&] { return a.game.p[0].x > 270 && a.game.p[1].x < 90 && c.game.tick > 10 && d.game.tick > 10; },
        6500);
    c.sendText("KEY " + to_string(a.room) + " 5");
    auto previousTick = a.game.tick;
    expect("spectator input cannot control either pilot",
           [&] { return a.game.tick > previousTick + 12 && a.game.p[0].y == 396 && a.game.p[1].y == 396; });
    c.sendText("LEAVE");
    expect("spectator exit", [&] { return !c.room && a.playing; });
    expect(
        "real round completes and achievements saved",
        [&] {
            return a.ended && b.ended && a.me.games == 1 && b.me.games == 1 && a.me.badges && b.me.badges &&
                   !a.scores.empty();
        },
        65000);
    expect("bot match complete", [&] { return d.ended && d.me.games == 1; }, 65000);
    a.sendText("CREATE");
    expect("can create another room after results", [&] { return a.room && !a.playing; });
    c.sendText("WATCH " + to_string(a.room));
    expect("can watch waiting room", [&] { return c.room == a.room && c.role == 2 && !c.playing; });
    b.sendText("JOIN " + to_string(a.room));
    expect("second round starts and existing observer switches to play view",
           [&] { return a.playing && b.playing && c.playing; });
    a.sendText("LEAVE");
    expect("early forfeit ends without modifying scores", [&] {
        return !a.room && b.ended && c.ended && b.reason == 2 && a.me.games == 1 && b.me.games == 1;
    });
    Session duplicate;
    users.push_back(&duplicate);
    connectTo(duplicate, "LOGIN", "A");
    expect("duplicate session rejected", [&] { return !duplicate.error.empty() && !duplicate.logged; });
    users.push_back(&e);
    connectTo(e, "REG", "C");
    expect("duplicate registration rejected", [&] { return !e.error.empty() && !e.logged; });
    std::cout << "RELOGIN " << prefix << "A" << std::endl;
}
