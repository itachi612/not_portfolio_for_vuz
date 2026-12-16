#include "../src/net.hpp"
#ifndef _WIN32
// socketpair exercises production stream framing in controlled chunks.
void check(bool v, const string &name) {
    if (!v)
        throw std::runtime_error(name);
    std::cout << "PASS " << name << '\n';
}
int main() {
    initialize();
    Socket pair[2]{};
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0)
        return 1;
    nonblock(pair[0]);
    Wire receiver;
    receiver.fd = pair[0];
    Wire sender;
    sender.fd = pair[1];
    if (!sender.cipher.negotiate(hex(receiver.cipher.pub, 32), true) ||
        !receiver.cipher.negotiate(hex(sender.cipher.pub, 32), false))
        throw std::runtime_error("Key agreement");
    vector<string> messages;
    auto read = [&] { receiver.readFrames([&](string msg) { messages.push_back(msg); }); };
    auto transmit = [&](const string &bytes) {
        if (send(sender.fd, bytes.data(), bytes.size(), 0) != int(bytes.size()))
            throw std::runtime_error("Send");
    };
    const string first = sender.cipher.seal("ONE") + "\n";
    const string second = sender.cipher.seal("TWO") + "\n";
    transmit(first.substr(0, 5));
    read();
    check(messages.empty() && !receiver.dead, "stream fragment buffered until LF");
    transmit(first.substr(5) + second);
    read();
    check(messages == vector<string>{"ONE", "TWO"} && !receiver.dead,
          "coalesced stream frames parsed in order");
    transmit(second);
    read();
    check(receiver.dead && messages.size() == 2, "duplicate TCP sequence closes stream");

    Cipher tx, rx;
    if (!tx.negotiate(hex(rx.pub, 32), true) || !rx.negotiate(hex(tx.pub, 32), false))
        throw std::runtime_error("UDP key agreement");
    const string old = tx.seal("OLD", 1);
    const string latest = tx.seal("FRESH", 1);
    check(rx.open(latest, 1) == "FRESH" && rx.open(old, 1).empty(), "out-of-order UDP snapshots ignored");
}
#else
int main() { std::cout << "SKIP POSIX socketpair transport checks\n"; }
#endif
