#pragma once
#include "game.hpp"
struct Stats {
    string name;
    int games = 0, wins = 0, best = 0, badges = 0;
};
inline std::istream &operator>>(std::istream &in, Stats &p) {
    return in >> p.name >> p.games >> p.wins >> p.best >> p.badges;
}
struct Listing {
    int id;
    string a, b;
    int watchers;
};
class Session {
    Wire tcp;
    Socket udp = bad;
    sockaddr_in addr{};
    int id = 0;
    string credentials;
    int64_t probe = 0, ping = 0, key = 0;
    void datagram(const string &msg) {
        if (udp == bad || !id)
            return;
        string data = to_string(id) + " " + tcp.cipher.seal(msg, 1);
        sendto(udp, data.data(), int(data.size()), 0, (sockaddr *)&addr, sizeof addr);
    }
    void parse(const string &line) {
        std::istringstream in(line);
        string op;
        in >> op;
        if (op == "AA1" && !tcp.cipher.ready) {
            if (!tcp.cipher.negotiate(tail(in), false)) {
                tcp.dead = true;
                return;
            }
            tcp.output = "AA1 " + hex(tcp.cipher.pub, 32) + "\n";
            return;
        }
        if (op == "READY") {
            in >> id;
            sendText(credentials);
            sodium_memzero(credentials.data(), credentials.size());
            credentials.clear();
        }
        if (op == "OK") {
            in >> me.name;
            logged = true;
        }
        if (op == "ERROR") {
            error = tail(in);
        }
        if (op == "ME")
            in >> me;
        if (op == "LIST") {
            rooms.clear();
            Listing r;
            while (in >> r.id >> r.a >> r.b >> r.watchers)
                rooms.push_back(r);
        }
        if (op == "TOP") {
            scores.clear();
            Stats p;
            while (in >> p)
                scores.push_back(p);
        }
        if (op == "CHAT") {
            string who;
            in >> who;
            chat.emplace_back(who, tail(in));
            if (chat.size() > 50)
                chat.erase(chat.begin());
        }
        if (op == "HOME") {
            resetRoom();
            ended = false;
        }
        if (op == "ROOM") {
            int dest;
            in >> dest >> role >> names[0] >> names[1];
            if (dest != room)
                chat.clear();
            room = dest;
            ended = false;
            playing = names[1] != "-";
            game = Game();
            lastState = -181;
        }
        if (op == "STATE") {
            int r, t;
            if (!(in >> r >> t) || !playing || r != room || t <= lastState)
                return;
            lastState = game.tick = t;
            for (auto &u : game.p)
                in >> u.x >> u.y >> u.hp >> u.inv >> u.shield >> u.cool >> u.stars;
            game.field.clear();
            Rock rock{};
            int code;
            while (in >> rock.x >> rock.y >> rock.r >> code) {
                rock.type = code != 0;
                rock.taken = code ? code - 1 : 0;
                game.field.push_back(rock);
            }
        }
        if (op == "END") {
            in >> winner >> points[0] >> points[1] >> reason;
            ended = true;
            resetRoom();
        }
    }
    void resetRoom() {
        room = 0;
        playing = false;
        chat.clear();
    }

  public:
    int room = 0, role = -1, lastState = -181, points[2]{}, winner = -1, reason = 0;
    bool logged = false, playing = false, ended = false;
    int64_t lastUdp = 0;
    string error, names[2];
    Stats me;
    vector<Listing> rooms;
    vector<Stats> scores;
    vector<std::pair<string, string>> chat;
    Game game;
    ~Session() {
        if (udp != bad)
            shut(udp);
    }
    void join(string ip, int port, string auth, bool enableUDP = true) {
        tcp.last = nowMs();
        addr = address(ip, port);
        credentials = auth;
        tcp.fd = socket(AF_INET, SOCK_STREAM, 0);
        if (tcp.fd == bad)
            throw std::runtime_error("socket");
        fast(tcp.fd);
        if (connect(tcp.fd, (sockaddr *)&addr, sizeof addr) != 0) {
#ifdef _WIN32
            if (!busy())
                throw std::runtime_error("connect");
#else
            if (errno != EINPROGRESS)
                throw std::runtime_error("connect");
#endif
            connecting = true;
        }
        if (enableUDP) {
            udp = socket(AF_INET, SOCK_DGRAM, 0);
            if (udp != bad)
                nonblock(udp);
        }
    }
    bool connecting = false;
    bool dead() const { return tcp.dead; }
    bool viaUdp() const { return lastUdp && nowMs() - lastUdp < 1800; }
    void sendText(string s) { tcp.queue(s); }
    void poll(int mask = 0) {
        auto t = nowMs();
        if (connecting) {
            fd_set w, e;
            FD_ZERO(&w);
            FD_SET(tcp.fd, &w);
            e = w;
            timeval tv{};
            int ready = select(int(tcp.fd) + 1, nullptr, &w, &e, &tv);
            if (!ready && t - tcp.last < 4500)
                return;
            int err = 0;
            AddrLen len = sizeof err;
            if (ready < 1 || getsockopt(tcp.fd, SOL_SOCKET, SO_ERROR, (char *)&err, &len) || err) {
                tcp.dead = true;
                return;
            }
            connecting = false;
        }
        tcp.readFrames([this](auto msg) { parse(msg); });
        if (!id || dead()) {
            tcp.flush();
            return;
        }
        if (t - ping > 3500) {
            sendText("PING");
            ping = t;
        }
        if (t - probe > 650) {
            datagram(viaUdp() ? "PROBE 1" : "PROBE 0");
            probe = t;
        }
        if (udp != bad)
            for (int j = 0; j < 20; j++) {
                char buf[4096];
                sockaddr_in a{};
                AddrLen len = sizeof a;
                int n = recvfrom(udp, buf, sizeof buf, 0, (sockaddr *)&a, &len);
                if (n < 1)
                    break;
                if (a.sin_addr.s_addr != addr.sin_addr.s_addr || a.sin_port != addr.sin_port)
                    continue;
                string msg = tcp.cipher.open(string(buf, n), 1);
                if (msg.empty())
                    continue;
                lastUdp = t;
                parse(msg);
            }
        if (playing && role != 2 && t - key >= 24) {
            string move = "KEY " + to_string(room) + " " + to_string(mask);
            if (viaUdp())
                datagram(move);
            else
                sendText(move);
            key = t;
        }
        tcp.flush();
    }
};
