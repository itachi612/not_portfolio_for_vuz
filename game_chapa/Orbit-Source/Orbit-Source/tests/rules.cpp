#include "../src/game.hpp"
#include <stdexcept>
void check(bool v, string name) {
    if (!v)
        throw std::runtime_error(name);
    std::cout << "PASS " << name << std::endl;
}
int main() {
    initialize();
    Game g;
    g.tick = 3;
    g.field = {{180, 396, 16, 1, 0}, {180, 396, 8, 1, 1}};
    g.step(16, 0);
    check(g.p[0].hp == 3 && g.p[1].hp == 2, "shield blocks contact");
    check(g.p[0].stars == 1 && g.p[1].stars == 1, "independent crystals");
    g.step(16, 0);
    check(g.p[0].stars == 1 && g.p[1].hp == 2 && g.p[0].cool == 419, "no double pickup or repeated damage");
    g.p[0].x = 16;
    g.p[1].y = 460;
    g.step(1, 8);
    check(g.p[0].x == 14 && g.p[1].y == 462, "bounds");
    g.tick = 3599;
    g.field.clear();
    check(g.step(0, 0) && g.winner() == 0, "time-out and points");
    g.p[0].hp = 0;
    g.p[0].stars = 500;
    check(g.winner() == 1, "survival priority");
    g.p[0] = g.p[1];
    check(g.winner() == 2, "draw");
    Cipher a, b;
    check(a.negotiate(hex(b.pub, 32), true) && b.negotiate(hex(a.pub, 32), false), "key agreement");
    auto packet = a.seal("hello");
    auto altered = packet;
    altered.back() = altered.back() == '0' ? '1' : '0';
    check(b.open(altered).empty() && b.open(packet) == "hello" && b.open(packet).empty(),
          "tamper and replay rejection");
    auto state = a.seal("test", 1);
    check(b.open(state).empty() && b.open(state, 1) == "test", "channel separation");
}
