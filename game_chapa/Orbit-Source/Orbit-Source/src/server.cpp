#include "game.hpp"
#include "store.hpp"
#include <memory>

struct Peer : Wire {
    int id, room = 0, role = -1, mask = 0;
    string name;
    sockaddr_in remote{}, udpa{};
    int64_t lastUdp = 0, lastAction = 0, lastChat = 0, lastInput = 0;
    int tries = 0;
};
struct Room {
    int id, owner, guest = 0;
    string names[2];
    Game game;
    bool running = false, bot = false;
};
class Server {
    Socket tcp = bad, udp = bad;
    std::map<int, std::unique_ptr<Peer>> users;
    std::map<int, Room> rooms;
    int nextUser = 1, nextRoom = 1;
    int64_t refresh = 0;
    Store store;

    void lobby(Peer &u) {
        string msg = "LIST";
        for (auto &[id, r] : rooms) {
            int watching = 0;
            for (auto &[_, p] : users)
                if (p->room == id && p->role == 2)
                    ++watching;
            msg += " " + to_string(id) + " " + r.names[0] + " " + (r.running ? r.names[1] : "-") + " " +
                   to_string(watching);
        }
        u.queue(msg);
        u.queue(store.top());
        u.queue("ME " + store.people.at(u.name).stats());
    }
    void update() { refresh = 0; }
    void position(Peer &u, Room &r, int seat) {
        u.room = r.id;
        u.role = seat;
        u.mask = 0;
        u.queue("ROOM " + to_string(r.id) + " " + to_string(seat) + " " + r.names[0] + " " +
                (r.running ? r.names[1] : "-"));
        if (r.running)
            u.queue(r.game.state(r.id));
    }
    void finish(int id, int winner, bool forfeit = false) {
        auto &r = rooms.at(id);
        auto &g = r.game;
        int points[] = {g.p[0].score(g.tick), g.p[1].score(g.tick)};
        if (forfeit)
            points[1 - winner] = 0;
        bool count = r.running && (!forfeit || g.tick >= 300);
        if (count) {
            store.exec("BEGIN IMMEDIATE");
            for (int i = 0; i < (r.bot ? 1 : 2); i++) {
                auto &p = store.people.at(r.names[i]);
                p.games++;
                p.wins += winner == i;
                p.best = std::max(p.best, points[i]);
                p.badges |= 1 | (p.wins ? 2 : 0) | (g.p[i].stars >= 3 ? 4 : 0) |
                            (g.tick >= Game::limit && g.p[i].hp == 3 ? 8 : 0) | (p.games >= 5 ? 16 : 0);
                store.save(p);
            }
            store.exec("COMMIT");
        }
        for (auto &[_, s] : users)
            if (s->room == id) {
                s->queue("END " + to_string(winner) + " " + to_string(points[0]) + " " +
                         to_string(points[1]) + " " + to_string(forfeit ? count ? 1 : 2 : 0));
                s->room = 0;
                s->role = -1;
                s->mask = 0;
            }
        rooms.erase(id);
        update();
    }
    void leave(Peer &u) {
        int id = u.room, role = u.role;
        u.room = 0;
        u.role = -1;
        u.mask = 0;
        if (id && role != 2)
            finish(id, 1 - role, true);
        u.queue("HOME");
        update();
    }
    void handle(Peer &u, const string &line) {
        if (!u.cipher.ready) {
            if (line.substr(0, 4) != "AA1 " || !u.cipher.negotiate(line.substr(4), true)) {
                u.dead = true;
                return;
            }
            u.queue("READY " + to_string(u.id));
            return;
        }
        std::istringstream in(line);
        string op;
        in >> op;
        auto t = nowMs();
        if (op == "PING") {
            u.queue("PONG");
            return;
        }
        if (op == "LOGIN" || op == "REG") {
            if (!u.name.empty())
                return;
            if (t - u.lastAction < 400 || ++u.tries > 10) {
                u.queue("ERROR Подождите или подключитесь заново");
                return;
            }
            u.lastAction = t;
            string nick;
            in >> nick;
            auto pass = tail(in);
            for (auto &[_, p] : users)
                if (!nick.empty() && nick == p->name) {
                    u.queue("ERROR Аккаунт уже в игре");
                    return;
                }
            string err = store.auth(nick, pass, op == "REG");
            if (!err.empty()) {
                u.queue("ERROR " + err);
                return;
            }
            u.name = nick;
            u.queue("OK " + nick);
            lobby(u);
            return;
        }
        if (u.name.empty())
            return;
        if (op == "SAY") {
            string msg = tail(in);
            if (msg.empty() || msg.size() > 180)
                return;
            if (t - u.lastChat < 450) {
                u.queue("ERROR Пауза между сообщениями");
                return;
            }
            u.lastChat = t;
            for (auto &[_, p] : users)
                if (!p->name.empty() && p->room == u.room)
                    p->queue("CHAT " + u.name + " " + msg);
            return;
        }
        if (op == "LEAVE") {
            leave(u);
            return;
        }
        if (u.room) {
            if (op == "KEY") {
                int room, m;
                if ((in >> room >> m) && room == u.room && u.role != 2 && m >= 0 && m <= 31) {
                    u.mask = m;
                    u.lastInput = t;
                }
            }
            return;
        }
        if (op == "CREATE" || op == "BOT") {
            if (rooms.size() >= 24) {
                u.queue("ERROR Нет свободных комнат");
                return;
            }
            auto &r = rooms[nextRoom];
            r.id = nextRoom++;
            r.owner = u.id;
            r.names[0] = u.name;
            if (op == "BOT") {
                r.bot = r.running = true;
                r.names[1] = "ION";
            }
            position(u, r, 0);
            update();
            return;
        }
        if (op == "JOIN" || op == "WATCH") {
            int id;
            if (!(in >> id) || !rooms.count(id)) {
                u.queue("ERROR Комната закрыта");
                return;
            }
            auto &r = rooms.at(id);
            if (op == "WATCH")
                position(u, r, 2);
            else if (!r.running) {
                r.guest = u.id;
                r.names[1] = u.name;
                r.running = true;
                for (auto &[_, s] : users)
                    if (s->room == id)
                        position(*s, r, s->role);
                position(u, r, 1);
            } else
                u.queue("ERROR В комнате уже два пилота");
            update();
        }
    }
    void datagrams() {
        for (int j = 0; j < 128; j++) {
            sockaddr_in a{};
            AddrLen len = sizeof a;
            char b[512];
            int n = recvfrom(udp, b, sizeof b, 0, (sockaddr *)&a, &len);
            if (n < 0)
                return;
            std::istringstream raw(string(b, n));
            int id;
            if (!(raw >> id) || !users.count(id))
                continue;
            auto &u = *users.at(id);
            if (u.remote.sin_addr.s_addr != a.sin_addr.s_addr)
                continue;
            string text = u.cipher.open(tail(raw), 1);
            if (text.empty())
                continue;
            u.udpa = a;
            u.lastUdp = text == "PROBE 0" ? 0 : nowMs();
            if (text == "PROBE 0" || text == "PROBE 1") {
                string msg = u.cipher.seal("ACK", 1);
                sendto(udp, msg.data(), int(msg.size()), 0, (sockaddr *)&a, sizeof a);
            } else if (!u.name.empty() && text.substr(0, 4) == "KEY ")
                handle(u, text);
        }
    }
    void step() {
        vector<int> ended;
        for (auto &[id, r] : rooms)
            if (r.running) {
                auto control = [&](int i) {
                    auto &p = *users.at(i);
                    return nowMs() - p.lastInput < 300 ? p.mask : 0;
                };
                auto &g = r.game;
                if (g.step(control(r.owner), r.bot ? 0 : control(r.guest), r.bot)) {
                    ended.push_back(id);
                    continue;
                }
                if (g.tick % 2 == 0) {
                    string state = g.state(id);
                    for (auto &[_, p] : users)
                        if (p->room == id) {
                            if (p->lastUdp && nowMs() - p->lastUdp < 1800) {
                                string msg = p->cipher.seal(state, 1);
                                sendto(udp, msg.data(), int(msg.size()), 0, (sockaddr *)&p->udpa,
                                       sizeof p->udpa);
                            }
                            if (g.tick % 30 == 0 || !p->lastUdp || nowMs() - p->lastUdp >= 1800)
                                p->queue(state);
                        }
                }
            }
        for (int i : ended)
            finish(i, rooms.at(i).game.winner());
    }

  public:
    void run(const string &ip, int port) {
        auto addr = address(ip, port);
        tcp = socket(AF_INET, SOCK_STREAM, 0);
        udp = socket(AF_INET, SOCK_DGRAM, 0);
#ifndef _WIN32
        int yes = 1;
        setsockopt(tcp, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
#endif
        if (bind(tcp, (sockaddr *)&addr, sizeof addr) || listen(tcp, 32) ||
            bind(udp, (sockaddr *)&addr, sizeof addr))
            throw std::runtime_error("Cannot bind TCP+UDP: port busy?");
        nonblock(tcp);
        nonblock(udp);
        std::cout << "ORBIT / server listening on " << ip << ":" << port
                  << " TCP + UDP\nKeep this window open. Ctrl+C to stop." << std::endl;
        int64_t clock = nowMs() * 60;
        while (true) {
            sockaddr_in a{};
            AddrLen len = sizeof a;
            Socket s = accept(tcp, (sockaddr *)&a, &len);
            if (s != bad) {
                if (users.size() >= 60)
                    shut(s);
                else {
                    fast(s);
                    auto &p = users[nextUser];
                    p = std::make_unique<Peer>();
                    p->fd = s;
                    p->remote = a;
                    p->id = nextUser++;
                    p->output = "AA1 " + hex(p->cipher.pub, 32) + "\n";
                }
            }
            datagrams();
            for (auto it = users.begin(); it != users.end();) {
                auto &p = *it->second;
                p.readFrames([&](string line) { handle(p, line); });
                p.flush();
                if (p.dead) {
                    if (p.room)
                        leave(p);
                    it = users.erase(it);
                } else
                    ++it;
            }
            if (nowMs() >= refresh) {
                for (auto &[_, p] : users)
                    if (!p->name.empty())
                        lobby(*p);
                refresh = nowMs() + 2500;
            }
            int64_t actual = nowMs() * 60;
            clock = std::max(clock, actual - 6000);
            while (clock + 1000 <= actual) {
                step();
                clock += 1000;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
};
int main(int argc, char **argv) {
    try {
        initialize();
        Server s;
        s.run(argc > 1 ? argv[1] : "127.0.0.1", argc > 2 ? std::stoi(argv[2]) : 42042);
    } catch (const std::exception &e) {
        std::cerr << "ORBIT: " << e.what() << std::endl;
        return 1;
    }
}
